#pragma once

#include "squad/admission_gate.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Bounded cache of the latest admitted status per peer. Read-only advisory
// data, never a command queue. Update only after admission succeeds. Single
// owner; adapters must serialize access.
class SquadStatusCache {
 public:
  static constexpr std::size_t kCapacity = SquadAdmissionGate::kPeerCapacity;

  enum class StoreResult : std::uint8_t {
    stored = 0, invalid, expired, stale_sequence, full
  };

  struct Entry {
    bool occupied{false};
    std::uint64_t peer_id{0};
    WearerStatusMessage message{};
  };

  struct CacheSnapshot {
    std::size_t fresh_entries{0};
    std::size_t expired_entries{0};
    std::uint64_t newest_age_ms{0};
  };

  StoreResult store_admitted(const WearerStatusMessage& message,
                             std::uint64_t now_ms) noexcept {
    if (!has_valid_structure(message) || now_ms == 0)
      return StoreResult::invalid;
    if (message.observation.expires_at_ms <= now_ms)
      return StoreResult::expired;

    Entry* available = nullptr;
    for (auto& entry : entries_) {
      if (entry.occupied && entry.peer_id == message.pseudonymous_sender_id) {
        if (message.observation.sequence_number <=
            entry.message.observation.sequence_number)
          return StoreResult::stale_sequence;
        entry.message = message;
        return StoreResult::stored;
      }
      if (!entry.occupied && available == nullptr) available = &entry;
      if (entry.occupied && entry.message.observation.expires_at_ms <= now_ms) {
        entry = Entry{};
        if (available == nullptr) available = &entry;
      }
    }
    if (available == nullptr) return StoreResult::full;
    available->occupied = true;
    available->peer_id = message.pseudonymous_sender_id;
    available->message = message;
    return StoreResult::stored;
  }

  const Entry* find(std::uint64_t peer_id, std::uint64_t now_ms) noexcept {
    if (peer_id == 0 || now_ms == 0) return nullptr;
    for (auto& entry : entries_) {
      if (!entry.occupied) continue;
      if (entry.message.observation.expires_at_ms <= now_ms) {
        entry = Entry{};
        continue;
      }
      if (entry.peer_id == peer_id) return &entry;
    }
    return nullptr;
  }

  CacheSnapshot summarize(std::uint64_t now_ms) noexcept {
    CacheSnapshot out{};
    if (now_ms == 0) return out;
    for (auto& entry : entries_) {
      if (!entry.occupied) continue;
      if (entry.message.observation.expires_at_ms <= now_ms) {
        entry = Entry{};
        ++out.expired_entries;
        continue;
      }
      ++out.fresh_entries;
      const auto created = entry.message.observation.created_at_ms;
      const auto age = now_ms >= created ? now_ms - created : 0;
      if (out.fresh_entries == 1 || age < out.newest_age_ms)
        out.newest_age_ms = age;
    }
    return out;
  }

  std::size_t expire(std::uint64_t now_ms) noexcept {
    if (now_ms == 0) return 0;
    std::size_t removed = 0;
    for (auto& entry : entries_) {
      if (entry.occupied && entry.message.observation.expires_at_ms <= now_ms) {
        entry = Entry{};
        ++removed;
      }
    }
    return removed;
  }

  bool revoke_peer(std::uint64_t peer_id) noexcept {
    for (auto& entry : entries_) {
      if (entry.occupied && entry.peer_id == peer_id) {
        entry = Entry{};
        return true;
      }
    }
    return false;
  }

  std::size_t size() const noexcept {
    std::size_t count = 0;
    for (const auto& entry : entries_) if (entry.occupied) ++count;
    return count;
  }

 private:
  std::array<Entry, kCapacity> entries_{};
};

}  // namespace boots::squad
