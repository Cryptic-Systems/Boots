#include "events/local_event.h"
#include "sensors/observation.h"

#include <cstdint>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
  using namespace boots;
  const bool acknowledge = argc > 1 && std::string(argv[1]) == "--ack";
  constexpr std::uint64_t now_ms = 5000;

  sensors::LocalStateEstimator estimator;
  sensors::SensorObservation motion{};
  motion.sensor_id = 1;
  motion.sequence_number = 1;
  motion.monotonic_timestamp_ms = 4500;
  motion.kind = sensors::ObservationKind::motion_intensity;
  motion.unit = sensors::MeasurementUnit::normalized_ratio;
  motion.quality = sensors::ObservationQuality::valid;
  motion.value = 0.32f;
  motion.confidence = 0.95f;

  const auto ingest = estimator.ingest(motion, now_ms, 2000);
  const auto snapshot = estimator.snapshot(now_ms, 2000);

  events::LocalEvent assistance{};
  assistance.event_id = 1001;
  assistance.kind = events::EventKind::assistance_requested;
  assistance.severity = events::EventSeverity::advisory;
  assistance.origin = events::EventOrigin::wearer_action;
  assistance.created_at_ms = 4600;
  assistance.expires_at_ms = 10000;
  assistance.confidence = 1.0f;

  events::LocalEventLedger ledger;
  const auto published = ledger.publish(assistance, now_ms);
  if (acknowledge) ledger.acknowledge(assistance.event_id, now_ms);
  events::EventView view{};
  const bool found = ledger.find(assistance.event_id, now_ms, view);

  std::cout << "Boots desktop simulation (synthetic data only)\n";
  std::cout << "Sensor ingest result: " << static_cast<int>(ingest) << "\n";
  std::cout << "Fresh observation channels: " << snapshot.fresh_channel_count << "\n";
  std::cout << "Stale observation channels: " << snapshot.stale_channel_count << "\n";
  std::cout << "Advisory event publish result: " << static_cast<int>(published) << "\n";
  if (found) {
    std::cout << "Event ID: " << view.event.event_id << "\n";
    std::cout << "Event status: " << static_cast<int>(view.status)
              << " (1=active, 2=acknowledged, 3=expired)\n";
  }
  std::cout << "No danger, fall, incapacitation, or medical inference is performed.\n";
  return ingest == sensors::IngestResult::accepted &&
                 published == events::PublishResult::accepted && found
             ? 0
             : 1;
}
