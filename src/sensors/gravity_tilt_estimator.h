#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace boots::sensors {

enum class TiltValidity : std::uint8_t { unavailable=0, valid, dynamic_motion, implausible_gravity, stale };

struct TiltEstimate {
  TiltValidity validity{TiltValidity::unavailable};
  float pitch_degrees{0.0f};
  float roll_degrees{0.0f};
  float confidence{0.0f};
  float acceleration_magnitude{0.0f};
  float gravity_magnitude{0.0f};
  float dynamic_acceleration{0.0f};
  std::uint64_t timestamp_ms{0};
  bool usable() const noexcept { return validity==TiltValidity::valid; }
};

// Estimates gravity direction from the accelerometer only. It deliberately
// refuses to publish tilt while measured acceleration is inconsistent with
// gravity or while the low-pass gravity estimate is still adapting.
class GravityTiltEstimator {
 public:
  static constexpr float kGravity=9.80665f;
  static constexpr std::uint64_t kMaximumGapMs=500;

  TiltEstimate update(float ax,float ay,float az,std::uint64_t timestamp_ms) noexcept {
    TiltEstimate out{};
    if (!std::isfinite(ax)||!std::isfinite(ay)||!std::isfinite(az)||timestamp_ms==0) return out;
    const float magnitude=std::sqrt(ax*ax+ay*ay+az*az);
    if (!std::isfinite(magnitude)||magnitude<1.0f||magnitude>40.0f) return out;

    if (!initialized_) {
      gravity_[0]=ax; gravity_[1]=ay; gravity_[2]=az;
      initialized_=true; last_timestamp_ms_=timestamp_ms;
      out.validity=TiltValidity::unavailable;
      out.acceleration_magnitude=magnitude; out.gravity_magnitude=magnitude;
      out.timestamp_ms=timestamp_ms;
      return out;
    }
    if (timestamp_ms<=last_timestamp_ms_) return out;
    const auto gap=timestamp_ms-last_timestamp_ms_;
    const float dt=static_cast<float>(gap)/1000.0f;
    last_timestamp_ms_=timestamp_ms;
    if (gap>kMaximumGapMs) {
      gravity_[0]=ax; gravity_[1]=ay; gravity_[2]=az;
      out.validity=TiltValidity::stale;
      out.acceleration_magnitude=magnitude; out.gravity_magnitude=magnitude;
      out.timestamp_ms=timestamp_ms;
      return out;
    }

    const float residual_x=ax-gravity_[0], residual_y=ay-gravity_[1], residual_z=az-gravity_[2];
    const float dynamic=std::sqrt(residual_x*residual_x+residual_y*residual_y+residual_z*residual_z);
    const float alpha=std::exp(-dt/0.8f);
    gravity_[0]=alpha*gravity_[0]+(1.0f-alpha)*ax;
    gravity_[1]=alpha*gravity_[1]+(1.0f-alpha)*ay;
    gravity_[2]=alpha*gravity_[2]+(1.0f-alpha)*az;
    const float gravity_magnitude=std::sqrt(gravity_[0]*gravity_[0]+gravity_[1]*gravity_[1]+gravity_[2]*gravity_[2]);
    const float gravity_error=std::fabs(magnitude-kGravity);
    out.acceleration_magnitude=magnitude;
    out.gravity_magnitude=gravity_magnitude;
    out.dynamic_acceleration=dynamic;
    out.timestamp_ms=timestamp_ms;

    const float penalty=std::max(dynamic/2.0f,gravity_error/1.5f);
    out.confidence=std::max(0.0f,std::min(1.0f,1.0f-penalty));
    if (gravity_magnitude<7.0f||gravity_magnitude>12.5f||magnitude<7.5f||magnitude>12.5f) {
      out.validity=TiltValidity::implausible_gravity;
      out.confidence=0.0f;
      return out;
    }
    if (dynamic>0.65f||gravity_error>0.75f) {
      out.validity=TiltValidity::dynamic_motion;
      return out;
    }

    constexpr float kRadiansToDegrees=57.29577951308232f;
    out.pitch_degrees=std::atan2(-gravity_[0],
        std::sqrt(gravity_[1]*gravity_[1]+gravity_[2]*gravity_[2]))*kRadiansToDegrees;
    out.roll_degrees=std::atan2(gravity_[1],gravity_[2])*kRadiansToDegrees;
    out.validity=TiltValidity::valid;
    return out;
  }

  void reset() noexcept { initialized_=false; last_timestamp_ms_=0; gravity_[0]=gravity_[1]=gravity_[2]=0.0f; }

 private:
  bool initialized_{false};
  std::uint64_t last_timestamp_ms_{0};
  float gravity_[3]{0.0f,0.0f,0.0f};
};

} // namespace boots::sensors
