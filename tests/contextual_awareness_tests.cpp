#include "guardian/contextual_awareness.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

int main() {
  using namespace boots;
  guardian::ContextualAwareness awareness;
  sensors::LocalStateSnapshot observations{};
  sensors::CapabilitySnapshot capabilities{};
  guardian::SquadAdvisoryInput squad{};

  auto empty = awareness.snapshot(observations, capabilities, squad, 10000);
  CHECK(empty.squad_state == guardian::SquadContextState::local_only);
  CHECK(!empty.local_context_available);
  CHECK(!empty.uncertainty_present);

  // Fresh environmental channels are counted, not converted into a hazard.
  auto& temperature = observations.channels[1];
  temperature.present = true;
  temperature.fresh = true;
  temperature.value = 42.0f;
  auto& water = observations.channels[3];
  water.present = true;
  water.fresh = true;
  water.value = 1.0f;
  water.confidence = 0.8f;
  auto& light = observations.channels[8];
  light.present = true;
  light.fresh = false;
  light.value = 0.0f;

  capabilities.count = 2;
  capabilities.available_count = 1;
  capabilities.disconnected_count = 1;
  capabilities.entries[0].state = sensors::CapabilityState::available;
  capabilities.entries[0].last_sample_timestamp_ms = 9000;
  capabilities.entries[1].state = sensors::CapabilityState::disconnected;

  auto local = awareness.snapshot(observations, capabilities, squad, 10000);
  CHECK(local.environmental_channels_present == 3);
  CHECK(local.environmental_channels_fresh == 2);
  CHECK(local.environmental_channels_stale == 1);
  CHECK(local.water_contact_sample_fresh);
  CHECK(local.water_contact_observed);
  CHECK(local.water_contact_confidence == 0.8f);
  CHECK(local.sensors_available == 1);
  CHECK(local.sensors_disconnected == 1);
  CHECK(local.local_context_available);
  CHECK(local.uncertainty_present);
  CHECK(local.squad_state == guardian::SquadContextState::local_only);

  // Fresh, non-conflicting peer context is advisory and never replaces local data.
  squad.transport_available = true;
  squad.fresh_advisories = 2;
  squad.newest_advisory_age_ms = 250;
  auto connected = awareness.snapshot(observations, capabilities, squad, 10000);
  CHECK(connected.squad_state == guardian::SquadContextState::connected_advisory);
  CHECK(connected.fresh_squad_advisories == 2);
  CHECK(connected.local_context_available);

  // Conflicts or rejected inputs downgrade only the squad context.
  squad.conflicting_reports = 1;
  auto conflicted = awareness.snapshot(observations, capabilities, squad, 10000);
  CHECK(conflicted.squad_state == guardian::SquadContextState::degraded_or_uncertain);
  CHECK(conflicted.uncertainty_present);
  CHECK(conflicted.environmental_channels_fresh == local.environmental_channels_fresh);

  // Connected transport without fresh advisories is not treated as current awareness.
  squad.conflicting_reports = 0;
  squad.fresh_advisories = 0;
  squad.rejected_advisories = 1;
  auto stale_peer = awareness.snapshot(observations, capabilities, squad, 10000);
  CHECK(stale_peer.squad_state == guardian::SquadContextState::degraded_or_uncertain);
  return 0;
}
