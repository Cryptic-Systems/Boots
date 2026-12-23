#include "sensors/adaptive_orientation_estimator.h"
#include <cmath>
#include <cstdio>

// Assertions must remain active in Release CI builds (NDEBUG is defined there).
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #condition); return __LINE__; } } while (false)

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

  AdaptiveOrientationEstimator platform_only;
  platform_only.update_rotation_vector(361.0f,12.0f,-8.0f,3000000000ULL,false,3);
  auto platform=platform_only.snapshot(3000000000ULL);
  CHECK(platform.has_estimate());
  CHECK(platform.heading_available && platform.platform_orientation_available);
  CHECK(!platform.platform_crosscheck_available);
  CHECK(std::fabs(platform.heading_degrees-1.0f)<0.01f);
  CHECK(platform.platform_source==PlatformOrientationSource::rotation_vector);
  CHECK(platform.platform_confidence>0.70f);

  AdaptiveOrientationEstimator source_priority;
  source_priority.update_rotation_vector(10.0f,0.0f,0.0f,3500000000ULL,false,3);
  source_priority.update_rotation_vector(80.0f,0.0f,0.0f,3600000000ULL,true,3);
  auto preferred=source_priority.snapshot(3600000000ULL);
  CHECK(preferred.platform_source==PlatformOrientationSource::rotation_vector);
  CHECK(std::fabs(preferred.heading_degrees-10.0f)<0.01f);
  source_priority.update_rotation_vector(80.0f,0.0f,0.0f,6000000000ULL,true,3);
  auto fallback=source_priority.snapshot(6000000000ULL);
  CHECK(fallback.platform_source==PlatformOrientationSource::geomagnetic_rotation_vector);
  CHECK(std::fabs(fallback.platform_confidence-0.65f)<0.01f);

  AdaptiveOrientationEstimator accel_baseline;
  accel_baseline.update_accelerometer(0,0,9.80665f,4000000000ULL);
  auto baseline=accel_baseline.update_accelerometer(0,0,9.80665f,4100000000ULL);
  AdaptiveOrientationEstimator corroborated;
  corroborated.update_accelerometer(0,0,9.80665f,4000000000ULL);
  corroborated.update_rotation_vector(45.0f,0.0f,0.0f,4050000000ULL,false,3);
  auto agreement=corroborated.update_accelerometer(0,0,9.80665f,4100000000ULL);
  CHECK(agreement.platform_orientation_available && agreement.platform_crosscheck_available);
  CHECK(agreement.platform_disagreement_degrees<0.1f);
  CHECK(std::fabs(agreement.confidence-baseline.confidence)<0.001f);

  AdaptiveOrientationEstimator disagreement;
  disagreement.update_accelerometer(0,0,9.80665f,5000000000ULL);
  disagreement.update_rotation_vector(0.0f,90.0f,0.0f,5050000000ULL,false,3);
  auto conflict=disagreement.update_accelerometer(0,0,9.80665f,5100000000ULL);
  CHECK(conflict.platform_disagreement_degrees>80.0f);
  CHECK(conflict.quality==OrientationQuality::degraded);
  CHECK(conflict.confidence<level.confidence);

  auto expired=platform_only.snapshot(6000000000ULL);
  CHECK(!expired.platform_orientation_available && !expired.heading_available);
  return 0;
}
