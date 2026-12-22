#pragma once

#include <algorithm>
#include <cmath>

namespace boots::safety {

// Placeholder structure only. Real-world values require qualified review,
// calibrated measurements, and applicable standards before any use.
struct Limits {
  float max_output_ceiling_dbfs;
  float min_limiter_attack_ms;
  float max_gain_boost_db;
};

inline constexpr Limits kLimits{
    -6.0f,  // PLACEHOLDER: not a validated exposure limit
    1.0f,   // PLACEHOLDER: not a validated attack-time requirement
    12.0f   // PLACEHOLDER: not a validated gain allowance
};

// Reject non-finite values and invalid ranges before clamping. If the range
// itself is invalid, return a neutral zero rather than invoking std::clamp
// with an inverted interval.
inline float validated(float value, float lower, float upper,
                       float fallback) noexcept {
  if (!std::isfinite(lower) || !std::isfinite(upper) || lower > upper) {
    return 0.0f;
  }

  const float safe_fallback =
      std::isfinite(fallback) ? std::clamp(fallback, lower, upper) : lower;

  if (!std::isfinite(value)) {
    return safe_fallback;
  }
  return std::clamp(value, lower, upper);
}

}  // namespace boots::safety
