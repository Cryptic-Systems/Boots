#pragma once

#include "squad/event_timeline.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Versioned, fixed-size snapshot exchanged with a platform persistence
// adapter. Platform code is responsible for atomic storage and for checking
// the monotonic-clock session marker before restoration.
struct EventTimelineArchive {
  static constexpr std::uint32_t kVersion = 1;
  std::uint32_t version{kVersion};
  std::uint64_t clock_session_marker{0};
  std::uint32_t entry_count{0};
  std::uint32_t dropped_oldest{0};
  std::array<SquadEventTimeline::Entry, SquadEventTimeline::kCapacity> entries{};
};

class EventTimelineArchiveCodec {
 public:
  static bool capture(SquadEventTimeline& timeline, std::uint64_t now_ms,
                      std::uint64_t clock_session_marker,
                      EventTimelineArchive& out) noexcept {
    if (now_ms == 0 || clock_session_marker == 0) return false;
    EventTimelineArchive candidate{};
    candidate.clock_session_marker = clock_session_marker;
    const auto summary = timeline.summarize(now_ms);
    candidate.dropped_oldest = static_cast<std::uint32_t>(
        summary.dropped_oldest > UINT32_MAX ? UINT32_MAX : summary.dropped_oldest);
    for (std::size_t i = 0; i < SquadEventTimeline::kCapacity; ++i) {
      SquadEventTimeline::Entry entry{};
      if (!timeline.entry_at(i, now_ms, entry)) continue;
      candidate.entries[candidate.entry_count++] = entry;
    }
    out = candidate;
    return true;
  }

  // Transactional restore: invalid or duplicate records never leave a
  // partially restored timeline. Expired entries remain in history.
  static bool restore(const EventTimelineArchive& archive,
                      std::uint64_t now_ms,
                      std::uint64_t expected_clock_session_marker,
                      SquadEventTimeline& destination) noexcept {
    if (archive.version != EventTimelineArchive::kVersion ||
        archive.clock_session_marker == 0 ||
        archive.clock_session_marker != expected_clock_session_marker ||
        now_ms == 0 || archive.entry_count > SquadEventTimeline::kCapacity)
      return false;

    SquadEventTimeline candidate;
    for (std::size_t i = 0; i < archive.entry_count; ++i) {
      const auto result = candidate.restore_entry(archive.entries[i], now_ms);
      if (result != SquadEventTimeline::Result::stored) return false;
    }
    destination = candidate;
    return true;
  }
};

}  // namespace boots::squad
