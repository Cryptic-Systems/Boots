#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace boots::sensors {
enum class ObservationKind : std::uint8_t { motion_intensity=1, ambient_temperature=2, ambient_humidity=3, water_contact=4, sensor_health=5, angular_velocity=6, magnetic_field=7, barometric_pressure=8, ambient_illuminance=9, proximity=10, linear_acceleration=11, gravity_magnitude=12, orientation_heading=13 };
enum class MeasurementUnit : std::uint8_t { normalized_ratio=1, degrees_celsius=2, percent=3, boolean=4, radians_per_second=5, microtesla=6, hectopascal=7, lux=8, centimeters=9, meters_per_second_squared=10, degrees=11 };
enum class ObservationQuality : std::uint8_t { valid=1, degraded=2 };
// Physiological/medical measurements are intentionally not part of this contract.
struct SensorObservation {
  std::uint32_t schema_version{1}; std::uint32_t sensor_id{0};
  std::uint64_t sequence_number{0}; std::uint64_t monotonic_timestamp_ms{0};
  ObservationKind kind{ObservationKind::motion_intensity};
  MeasurementUnit unit{MeasurementUnit::normalized_ratio};
  ObservationQuality quality{ObservationQuality::valid};
  float value{0.0f}; float confidence{0.0f};
};
inline bool has_valid_structure(const SensorObservation& o) noexcept {
  if (o.schema_version!=1 || o.sensor_id==0 || o.sequence_number==0 || o.monotonic_timestamp_ms==0) return false;
  if (o.quality!=ObservationQuality::valid && o.quality!=ObservationQuality::degraded) return false;
  if (!(o.confidence>=0.0f && o.confidence<=1.0f)) return false;
  switch(o.kind) {
    case ObservationKind::motion_intensity:
    case ObservationKind::sensor_health: return o.unit==MeasurementUnit::normalized_ratio && o.value>=0.0f && o.value<=1.0f;
    case ObservationKind::angular_velocity: return o.unit==MeasurementUnit::radians_per_second && o.value>=0.0f && o.value<=1000.0f;
    case ObservationKind::linear_acceleration:
    case ObservationKind::gravity_magnitude: return o.unit==MeasurementUnit::meters_per_second_squared && o.value>=0.0f && o.value<=200.0f;
    case ObservationKind::orientation_heading: return o.unit==MeasurementUnit::degrees && o.value>=0.0f && o.value<360.0f;
    case ObservationKind::magnetic_field: return o.unit==MeasurementUnit::microtesla && o.value>=0.0f && o.value<=2000.0f;
    case ObservationKind::barometric_pressure: return o.unit==MeasurementUnit::hectopascal && o.value>=100.0f && o.value<=1200.0f;
    case ObservationKind::ambient_illuminance: return o.unit==MeasurementUnit::lux && o.value>=0.0f && o.value<=200000.0f;
    case ObservationKind::proximity: return o.unit==MeasurementUnit::centimeters && o.value>=0.0f && o.value<=1000.0f;
    case ObservationKind::ambient_temperature: return o.unit==MeasurementUnit::degrees_celsius && o.value>=-100.0f && o.value<=150.0f;
    case ObservationKind::ambient_humidity: return o.unit==MeasurementUnit::percent && o.value>=0.0f && o.value<=100.0f;
    case ObservationKind::water_contact: return o.unit==MeasurementUnit::boolean && (o.value==0.0f || o.value==1.0f);
  }
  return false;
}
enum class IngestResult : std::uint8_t { accepted=0, invalid_structure, stale, future_timestamp, out_of_order, capacity_exceeded };
struct ObservationView {
  bool present{false}; bool fresh{false}; std::uint32_t sensor_id{0};
  std::uint64_t sequence_number{0}; std::uint64_t timestamp_ms{0}; std::uint64_t age_ms{0};
  ObservationQuality quality{ObservationQuality::degraded}; float value{0.0f}; float confidence{0.0f};
};
struct LocalStateSnapshot {
  static constexpr std::size_t kChannelCount=13;
  std::array<ObservationView,kChannelCount> channels{};
  std::size_t fresh_channel_count{0}; std::size_t stale_channel_count{0};
};
class LocalStateEstimator {
 public:
  static constexpr std::size_t kCapacity=48;
  // Single-owner API; adapters hand off through a bounded queue.
  IngestResult ingest(const SensorObservation& o,std::uint64_t now_ms,std::uint64_t max_age_ms) noexcept {
    if(!has_valid_structure(o)) return IngestResult::invalid_structure;
    if(o.monotonic_timestamp_ms>now_ms) return IngestResult::future_timestamp;
    if(now_ms-o.monotonic_timestamp_ms>max_age_ms) return IngestResult::stale;
    Slot* available=nullptr;
    for(auto& slot:slots_) {
      if(slot.used && slot.observation.sensor_id==o.sensor_id && slot.observation.kind==o.kind) {
        if(o.sequence_number<=slot.observation.sequence_number || o.monotonic_timestamp_ms<=slot.observation.monotonic_timestamp_ms) return IngestResult::out_of_order;
        available=&slot; break;
      }
      if(!slot.used && available==nullptr) available=&slot;
    }
    if(available==nullptr) return IngestResult::capacity_exceeded;
    available->used=true; available->observation=o; return IngestResult::accepted;
  }
  LocalStateSnapshot snapshot(std::uint64_t now_ms,std::uint64_t max_age_ms) const noexcept {
    LocalStateSnapshot out{};
    for(const auto& slot:slots_) {
      if(!slot.used) continue;
      const auto& o=slot.observation; const auto i=index_of(o.kind);
      if(i>=out.channels.size()) continue;
      auto& v=out.channels[i]; if(v.present && v.timestamp_ms>=o.monotonic_timestamp_ms) continue;
      v.present=true; v.sensor_id=o.sensor_id; v.sequence_number=o.sequence_number; v.timestamp_ms=o.monotonic_timestamp_ms;
      v.age_ms=now_ms>=o.monotonic_timestamp_ms?now_ms-o.monotonic_timestamp_ms:0;
      const auto freshness_window_ms = freshness_window_for(o.kind, max_age_ms);
      v.fresh=now_ms>=o.monotonic_timestamp_ms && v.age_ms<=freshness_window_ms;
      v.quality=o.quality; v.value=o.value; v.confidence=o.confidence;
    }
    for(const auto& v:out.channels) if(v.present) { if(v.fresh) ++out.fresh_channel_count; else ++out.stale_channel_count; }
    return out;
  }
 private:
  // Android light, proximity and several environmental sensors are commonly
  // on-change sensors: silence means the value is stable, not that it vanished.
  static constexpr std::uint64_t freshness_window_for(ObservationKind kind,
                                                        std::uint64_t default_ms) noexcept {
    switch (kind) {
      case ObservationKind::ambient_illuminance:
      case ObservationKind::proximity:
      case ObservationKind::barometric_pressure:
      case ObservationKind::ambient_temperature:
      case ObservationKind::ambient_humidity:
        return default_ms < 120000 ? 120000 : default_ms;
      default:
        return default_ms;
    }
  }
  struct Slot { bool used{false}; SensorObservation observation{}; };
  static constexpr std::size_t index_of(ObservationKind k) noexcept {
    switch(k) {
      case ObservationKind::motion_intensity:return 0; case ObservationKind::ambient_temperature:return 1;
      case ObservationKind::ambient_humidity:return 2; case ObservationKind::water_contact:return 3;
      case ObservationKind::sensor_health:return 4; case ObservationKind::angular_velocity:return 5;
      case ObservationKind::magnetic_field:return 6; case ObservationKind::barometric_pressure:return 7;
      case ObservationKind::ambient_illuminance:return 8; case ObservationKind::proximity:return 9; case ObservationKind::linear_acceleration:return 10;
      case ObservationKind::gravity_magnitude:return 11; case ObservationKind::orientation_heading:return 12;
    }
    return LocalStateSnapshot::kChannelCount;
  }
  std::array<Slot,kCapacity> slots_{};
};
} // namespace boots::sensors
