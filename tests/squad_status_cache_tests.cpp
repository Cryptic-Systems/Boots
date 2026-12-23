#include "squad/status_cache.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

int main() {
  using namespace boots::squad;
  SquadStatusCache cache;

  WearerStatusMessage a{};
  a.pseudonymous_sender_id = 11;
  a.observation.sequence_number = 1;
  a.observation.created_at_ms = 100;
  a.observation.expires_at_ms = 1000;
  a.observation.confidence = 0.7f;
  a.status = WearerStatus::okay;

  CHECK(cache.store_admitted(a, 200) == SquadStatusCache::StoreResult::stored);
  CHECK(cache.size() == 1);
  const auto* first = cache.find(11, 300);
  CHECK(first != nullptr && first->message.status == WearerStatus::okay);
  CHECK(cache.find(11, 1000) == nullptr);
  CHECK(cache.size() == 0);

  auto newer = a;
  newer.observation.sequence_number = 2;
  newer.observation.created_at_ms = 300;
  newer.observation.expires_at_ms = 2000;
  newer.status = WearerStatus::needs_check_in;
  CHECK(cache.store_admitted(a, 200) == SquadStatusCache::StoreResult::stored);
  CHECK(cache.store_admitted(newer, 400) == SquadStatusCache::StoreResult::stored);
  const auto* latest = cache.find(11, 500);
  CHECK(latest != nullptr);
  CHECK(latest->message.observation.sequence_number == 2);
  CHECK(latest->message.status == WearerStatus::needs_check_in);
  CHECK(cache.store_admitted(a, 500) ==
         SquadStatusCache::StoreResult::stale_sequence);

  auto invalid = newer;
  invalid.pseudonymous_sender_id = 0;
  CHECK(cache.store_admitted(invalid, 500) == SquadStatusCache::StoreResult::invalid);

  auto other = newer;
  other.pseudonymous_sender_id = 12;
  other.observation.sequence_number = 1;
  CHECK(cache.store_admitted(other, 500) == SquadStatusCache::StoreResult::stored);
  CHECK(cache.size() == 2);
  CHECK(cache.revoke_peer(11));
  CHECK(cache.find(11, 600) == nullptr);
  CHECK(cache.find(12, 600) != nullptr);

  CHECK(cache.expire(2000) == 1);
  CHECK(cache.size() == 0);
  return 0;
}
