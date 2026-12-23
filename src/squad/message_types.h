#pragma once

#include <cmath>
#include <cstdint>

namespace boots::squad {

// This is a local data contract, not a network protocol. Authentication,
// encryption, authorization, replay protection, and transport framing belong
// in a separately reviewed adapter; no custom cryptography is implemented here.

enum class MessageType : std::uint8_t {
  wearer_status = 1,
  assistance_alert = 2,
  connectivity_status = 3,
  environment_notice = 4,
  guardian_health = 5,
};

enum class WearerStatus : std::uint8_t {
  unknown = 0,
  okay = 1,
  needs_check_in = 2,
};

struct ObservationMetadata {
  std::uint64_t sequence_number{0};
  std::uint64_t created_at_ms{0};
  std::uint64_t expires_at_ms{0};
  float confidence{0.0f};
};

struct WearerStatusMessage {
  std::uint32_t schema_version{1};
  std::uint64_t pseudonymous_sender_id{0};
  ObservationMetadata observation{};
  WearerStatus status{WearerStatus::unknown};
};

// Structural validation only. A valid result does not establish authenticity,
// truth, freshness relative to the receiver's clock, or authorization.
inline bool has_valid_structure(const WearerStatusMessage& message) noexcept {
  const auto status_value = static_cast<std::uint8_t>(message.status);
  return message.schema_version == 1 &&
         message.pseudonymous_sender_id != 0 &&
         message.observation.sequence_number != 0 &&
         message.observation.created_at_ms != 0 &&
         message.observation.expires_at_ms >
             message.observation.created_at_ms &&
         std::isfinite(message.observation.confidence) &&
         message.observation.confidence >= 0.0f &&
         message.observation.confidence <= 1.0f &&
         status_value <= static_cast<std::uint8_t>(WearerStatus::needs_check_in);
}

}  // namespace boots::squad
