#pragma once
#include <algorithm>
#include <cmath>

// Compiled-in protective limits. No runtime setting may exceed these.
// PLACEHOLDER VALUES: must be set from recognized hearing-protection standards
// and reviewed by a qualified person before any field use. See SAFETY.md.
namespace boots::safety {

struct Limits {
  float max_output_ceiling_dbfs;   // never allow output above this
  float min_limiter_attack_ms;     // never allow slower protection than this
  float max_gain_boost_db;         // cap on any boost
};

inline constexpr Limits kLimits{
    /*max_output_ceiling_dbfs=*/-6.0f,   // PLACEHOLDER
    /*min_limiter_attack_ms=*/1.0f,      // PLACEHOLDER
    /*max_gain_boost_db=*/12.0f          // PLACEHOLDER
};

// Reject NaN/inf, then clamp. Returns the protective fallback if invalid.
inline float validated(float v, float lo, float hi, float fallback) {
  if (!std::isfinite(v)) return fallback;
  return std::clamp(v, lo, hi);
}

}  // namespace boots::safety
