#include "events/local_event.h"
#include "guardian/supervisor.h"
#include "sensors/observation.h"

#include <cassert>

int main() {
  using namespace boots;
  sensors::LocalStateSnapshot empty{};
  events::LocalEventLedger ledger;
  auto status = guardian::evaluate(empty, ledger, 1000);
  assert(status.state == guardian::OperatingState::initializing);
  assert(status.network_required == false);

  sensors::LocalStateEstimator estimator;
  sensors::SensorObservation motion{};
  motion.sensor_id = 1;
  motion.sequence_number = 1;
  motion.monotonic_timestamp_ms = 1000;
  motion.kind = sensors::ObservationKind::motion_intensity;
  motion.unit = sensors::MeasurementUnit::normalized_ratio;
  motion.value = 0.25f;
  motion.confidence = 0.9f;
  assert(estimator.ingest(motion, 1100, 500) == sensors::IngestResult::accepted);
  status = guardian::evaluate(estimator.snapshot(1200, 500), ledger, 1200);
  assert(status.state == guardian::OperatingState::local_ready);
  assert(status.fresh_sensor_channels == 1);

  status = guardian::evaluate(estimator.snapshot(2000, 500), ledger, 2000);
  assert(status.state == guardian::OperatingState::degraded);
  assert(status.stale_sensor_channels == 1);

  events::LocalEvent event{};
  event.event_id = 7;
  event.kind = events::EventKind::assistance_requested;
  event.severity = events::EventSeverity::advisory;
  event.origin = events::EventOrigin::wearer_action;
  event.created_at_ms = 2100;
  event.expires_at_ms = 9000;
  event.confidence = 1.0f;
  assert(ledger.publish(event, 2200) == events::PublishResult::accepted);
  status = guardian::evaluate(estimator.snapshot(2200, 500), ledger, 2200);
  assert(status.state == guardian::OperatingState::attention_required);
  assert(status.active_events == 1);

  assert(ledger.acknowledge(7, 2300) == events::AcknowledgeResult::acknowledged);
  status = guardian::evaluate(estimator.snapshot(2300, 500), ledger, 2300);
  assert(status.state == guardian::OperatingState::degraded);
  assert(status.acknowledged_events == 1);

  status = guardian::evaluate(estimator.snapshot(10000, 500), ledger, 10000);
  assert(status.state == guardian::OperatingState::degraded);
  assert(status.active_events == 0);
  return 0;
}
