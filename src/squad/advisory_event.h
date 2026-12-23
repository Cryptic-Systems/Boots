#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Shared events are bounded advisory observations only. They are never
// executable commands and cannot alter another guardian's local policy.
enum class AdvisoryEventKind : std::uint8_t {
  assistance_request = 1,
  equipment_health = 2,
  environmental_observation = 3,
};

enum class EventSourceKind : std::uint8_t {
  wearer_input = 1,
  local_guardian = 2,
  physical_sensor = 3,
  equipment_monitor = 4,
};

enum class AssistanceReason : std::uint8_t {
  check_in_requested = 1,
  assistance_requested = 2,
};

enum class EquipmentComponent : std::uint8_t {
  battery = 1,
  sensor_cluster = 2,
  audio_path = 3,
  guardian_compute = 4,
  enclosure = 5,
};

enum class EquipmentCondition : std::uint8_t {
  operational = 1,
  degraded = 2,
  unavailable = 3,
};

enum class EnvironmentChannel : std::uint8_t {
  ambient_temperature = 1,
  relative_humidity = 2,
  ambient_illuminance = 3,
  barometric_pressure = 4,
  water_contact = 5,
};

enum class EventValueUnit : std::uint8_t {
  none = 0,
  celsius = 1,
  percent = 2,
  lux = 3,
  hectopascal = 4,
  boolean = 5,
};

inline constexpr std::uint64_t kMaximumAdvisoryEventLifetimeMs = 24ULL * 60ULL * 60ULL * 1000ULL;

struct AdvisoryEvent {
  std::uint32_t schema_version{1};
  std::uint64_t pseudonymous_sender_id{0};
  std::uint64_t sequence_number{0};
  std::uint64_t created_at_ms{0};
  std::uint64_t expires_at_ms{0};
  std::uint64_t source_id{0};
  EventSourceKind source_kind{EventSourceKind::local_guardian};
  AdvisoryEventKind kind{AdvisoryEventKind::assistance_request};
  std::uint8_t severity{0};  // 0..3; descriptive priority, not a threat score.
  float confidence{0.0f};
  std::uint8_t reason_or_channel{0};
  std::uint8_t condition{0};
  EventValueUnit value_unit{EventValueUnit::none};
  float value{0.0f};
};

inline bool has_valid_structure(const AdvisoryEvent& event) noexcept {
  const auto source = static_cast<std::uint8_t>(event.source_kind);
  const auto kind = static_cast<std::uint8_t>(event.kind);
  const auto unit = static_cast<std::uint8_t>(event.value_unit);
  if (event.schema_version != 1 || event.pseudonymous_sender_id == 0 ||
      event.sequence_number == 0 || event.created_at_ms == 0 ||
      event.expires_at_ms <= event.created_at_ms ||
      event.expires_at_ms - event.created_at_ms > kMaximumAdvisoryEventLifetimeMs ||
      event.source_id == 0 ||
      source < static_cast<std::uint8_t>(EventSourceKind::wearer_input) ||
      source > static_cast<std::uint8_t>(EventSourceKind::equipment_monitor) ||
      kind < static_cast<std::uint8_t>(AdvisoryEventKind::assistance_request) ||
      kind > static_cast<std::uint8_t>(AdvisoryEventKind::environmental_observation) ||
      event.severity > 3 || !std::isfinite(event.confidence) ||
      event.confidence < 0.0f || event.confidence > 1.0f ||
      unit > static_cast<std::uint8_t>(EventValueUnit::boolean) ||
      !std::isfinite(event.value)) return false;

  switch (event.kind) {
    case AdvisoryEventKind::assistance_request:
      return (event.source_kind == EventSourceKind::wearer_input ||
              event.source_kind == EventSourceKind::local_guardian) &&
             event.reason_or_channel >=
                 static_cast<std::uint8_t>(AssistanceReason::check_in_requested) &&
             event.reason_or_channel <=
                 static_cast<std::uint8_t>(AssistanceReason::assistance_requested) &&
             event.condition == 0 && event.value_unit == EventValueUnit::none &&
             event.value == 0.0f;
    case AdvisoryEventKind::equipment_health:
      return event.reason_or_channel >= static_cast<std::uint8_t>(EquipmentComponent::battery) &&
             event.reason_or_channel <= static_cast<std::uint8_t>(EquipmentComponent::enclosure) &&
             event.source_kind == EventSourceKind::equipment_monitor && event.condition >=
                 static_cast<std::uint8_t>(EquipmentCondition::operational) &&
             event.condition <=
                 static_cast<std::uint8_t>(EquipmentCondition::unavailable) &&
             event.value_unit == EventValueUnit::none && event.value == 0.0f;
    case AdvisoryEventKind::environmental_observation: {
      if (event.source_kind != EventSourceKind::physical_sensor ||
          event.reason_or_channel <
              static_cast<std::uint8_t>(EnvironmentChannel::ambient_temperature) ||
          event.reason_or_channel >
              static_cast<std::uint8_t>(EnvironmentChannel::water_contact) ||
          event.condition != 0) return false;
      const auto channel = static_cast<EnvironmentChannel>(event.reason_or_channel);
      const EventValueUnit expected =
          channel == EnvironmentChannel::ambient_temperature ? EventValueUnit::celsius :
          channel == EnvironmentChannel::relative_humidity ? EventValueUnit::percent :
          channel == EnvironmentChannel::ambient_illuminance ? EventValueUnit::lux :
          channel == EnvironmentChannel::barometric_pressure ? EventValueUnit::hectopascal :
          EventValueUnit::boolean;
      if (event.value_unit != expected) return false;
      if (channel == EnvironmentChannel::ambient_temperature &&
          (event.value < -100.0f || event.value > 100.0f)) return false;
      if (channel == EnvironmentChannel::relative_humidity &&
          (event.value < 0.0f || event.value > 100.0f)) return false;
      if (channel == EnvironmentChannel::ambient_illuminance && event.value < 0.0f)
        return false;
      if (channel == EnvironmentChannel::barometric_pressure && event.value <= 0.0f)
        return false;
      if (channel == EnvironmentChannel::water_contact &&
          event.value != 0.0f && event.value != 1.0f) return false;
      return true;
    }
  }
  return false;
}

}  // namespace boots::squad
