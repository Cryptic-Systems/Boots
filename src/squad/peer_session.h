#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Descriptive lifecycle only. Authentication and authorization are verified
// by an external, reviewed adapter; this registry performs no cryptography.
enum class PeerSessionState : std::uint8_t {
  unprovisioned = 0,
  provisioned,
  authenticated,
  disconnected,
  expired,
  revoked
};

enum class PeerSessionResult : std::uint8_t {
  accepted = 0,
  invalid,
  capacity,
  unknown_peer,
  already_provisioned,
  unauthenticated,
  unauthorized,
  identity_mismatch,
  invalid_epoch,
  stale_epoch,
  expired_session,
  excessive_lifetime,
  not_authenticated,
  clock_regression
};

struct SessionVerification {
  bool authentication_verified{false};
  bool authorization_verified{false};
  std::uint64_t authenticated_peer_id{0};
  std::uint64_t session_epoch{0};
  std::uint64_t expires_at_ms{0};
};

// Minimal state safe to persist locally: identity, revocation and epoch high-water
// mark. Live authentication and expiry are intentionally never restored.
struct PersistentPeerRecord {
  std::uint64_t peer_id{0};
  std::uint64_t last_epoch{0};
  bool revoked{false};
};

// Fixed-capacity, single-owner peer-session lifecycle. Provisioning is a
// local administrative action. Establishment accepts only adapter-verified
// identity and a strictly increasing epoch. No network or key material is
// stored here. Persistent records contain no credentials or live sessions.
class PeerSessionRegistry {
 public:
  static constexpr std::size_t kPeerCapacity = 16;
  static constexpr std::uint64_t kMaximumSessionLifetimeMs = 24ULL * 60ULL * 60ULL * 1000ULL;

  PeerSessionResult provision_peer(std::uint64_t peer_id) noexcept {
    if (peer_id == 0) return PeerSessionResult::invalid;
    if (auto* existing = find(peer_id)) {
      if (existing->state != PeerSessionState::revoked)
        return PeerSessionResult::already_provisioned;
      existing->state = PeerSessionState::provisioned;
      existing->established_at_ms = 0;
      existing->expires_at_ms = 0;
      existing->session_epoch = 0;
      return PeerSessionResult::accepted;  // Retain last_epoch across reprovisioning.
    }
    for (auto& peer : peers_) {
      if (!peer.used) {
        peer.used = true;
        peer.peer_id = peer_id;
        peer.state = PeerSessionState::provisioned;
        return PeerSessionResult::accepted;
      }
    }
    return PeerSessionResult::capacity;
  }

  PeerSessionResult establish(std::uint64_t expected_peer_id,
                              const SessionVerification& verification,
                              std::uint64_t now_ms) noexcept {
    const auto clock = advance_clock(now_ms);
    if (clock != PeerSessionResult::accepted) return clock;
    if (expected_peer_id == 0 || verification.authenticated_peer_id == 0 ||
        verification.session_epoch == 0 || verification.expires_at_ms == 0)
      return PeerSessionResult::invalid;
    if (verification.authenticated_peer_id != expected_peer_id)
      return PeerSessionResult::identity_mismatch;
    if (!verification.authentication_verified) return PeerSessionResult::unauthenticated;
    if (!verification.authorization_verified) return PeerSessionResult::unauthorized;

    Peer* peer = find(expected_peer_id);
    if (peer == nullptr) return PeerSessionResult::unknown_peer;
    if (peer->state == PeerSessionState::revoked)
      return PeerSessionResult::unknown_peer;
    if (verification.session_epoch <= peer->last_epoch)
      return PeerSessionResult::stale_epoch;
    if (verification.expires_at_ms <= now_ms)
      return PeerSessionResult::expired_session;
    if (verification.expires_at_ms - now_ms > kMaximumSessionLifetimeMs)
      return PeerSessionResult::excessive_lifetime;

    peer->session_epoch = verification.session_epoch;
    peer->last_epoch = verification.session_epoch;
    peer->established_at_ms = now_ms;
    peer->expires_at_ms = verification.expires_at_ms;
    peer->state = PeerSessionState::authenticated;
    return PeerSessionResult::accepted;
  }

  PeerSessionResult disconnect(std::uint64_t peer_id,
                               std::uint64_t now_ms) noexcept {
    const auto clock = advance_clock(now_ms);
    if (clock != PeerSessionResult::accepted) return clock;
    Peer* peer = find(peer_id);
    if (peer == nullptr || peer->state == PeerSessionState::revoked)
      return PeerSessionResult::unknown_peer;
    refresh(*peer, now_ms);
    if (peer->state != PeerSessionState::authenticated)
      return PeerSessionResult::not_authenticated;
    peer->state = PeerSessionState::disconnected;
    return PeerSessionResult::accepted;
  }

  PeerSessionResult revoke(std::uint64_t peer_id,
                           std::uint64_t now_ms) noexcept {
    const auto clock = advance_clock(now_ms);
    if (clock != PeerSessionResult::accepted) return clock;
    Peer* peer = find(peer_id);
    if (peer == nullptr) return PeerSessionResult::unknown_peer;
    peer->state = PeerSessionState::revoked;
    peer->session_epoch = 0;
    peer->established_at_ms = 0;
    peer->expires_at_ms = 0;
    return PeerSessionResult::accepted;
  }

  PeerSessionResult query_state(std::uint64_t peer_id, std::uint64_t now_ms,
                                 PeerSessionState& out_state) noexcept {
    const auto clock = advance_clock(now_ms);
    if (clock != PeerSessionResult::accepted) return clock;
    Peer* peer = find(peer_id);
    if (peer == nullptr) {
      out_state = PeerSessionState::unprovisioned;
      return PeerSessionResult::accepted;
    }
    refresh(*peer, now_ms);
    out_state = peer->state;
    return PeerSessionResult::accepted;
  }

  // Convenience query. Use query_state when callers must distinguish an
  // unknown peer from a clock error.
  PeerSessionState state(std::uint64_t peer_id, std::uint64_t now_ms) noexcept {
    PeerSessionState out = PeerSessionState::unprovisioned;
    (void)query_state(peer_id, now_ms, out);
    return out;
  }

  bool is_authenticated(std::uint64_t peer_id,
                        std::uint64_t now_ms) noexcept {
    return state(peer_id, now_ms) == PeerSessionState::authenticated;
  }

  std::uint64_t session_epoch(std::uint64_t peer_id,
                              std::uint64_t now_ms) noexcept {
    if (advance_clock(now_ms) != PeerSessionResult::accepted) return 0;
    Peer* peer = find(peer_id);
    if (peer == nullptr) return 0;
    refresh(*peer, now_ms);
    return peer->state == PeerSessionState::authenticated ? peer->session_epoch : 0;
  }

  std::size_t expire(std::uint64_t now_ms) noexcept {
    if (advance_clock(now_ms) != PeerSessionResult::accepted) return 0;
    std::size_t count = 0;
    for (auto& peer : peers_) {
      if (!peer.used) continue;
      const auto before = peer.state;
      refresh(peer, now_ms);
      if (before != PeerSessionState::expired &&
          peer.state == PeerSessionState::expired) ++count;
    }
    return count;
  }

  bool persistent_record_at(std::size_t index,
                            PersistentPeerRecord& out) const noexcept {
    if (index >= peers_.size() || !peers_[index].used) return false;
    out.peer_id = peers_[index].peer_id;
    out.last_epoch = peers_[index].last_epoch;
    out.revoked = peers_[index].state == PeerSessionState::revoked;
    return true;
  }

  // Restore is allowed only into an empty candidate registry. It deliberately
  // restores peers as PROVISIONED or REVOKED, never AUTHENTICATED.
  bool restore_persistent_record(const PersistentPeerRecord& record) noexcept {
    if (record.peer_id == 0) return false;
    if (find(record.peer_id) != nullptr) return false;
    for (auto& peer : peers_) {
      if (!peer.used) {
        peer.used = true;
        peer.peer_id = record.peer_id;
        peer.last_epoch = record.last_epoch;
        peer.session_epoch = 0;
        peer.established_at_ms = 0;
        peer.expires_at_ms = 0;
        peer.state = record.revoked ? PeerSessionState::revoked
                                    : PeerSessionState::provisioned;
        return true;
      }
    }
    return false;
  }

  std::size_t stored_peer_count() const noexcept {
    std::size_t count = 0;
    for (const auto& peer : peers_) if (peer.used) ++count;
    return count;
  }

  std::size_t provisioned_count() const noexcept {
    std::size_t count = 0;
    for (const auto& peer : peers_)
      if (peer.used && peer.state != PeerSessionState::revoked) ++count;
    return count;
  }

 private:
  struct Peer {
    bool used{false};
    std::uint64_t peer_id{0};
    PeerSessionState state{PeerSessionState::unprovisioned};
    std::uint64_t session_epoch{0};
    std::uint64_t last_epoch{0};
    std::uint64_t established_at_ms{0};
    std::uint64_t expires_at_ms{0};
  };

  Peer* find(std::uint64_t peer_id) noexcept {
    if (peer_id == 0) return nullptr;
    for (auto& peer : peers_)
      if (peer.used && peer.peer_id == peer_id) return &peer;
    return nullptr;
  }

  PeerSessionResult advance_clock(std::uint64_t now_ms) noexcept {
    if (now_ms == 0) return PeerSessionResult::invalid;
    if (last_now_ms_ != 0 && now_ms < last_now_ms_)
      return PeerSessionResult::clock_regression;
    last_now_ms_ = now_ms;
    return PeerSessionResult::accepted;
  }

  static void refresh(Peer& peer, std::uint64_t now_ms) noexcept {
    if ((peer.state == PeerSessionState::authenticated ||
         peer.state == PeerSessionState::disconnected) &&
        peer.expires_at_ms <= now_ms) {
      peer.state = PeerSessionState::expired;
      peer.session_epoch = 0;
    }
  }

  std::array<Peer, kPeerCapacity> peers_{};
  std::uint64_t last_now_ms_{0};
};

}  // namespace boots::squad
