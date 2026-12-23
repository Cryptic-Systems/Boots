#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace boots::sensors {

enum class OrientationQuality : std::uint8_t { unavailable=0, accelerometer_estimate, fused_estimate, degraded, stale };
enum class PlatformOrientationSource : std::uint8_t { none=0, rotation_vector, geomagnetic_rotation_vector };

struct OrientationEstimate {
  OrientationQuality quality{OrientationQuality::unavailable};
  float pitch_degrees{0.0f};
  float roll_degrees{0.0f};
  float confidence{0.0f};
  float accelerometer_confidence{0.0f};
  float gyro_accel_disagreement_degrees{0.0f};
  float heading_degrees{0.0f};
  float platform_confidence{0.0f};
  float platform_disagreement_degrees{0.0f};
  PlatformOrientationSource platform_source{PlatformOrientationSource::none};
  bool heading_available{false};
  bool platform_orientation_available{false};
  bool platform_crosscheck_available{false};
  bool gyroscope_available{false};
  std::uint64_t timestamp_ns{0};
  bool has_estimate() const noexcept { return quality!=OrientationQuality::unavailable || platform_orientation_available; }
  bool high_confidence() const noexcept { return confidence>=0.80f && quality==OrientationQuality::fused_estimate; }
};

// Adaptive tilt estimator. Accelerometer-only devices still receive a visible,
// explicitly lower-confidence tilt estimate. When a gyroscope is present it
// propagates short-term rotation and the accelerometer corrects long-term drift.
// Neither sensor is universally "more accurate": each has different failure modes.
class AdaptiveOrientationEstimator {
 public:
  static constexpr float kGravity=9.80665f;
  static constexpr std::uint64_t kMaxAccelGapNs=500000000ULL;
  static constexpr std::uint64_t kMaxGyroGapNs=250000000ULL;

  // Android rotation-vector sensors are already platform-fused and may reuse
  // the same accelerometer/gyro/magnetometer package. Treat them as a correlated
  // cross-check, never as independent evidence that increases confidence.
  void update_rotation_vector(float heading,float pitch,float roll,
                              std::uint64_t timestamp_ns,bool geomagnetic,
                              int accuracy) noexcept {
    if (!std::isfinite(heading)||!std::isfinite(pitch)||!std::isfinite(roll)||timestamp_ns==0) return;
    if (rotation_initialized_ && timestamp_ns<=rotation_timestamp_ns_) return;
    // Prefer the full rotation vector while it is fresh; use the geomagnetic
    // variant as a fallback when the preferred stream is absent or stale.
    if (geomagnetic && rotation_source_==PlatformOrientationSource::rotation_vector
        && timestamp_ns-rotation_timestamp_ns_<=2000000000ULL) return;
    rotation_initialized_=true;
    rotation_timestamp_ns_=timestamp_ns;
    rotation_heading_=wrap_degrees(heading);
    rotation_pitch_=wrap_degrees(pitch);
    rotation_roll_=wrap_degrees(roll);
    rotation_source_=geomagnetic ? PlatformOrientationSource::geomagnetic_rotation_vector
                                 : PlatformOrientationSource::rotation_vector;
    const float source_base=geomagnetic ? 0.65f : 0.75f;
    float accuracy_factor=0.75f;
    if (accuracy==3) accuracy_factor=1.0f;
    else if (accuracy==2) accuracy_factor=0.85f;
    else if (accuracy==1) accuracy_factor=0.60f;
    else if (accuracy==0) accuracy_factor=0.30f;
    rotation_confidence_=source_base*accuracy_factor;
  }

  OrientationEstimate snapshot(std::uint64_t timestamp_ns) const noexcept {
    return make_estimate(timestamp_ns,0.0f,0.0f);
  }

  void update_gyroscope(float gx,float gy,float gz,std::uint64_t timestamp_ns) noexcept {
    if (!std::isfinite(gx)||!std::isfinite(gy)||!std::isfinite(gz)||timestamp_ns==0) return;
    if (!gyro_initialized_) {
      gyro_initialized_=true;
      gyro_timestamp_ns_=timestamp_ns;
      gyro_available_=true;
      return;
    }
    if (timestamp_ns<=gyro_timestamp_ns_) return;
    const auto gap=timestamp_ns-gyro_timestamp_ns_;
    gyro_timestamp_ns_=timestamp_ns;
    if (gap>kMaxGyroGapNs) {
      gyro_available_=false;
      gyro_integrity_=0.0f;
      return;
    }
    const float dt=static_cast<float>(gap)*1.0e-9f;
    // Small-angle tilt propagation in the device frame. Yaw is intentionally
    // not inferred here; full 3-D heading uses a rotation-vector/magnetometer path.
    if (orientation_initialized_) {
      gyro_roll_ += gx*dt*57.29577951308232f;
      gyro_pitch_ += gy*dt*57.29577951308232f;
      fused_roll_=gyro_roll_;
      fused_pitch_=gyro_pitch_;
    }
    gyro_available_=true;
    gyro_integrity_=std::max(0.0f,std::min(1.0f,1.0f-static_cast<float>(gap)/
        static_cast<float>(kMaxGyroGapNs)));
  }

  OrientationEstimate update_accelerometer(float ax,float ay,float az,
                                             std::uint64_t timestamp_ns) noexcept {
    OrientationEstimate out{};
    if (!std::isfinite(ax)||!std::isfinite(ay)||!std::isfinite(az)||timestamp_ns==0) return out;
    const float magnitude=std::sqrt(ax*ax+ay*ay+az*az);
    if (!std::isfinite(magnitude)||magnitude<1.0f||magnitude>40.0f) return out;
    if (!accel_initialized_) {
      gravity_[0]=ax; gravity_[1]=ay; gravity_[2]=az;
      accel_initialized_=true;
      accel_timestamp_ns_=timestamp_ns;
      accel_pitch_=pitch_from_gravity(ax,ay,az);
      accel_roll_=roll_from_gravity(ax,ay,az);
      if (!orientation_initialized_) {
        fused_pitch_=gyro_pitch_=accel_pitch_;
        fused_roll_=gyro_roll_=accel_roll_;
        orientation_initialized_=true;
      }
      // A single plausible gravity sample gives a visible initial tilt, but
      // cannot establish whether the device is accelerating. Keep confidence low.
      accel_confidence_=(magnitude>=7.5f&&magnitude<=12.5f)?0.35f:0.0f;
      return make_estimate(timestamp_ns,magnitude,0.0f);
    }
    if (timestamp_ns<=accel_timestamp_ns_) return out;
    const auto gap=timestamp_ns-accel_timestamp_ns_;
    accel_timestamp_ns_=timestamp_ns;
    if (gap>kMaxAccelGapNs) {
      gravity_[0]=ax; gravity_[1]=ay; gravity_[2]=az;
      accel_pitch_=pitch_from_gravity(ax,ay,az);
      accel_roll_=roll_from_gravity(ax,ay,az);
      accel_confidence_=0.0f;
      return make_estimate(timestamp_ns,magnitude,0.0f,true);
    }

    const float rx=ax-gravity_[0], ry=ay-gravity_[1], rz=az-gravity_[2];
    const float dynamic=std::sqrt(rx*rx+ry*ry+rz*rz);
    const float dt=static_cast<float>(gap)*1.0e-9f;
    const float alpha=std::exp(-dt/0.8f);
    gravity_[0]=alpha*gravity_[0]+(1.0f-alpha)*ax;
    gravity_[1]=alpha*gravity_[1]+(1.0f-alpha)*ay;
    gravity_[2]=alpha*gravity_[2]+(1.0f-alpha)*az;
    const float gm=std::sqrt(gravity_[0]*gravity_[0]+gravity_[1]*gravity_[1]+gravity_[2]*gravity_[2]);
    accel_pitch_=pitch_from_gravity(gravity_[0],gravity_[1],gravity_[2]);
    accel_roll_=roll_from_gravity(gravity_[0],gravity_[1],gravity_[2]);
    const float gravity_error=std::fabs(magnitude-kGravity);
    const float penalty=std::max(dynamic/2.0f,gravity_error/1.5f);
    accel_confidence_=(gm>=7.0f&&gm<=12.5f&&magnitude>=7.5f&&magnitude<=12.5f)
        ? std::max(0.0f,std::min(1.0f,1.0f-penalty)) : 0.0f;

    if (!orientation_initialized_) {
      fused_pitch_=gyro_pitch_=accel_pitch_;
      fused_roll_=gyro_roll_=accel_roll_;
      orientation_initialized_=true;
    }
    const bool gyro_fresh=gyro_available_ && timestamp_ns>=gyro_timestamp_ns_
        && timestamp_ns-gyro_timestamp_ns_<=kMaxGyroGapNs;
    if (gyro_fresh) {
      const float correction=1.0f-std::exp(-dt/2.0f);
      fused_pitch_ += correction*angle_delta(accel_pitch_,fused_pitch_);
      fused_roll_ += correction*angle_delta(accel_roll_,fused_roll_);
      gyro_pitch_=fused_pitch_;
      gyro_roll_=fused_roll_;
    } else {
      fused_pitch_=accel_pitch_;
      fused_roll_=accel_roll_;
    }
    return make_estimate(timestamp_ns,magnitude,dynamic);
  }

  void reset() noexcept {
    accel_initialized_=gyro_initialized_=orientation_initialized_=gyro_available_=false;
    rotation_initialized_=false;
    rotation_timestamp_ns_=0;
    rotation_heading_=rotation_pitch_=rotation_roll_=rotation_confidence_=0.0f;
    rotation_source_=PlatformOrientationSource::none;
    accel_timestamp_ns_=gyro_timestamp_ns_=0;
    accel_confidence_=gyro_integrity_=0.0f;
    gravity_[0]=gravity_[1]=gravity_[2]=0.0f;
    fused_pitch_=fused_roll_=gyro_pitch_=gyro_roll_=0.0f;
  }

 private:
  static float pitch_from_gravity(float x,float y,float z) noexcept {
    return std::atan2(-x,std::sqrt(y*y+z*z))*57.29577951308232f;
  }
  static float roll_from_gravity(float x,float y,float z) noexcept {
    (void)x;
    return std::atan2(y,z)*57.29577951308232f;
  }
  static float wrap_degrees(float value) noexcept {
    float wrapped=std::fmod(value,360.0f);
    if (wrapped<0.0f) wrapped+=360.0f;
    return wrapped;
  }
  static float angle_delta(float target,float current) noexcept {
    float d=std::fmod(target-current+540.0f,360.0f)-180.0f;
    return d;
  }
  OrientationEstimate make_estimate(std::uint64_t timestamp_ns,float magnitude,
                                    float dynamic,bool stale=false) const noexcept {
    OrientationEstimate out{};
    out.pitch_degrees=fused_pitch_;
    out.roll_degrees=fused_roll_;
    out.timestamp_ns=timestamp_ns;
    out.accelerometer_confidence=accel_confidence_;
    out.platform_orientation_available=rotation_initialized_ && timestamp_ns>=rotation_timestamp_ns_
        && timestamp_ns-rotation_timestamp_ns_<=2000000000ULL;
    if (out.platform_orientation_available) {
      out.heading_available=true;
      out.heading_degrees=rotation_heading_;
      out.platform_confidence=rotation_confidence_;
      out.platform_source=rotation_source_;
      const bool accel_fresh=accel_initialized_ && timestamp_ns>=accel_timestamp_ns_
          && timestamp_ns-accel_timestamp_ns_<=kMaxAccelGapNs;
      if (accel_fresh && orientation_initialized_) {
        out.platform_crosscheck_available=true;
        out.platform_disagreement_degrees=std::max(
            std::fabs(angle_delta(rotation_pitch_,fused_pitch_)),
            std::fabs(angle_delta(rotation_roll_,fused_roll_)));
      }
    }
    out.gyroscope_available=gyro_available_ && timestamp_ns>=gyro_timestamp_ns_
        && timestamp_ns-gyro_timestamp_ns_<=kMaxGyroGapNs;
    out.gyro_accel_disagreement_degrees=std::max(
        std::fabs(angle_delta(accel_pitch_,fused_pitch_)),
        std::fabs(angle_delta(accel_roll_,fused_roll_)));
    if (stale) {
      out.quality=OrientationQuality::stale;
      out.confidence=0.0f;
      return out;
    }
    if (out.gyroscope_available) {
      const float agreement=std::max(0.0f,1.0f-out.gyro_accel_disagreement_degrees/45.0f);
      out.confidence=std::min(1.0f,0.65f*accel_confidence_+0.20f*gyro_integrity_+0.15f*agreement);
      out.quality=(accel_confidence_>0.55f && out.gyro_accel_disagreement_degrees<20.0f)
          ? OrientationQuality::fused_estimate : OrientationQuality::degraded;
    } else {
      out.confidence=0.65f*accel_confidence_;
      out.quality=accel_confidence_>0.55f ? OrientationQuality::accelerometer_estimate
                                          : OrientationQuality::degraded;
    }
    // Correlated platform fusion can veto confidence when it disagrees, but
    // agreement never adds confidence to the accelerometer/gyro estimate.
    if (out.platform_orientation_available && out.platform_disagreement_degrees>30.0f) {
      out.confidence*=0.60f;
      out.quality=OrientationQuality::degraded;
    }
    (void)magnitude; (void)dynamic;
    return out;
  }

  bool accel_initialized_{false}, gyro_initialized_{false}, orientation_initialized_{false};
  bool gyro_available_{false}, rotation_initialized_{false};
  std::uint64_t rotation_timestamp_ns_{0};
  float rotation_heading_{0.0f}, rotation_pitch_{0.0f}, rotation_roll_{0.0f};
  float rotation_confidence_{0.0f};
  PlatformOrientationSource rotation_source_{PlatformOrientationSource::none};
  std::uint64_t accel_timestamp_ns_{0}, gyro_timestamp_ns_{0};
  float gravity_[3]{0.0f,0.0f,0.0f};
  float accel_pitch_{0.0f}, accel_roll_{0.0f};
  float fused_pitch_{0.0f}, fused_roll_{0.0f};
  float gyro_pitch_{0.0f}, gyro_roll_{0.0f};
  float accel_confidence_{0.0f}, gyro_integrity_{0.0f};
};

} // namespace boots::sensors
