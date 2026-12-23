#include "squad/event_timeline.h"

#include <cstdio>
#include <string_view>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

using namespace boots::squad;

static AdvisoryEvent make_assistance(std::uint64_t peer, std::uint64_t seq,
                                     std::uint64_t created, std::uint64_t expiry) {
  AdvisoryEvent event{};
  event.pseudonymous_sender_id = peer;
  event.sequence_number = seq;
  event.created_at_ms = created;
  event.expires_at_ms = expiry;
  event.source_id = 12;
  event.source_kind = EventSourceKind::wearer_input;
  event.kind = AdvisoryEventKind::assistance_request;
  event.severity = 2;
  event.confidence = 1.0f;
  event.reason_or_channel =
      static_cast<std::uint8_t>(AssistanceReason::assistance_requested);
  return event;
}

int main() {
  SquadEventTimeline timeline;
  auto assistance = make_assistance(44, 1, 100, 1000);
  CHECK(timeline.record_admitted(assistance, 200) == SquadEventTimeline::Result::stored);
  CHECK(timeline.record_admitted(assistance, 200) == SquadEventTimeline::Result::duplicate);
  CHECK(std::string_view(SquadEventTimeline::summary(assistance)) ==
        "Assistance requested");

  SquadEventTimeline::Entry entry{};
  CHECK(timeline.entry_at(0, 300, entry));
  CHECK(entry.event.sequence_number == 1);
  CHECK(timeline.find(44, 1, 300, entry));
  CHECK(entry.state == SquadEventTimeline::State::active);
  CHECK(entry.acknowledged_at_ms == 0);
  CHECK(timeline.acknowledge(44, 1, 900, 400) ==
        SquadEventTimeline::Result::stored);
  CHECK(timeline.acknowledge(44, 1, 900, 450) ==
        SquadEventTimeline::Result::already_acknowledged);
  CHECK(timeline.find(44, 1, 500, entry));
  CHECK(entry.state == SquadEventTimeline::State::acknowledged);
  CHECK(entry.acknowledged_at_ms == 400);
  CHECK(entry.acknowledging_guardian_id == 900);
  CHECK(entry.closed_at_ms == 0);

  auto snapshot = timeline.summarize(500);
  CHECK(snapshot.retained == 1);
  CHECK(snapshot.active == 0);
  CHECK(snapshot.acknowledged == 1);
  CHECK(snapshot.assistance_requests == 0);

  CHECK(timeline.acknowledge(44, 1, 900, 1000) ==
        SquadEventTimeline::Result::expired);
  CHECK(timeline.find(44, 1, 1000, entry));
  CHECK(entry.state == SquadEventTimeline::State::expired);
  CHECK(entry.acknowledged_at_ms == 400); // Local acknowledgement audit survives expiry.
  snapshot = timeline.summarize(1000);
  CHECK(snapshot.expired == 1 && snapshot.retained == 1);
  CHECK(timeline.resolve_assistance(44, 1, 901, 1100) ==
        SquadEventTimeline::Result::stored);
  CHECK(timeline.find(44, 1, 1100, entry));
  CHECK(entry.state == SquadEventTimeline::State::resolved);
  CHECK(entry.acknowledged_at_ms == 400);
  CHECK(entry.closed_at_ms == 1100);
  CHECK(entry.closing_guardian_id == 901);
  CHECK(timeline.resolve_assistance(44, 1, 901, 1200) ==
        SquadEventTimeline::Result::already_closed);

  SquadEventTimeline cancelled;
  CHECK(cancelled.record_admitted(make_assistance(46, 1, 100, 500), 200) ==
        SquadEventTimeline::Result::stored);
  CHECK(cancelled.cancel_assistance(46, 1, 902, 250) ==
        SquadEventTimeline::Result::stored);
  CHECK(cancelled.find(46, 1, 600, entry));
  CHECK(entry.state == SquadEventTimeline::State::cancelled);
  CHECK(entry.closed_at_ms == 250);
  CHECK(cancelled.summarize(600).cancelled == 1);

  CHECK(timeline.acknowledge(0, 1, 900, 500) ==
        SquadEventTimeline::Result::invalid_acknowledgement);
  CHECK(timeline.acknowledge(44, 99, 900, 500) ==
        SquadEventTimeline::Result::not_found);
  CHECK(timeline.record_admitted(make_assistance(45, 1, 700, 800), 900) ==
        SquadEventTimeline::Result::expired);
  CHECK(timeline.record_admitted(make_assistance(45, 1, 1100, 1500), 1000) ==
        SquadEventTimeline::Result::invalid);

  SquadEventTimeline bounded;
  for (std::uint64_t i = 1; i <= SquadEventTimeline::kCapacity; ++i)
    CHECK(bounded.record_admitted(make_assistance(i, 1, 100, 10000), 200) ==
          SquadEventTimeline::Result::stored);
  CHECK(bounded.size() == SquadEventTimeline::kCapacity);
  CHECK(bounded.record_admitted(make_assistance(100, 1, 200, 10000), 300) ==
        SquadEventTimeline::Result::stored);
  CHECK(bounded.size() == SquadEventTimeline::kCapacity);
  snapshot = bounded.summarize(300);
  CHECK(snapshot.dropped_oldest == 1);
  CHECK(snapshot.active == SquadEventTimeline::kCapacity);

  auto equipment = make_assistance(200, 1, 100, 1000);
  equipment.kind = AdvisoryEventKind::equipment_health;
  equipment.source_kind = EventSourceKind::equipment_monitor;
  equipment.reason_or_channel = static_cast<std::uint8_t>(EquipmentComponent::battery);
  equipment.condition = static_cast<std::uint8_t>(EquipmentCondition::degraded);
  CHECK(std::string_view(SquadEventTimeline::summary(equipment)) ==
        "Battery status update");
  return 0;
}
