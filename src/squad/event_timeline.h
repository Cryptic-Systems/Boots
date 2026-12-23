#pragma once

#include "squad/advisory_event.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Human-readable, local-only history of already-admitted advisory events.
// Acknowledgement records that this local guardian displayed/handled the
// notice; it never changes the sender's event or asserts that the situation
// is resolved. Single-owner fixed storage; no allocation or transport I/O.
class SquadEventTimeline {
 public:
  static constexpr std::size_t kCapacity = 64;

  enum class State : std::uint8_t { active = 0, acknowledged, expired, resolved, cancelled };

  enum class Result : std::uint8_t {
    stored = 0, invalid, expired, duplicate, full,
    not_found, already_acknowledged, invalid_acknowledgement,
    already_closed, not_assistance_request
  };

  struct Entry {
    bool occupied{false};
    AdvisoryEvent event{};
    State state{State::active};
    std::uint64_t acknowledged_at_ms{0};
    std::uint64_t acknowledging_guardian_id{0};
    std::uint64_t closed_at_ms{0};
    std::uint64_t closing_guardian_id{0};
  };

  struct Snapshot {
    std::size_t active{0};
    std::size_t acknowledged{0};
    std::size_t expired{0};
    std::size_t resolved{0};
    std::size_t cancelled{0};
    std::size_t retained{0};
    std::size_t assistance_requests{0};
    std::size_t equipment_health_updates{0};
    std::size_t environmental_observations{0};
    std::size_t dropped_oldest{0};
  };

  Result record_admitted(const AdvisoryEvent& event,
                         std::uint64_t now_ms) noexcept {
    if (!has_valid_structure(event) || now_ms == 0 ||
        event.created_at_ms > now_ms) return Result::invalid;
    if (event.expires_at_ms <= now_ms) return Result::expired;

    for (const auto& entry : entries_) {
      if (entry.occupied &&
          entry.event.pseudonymous_sender_id == event.pseudonymous_sender_id &&
          entry.event.sequence_number == event.sequence_number)
        return Result::duplicate;
    }

    Entry* destination = nullptr;
    for (auto& entry : entries_) {
      if (!entry.occupied) { destination = &entry; break; }
    }
    if (destination == nullptr) {
      // Bounded history: reclaim the oldest retained record, never allocate.
      destination = &entries_[oldest_index_];
      oldest_index_ = (oldest_index_ + 1) % kCapacity;
      ++dropped_oldest_;
    }
    *destination = Entry{};
    destination->occupied = true;
    destination->event = event;
    destination->state = State::active;
    return Result::stored;
  }

  Result acknowledge(std::uint64_t peer_id, std::uint64_t sequence,
                     std::uint64_t local_guardian_id,
                     std::uint64_t now_ms) noexcept {
    if (peer_id == 0 || sequence == 0 || local_guardian_id == 0 ||
        now_ms == 0) return Result::invalid_acknowledgement;
    Entry* entry = find_entry(peer_id, sequence);
    if (entry == nullptr) return Result::not_found;
    refresh_expiry(*entry, now_ms);
    if (entry->state == State::expired) return Result::expired;
    if (entry->state == State::acknowledged) return Result::already_acknowledged;
    if (entry->state == State::resolved || entry->state == State::cancelled)
      return Result::already_closed;
    if (now_ms < entry->event.created_at_ms)
      return Result::invalid_acknowledgement;
    entry->state = State::acknowledged;
    entry->acknowledged_at_ms = now_ms;
    entry->acknowledging_guardian_id = local_guardian_id;
    return Result::stored;
  }

  // Resolution and cancellation are explicit local lifecycle actions. They
  // are restricted to assistance requests and remain possible after expiry,
  // so an expired request can be closed without rewriting its history.
  Result close_assistance(std::uint64_t peer_id, std::uint64_t sequence,
                          std::uint64_t local_guardian_id,
                          std::uint64_t now_ms, bool resolved) noexcept {
    if (peer_id == 0 || sequence == 0 || local_guardian_id == 0 ||
        now_ms == 0) return Result::invalid_acknowledgement;
    Entry* entry = find_entry(peer_id, sequence);
    if (entry == nullptr) return Result::not_found;
    refresh_expiry(*entry, now_ms);
    if (entry->event.kind != AdvisoryEventKind::assistance_request)
      return Result::not_assistance_request;
    if (entry->state == State::resolved || entry->state == State::cancelled)
      return Result::already_closed;
    if (now_ms < entry->event.created_at_ms)
      return Result::invalid_acknowledgement;
    entry->state = resolved ? State::resolved : State::cancelled;
    entry->closed_at_ms = now_ms;
    entry->closing_guardian_id = local_guardian_id;
    return Result::stored;
  }

  Result resolve_assistance(std::uint64_t peer_id, std::uint64_t sequence,
                            std::uint64_t local_guardian_id,
                            std::uint64_t now_ms) noexcept {
    return close_assistance(peer_id, sequence, local_guardian_id, now_ms, true);
  }

  Result cancel_assistance(std::uint64_t peer_id, std::uint64_t sequence,
                           std::uint64_t local_guardian_id,
                           std::uint64_t now_ms) noexcept {
    return close_assistance(peer_id, sequence, local_guardian_id, now_ms, false);
  }

  bool find(std::uint64_t peer_id, std::uint64_t sequence,
            std::uint64_t now_ms, Entry& out) noexcept {
    if (peer_id == 0 || sequence == 0 || now_ms == 0) return false;
    Entry* entry = find_entry(peer_id, sequence);
    if (entry == nullptr) return false;
    refresh_expiry(*entry, now_ms);
    out = *entry;
    return true;
  }

  Snapshot summarize(std::uint64_t now_ms) noexcept {
    Snapshot out{};
    if (now_ms == 0) return out;
    out.dropped_oldest = dropped_oldest_;
    for (auto& entry : entries_) {
      if (!entry.occupied) continue;
      refresh_expiry(entry, now_ms);
      ++out.retained;
      switch (entry.state) {
        case State::active:
          ++out.active;
          count_kind(entry.event.kind, out);
          break;
        case State::acknowledged: ++out.acknowledged; break;
        case State::expired: ++out.expired; break;
        case State::resolved: ++out.resolved; break;
        case State::cancelled: ++out.cancelled; break;
      }
    }
    return out;
  }

  bool entry_at(std::size_t index, std::uint64_t now_ms,
                Entry& out) noexcept {
    if (index >= kCapacity || now_ms == 0 || !entries_[index].occupied)
      return false;
    refresh_expiry(entries_[index], now_ms);
    out = entries_[index];
    return true;
  }

  // Restore one validated record from a local archive. The caller must
  // first verify that the archive belongs to the current monotonic-clock
  // session; elapsedRealtime timestamps are not portable across device boots.
  Result restore_entry(const Entry& restored, std::uint64_t now_ms) noexcept {
    if (!restored.occupied || now_ms == 0 ||
        !has_valid_structure(restored.event) ||
        restored.event.created_at_ms > now_ms ||
        restored.event.expires_at_ms <= restored.event.created_at_ms)
      return Result::invalid;
    if (restored.state != State::active &&
        restored.state != State::acknowledged &&
        restored.state != State::expired &&
        restored.state != State::resolved &&
        restored.state != State::cancelled) return Result::invalid;
    const bool has_acknowledgement =
        restored.acknowledged_at_ms != 0 ||
        restored.acknowledging_guardian_id != 0;
    if (has_acknowledgement) {
      if (restored.acknowledged_at_ms < restored.event.created_at_ms ||
          restored.acknowledged_at_ms > now_ms ||
          restored.acknowledging_guardian_id == 0)
        return Result::invalid_acknowledgement;
    }
    if (restored.state == State::acknowledged && !has_acknowledgement)
      return Result::invalid_acknowledgement;
    if (restored.state == State::active && has_acknowledgement)
      return Result::invalid_acknowledgement;
    const bool has_closure = restored.closed_at_ms != 0 || restored.closing_guardian_id != 0;
    if (has_closure) {
      if (restored.closed_at_ms < restored.event.created_at_ms ||
          restored.closed_at_ms > now_ms || restored.closing_guardian_id == 0 ||
          (restored.state != State::resolved && restored.state != State::cancelled))
        return Result::invalid;
    }
    if ((restored.state == State::resolved || restored.state == State::cancelled) &&
        (!has_closure || restored.event.kind != AdvisoryEventKind::assistance_request))
      return Result::invalid;
    for (const auto& entry : entries_) {
      if (entry.occupied &&
          entry.event.pseudonymous_sender_id == restored.event.pseudonymous_sender_id &&
          entry.event.sequence_number == restored.event.sequence_number)
        return Result::duplicate;
    }
    Entry* destination = nullptr;
    for (auto& entry : entries_) {
      if (!entry.occupied) { destination = &entry; break; }
    }
    if (destination == nullptr) return Result::full;
    *destination = restored;
    if (destination->event.expires_at_ms <= now_ms &&
        (destination->state == State::active || destination->state == State::acknowledged))
      destination->state = State::expired;
    return Result::stored;
  }

  std::size_t size() const noexcept {
    std::size_t count = 0;
    for (const auto& entry : entries_) if (entry.occupied) ++count;
    return count;
  }

  void restore_dropped_oldest(std::size_t count) noexcept {
    dropped_oldest_ = count;
  }

  static const char* summary(const AdvisoryEvent& event) noexcept {
    switch (event.kind) {
      case AdvisoryEventKind::assistance_request:
        return event.reason_or_channel ==
            static_cast<std::uint8_t>(AssistanceReason::check_in_requested)
            ? "Check-in requested" : "Assistance requested";
      case AdvisoryEventKind::equipment_health:
        switch (static_cast<EquipmentComponent>(event.reason_or_channel)) {
          case EquipmentComponent::battery: return "Battery status update";
          case EquipmentComponent::sensor_cluster: return "Sensor cluster update";
          case EquipmentComponent::audio_path: return "Audio path update";
          case EquipmentComponent::guardian_compute: return "Guardian compute update";
          case EquipmentComponent::enclosure: return "Enclosure status update";
        }
        return "Equipment status update";
      case AdvisoryEventKind::environmental_observation:
        switch (static_cast<EnvironmentChannel>(event.reason_or_channel)) {
          case EnvironmentChannel::ambient_temperature: return "Ambient temperature";
          case EnvironmentChannel::relative_humidity: return "Relative humidity";
          case EnvironmentChannel::ambient_illuminance: return "Ambient light";
          case EnvironmentChannel::barometric_pressure: return "Barometric pressure";
          case EnvironmentChannel::water_contact: return "Water contact observation";
        }
        return "Environmental observation";
    }
    return "Advisory event";
  }

 private:
  static void count_kind(AdvisoryEventKind kind, Snapshot& out) noexcept {
    switch (kind) {
      case AdvisoryEventKind::assistance_request: ++out.assistance_requests; break;
      case AdvisoryEventKind::equipment_health: ++out.equipment_health_updates; break;
      case AdvisoryEventKind::environmental_observation:
        ++out.environmental_observations; break;
    }
  }

  static void refresh_expiry(Entry& entry, std::uint64_t now_ms) noexcept {
    if (entry.occupied && entry.state != State::expired &&
        entry.event.expires_at_ms <= now_ms &&
        (entry.state == State::active || entry.state == State::acknowledged))
      entry.state = State::expired;
  }

  Entry* find_entry(std::uint64_t peer_id, std::uint64_t sequence) noexcept {
    for (auto& entry : entries_)
      if (entry.occupied &&
          entry.event.pseudonymous_sender_id == peer_id &&
          entry.event.sequence_number == sequence) return &entry;
    return nullptr;
  }

  std::array<Entry, kCapacity> entries_{};
  std::size_t oldest_index_{0};
  std::size_t dropped_oldest_{0};
};

}  // namespace boots::squad
