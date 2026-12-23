#include "squad/advisory_event_cache.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

using namespace boots::squad;

static AdvisoryEvent assistance(std::uint64_t peer, std::uint64_t seq,
                                std::uint64_t created, std::uint64_t expiry) {
  AdvisoryEvent event{};
  event.pseudonymous_sender_id = peer;
  event.sequence_number = seq;
  event.created_at_ms = created;
  event.expires_at_ms = expiry;
  event.source_id = 7;
  event.source_kind = EventSourceKind::wearer_input;
  event.kind = AdvisoryEventKind::assistance_request;
  event.severity = 2;
  event.confidence = 1.0f;
  event.reason_or_channel =
      static_cast<std::uint8_t>(AssistanceReason::assistance_requested);
  return event;
}

int main() {
  SquadEventCache cache;
  auto request = assistance(10, 1, 100, 1000);
  CHECK(has_valid_structure(request));
  CHECK(cache.store_admitted(request, 200) == SquadEventCache::StoreResult::stored);
  CHECK(cache.find(10, 1, 300) != nullptr);

  auto duplicate = request;
  CHECK(cache.store_admitted(duplicate, 300) ==
        SquadEventCache::StoreResult::stale_or_duplicate);
  auto newer = assistance(10, 2, 300, 1200);
  CHECK(cache.store_admitted(newer, 400) == SquadEventCache::StoreResult::stored);
  CHECK(cache.find(10, 2, 500) != nullptr);

  auto equipment = assistance(10, 3, 500, 1500);
  equipment.kind = AdvisoryEventKind::equipment_health;
  equipment.source_kind = EventSourceKind::equipment_monitor;
  equipment.reason_or_channel = 1;
  equipment.condition = static_cast<std::uint8_t>(EquipmentCondition::degraded);
  equipment.value_unit = EventValueUnit::none;
  CHECK(has_valid_structure(equipment));
  CHECK(cache.store_admitted(equipment, 600) == SquadEventCache::StoreResult::stored);

  auto environment = assistance(11, 1, 600, 1600);
  environment.kind = AdvisoryEventKind::environmental_observation;
  environment.source_kind = EventSourceKind::physical_sensor;
  environment.reason_or_channel =
      static_cast<std::uint8_t>(EnvironmentChannel::relative_humidity);
  environment.value_unit = EventValueUnit::percent;
  environment.value = 54.0f;
  environment.severity = 0;
  CHECK(has_valid_structure(environment));
  CHECK(cache.store_admitted(environment, 700) == SquadEventCache::StoreResult::stored);

  auto invalid = environment;
  invalid.value = 140.0f;
  CHECK(!has_valid_structure(invalid));
  CHECK(cache.store_admitted(invalid, 800) == SquadEventCache::StoreResult::invalid);
  invalid = environment;
  invalid.source_kind = EventSourceKind::local_guardian;
  CHECK(!has_valid_structure(invalid));
  invalid = environment;
  invalid.reason_or_channel = static_cast<std::uint8_t>(EnvironmentChannel::ambient_temperature);
  invalid.value_unit = EventValueUnit::celsius;
  invalid.value = 150.0f;
  CHECK(!has_valid_structure(invalid));
  invalid = environment;
  invalid.confidence = 1.5f;
  CHECK(!has_valid_structure(invalid));
  invalid = environment;
  invalid.expires_at_ms = invalid.created_at_ms + kMaximumAdvisoryEventLifetimeMs + 1;
  CHECK(!has_valid_structure(invalid));
  invalid = assistance(12, 1, 3000, 4000);
  CHECK(cache.store_admitted(invalid, 2000) == SquadEventCache::StoreResult::invalid);

  auto snapshot = cache.summarize(800);
  CHECK(snapshot.active_events == 4);
  CHECK(snapshot.assistance_requests == 2);
  CHECK(snapshot.equipment_updates == 1);
  CHECK(snapshot.environmental_observations == 1);
  CHECK(snapshot.newest_age_ms == 200);

  CHECK(cache.store_admitted(assistance(10, 4, 800, 1400), 850) ==
        SquadEventCache::StoreResult::stored);
  CHECK(cache.size() == 5);
  CHECK(cache.store_admitted(assistance(10, 5, 900, 1500), 950) ==
        SquadEventCache::StoreResult::stored);
  CHECK(cache.size() == 5); // Per-peer cap evicts the oldest event for that peer.
  CHECK(cache.find(10, 1, 950) == nullptr);
  CHECK(cache.find(10, 5, 950) != nullptr);

  CHECK(cache.revoke_peer(10));
  CHECK(cache.find(10, 4, 850) == nullptr);
  CHECK(cache.find(11, 1, 850) != nullptr);

  CHECK(cache.summarize(1600).active_events == 0);
  CHECK(cache.size() == 0);

  SquadEventCache bounded;
  for (std::uint64_t peer = 1; peer <= SquadEventCache::kPeerCapacity; ++peer) {
    auto event = assistance(peer, 1, 100, 10000);
    CHECK(bounded.store_admitted(event, 200) == SquadEventCache::StoreResult::stored);
  }
  CHECK(bounded.store_admitted(assistance(99, 1, 100, 10000), 200) ==
        SquadEventCache::StoreResult::peer_capacity);
  return 0;
}
