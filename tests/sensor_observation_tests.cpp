#include "sensors/observation.h"
#include <cassert>
#include <limits>
namespace {
boots::sensors::SensorObservation motion(std::uint32_t id,std::uint64_t seq,std::uint64_t ts,float value=0.4f) {
  boots::sensors::SensorObservation o{}; o.sensor_id=id; o.sequence_number=seq; o.monotonic_timestamp_ms=ts;
  o.kind=boots::sensors::ObservationKind::motion_intensity; o.unit=boots::sensors::MeasurementUnit::normalized_ratio;
  o.value=value; o.confidence=0.9f; return o;
}
}
int main() {
  using namespace boots::sensors; LocalStateEstimator e; auto o=motion(1,1,1000);
  assert(has_valid_structure(o)); assert(e.ingest(o,1100,500)==IngestResult::accepted);
  auto s=e.snapshot(1200,500); assert(s.fresh_channel_count==1 && s.stale_channel_count==0);
  assert(s.channels[0].present && s.channels[0].fresh && s.channels[0].value==0.4f);
  assert(e.ingest(o,1200,500)==IngestResult::out_of_order);
  assert(e.ingest(motion(1,2,900),1200,500)==IngestResult::out_of_order);
  assert(e.ingest(motion(2,1,1300),1200,500)==IngestResult::future_timestamp);
  assert(e.ingest(motion(2,1,100),1200,500)==IngestResult::stale);
  auto bad=motion(2,1,1100,std::numeric_limits<float>::quiet_NaN());
  assert(!has_valid_structure(bad) && e.ingest(bad,1200,500)==IngestResult::invalid_structure);
  auto wrong=motion(3,1,1100); wrong.unit=MeasurementUnit::percent; assert(!has_valid_structure(wrong));
  SensorObservation gyro{}; gyro.sensor_id=5; gyro.sequence_number=1; gyro.monotonic_timestamp_ms=1100;
  gyro.kind=ObservationKind::angular_velocity; gyro.unit=MeasurementUnit::radians_per_second;
  gyro.value=1.25f; gyro.confidence=1.0f;
  assert(has_valid_structure(gyro));
  assert(e.ingest(gyro,1200,500)==IngestResult::accepted);
  s=e.snapshot(1200,500); assert(s.fresh_channel_count==2);
  assert(s.channels[5].present && s.channels[5].fresh && s.channels[5].value==1.25f);
  SensorObservation linear{}; linear.sensor_id=21; linear.sequence_number=1; linear.monotonic_timestamp_ms=1100;
  linear.kind=ObservationKind::linear_acceleration; linear.unit=MeasurementUnit::meters_per_second_squared; linear.value=2.75f; linear.confidence=0.95f;
  assert(has_valid_structure(linear)); assert(e.ingest(linear,1200,500)==IngestResult::accepted);
  SensorObservation gravity{}; gravity.sensor_id=22; gravity.sequence_number=1; gravity.monotonic_timestamp_ms=1100;
  gravity.kind=ObservationKind::gravity_magnitude; gravity.unit=MeasurementUnit::meters_per_second_squared; gravity.value=9.81f; gravity.confidence=0.95f;
  assert(has_valid_structure(gravity)); assert(e.ingest(gravity,1200,500)==IngestResult::accepted);
  SensorObservation heading{}; heading.sensor_id=23; heading.sequence_number=1; heading.monotonic_timestamp_ms=1100;
  heading.kind=ObservationKind::orientation_heading; heading.unit=MeasurementUnit::degrees; heading.value=359.5f; heading.confidence=0.8f;
  assert(has_valid_structure(heading)); assert(e.ingest(heading,1200,500)==IngestResult::accepted);
  s=e.snapshot(1200,500); assert(s.channels[10].present && s.channels[11].present && s.channels[12].present);
  heading.value=360.0f; assert(!has_valid_structure(heading)); linear.value=201.0f; assert(!has_valid_structure(linear));
  auto bad_gyro=gyro; bad_gyro.unit=MeasurementUnit::normalized_ratio;
  assert(!has_valid_structure(bad_gyro));
  bad_gyro=gyro; bad_gyro.value=1001.0f;
  assert(!has_valid_structure(bad_gyro));
  SensorObservation temp{}; temp.sensor_id=4; temp.sequence_number=1; temp.monotonic_timestamp_ms=1100;
  temp.kind=ObservationKind::ambient_temperature; temp.unit=MeasurementUnit::degrees_celsius; temp.value=28.5f; temp.confidence=0.8f;
  assert(e.ingest(temp,1200,500)==IngestResult::accepted);
  s=e.snapshot(62000,500); assert(s.fresh_channel_count==0 && s.stale_channel_count==3);

  SensorObservation magnetic{}; magnetic.sensor_id=6; magnetic.sequence_number=1; magnetic.monotonic_timestamp_ms=1100;
  magnetic.kind=ObservationKind::magnetic_field; magnetic.unit=MeasurementUnit::microtesla;
  magnetic.value=42.0f; magnetic.confidence=0.95f;
  assert(has_valid_structure(magnetic));
  assert(e.ingest(magnetic,1200,500)==IngestResult::accepted);
  SensorObservation pressure{}; pressure.sensor_id=7; pressure.sequence_number=1; pressure.monotonic_timestamp_ms=1100;
  pressure.kind=ObservationKind::barometric_pressure; pressure.unit=MeasurementUnit::hectopascal;
  pressure.value=1013.2f; pressure.confidence=0.9f;
  assert(has_valid_structure(pressure));
  assert(e.ingest(pressure,1200,500)==IngestResult::accepted);
  SensorObservation light{}; light.sensor_id=8; light.sequence_number=1; light.monotonic_timestamp_ms=1100;
  light.kind=ObservationKind::ambient_illuminance; light.unit=MeasurementUnit::lux;
  light.value=250.0f; light.confidence=1.0f;
  assert(has_valid_structure(light));
  assert(e.ingest(light,1200,500)==IngestResult::accepted);
  SensorObservation near{}; near.sensor_id=9; near.sequence_number=1; near.monotonic_timestamp_ms=1100;
  near.kind=ObservationKind::proximity; near.unit=MeasurementUnit::centimeters;
  near.value=5.0f; near.confidence=1.0f;
  assert(has_valid_structure(near));
  assert(e.ingest(near,1200,500)==IngestResult::accepted);
  s=e.snapshot(1200,500);
  assert(s.channels[6].present && s.channels[7].present && s.channels[8].present && s.channels[9].present);
  const auto stable_event_channels = e.snapshot(10000,500);
  assert(stable_event_channels.channels[8].fresh && stable_event_channels.channels[9].fresh);
  assert(!stable_event_channels.channels[0].fresh && !stable_event_channels.channels[5].fresh);
  magnetic.value=2001.0f; assert(!has_valid_structure(magnetic));
  pressure.value=99.0f; assert(!has_valid_structure(pressure));
  light.value=-1.0f; assert(!has_valid_structure(light));
  near.value=1001.0f; assert(!has_valid_structure(near));
  LocalStateEstimator full;
  for(std::uint32_t i=1;i<=LocalStateEstimator::kCapacity;++i) assert(full.ingest(motion(i,1,1000),1000,100)==IngestResult::accepted);
  assert(full.ingest(motion(999,1,1000),1000,100)==IngestResult::capacity_exceeded);
  return 0;
}
