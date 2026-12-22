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
  s=e.snapshot(1200,500); assert(s.fresh_channel_count==3);
  assert(s.channels[5].present && s.channels[5].fresh && s.channels[5].value==1.25f);
  auto bad_gyro=gyro; bad_gyro.unit=MeasurementUnit::normalized_ratio;
  assert(!has_valid_structure(bad_gyro));
  bad_gyro=gyro; bad_gyro.value=1001.0f;
  assert(!has_valid_structure(bad_gyro));
  SensorObservation temp{}; temp.sensor_id=4; temp.sequence_number=1; temp.monotonic_timestamp_ms=1100;
  temp.kind=ObservationKind::ambient_temperature; temp.unit=MeasurementUnit::degrees_celsius; temp.value=28.5f; temp.confidence=0.8f;
  assert(e.ingest(temp,1200,500)==IngestResult::accepted);
  s=e.snapshot(2000,500); assert(s.fresh_channel_count==0 && s.stale_channel_count==3);
  LocalStateEstimator full;
  for(std::uint32_t i=1;i<=LocalStateEstimator::kCapacity;++i) assert(full.ingest(motion(i,1,1000),1000,100)==IngestResult::accepted);
  assert(full.ingest(motion(999,1,1000),1000,100)==IngestResult::capacity_exceeded);
  return 0;
}
