#pragma once

#include "squad/message_types.h"
#include "squad/advisory_event.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

struct TransportVerification {
  bool authentication_verified{false};
  bool authorization_verified{false};
  std::uint64_t authenticated_peer_id{0};
  std::size_t encoded_message_bytes{0};
};

enum class AdmissionResult : std::uint8_t {
  accepted = 0, invalid_message, unauthenticated, unauthorized,
  identity_mismatch, unknown_peer, oversized, future_timestamp, expired,
  excessive_lifetime, replay_or_out_of_order, rate_limited, clock_regression
};

// Fixed-storage, single-owner gate. The adapter must provide verified
// authentication and message-specific authorization; this class implements
// neither cryptography nor transport. Peers are provisioned locally only.
// Replay high-water marks are volatile and must be rebound to a fresh,
// authenticated session epoch after process restart.
class SquadAdmissionGate {
 public:
  static constexpr std::size_t kPeerCapacity = 16;
  static constexpr std::size_t kMaximumEncodedBytes = 256;
  static constexpr std::uint64_t kMaximumClockSkewMs = 2000;
  static constexpr std::uint64_t kMaximumMessageLifetimeMs = 60000;
  static constexpr std::uint64_t kMinimumReceiveIntervalMs = 100;

  AdmissionResult authorize_peer(std::uint64_t peer_id) noexcept {
    if (peer_id == 0) return AdmissionResult::invalid_message;
    for (const auto& peer : peers_)
      if (peer.used && peer.peer_id == peer_id) return AdmissionResult::accepted;
    for (auto& peer : peers_) {
      if (!peer.used) {
        peer.used = true;
        peer.peer_id = peer_id;
        return AdmissionResult::accepted;
      }
    }
    return AdmissionResult::unknown_peer;
  }

  bool revoke_peer(std::uint64_t peer_id) noexcept {
    for (auto& peer : peers_) {
      if (peer.used && peer.peer_id == peer_id) {
        peer = PeerState{};
        return true;
      }
    }
    return false;
  }

  // Call only after a separate session registry accepts a strictly newer,
  // adapter-authenticated session epoch. This clears volatile message replay
  // windows without changing the local peer allowlist.
  bool reset_peer_replay_state(std::uint64_t peer_id) noexcept {
    PeerState* peer = find_peer(peer_id);
    if (peer == nullptr) return false;
    peer->last_sequence = 0;
    peer->last_receive_ms = 0;
    peer->last_event_sequence = 0;
    peer->last_event_receive_ms = 0;
    return true;
  }

  AdmissionResult admit(const AdvisoryEvent& event,
                        const TransportVerification& transport,
                        std::uint64_t receiver_now_ms) noexcept {
    if (!has_valid_structure(event) || receiver_now_ms == 0)
      return AdmissionResult::invalid_message;
    if (!transport.authentication_verified) return AdmissionResult::unauthenticated;
    if (!transport.authorization_verified) return AdmissionResult::unauthorized;
    if (transport.authenticated_peer_id == 0 ||
        transport.authenticated_peer_id != event.pseudonymous_sender_id)
      return AdmissionResult::identity_mismatch;
    if (transport.encoded_message_bytes == 0 ||
        transport.encoded_message_bytes > kMaximumEncodedBytes)
      return AdmissionResult::oversized;

    PeerState* peer = find_peer(transport.authenticated_peer_id);
    if (peer == nullptr) return AdmissionResult::unknown_peer;

    if (event.created_at_ms > receiver_now_ms &&
        event.created_at_ms - receiver_now_ms > kMaximumClockSkewMs)
      return AdmissionResult::future_timestamp;
    if (event.expires_at_ms <= receiver_now_ms) return AdmissionResult::expired;
    if (event.expires_at_ms - event.created_at_ms >
        kMaximumAdvisoryEventLifetimeMs)
      return AdmissionResult::excessive_lifetime;
    if (event.sequence_number <= peer->last_event_sequence)
      return AdmissionResult::replay_or_out_of_order;
    if (peer->last_event_receive_ms != 0) {
      if (receiver_now_ms < peer->last_event_receive_ms)
        return AdmissionResult::clock_regression;
      if (receiver_now_ms - peer->last_event_receive_ms <
          kMinimumReceiveIntervalMs)
        return AdmissionResult::rate_limited;
    }

    peer->last_event_sequence = event.sequence_number;
    peer->last_event_receive_ms = receiver_now_ms;
    return AdmissionResult::accepted;
  }

  AdmissionResult admit(const WearerStatusMessage& message,
                        const TransportVerification& transport,
                        std::uint64_t receiver_now_ms) noexcept {
    if (!has_valid_structure(message) || receiver_now_ms == 0)
      return AdmissionResult::invalid_message;
    if (!transport.authentication_verified) return AdmissionResult::unauthenticated;
    if (!transport.authorization_verified) return AdmissionResult::unauthorized;
    if (transport.authenticated_peer_id == 0 ||
        transport.authenticated_peer_id != message.pseudonymous_sender_id)
      return AdmissionResult::identity_mismatch;
    if (transport.encoded_message_bytes == 0 ||
        transport.encoded_message_bytes > kMaximumEncodedBytes)
      return AdmissionResult::oversized;

    PeerState* peer = find_peer(transport.authenticated_peer_id);
    if (peer == nullptr) return AdmissionResult::unknown_peer;

    const auto created = message.observation.created_at_ms;
    const auto expires = message.observation.expires_at_ms;
    if (created > receiver_now_ms &&
        created - receiver_now_ms > kMaximumClockSkewMs)
      return AdmissionResult::future_timestamp;
    if (expires <= receiver_now_ms) return AdmissionResult::expired;
    if (expires - created > kMaximumMessageLifetimeMs)
      return AdmissionResult::excessive_lifetime;
    if (message.observation.sequence_number <= peer->last_sequence)
      return AdmissionResult::replay_or_out_of_order;
    if (peer->last_receive_ms != 0) {
      if (receiver_now_ms < peer->last_receive_ms)
        return AdmissionResult::clock_regression;
      if (receiver_now_ms - peer->last_receive_ms < kMinimumReceiveIntervalMs)
        return AdmissionResult::rate_limited;
    }

    peer->last_sequence = message.observation.sequence_number;
    peer->last_receive_ms = receiver_now_ms;
    return AdmissionResult::accepted;
  }

 private:
  struct PeerState {
    bool used{false};
    std::uint64_t peer_id{0};
    std::uint64_t last_sequence{0};
    std::uint64_t last_receive_ms{0};
    std::uint64_t last_event_sequence{0};
    std::uint64_t last_event_receive_ms{0};
  };

  PeerState* find_peer(std::uint64_t peer_id) noexcept {
    for (auto& peer : peers_)
      if (peer.used && peer.peer_id == peer_id) return &peer;
    return nullptr;
  }

  std::array<PeerState, kPeerCapacity> peers_{};
};

}  // namespace boots::squad
