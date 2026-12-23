#pragma once

#include "squad/admission_gate.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Bounded cache of the latest admitted status per peer. It is a read-only
// advisory data store, not a command queue. Call update only after admission
// succeeds; the cache performs its own identity/expiry checks as defense in
// depth. Single-owner API; adapters must serialize access.
class SquadStatusCache {
 public:
  static constexpr std::size_t kCapacity = SquadAdmissionGate::kPeerCapacity;

  enum class StoreResult : std::uint8_t {
    stored = 0, invalid, expired, unknown_peer, full
  };

  struct Entry {
    bool occupied{false};
    std::uint64_t peer_id{0};
    WearerStatusMessage message{};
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
