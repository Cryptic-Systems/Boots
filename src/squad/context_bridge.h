#pragma once

#include "guardian/contextual_awareness.h"
#include "squad/status_cache.h"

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

}  // namespace boots::squad
