#include "sensors/gravity_tilt_estimator.h"
#include <cassert>
#include <cmath>

int main() {
  using namespace boots::sensors;
  GravityTiltEstimator estimator;
  auto first=estimator.update(0.0f,0.0f,9.80665f,1000);
  assert(first.validity==TiltValidity::unavailable);
  auto level=estimator.update(0.0f,0.0f,9.80665f,1100);
  assert(level.usable());
  assert(std::fabs(level.pitch_degrees)<0.1f && std::fabs(level.roll_degrees)<0.1f);
  assert(level.confidence>0.99f);

  estimator.reset();
  estimator.update(0.0f,4.9033f,8.4957f,2000);
  auto tilted=estimator.update(0.0f,4.9033f,8.4957f,2100);
  assert(tilted.usable());
  assert(std::fabs(tilted.roll_degrees-30.0f)<0.2f);

  auto dynamic=estimator.update(4.0f,4.9033f,8.4957f,2200);
  assert(dynamic.validity==TiltValidity::dynamic_motion);
  assert(!dynamic.usable() && dynamic.confidence<1.0f);
  auto recovery=estimator.update(0.0f,4.9033f,8.4957f,2300);
  assert(recovery.validity==TiltValidity::dynamic_motion || recovery.usable());

  auto stale=estimator.update(0.0f,4.9033f,8.4957f,3000);
  assert(stale.validity==TiltValidity::stale);
  auto invalid=estimator.update(NAN,0.0f,9.8f,3100);
  assert(invalid.validity==TiltValidity::unavailable);
  return 0;
}
