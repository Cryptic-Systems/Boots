#pragma once

#include "sensors/observation.h"
#include "sensors/capability_registry.h"

#include <cstddef>
#include <cstdint>

namespace boots::guardian {

// Transport adapters may populate this only after their own authentication,
// authorization, replay and freshness checks. This contract performs no I/O.
struct SquadAdvisoryInput {
  bool transport_available{false};
  std::size_t fresh_advisories{0};
  std::size_t expired_advisories{0};
  std::size_t rejected_advisories{0};
  std::size_t conflicting_reports{0};
  std::uint64_t newest_advisory_age_ms{0};
  std::size_t assistance_requests{0};
  std::size_t equipment_health_updates{0};
  std::size_t environmental_events{0};
};

enum class SquadContextState : std::uint8_t {
  local_only = 0,
  connected_advisory,
  degraded_or_uncertain
};

struct ContextualAwarenessSnapshot {
  std::size_t environmental_channels_present{0};
  std::size_t environmental_channels_fresh{0};
  std::size_t environmental_channels_stale{0};
  bool water_contact_sample_fresh{false};
  bool water_contact_observed{false};
  float water_contact_confidence{0.0f};

  std::size_t sensors_available{0};
  std::size_t sensors_disconnected{0};
  std::size_t sensors_faulted{0};
  std::size_t sensors_unsupported{0};
  std::size_t sensors_with_stale_samples{0};

  SquadContextState squad_state{SquadContextState::local_only};
  std::size_t fresh_squad_advisories{0};
  std::size_t expired_squad_advisories{0};
  std::size_t rejected_squad_advisories{0};
  std::size_t conflicting_squad_reports{0};
  std::uint64_t newest_squad_advisory_age_ms{0};
  std::size_t squad_assistance_requests{0};
  std::size_t squad_equipment_health_updates{0};
  std::size_t squad_environmental_events{0};

  bool local_context_available{false};
  bool uncertainty_present{false};
};

// Summarizes observation coverage and equipment health. It deliberately does
// not classify hazards, infer wearer condition, or let peer data control a
// local guardian. Local context remains available when squad transport is off.
class ContextualAwareness {
 public:
  static constexpr std::uint64_t kCapabilityFreshnessMs = 5000;

  ContextualAwarenessSnapshot snapshot(
      const sensors::LocalStateSnapshot& observations,
      const sensors::CapabilitySnapshot& capabilities,
      const SquadAdvisoryInput& squad,
      std::uint64_t now_ms) const noexcept {
    ContextualAwarenessSnapshot out{};
    const auto& channels = observations.channels;
    constexpr std::size_t environmental_indices[] = {1, 2, 3, 7, 8, 9};
    for (const auto index : environmental_indices) {
      const auto& channel = channels[index];
      if (!channel.present) continue;
      ++out.environmental_channels_present;
      if (channel.fresh) ++out.environmental_channels_fresh;
      else ++out.environmental_channels_stale;
    }

    const auto& water = channels[3];
    if (water.present && water.fresh) {
      out.water_contact_sample_fresh = true;
      out.water_contact_observed = water.value == 1.0f;
      out.water_contact_confidence = water.confidence;
    }

    out.sensors_available = capabilities.available_count;
    out.sensors_disconnected = capabilities.disconnected_count;
    out.sensors_faulted = capabilities.faulted_count;
    out.sensors_unsupported = capabilities.unsupported_count;
    for (std::size_t i = 0; i < capabilities.count; ++i) {
      const auto& capability = capabilities.entries[i];
      if (capability.state != sensors::CapabilityState::available ||
          capability.last_sample_timestamp_ms == 0 ||
          now_ms < capability.last_sample_timestamp_ms ||
          now_ms - capability.last_sample_timestamp_ms > kCapabilityFreshnessMs) {
        if (capability.state == sensors::CapabilityState::available)
          ++out.sensors_with_stale_samples;
      }
    }

    out.fresh_squad_advisories = squad.fresh_advisories;
    out.expired_squad_advisories = squad.expired_advisories;
    out.rejected_squad_advisories = squad.rejected_advisories;
    out.conflicting_squad_reports = squad.conflicting_reports;
    out.newest_squad_advisory_age_ms = squad.newest_advisory_age_ms;
    out.squad_assistance_requests = squad.assistance_requests;
    out.squad_equipment_health_updates = squad.equipment_health_updates;
    out.squad_environmental_events = squad.environmental_events;
    if (!squad.transport_available) {
      out.squad_state = SquadContextState::local_only;
    } else if (squad.fresh_advisories == 0 ||
               squad.conflicting_reports != 0 ||
               squad.rejected_advisories != 0) {
      out.squad_state = SquadContextState::degraded_or_uncertain;
    } else {
      out.squad_state = SquadContextState::connected_advisory;
    }

    out.local_context_available = out.environmental_channels_fresh != 0 ||
        out.sensors_available != 0 || out.sensors_disconnected != 0 ||
        out.sensors_faulted != 0;
    out.uncertainty_present = out.environmental_channels_stale != 0 ||
        out.sensors_disconnected != 0 || out.sensors_faulted != 0 ||
        out.sensors_with_stale_samples != 0 ||
        out.squad_state == SquadContextState::degraded_or_uncertain;
    return out;
  }
};

}  // namespace boots::guardian
