#pragma once

#include "guardian/contextual_awareness.h"
#include "squad/status_cache.h"
#include "squad/advisory_event_cache.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Converts already-admitted, locally cached status into the guardian's
// advisory-only summary. It performs no transport I/O and cannot change local
// policy. rejected/conflicting counts are supplied by the adapter's audit
// counters; this bridge never invents consensus or diagnoses a wearer.
inline guardian::SquadAdvisoryInput make_context_input(
    SquadStatusCache& cache, bool transport_available,
    std::size_t rejected_advisories, std::size_t conflicting_reports,
    std::uint64_t now_ms) noexcept {
  guardian::SquadAdvisoryInput out{};
  out.transport_available = transport_available;
  const auto summary = cache.summarize(now_ms);
  out.fresh_advisories = summary.fresh_entries;
  out.expired_advisories = summary.expired_entries;
  out.rejected_advisories = rejected_advisories;
  out.conflicting_reports = conflicting_reports;
  out.newest_advisory_age_ms = summary.newest_age_ms;
  return out;
}

// Event cache inputs are already-admitted advisory events. Their counts are
// descriptive only: no event triggers a local action or diagnoses a peer.
inline guardian::SquadAdvisoryInput make_context_input(
    SquadStatusCache& status_cache, SquadEventCache& event_cache,
    bool transport_available, std::size_t rejected_advisories,
    std::size_t conflicting_reports, std::uint64_t now_ms) noexcept {
  auto out = make_context_input(status_cache, transport_available,
                                rejected_advisories, conflicting_reports, now_ms);
  const auto events = event_cache.summarize(now_ms);
  out.fresh_advisories += events.active_events;
  out.expired_advisories += events.expired_events;
  out.assistance_requests = events.assistance_requests;
  out.equipment_health_updates = events.equipment_updates;
  out.environmental_events = events.environmental_observations;
  if (events.active_events != 0 &&
      (out.fresh_advisories == events.active_events ||
       events.newest_age_ms < out.newest_advisory_age_ms)) {
    out.newest_advisory_age_ms = events.newest_age_ms;
  }
  return out;
}

}  // namespace boots::squad
