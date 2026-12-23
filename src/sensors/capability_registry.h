#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::sensors {

enum class CapabilityKind : std::uint8_t {
  accelerometer=1, gyroscope, magnetometer, barometer, ambient_light, rotation_vector,
  proximity, ambient_temperature, relative_humidity, water_contact,
  acoustic_level, external_environment, equipment_health
};
enum class CapabilityState : std::uint8_t { unsupported=0, available, disconnected, faulted };
enum class CapabilityResult : std::uint8_t { accepted=0, invalid, duplicate_id, capacity_exceeded, not_found };

struct SensorCapability {
  std::uint32_t sensor_id{0};
  CapabilityKind kind{CapabilityKind::accelerometer};
  CapabilityState state{CapabilityState::unsupported};
  std::uint32_t source_id{0};
  std::uint32_t minimum_delay_us{0};
  std::uint32_t maximum_delay_us{0};
  float maximum_range{0.0f};
  std::uint64_t last_sample_timestamp_ms{0};
  std::uint64_t sample_count{0};
};

struct CapabilitySnapshot {
  static constexpr std::size_t kCapacity=32;
  std::array<SensorCapability,kCapacity> entries{};
  std::size_t count{0};
  std::size_t available_count{0};
  std::size_t disconnected_count{0};
  std::size_t faulted_count{0};
  std::size_t unsupported_count{0};
};

// Fixed-capacity registry. A sensor_id identifies one physical or external
// source; multiple devices may expose the same CapabilityKind. Single-owner.
class SensorCapabilityRegistry {
 public:
  static constexpr std::size_t kCapacity=CapabilitySnapshot::kCapacity;

  CapabilityResult register_sensor(const SensorCapability& capability) noexcept {
    if (capability.sensor_id==0 || capability.source_id==0 ||
        !valid_kind(capability.kind) || !valid_state(capability.state) ||
        capability.maximum_range<0.0f) return CapabilityResult::invalid;
    for (auto& slot: slots_) {
      if (!slot.used) continue;
      if (slot.value.sensor_id==capability.sensor_id) {
        if (slot.value.kind!=capability.kind || slot.value.source_id!=capability.source_id)
          return CapabilityResult::duplicate_id;
        slot.value=capability;
        return CapabilityResult::accepted;
      }
    }
    for (auto& slot: slots_) {
      if (!slot.used) { slot.used=true; slot.value=capability; return CapabilityResult::accepted; }
    }
    return CapabilityResult::capacity_exceeded;
  }

  CapabilityResult set_state(std::uint32_t sensor_id, CapabilityState state) noexcept {
    if (!valid_state(state)) return CapabilityResult::invalid;
    for (auto& slot: slots_) if (slot.used && slot.value.sensor_id==sensor_id) {
      slot.value.state=state;
      return CapabilityResult::accepted;
    }
    return CapabilityResult::not_found;
  }

  CapabilityResult record_sample(std::uint32_t sensor_id, std::uint64_t timestamp_ms) noexcept {
    if (timestamp_ms==0) return CapabilityResult::invalid;
    for (auto& slot: slots_) if (slot.used && slot.value.sensor_id==sensor_id) {
      if (slot.value.state!=CapabilityState::available) return CapabilityResult::invalid;
      if (timestamp_ms<=slot.value.last_sample_timestamp_ms) return CapabilityResult::invalid;
      slot.value.last_sample_timestamp_ms=timestamp_ms;
      ++slot.value.sample_count;
      return CapabilityResult::accepted;
    }
    return CapabilityResult::not_found;
  }

  CapabilitySnapshot snapshot() const noexcept {
    CapabilitySnapshot out{};
    for (const auto& slot: slots_) {
      if (!slot.used) continue;
      out.entries[out.count++]=slot.value;
      switch(slot.value.state) {
        case CapabilityState::available: ++out.available_count; break;
        case CapabilityState::disconnected: ++out.disconnected_count; break;
        case CapabilityState::faulted: ++out.faulted_count; break;
        case CapabilityState::unsupported: ++out.unsupported_count; break;
      }
    }
    return out;
  }

 private:
  struct Slot { bool used{false}; SensorCapability value{}; };
  static constexpr bool valid_kind(CapabilityKind k) noexcept {
    return k>=CapabilityKind::accelerometer && k<=CapabilityKind::equipment_health;
  }
  static constexpr bool valid_state(CapabilityState s) noexcept {
    return s>=CapabilityState::unsupported && s<=CapabilityState::faulted;
  }
  std::array<Slot,kCapacity> slots_{};
};

} // namespace boots::sensors
