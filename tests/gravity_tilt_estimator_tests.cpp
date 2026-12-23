#include "sensors/adaptive_orientation_estimator.h"
#include <cmath>

// Assertions must remain active in Release CI builds (NDEBUG is defined there).\n#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

int main() {
  using namespace boots::sensors;
  AdaptiveOrientationEstimator low_end;
  auto first=low_end.update_accelerometer(0,0,9.80665f,1000000000ULL);
  CHECK(first.has_estimate());\n  CHECK(first.quality==OrientationQuality::degraded);\n  CHECK(first.confidence>0.0f && first.confidence<0.5f);
  auto level=low_end.update_accelerometer(0,0,9.80665f,1100000000ULL);
  assert(level.has_estimate());
  assert(level.quality==OrientationQuality::accelerometer_estimate);
  assert(std::fabs(level.pitch_degrees)<0.1f && std::fabs(level.roll_degrees)<0.1f);
  assert(level.confidence>0.60f && !level.gyroscope_available);

  low_end.reset();
  low_end.update_accelerometer(0,4.9033f,8.4957f,2000000000ULL);
  auto tilted=low_end.update_accelerometer(0,4.9033f,8.4957f,2100000000ULL);
  assert(tilted.has_estimate());
  assert(std::fabs(tilted.roll_degrees-30.0f)<0.2f);

  auto moving=low_end.update_accelerometer(4.0f,4.9033f,8.4957f,2200000000ULL);
  assert(moving.has_estimate());
  assert(moving.quality==OrientationQuality::degraded);
  assert(moving.confidence<tilted.confidence);

  AdaptiveOrientationEstimator fused;
  fused.update_accelerometer(0,0,9.80665f,1000000000ULL);
  fused.update_gyroscope(0,0,0,1050000000ULL);
  auto fused_level=fused.update_accelerometer(0,0,9.80665f,1100000000ULL);
  assert(fused_level.has_estimate());
  assert(fused_level.gyroscope_available);
  assert(fused_level.quality==OrientationQuality::fused_estimate);
  assert(fused_level.confidence>0.75f);

  fused.update_gyroscope(0.5f,0,0,1200000000ULL);
  auto rotated=fused.update_accelerometer(0,0,9.80665f,1300000000ULL);
  assert(rotated.has_estimate());
  assert(std::fabs(rotated.roll_degrees)>0.1f);

  auto stale=fused.update_accelerometer(0,0,9.80665f,2000000000ULL);
  assert(stale.quality==OrientationQuality::stale);
  return 0;
}
