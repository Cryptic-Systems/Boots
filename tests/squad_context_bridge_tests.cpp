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

  auto connected = make_context_input(cache, true, 0, 0, 1500);
  CHECK(connected.transport_available);
  CHECK(connected.fresh_advisories == 2);
  CHECK(connected.expired_advisories == 0);
  CHECK(connected.newest_advisory_age_ms == 500);

  auto uncertain = make_context_input(cache, true, 1, 0, 1600);
  CHECK(uncertain.rejected_advisories == 1);

  auto partially_expired = make_context_input(cache, true, 0, 0, 5000);
  CHECK(partially_expired.fresh_advisories == 1);
  CHECK(partially_expired.expired_advisories == 1);
  CHECK(partially_expired.newest_advisory_age_ms == 4500);

  auto expired = make_context_input(cache, true, 0, 0, 6000);
  CHECK(expired.fresh_advisories == 0);
  CHECK(expired.expired_advisories == 1);

  auto no_transport = make_context_input(cache, false, 0, 0, 6100);
  CHECK(!no_transport.transport_available);
  CHECK(no_transport.fresh_advisories == 0);
  return 0;
}
