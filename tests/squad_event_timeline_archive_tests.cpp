#include "squad/event_timeline_archive.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

using namespace boots::squad;

static AdvisoryEvent make_event(std::uint64_t sender, std::uint64_t sequence,
                                std::uint64_t created, std::uint64_t expires) {
  AdvisoryEvent event{};
  event.pseudonymous_sender_id = sender;
  event.sequence_number = sequence;
  event.created_at_ms = created;
  event.expires_at_ms = expires;
  event.source_id = sender + 100;
  event.source_kind = EventSourceKind::wearer_input;
  event.kind = AdvisoryEventKind::assistance_request;
  event.severity = 1;
  event.confidence = 0.9f;
  event.reason_or_channel =
      static_cast<std::uint8_t>(AssistanceReason::assistance_requested);
  return event;
}

int main() {
  SquadEventTimeline source;
  CHECK(source.record_admitted(make_event(1, 1, 100, 1000), 200) ==
        SquadEventTimeline::Result::stored);
  CHECK(source.record_admitted(make_event(2, 1, 100, 300), 200) ==
        SquadEventTimeline::Result::stored);
  CHECK(source.acknowledge(1, 1, 77, 250) == SquadEventTimeline::Result::stored);

  EventTimelineArchive archive{};
  CHECK(EventTimelineArchiveCodec::capture(source, 400, 9876, archive));
  CHECK(archive.version == EventTimelineArchive::kVersion);
  CHECK(archive.entry_count == 2);

  // Version 1 archives predate explicit closure metadata and remain readable.
  auto legacy_archive = archive;
  legacy_archive.version = 1;
  SquadEventTimeline legacy_restored;
  CHECK(EventTimelineArchiveCodec::restore(legacy_archive, 400, 9876, legacy_restored));
  CHECK(legacy_restored.size() == 2);

  SquadEventTimeline restored;
  CHECK(EventTimelineArchiveCodec::restore(archive, 400, 9876, restored));
  CHECK(restored.size() == 2);
  SquadEventTimeline::Entry entry{};
  CHECK(restored.find(1, 1, 400, entry));
  CHECK(entry.state == SquadEventTimeline::State::acknowledged);
  CHECK(entry.acknowledged_at_ms == 250);
  CHECK(entry.acknowledging_guardian_id == 77);
  CHECK(entry.closed_at_ms == 0);
  CHECK(restored.find(2, 1, 400, entry));
  CHECK(entry.state == SquadEventTimeline::State::expired);

  // An acknowledged request can be explicitly resolved even after expiry.
  CHECK(source.resolve_assistance(1, 1, 88, 1300) ==
        SquadEventTimeline::Result::stored);
  CHECK(EventTimelineArchiveCodec::capture(source, 1300, 9876, archive));
  SquadEventTimeline resolved_restore;
  CHECK(EventTimelineArchiveCodec::restore(archive, 1300, 9876, resolved_restore));
  CHECK(resolved_restore.find(1, 1, 1300, entry));
  CHECK(entry.state == SquadEventTimeline::State::resolved);
  CHECK(entry.acknowledged_at_ms == 250);
  CHECK(entry.acknowledging_guardian_id == 77);
  CHECK(entry.closed_at_ms == 1300);
  CHECK(entry.closing_guardian_id == 88);
  CHECK(resolved_restore.summarize(1300).expired == 1);

  // Acknowledgement metadata survives expiry even when the request remains unresolved.
  SquadEventTimeline expiry_source;
  CHECK(expiry_source.record_admitted(make_event(3, 1, 100, 1000), 200) ==
        SquadEventTimeline::Result::stored);
  CHECK(expiry_source.acknowledge(3, 1, 77, 250) ==
        SquadEventTimeline::Result::stored);
  CHECK(expiry_source.summarize(1200).expired == 1);
  CHECK(EventTimelineArchiveCodec::capture(expiry_source, 1200, 9876, archive));
  SquadEventTimeline expired_restore;
  CHECK(EventTimelineArchiveCodec::restore(archive, 1200, 9876, expired_restore));
  CHECK(expired_restore.find(3, 1, 1200, entry));
  CHECK(entry.state == SquadEventTimeline::State::expired);
  CHECK(entry.acknowledged_at_ms == 250);
  CHECK(entry.acknowledging_guardian_id == 77);
  CHECK(entry.closed_at_ms == 0);

  // Clock-session mismatch, unknown schema, and over-capacity archives fail
  // without mutating the destination timeline.
  SquadEventTimeline untouched;
  CHECK(untouched.record_admitted(make_event(9, 1, 100, 2000), 150) ==
        SquadEventTimeline::Result::stored);
  CHECK(!EventTimelineArchiveCodec::restore(archive, 1200, 9999, untouched));
  CHECK(untouched.size() == 1);
  auto corrupt = archive;
  corrupt.version++;
  CHECK(!EventTimelineArchiveCodec::restore(corrupt, 1200, 9876, untouched));
  corrupt = archive;
  corrupt.entry_count = static_cast<std::uint32_t>(SquadEventTimeline::kCapacity + 1);
  CHECK(!EventTimelineArchiveCodec::restore(corrupt, 1200, 9876, untouched));
  CHECK(untouched.size() == 1);

  // Invalid record and duplicate identity reject the entire archive.
  corrupt = archive;
  corrupt.entries[0].event.confidence = 2.0f;
  CHECK(!EventTimelineArchiveCodec::restore(corrupt, 1200, 9876, untouched));
  corrupt = archive;
  corrupt.entry_count = 2;
  corrupt.entries[1] = corrupt.entries[0];
  CHECK(!EventTimelineArchiveCodec::restore(corrupt, 1200, 9876, untouched));
  CHECK(untouched.size() == 1);

  SquadEventTimeline full;
  for (std::uint64_t i = 1; i <= SquadEventTimeline::kCapacity; ++i)
    CHECK(full.record_admitted(make_event(i, 1, 100 + i, 10000), 200) ==
          SquadEventTimeline::Result::stored);
  CHECK(full.record_admitted(make_event(100, 1, 300, 10000), 300) ==
        SquadEventTimeline::Result::stored);
  EventTimelineArchive full_archive{};
  CHECK(EventTimelineArchiveCodec::capture(full, 400, 9876, full_archive));
  SquadEventTimeline full_restored;
  CHECK(EventTimelineArchiveCodec::restore(full_archive, 400, 9876, full_restored));
  CHECK(full_restored.summarize(400).dropped_oldest == 1);
  // Restored chronology keeps the oldest surviving entry at the eviction head.
  CHECK(full_restored.record_admitted(make_event(101, 1, 500, 10000), 500) ==
        SquadEventTimeline::Result::stored);
  CHECK(full_restored.find(2, 1, 500, entry) == false);
  CHECK(full_restored.find(3, 1, 500, entry));

  EventTimelineArchive empty{};
  CHECK(!EventTimelineArchiveCodec::capture(source, 1200, 0, empty));
  CHECK(!EventTimelineArchiveCodec::capture(source, 0, 9876, empty));
  return 0;
}
