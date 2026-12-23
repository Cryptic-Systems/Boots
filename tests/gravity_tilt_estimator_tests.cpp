#include "sensors/adaptive_orientation_estimator.h"
#include <cmath>
#include <cstdio>

// Assertions must remain active in Release CI builds (NDEBUG is defined there).
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

int main() {
  using namespace boots::sensors;
  AdaptiveOrientationEstimator low_end;
  auto first=low_end.update_accelerometer(0,0,9.80665f,1000000000ULL);
  CHECK(first.has_estimate());
  CHECK(first.quality==OrientationQuality::degraded);
  CHECK(first.confidence>0.0f && first.confidence<0.5f);
  auto level=low_end.update_accelerometer(0,0,9.80665f,1100000000ULL);
  CHECK(level.has_estimate());
  CHECK(level.quality==OrientationQuality::accelerometer_estimate);
  CHECK(std::fabs(level.pitch_degrees)<0.1f && std::fabs(level.roll_degrees)<0.1f);
  CHECK(level.confidence>0.60f && !level.gyroscope_available);

  low_end.reset();
  low_end.update_accelerometer(0,4.9033f,8.4957f,2000000000ULL);
  auto tilted=low_end.update_accelerometer(0,4.9033f,8.4957f,2100000000ULL);
  CHECK(tilted.has_estimate());
  CHECK(std::fabs(tilted.roll_degrees-30.0f)<0.2f);

  auto moving=low_end.update_accelerometer(4.0f,4.9033f,8.4957f,2200000000ULL);
  CHECK(moving.has_estimate());
  CHECK(moving.quality==OrientationQuality::degraded);
  CHECK(moving.confidence<tilted.confidence);

  AdaptiveOrientationEstimator fused;
  fused.update_accelerometer(0,0,9.80665f,1000000000ULL);
  fused.update_gyroscope(0,0,0,1050000000ULL);
  auto fused_level=fused.update_accelerometer(0,0,9.80665f,1100000000ULL);
  CHECK(fused_level.has_estimate());
  CHECK(fused_level.gyroscope_available);
  CHECK(fused_level.quality==OrientationQuality::fused_estimate);
  CHECK(fused_level.confidence>0.75f);

  fused.update_gyroscope(0.5f,0,0,1200000000ULL);
  auto rotated=fused.update_accelerometer(0,0,9.80665f,1300000000ULL);
  CHECK(rotated.has_estimate());
  CHECK(std::fabs(rotated.roll_degrees)>0.1f);

  auto stale=fused.update_accelerometer(0,0,9.80665f,2000000000ULL);
  CHECK(stale.quality==OrientationQuality::stale);
  return 0;
}
