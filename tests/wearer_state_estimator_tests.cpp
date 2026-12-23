#include "guardian/wearer_state_estimator.h"

#include <cassert>

int main() {
  using namespace boots;
  guardian::WearerStateEstimator estimator;
  sensors::SensorCapabilityRegistry registry;
  sensors::SensorCapability accel{};
  accel.sensor_id = 10;
  accel.source_id = 1;
  accel.kind = sensors::CapabilityKind::accelerometer;
  accel.state = sensors::CapabilityState::available;
  assert(registry.register_sensor(accel) == sensors::CapabilityResult::accepted);

  sensors::OrientationEstimate orientation{};
  orientation.quality = sensors::OrientationQuality::degraded;
  orientation.confidence = 0.2f;

  // No evidence yet is not the same as stillness.
  auto view = estimator.snapshot(1000, registry.snapshot(), orientation);
  assert(view.motion_context == guardian::WearerMotionContext::initializing);
  assert(!view.human_verification_suggested);

  // A continuous sequence of quiet, fresh accelerometer observations.
  for (std::uint64_t t = 1000; t <= 31000; t += 1000) {
    assert(estimator.ingest_motion(0.0f, 0.9f, t));
    assert(registry.record_sample(10, t) == sensors::CapabilityResult::accepted);
  }
  view = estimator.snapshot(31000, registry.snapshot(), orientation);
  assert(view.motion_context == guardian::WearerMotionContext::no_motion_observed);
  assert(view.no_motion_duration_ms == 30000);
  assert(view.human_verification_suggested);
  assert(view.stillness_is_not_incapacitation);
  // Low orientation confidence is exposed, but does not invalidate a fresh accelerometer motion stream.
  assert(view.orientation_confidence == 0.2f);

  // Movement resets the quiet interval immediately.
  assert(estimator.ingest_motion(0.15f, 0.9f, 32000));
  assert(registry.record_sample(10, 32000) == sensors::CapabilityResult::accepted);
  view = estimator.snapshot(32000, registry.snapshot(), orientation);
  assert(view.motion_context == guardian::WearerMotionContext::movement_observed);
  assert(!view.human_verification_suggested);

  // A sensor outage breaks continuity; old stillness cannot trigger a check.
  view = estimator.snapshot(40000, registry.snapshot(), orientation);
  assert(view.motion_context == guardian::WearerMotionContext::sensor_data_unreliable);
  assert(!view.human_verification_suggested);

  // A fresh sample after a long gap starts a new observation window.
  assert(estimator.ingest_motion(0.0f, 0.9f, 41000));
  assert(registry.record_sample(10, 41000) == sensors::CapabilityResult::accepted);
  view = estimator.snapshot(41000, registry.snapshot(), orientation);
  assert(view.motion_context == guardian::WearerMotionContext::movement_observed);
  assert(view.no_motion_duration_ms == 0);

  // Uncertain samples cannot build a no-motion interval.
  assert(estimator.ingest_motion(0.0f, 0.1f, 42000));
  assert(registry.record_sample(10, 42000) == sensors::CapabilityResult::accepted);
  view = estimator.snapshot(42000, registry.snapshot(), orientation);
  assert(view.motion_context == guardian::WearerMotionContext::sensor_data_unreliable);

  // Unsupported/missing accelerometer health prevents a human-check suggestion.
  sensors::SensorCapabilityRegistry missing;
  view = estimator.snapshot(42000, missing.snapshot(), orientation);
  assert(view.motion_context == guardian::WearerMotionContext::sensor_data_unreliable);
  assert(!view.human_verification_suggested);
  return 0;
}
