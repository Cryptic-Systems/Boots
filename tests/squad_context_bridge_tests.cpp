#include "squad/context_bridge.h"

#include <cassert>

int main() {
  using namespace boots::squad;
  SquadStatusCache cache;

  auto offline = make_context_input(cache, false, 0, 0, 1000);
  assert(!offline.transport_available);
  assert(offline.fresh_advisories == 0);

  WearerStatusMessage first{};
  first.pseudonymous_sender_id = 101;
  first.observation.sequence_number = 1;
  first.observation.created_at_ms = 1000;
  first.observation.expires_at_ms = 5000;
  first.observation.confidence = 0.9f;
  first.status = WearerStatus::okay;
  assert(cache.store_admitted(first, 1100) == SquadStatusCache::StoreResult::stored);

  auto older = first;
  older.pseudonymous_sender_id = 102;
  older.observation.created_at_ms = 500;
  older.observation.expires_at_ms = 6000;
  assert(cache.store_admitted(older, 1100) == SquadStatusCache::StoreResult::stored);

  auto connected = make_context_input(cache, true, 0, 0, 1500);
  assert(connected.transport_available);
  assert(connected.fresh_advisories == 2);
  assert(connected.expired_advisories == 0);
  assert(connected.newest_advisory_age_ms == 500);

  auto uncertain = make_context_input(cache, true, 1, 0, 1600);
  assert(uncertain.rejected_advisories == 1);

  auto partially_expired = make_context_input(cache, true, 0, 0, 5000);
  assert(partially_expired.fresh_advisories == 1);
  assert(partially_expired.expired_advisories == 1);
  assert(partially_expired.newest_advisory_age_ms == 4500);

  auto expired = make_context_input(cache, true, 0, 0, 6000);
  assert(expired.fresh_advisories == 0);
  assert(expired.expired_advisories == 1);

  auto no_transport = make_context_input(cache, false, 0, 0, 6100);
  assert(!no_transport.transport_available);
  assert(no_transport.fresh_advisories == 0);
  return 0;
}
