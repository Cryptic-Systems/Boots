#pragma once

#include "events/local_event.h"
#include "sensors/observation.h"

#include <cstddef>
#include <cstdint>

namespace boots::guardian {

enum class OperatingState : std::uint8_t {
  initializing = 1,
  local_ready = 2,
  degraded = 3,
  attention_required = 4
};

struct GuardianStatus {
  OperatingState state{OperatingState::initializing};
  std::size_t fresh_sensor_channels{0};
  std::size_t stale_sensor_channels{0};
  std::size_t active_events{0};
  std::size_t acknowledged_events{0};
  bool sensor_data_available{false};
  bool event_ledger_available{true};
  bool network_required{false}; // Local operation never depends on connectivity.
};

// This is a local health/status summary, not a threat, fall, medical, or
// incapacitation classifier. It cannot control effectors or peer devices.
inline GuardianStatus evaluate(const sensors::LocalStateSnapshot& sensors,
                               const events::LocalEventLedger& events,
                               std::uint64_t now_ms) noexcept {
  GuardianStatus out{};
  out.fresh_sensor_channels = sensors.fresh_channel_count;
  out.stale_sensor_channels = sensors.stale_channel_count;
  out.sensor_data_available = sensors.fresh_channel_count > 0;

  const auto event_counts = events.counts(now_ms);
  out.active_events = event_counts.active;
  out.acknowledged_events = event_counts.acknowledged;

  if (event_counts.active > 0) {
    out.state = OperatingState::attention_required;
  } else if (out.fresh_sensor_channels == 0 && out.stale_sensor_channels == 0) {
    out.state = OperatingState::initializing;
  } else if (out.stale_sensor_channels > 0) {
    out.state = OperatingState::degraded;
  } else {
    out.state = OperatingState::local_ready;
  }
  return out;
}

}  // namespace boots::guardian
