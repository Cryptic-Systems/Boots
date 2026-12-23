#pragma once

#include "squad/admission_gate.h"
#include "squad/advisory_event_cache.h"
#include "squad/peer_session.h"
#include "squad/status_cache.h"

#include <cstdint>

namespace boots::squad {

// Coordinates local peer revocation across every in-memory squad ingress
// surface. Single-owner only: callers must serialize this operation with
// admission, cache writes, session establishment and reads.
struct PeerRevocationReport {
  PeerSessionResult session_result{PeerSessionResult::invalid};
  bool admission_peer_removed{false};
  bool status_removed{false};
  bool events_removed{false};

  bool completed() const noexcept {
    return session_result == PeerSessionResult::accepted ||
           session_result == PeerSessionResult::unknown_peer;
  }
};

class SquadPeerRevocation {
 public:
  PeerRevocationReport revoke(std::uint64_t peer_id, std::uint64_t now_ms,
                              PeerSessionRegistry& sessions,
                              SquadAdmissionGate& admission,
                              SquadStatusCache& statuses,
                              SquadEventCache& events) const noexcept {
    PeerRevocationReport report{};
    if (peer_id == 0 || now_ms == 0) {
      report.session_result = PeerSessionResult::invalid;
      return report;
    }

    report.session_result = sessions.revoke(peer_id, now_ms);

    // A clock error means the registry rejected the operation. Do not create
    // a partial state change by clearing other stores in that case.
    if (report.session_result != PeerSessionResult::accepted &&
        report.session_result != PeerSessionResult::unknown_peer)
      return report;

    // Also purge stale records if the session registry no longer knows this
    // identity. This makes cleanup idempotent and fail-closed across stores.
    report.admission_peer_removed = admission.revoke_peer(peer_id);
    report.status_removed = statuses.revoke_peer(peer_id);
    report.events_removed = events.revoke_peer(peer_id);
    return report;
  }
};

}  // namespace boots::squad
