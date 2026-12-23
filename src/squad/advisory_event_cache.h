#pragma once

#include "squad/advisory_event.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Stores only events already accepted by a separately reviewed admission
// layer. Single-owner, fixed-storage cache; no network or cryptography.
class SquadEventCache {
 public:
  static constexpr std::size_t kPeerCapacity = 16;
  static constexpr std::size_t kEventsPerPeer = 4;
  static constexpr std::size_t kCapacity = kPeerCapacity * kEventsPerPeer;

  enum class StoreResult : std::uint8_t {
    stored = 0, invalid, expired, stale_or_duplicate, peer_capacity,
    peer_event_limit, full
  };

  struct Entry {
    bool occupied{false};
    AdvisoryEvent event{};
  };

  struct Snapshot {
    std::size_t active_events{0};
    std::size_t expired_events{0};
    std::size_t assistance_requests{0};
    std::size_t equipment_updates{0};
    std::size_t environmental_observations{0};
    std::uint64_t newest_age_ms{0};
  };

  StoreResult store_admitted(const AdvisoryEvent& event,
                             std::uint64_t now_ms) noexcept {
    if (!has_valid_structure(event) || now_ms == 0 || event.created_at_ms > now_ms)
      return StoreResult::invalid;
    if (event.expires_at_ms <= now_ms) return StoreResult::expired;

    PeerState* peer = find_peer(event.pseudonymous_sender_id);
    if (peer == nullptr) {
      for (auto& candidate : peers_) {
        if (!candidate.used) {
          candidate.used = true;
          candidate.peer_id = event.pseudonymous_sender_id;
          peer = &candidate;
          break;
        }
      }
      if (peer == nullptr) return StoreResult::peer_capacity;
    }
    if (event.sequence_number <= peer->last_sequence)
      return StoreResult::stale_or_duplicate;

    Entry* free_entry = nullptr;
    Entry* oldest_peer_entry = nullptr;
    std::size_t peer_count = 0;
    for (auto& entry : entries_) {
      if (!entry.occupied) {
        if (free_entry == nullptr) free_entry = &entry;
        continue;
      }
      if (entry.event.expires_at_ms <= now_ms) {
        entry = Entry{};
        if (free_entry == nullptr) free_entry = &entry;
        continue;
      }
      if (entry.event.pseudonymous_sender_id == event.pseudonymous_sender_id) {
        ++peer_count;
        if (oldest_peer_entry == nullptr ||
            entry.event.sequence_number < oldest_peer_entry->event.sequence_number)
          oldest_peer_entry = &entry;
      }
    }

    Entry* destination = free_entry;
    if (peer_count >= kEventsPerPeer) destination = oldest_peer_entry;
    if (destination == nullptr) return StoreResult::full;
    if (peer_count >= kEventsPerPeer && destination == nullptr)
      return StoreResult::peer_event_limit;

    destination->occupied = true;
    destination->event = event;
    peer->last_sequence = event.sequence_number;
    return StoreResult::stored;
  }

  const AdvisoryEvent* find(std::uint64_t peer_id, std::uint64_t sequence,
                            std::uint64_t now_ms) noexcept {
    if (peer_id == 0 || sequence == 0 || now_ms == 0) return nullptr;
    for (auto& entry : entries_) {
      if (!entry.occupied) continue;
      if (entry.event.expires_at_ms <= now_ms) {
        entry = Entry{};
        continue;
      }
      if (entry.event.pseudonymous_sender_id == peer_id &&
          entry.event.sequence_number == sequence) return &entry.event;
    }
    return nullptr;
  }

  Snapshot summarize(std::uint64_t now_ms) noexcept {
    Snapshot out{};
    if (now_ms == 0) return out;
    for (auto& entry : entries_) {
      if (!entry.occupied) continue;
      if (entry.event.expires_at_ms <= now_ms) {
        entry = Entry{};
        ++out.expired_events;
        continue;
      }
      ++out.active_events;
      switch (entry.event.kind) {
        case AdvisoryEventKind::assistance_request: ++out.assistance_requests; break;
        case AdvisoryEventKind::equipment_health: ++out.equipment_updates; break;
        case AdvisoryEventKind::environmental_observation:
          ++out.environmental_observations; break;
      }
      const auto age = now_ms >= entry.event.created_at_ms
                           ? now_ms - entry.event.created_at_ms : 0;
      if (out.active_events == 1 || age < out.newest_age_ms)
        out.newest_age_ms = age;
    }
    return out;
  }

  bool revoke_peer(std::uint64_t peer_id) noexcept {
    bool removed = false;
    for (auto& entry : entries_) {
      if (entry.occupied && entry.event.pseudonymous_sender_id == peer_id) {
        entry = Entry{};
        removed = true;
      }
    }
    for (auto& peer : peers_) {
      if (peer.used && peer.peer_id == peer_id) {
        peer = PeerState{};
        removed = true;
      }
    }
    return removed;
  }

  std::size_t size() const noexcept {
    std::size_t count = 0;
    for (const auto& entry : entries_) if (entry.occupied) ++count;
    return count;
  }

 private:
  struct PeerState {
    bool used{false};
    std::uint64_t peer_id{0};
    std::uint64_t last_sequence{0};
  };

  PeerState* find_peer(std::uint64_t id) noexcept {
    for (auto& peer : peers_)
      if (peer.used && peer.peer_id == id) return &peer;
    return nullptr;
  }

  std::array<PeerState, kPeerCapacity> peers_{};
  std::array<Entry, kCapacity> entries_{};
};

}  // namespace boots::squad
