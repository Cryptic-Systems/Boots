#include "events/local_event.h"
#include <cassert>
#include <limits>

namespace {
boots::events::LocalEvent make_event(std::uint64_t id, std::uint64_t created=1000,
                                     std::uint64_t expires=5000) {
  boots::events::LocalEvent e{};
  e.event_id=id;
  e.kind=boots::events::EventKind::assistance_requested;
  e.severity=boots::events::EventSeverity::advisory;
  e.origin=boots::events::EventOrigin::wearer_action;
  e.created_at_ms=created;
  e.expires_at_ms=expires;
  e.confidence=1.0f;
  return e;
}
}

int main() {
  using namespace boots::events;
  LocalEventLedger ledger;
  auto e=make_event(1);
  assert(has_valid_structure(e));
  assert(ledger.publish(e,1100)==PublishResult::accepted);
  assert(ledger.publish(e,1100)==PublishResult::duplicate_id);
  assert(ledger.size()==1);

  EventView view{};
  assert(ledger.find(1,1200,view));
  assert(view.status==EventStatus::active);
  assert(view.event.origin==EventOrigin::wearer_action);
  assert(view.event.confidence==1.0f);

  assert(ledger.acknowledge(1,1300)==AcknowledgeResult::acknowledged);
  assert(ledger.acknowledge(1,1301)==AcknowledgeResult::already_acknowledged);
  assert(ledger.find(1,1301,view) && view.status==EventStatus::acknowledged);

  assert(ledger.publish(make_event(2,1500,5000),1400)==PublishResult::future_created);
  assert(ledger.publish(make_event(3,1000,1100),1100)==PublishResult::already_expired);
  assert(ledger.acknowledge(999,1200)==AcknowledgeResult::not_found);

  auto malformed=make_event(4);
  malformed.confidence=std::numeric_limits<float>::quiet_NaN();
  assert(!has_valid_structure(malformed));
  assert(ledger.publish(malformed,1100)==PublishResult::invalid_structure);

  auto sensor_event=make_event(5);
  sensor_event.origin=EventOrigin::local_sensor;
  sensor_event.source_sensor_id=42;
  sensor_event.source_sequence_number=7;
  assert(has_valid_structure(sensor_event));
  sensor_event.source_sensor_id=0;
  assert(!has_valid_structure(sensor_event));

  auto expiring=make_event(6,1000,1600);
  assert(ledger.publish(expiring,1100)==PublishResult::accepted);
  assert(ledger.acknowledge(6,1600)==AcknowledgeResult::expired);
  assert(ledger.find(6,1600,view) && view.status==EventStatus::expired);
  assert(ledger.close(6,1700,true)==CloseResult::closed);
  assert(ledger.find(6,1700,view) && view.status==EventStatus::resolved);
  assert(ledger.close(6,1800,false)==CloseResult::already_closed);
  assert(ledger.counts(1800).expired==0);

  auto late=make_event(7,1000,1700);
  assert(ledger.publish(late,1100)==PublishResult::accepted);
  ledger.expire(1700);
  assert(ledger.find(7,1700,view) && view.status==EventStatus::expired);

  LocalEventLedger full;
  for(std::uint64_t id=1;id<=LocalEventLedger::kCapacity;++id)
    assert(full.publish(make_event(id),1100)==PublishResult::accepted);
  assert(full.publish(make_event(100),1100)==PublishResult::capacity_exceeded);
  full.expire(5000);
  assert(full.publish(make_event(100,5100,9000),5200)==PublishResult::accepted);
  assert(full.size()==LocalEventLedger::kCapacity);
  assert(full.find(100,5200,view) && view.status==EventStatus::active);

  LocalEventLedger closed_full;
  for(std::uint64_t id=1;id<=LocalEventLedger::kCapacity;++id) {
    assert(closed_full.publish(make_event(id),1100)==PublishResult::accepted);
    assert(closed_full.close(id,1200,true)==CloseResult::closed);
  }
  assert(closed_full.publish(make_event(200,1300,9000),1400)==PublishResult::accepted);
  assert(closed_full.size()==LocalEventLedger::kCapacity);
  return 0;
}
