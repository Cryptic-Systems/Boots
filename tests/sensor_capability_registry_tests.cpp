#include "sensors/capability_registry.h"
#include <cassert>

int main() {
  using namespace boots::sensors;
  SensorCapabilityRegistry registry;
  SensorCapability accel{};
  accel.sensor_id=10; accel.source_id=1; accel.kind=CapabilityKind::accelerometer;
  accel.state=CapabilityState::available; accel.maximum_range=40.0f;
  assert(registry.register_sensor(accel)==CapabilityResult::accepted);
  assert(registry.record_sample(10,100)==CapabilityResult::accepted);
  assert(registry.record_sample(10,100)==CapabilityResult::invalid);
  assert(registry.record_sample(10,90)==CapabilityResult::invalid);

  SensorCapability external=accel;
  external.sensor_id=20; external.source_id=2;
  assert(registry.register_sensor(external)==CapabilityResult::accepted);
  external.sensor_id=10; external.source_id=2;
  assert(registry.register_sensor(external)==CapabilityResult::duplicate_id);
  assert(registry.set_state(20,CapabilityState::disconnected)==CapabilityResult::accepted);
  assert(registry.record_sample(20,200)==CapabilityResult::invalid);
  assert(registry.set_state(999,CapabilityState::faulted)==CapabilityResult::not_found);

  SensorCapability orientation{}; orientation.sensor_id=31; orientation.source_id=4;
  orientation.kind=CapabilityKind::rotation_vector; orientation.state=CapabilityState::available;
  assert(registry.register_sensor(orientation)==CapabilityResult::accepted);

  SensorCapability unsupported{};
  unsupported.sensor_id=30; unsupported.source_id=3;
  unsupported.kind=CapabilityKind::barometer;
  unsupported.state=CapabilityState::unsupported;
  assert(registry.register_sensor(unsupported)==CapabilityResult::accepted);

  const auto view=registry.snapshot();
  assert(view.count==4);
  assert(view.available_count==2);
  assert(view.disconnected_count==1);
  assert(view.unsupported_count==1);
  assert(view.entries[0].sample_count==1);
  assert(view.entries[0].last_sample_timestamp_ms==100);

  SensorCapabilityRegistry full;
  for(std::uint32_t i=1;i<=SensorCapabilityRegistry::kCapacity;++i) {
    SensorCapability item{};
    item.sensor_id=i; item.source_id=1; item.state=CapabilityState::available;
    assert(full.register_sensor(item)==CapabilityResult::accepted);
  }
  SensorCapability overflow{}; overflow.sensor_id=999; overflow.source_id=1;
  assert(full.register_sensor(overflow)==CapabilityResult::capacity_exceeded);
  return 0;
}
