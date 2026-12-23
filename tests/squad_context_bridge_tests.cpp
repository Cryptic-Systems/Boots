#include "squad/context_bridge.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

int main() {
  using namespace boots::squad;
  SquadStatusCache cache;

  auto offline = make_context_input(cache, false, 0, 0, 1000);
  CHECK(!offline.transport_available);
  CHECK(offline.fresh_advisories == 0);

  WearerStatusMessage first{};
  first.pseudonymous_sender_id = 101;
  first.observation.sequence_number = 1;
  first.observation.created_at_ms = 1000;
  first.observation.expires_at_ms = 5000;
  first.observation.confidence = 0.9f;
  first.status = WearerStatus::okay;
  CHECK(cache.store_admitted(first, 1100) == SquadStatusCache::StoreResult::stored);

  auto older = first;
  older.pseudonymous_sender_id = 102;
  older.observation.created_at_ms = 500;
  older.observation.expires_at_ms = 6000;
  CHECK(cache.store_admitted(older, 1100) == SquadStatusCache::StoreResult::stored);

  SquadEventCache event_cache;
  AdvisoryEvent assistance{};
  assistance.pseudonymous_sender_id = 101;
  assistance.sequence_number = 1;
  assistance.created_at_ms = 1200;
  assistance.expires_at_ms = 4500;
  assistance.source_id = 7;
  assistance.source_kind = EventSourceKind::wearer_input;
  assistance.kind = AdvisoryEventKind::assistance_request;
  assistance.severity = 2;
  assistance.confidence = 1.0f;
  assistance.reason_or_channel =
      static_cast<std::uint8_t>(AssistanceReason::assistance_requested);
  CHECK(event_cache.store_admitted(assistance, 1300) ==
        SquadEventCache::StoreResult::stored);

  AdvisoryEvent equipment{};
  equipment.pseudonymous_sender_id = 102;
  equipment.sequence_number = 1;
  equipment.created_at_ms = 900;
  equipment.expires_at_ms = 4500;
  equipment.source_id = 8;
  equipment.source_kind = EventSourceKind::equipment_monitor;
  equipment.kind = AdvisoryEventKind::equipment_health;
  equipment.confidence = 0.95f;
  equipment.reason_or_channel = static_cast<std::uint8_t>(EquipmentComponent::battery);
  equipment.condition = static_cast<std::uint8_t>(EquipmentCondition::degraded);
  CHECK(event_cache.store_admitted(equipment, 1300) ==
        SquadEventCache::StoreResult::stored);

  AdvisoryEvent environment{};
  environment.pseudonymous_sender_id = 101;
  environment.sequence_number = 2;
  environment.created_at_ms = 1300;
  environment.expires_at_ms = 4500;
  environment.source_id = 9;
  environment.source_kind = EventSourceKind::physical_sensor;
  environment.kind = AdvisoryEventKind::environmental_observation;
  environment.confidence = 0.8f;
  environment.reason_or_channel =
      static_cast<std::uint8_t>(EnvironmentChannel::relative_humidity);
  environment.value_unit = EventValueUnit::percent;
  environment.value = 45.0f;
  CHECK(event_cache.store_admitted(environment, 1400) ==
        SquadEventCache::StoreResult::stored);

  auto connected = make_context_input(cache, event_cache, true, 0, 0, 1500);
  CHECK(connected.transport_available);
  CHECK(connected.fresh_advisories == 5);
  CHECK(connected.expired_advisories == 0);
  CHECK(connected.newest_advisory_age_ms == 200);
  CHECK(connected.assistance_requests == 1);
  CHECK(connected.equipment_health_updates == 1);
  CHECK(connected.environmental_events == 1);

  boots::sensors::LocalStateSnapshot local_observations{};
  boots::sensors::CapabilitySnapshot local_capabilities{};
  boots::guardian::ContextualAwareness awareness;
  const auto guardian_view = awareness.snapshot(local_observations, local_capabilities,
                                                  connected, 1500);
  CHECK(guardian_view.squad_assistance_requests == 1);
  CHECK(guardian_view.squad_equipment_health_updates == 1);
  CHECK(guardian_view.squad_environmental_events == 1);
  CHECK(guardian_view.squad_state == boots::guardian::SquadContextState::connected_advisory);

  auto uncertain = make_context_input(cache, event_cache, true, 1, 0, 1600);
  CHECK(uncertain.rejected_advisories == 1);

  auto partially_expired = make_context_input(cache, event_cache, true, 0, 0, 5000);
  CHECK(partially_expired.fresh_advisories == 1);
  CHECK(partially_expired.expired_advisories == 4);
  CHECK(partially_expired.newest_advisory_age_ms == 4500);

  auto expired = make_context_input(cache, event_cache, true, 0, 0, 6000);
  CHECK(expired.fresh_advisories == 0);
  CHECK(expired.expired_advisories == 1);

  auto no_transport = make_context_input(cache, event_cache, false, 0, 0, 6100);
  CHECK(!no_transport.transport_available);
  CHECK(no_transport.fresh_advisories == 0);
  return 0;
}
