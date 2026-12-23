#pragma once

#include "sensors/adaptive_orientation_estimator.h"
#include "sensors/capability_registry.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace boots::guardian {

enum class WearerMotionContext : std::uint8_t {
  initializing = 0,
  movement_observed,
  quiet_observed,
  no_motion_observed,
  sensor_data_unreliable
};

struct WearerStateSnapshot {
  WearerMotionContext motion_context{WearerMotionContext::initializing};
  std::uint64_t observation_duration_ms{0};
  std::uint64_t no_motion_duration_ms{0};
  std::uint64_t last_sample_age_ms{0};
  std::uint64_t sample_count{0};
  float latest_motion_intensity{0.0f};
  float motion_confidence{0.0f};
  sensors::OrientationQuality orientation_quality{sensors::OrientationQuality::unavailable};
  float orientation_confidence{0.0f};
  bool accelerometer_available{false};
  bool sensor_data_fresh{false};
  bool human_verification_suggested{false};
  // Always true: stillness is context, never a diagnosis or proof of incapacity.
  bool stillness_is_not_incapacitation{true};
};

class WearerStateEstimator {
 public:
  static constexpr std::uint64_t kMaximumSampleGapMs = 5000;
  static constexpr std::uint64_t kHumanCheckContextMs = 30000;
  static constexpr float kMotionThreshold = 0.01f;

  // Input is normalized linear-motion intensity from the platform adapter.
  // The caller owns this estimator on one thread and supplies monotonic time.
  bool ingest_motion(float intensity, float confidence,
                     std::uint64_t timestamp_ms) noexcept {
    if (!std::isfinite(intensity) || !std::isfinite(confidence) ||
        intensity < 0.0f || intensity > 1.0f ||
        confidence < 0.0f || confidence > 1.0f || timestamp_ms == 0)
      return false;
    if (sample_count_ != 0 && timestamp_ms <= last_sample_ms_) return false;

    if (sample_count_ == 0 || timestamp_ms - last_sample_ms_ > kMaximumSampleGapMs) {
      coverage_start_ms_ = timestamp_ms;
      quiet_start_ms_ = 0;
    }
    last_sample_ms_ = timestamp_ms;
    ++sample_count_;
    latest_intensity_ = intensity;
    latest_confidence_ = confidence;

    if (confidence < 0.35f) {
      quiet_start_ms_ = 0;
      return true;
    }
    if (intensity > kMotionThreshold) {
      last_movement_ms_ = timestamp_ms;
      quiet_start_ms_ = 0;
    } else if (quiet_start_ms_ == 0) {
      quiet_start_ms_ = timestamp_ms;
    }
    return true;
  }

  WearerStateSnapshot snapshot(
      std::uint64_t now_ms,
      const sensors::CapabilitySnapshot& capabilities,
      const sensors::OrientationEstimate& orientation) const noexcept {
    WearerStateSnapshot out{};
    out.sample_count = sample_count_;
    out.latest_motion_intensity = latest_intensity_;
    out.motion_confidence = latest_confidence_;
    out.orientation_quality = orientation.quality;
    out.orientation_confidence = orientation.confidence;

    if (sample_count_ == 0 || now_ms < last_sample_ms_) return out;
    out.last_sample_age_ms = now_ms - last_sample_ms_;
    out.observation_duration_ms = now_ms >= coverage_start_ms_
        ? now_ms - coverage_start_ms_ : 0;

    for (std::size_t i = 0; i < capabilities.count; ++i) {
      const auto& capability = capabilities.entries[i];
      if (capability.kind != sensors::CapabilityKind::accelerometer) continue;
      out.accelerometer_available =
          capability.state == sensors::CapabilityState::available;
      out.sensor_data_fresh = out.accelerometer_available &&
          capability.last_sample_timestamp_ms != 0 &&
          now_ms >= capability.last_sample_timestamp_ms &&
          now_ms - capability.last_sample_timestamp_ms <= kMaximumSampleGapMs &&
          out.last_sample_age_ms <= kMaximumSampleGapMs;
      break;
    }

    if (!out.sensor_data_fresh || latest_confidence_ < 0.35f) {
      out.motion_context = WearerMotionContext::sensor_data_unreliable;
      return out;
    }
    if (quiet_start_ms_ == 0) {
      out.motion_context = WearerMotionContext::movement_observed;
      return out;
    }
    out.no_motion_duration_ms = now_ms >= quiet_start_ms_
        ? now_ms - quiet_start_ms_ : 0;
    if (out.no_motion_duration_ms >= kHumanCheckContextMs) {
      out.motion_context = WearerMotionContext::no_motion_observed;
      out.human_verification_suggested = true;
    } else {
      out.motion_context = WearerMotionContext::quiet_observed;
    }
    return out;
  }

  void reset() noexcept {
    last_sample_ms_ = coverage_start_ms_ = quiet_start_ms_ = last_movement_ms_ = 0;
    sample_count_ = 0;
    latest_intensity_ = latest_confidence_ = 0.0f;
  }

 private:
  std::uint64_t last_sample_ms_{0};
  std::uint64_t coverage_start_ms_{0};
  std::uint64_t quiet_start_ms_{0};
  std::uint64_t last_movement_ms_{0};
  std::uint64_t sample_count_{0};
  float latest_intensity_{0.0f};
  float latest_confidence_{0.0f};
};

}  // namespace boots::guardian
