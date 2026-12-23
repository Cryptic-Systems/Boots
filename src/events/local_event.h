#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::events {

// Events are advisory records, not diagnoses, commands, or proof of danger.
// Producers must be explicit about why an event exists and what evidence it uses.
enum class EventKind : std::uint8_t {
  sensor_degraded = 1,
  observation_missing = 2,
  environmental_condition = 3,
  assistance_requested = 4,
  system_health = 5
};
enum class EventSeverity : std::uint8_t { informational = 1, advisory = 2, urgent = 3 };
enum class EventOrigin : std::uint8_t { local_sensor = 1, wearer_action = 2, system_health = 3 };
enum class EventStatus : std::uint8_t { active = 1, acknowledged = 2, expired = 3, resolved = 4, cancelled = 5 };

struct LocalEvent {
  std::uint32_t schema_version{1};
  std::uint64_t event_id{0};
  EventKind kind{EventKind::system_health};
  EventSeverity severity{EventSeverity::informational};
  EventOrigin origin{EventOrigin::system_health};
  std::uint32_t source_sensor_id{0}; // zero when not tied to a physical sensor
  std::uint64_t source_sequence_number{0};
  std::uint64_t created_at_ms{0};
  std::uint64_t expires_at_ms{0};
  float confidence{0.0f};
};

inline bool has_valid_structure(const LocalEvent& e) noexcept {
  if (e.schema_version != 1 || e.event_id == 0 || e.created_at_ms == 0 ||
      e.expires_at_ms <= e.created_at_ms) return false;
  if (!(e.confidence >= 0.0f && e.confidence <= 1.0f)) return false;
  switch (e.kind) {
    case EventKind::sensor_degraded:
    case EventKind::observation_missing:
    case EventKind::environmental_condition:
    case EventKind::assistance_requested:
    case EventKind::system_health: break;
    default: return false;
  }
  switch (e.severity) {
    case EventSeverity::informational:
    case EventSeverity::advisory:
    case EventSeverity::urgent: break;
    default: return false;
  }
  switch (e.origin) {
    case EventOrigin::local_sensor:
    case EventOrigin::wearer_action:
    case EventOrigin::system_health: break;
    default: return false;
  }
  if (e.origin == EventOrigin::local_sensor && e.source_sensor_id == 0) return false;
  if (e.origin != EventOrigin::local_sensor &&
      (e.source_sensor_id != 0 || e.source_sequence_number != 0)) return false;
  return true;
}

enum class PublishResult : std::uint8_t {
  accepted = 0, invalid_structure, future_created, already_expired,
  duplicate_id, capacity_exceeded
};
enum class AcknowledgeResult : std::uint8_t {
  acknowledged = 0, not_found, already_acknowledged, expired
};
enum class CloseResult : std::uint8_t { closed = 0, not_found, already_closed, invalid_time };

struct EventView {
  LocalEvent event{};
  EventStatus status{EventStatus::active};
};

struct EventCounts {
  std::size_t active{0};
  std::size_t acknowledged{0};
  std::size_t expired{0};
};

class LocalEventLedger {
 public:
  static constexpr std::size_t kCapacity = 32;

  PublishResult publish(const LocalEvent& event, std::uint64_t now_ms) noexcept {
    if (!has_valid_structure(event)) return PublishResult::invalid_structure;
    if (event.created_at_ms > now_ms) return PublishResult::future_created;
    if (event.expires_at_ms <= now_ms) return PublishResult::already_expired;
    for (const auto& slot : slots_) {
      if (slot.used && slot.view.event.event_id == event.event_id)
        return PublishResult::duplicate_id;
    }
    Slot* destination = nullptr;
    Slot* oldest_reclaimable = nullptr;
    for (auto& slot : slots_) {
      if (!slot.used) {
        destination = &slot;
        break;
      }
      const bool reclaimable = slot.view.status == EventStatus::expired ||
          slot.view.status == EventStatus::resolved ||
          slot.view.status == EventStatus::cancelled;
      if (reclaimable &&
          (oldest_reclaimable == nullptr ||
           slot.view.event.expires_at_ms < oldest_reclaimable->view.event.expires_at_ms)) {
        oldest_reclaimable = &slot;
      }
    }
    // Preserve active and acknowledged events. Reclaim an expired record only
    // when the bounded ledger is full; duplicate suppression is therefore
    // guaranteed for every event still retained in the ledger.
    if (destination == nullptr) destination = oldest_reclaimable;
    if (destination == nullptr) return PublishResult::capacity_exceeded;
    destination->used = true;
    destination->view = EventView{event, EventStatus::active};
    return PublishResult::accepted;
  }

  AcknowledgeResult acknowledge(std::uint64_t event_id, std::uint64_t now_ms) noexcept {
    for (auto& slot : slots_) {
      if (!slot.used || slot.view.event.event_id != event_id) continue;
      if (now_ms >= slot.view.event.expires_at_ms) {
        slot.view.status = EventStatus::expired;
        return AcknowledgeResult::expired;
      }
      if (slot.view.status == EventStatus::expired) return AcknowledgeResult::expired;
      if (slot.view.status == EventStatus::acknowledged)
        return AcknowledgeResult::already_acknowledged;
      slot.view.status = EventStatus::acknowledged;
      return AcknowledgeResult::acknowledged;
    }
    return AcknowledgeResult::not_found;
  }

  CloseResult close(std::uint64_t event_id, std::uint64_t now_ms,
                    bool resolved) noexcept {
    if (event_id == 0 || now_ms == 0) return CloseResult::invalid_time;
    for (auto& slot : slots_) {
      if (!slot.used || slot.view.event.event_id != event_id) continue;
      if (now_ms < slot.view.event.created_at_ms) return CloseResult::invalid_time;
      if (slot.view.status == EventStatus::resolved ||
          slot.view.status == EventStatus::cancelled) return CloseResult::already_closed;
      slot.view.status = resolved ? EventStatus::resolved : EventStatus::cancelled;
      return CloseResult::closed;
    }
    return CloseResult::not_found;
  }

  void expire(std::uint64_t now_ms) noexcept {
    for (auto& slot : slots_) {
      if (slot.used && (slot.view.status == EventStatus::active ||
                        slot.view.status == EventStatus::acknowledged) &&
          now_ms >= slot.view.event.expires_at_ms)
        slot.view.status = EventStatus::expired;
    }
  }

  bool find(std::uint64_t event_id, std::uint64_t now_ms, EventView& out) noexcept {
    expire(now_ms);
    for (const auto& slot : slots_) {
      if (slot.used && slot.view.event.event_id == event_id) {
        out = slot.view;
        return true;
      }
    }
    return false;
  }

  std::size_t size() const noexcept {
    std::size_t count = 0;
    for (const auto& slot : slots_) if (slot.used) ++count;
    return count;
  }

  EventCounts counts(std::uint64_t now_ms) const noexcept {
    EventCounts out{};
    for (const auto& slot : slots_) {
      if (!slot.used) continue;
      if (slot.view.status == EventStatus::resolved ||
          slot.view.status == EventStatus::cancelled) continue;
      if (slot.view.status == EventStatus::expired ||
          now_ms >= slot.view.event.expires_at_ms) {
        ++out.expired;
      } else if (slot.view.status == EventStatus::acknowledged) {
        ++out.acknowledged;
      } else {
        ++out.active;
      }
    }
    return out;
  }

 private:
  struct Slot { bool used{false}; EventView view{}; };
  std::array<Slot, kCapacity> slots_{};
};

}  // namespace boots::events
