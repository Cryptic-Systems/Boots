#include "safety/safety_profile.h"

#include <cassert>
#include <cmath>
#include <limits>

int main() {
  using boots::safety::validated;

  assert(validated(0.5f, 0.0f, 1.0f, 0.25f) == 0.5f);
  assert(validated(-2.0f, 0.0f, 1.0f, 0.25f) == 0.0f);
  assert(validated(2.0f, 0.0f, 1.0f, 0.25f) == 1.0f);
  assert(validated(std::numeric_limits<float>::quiet_NaN(),
                   0.0f, 1.0f, 0.25f) == 0.25f);
  assert(validated(std::numeric_limits<float>::infinity(),
                   0.0f, 1.0f, 0.25f) == 0.25f);
  assert(validated(0.5f, 1.0f, 0.0f, 0.25f) == 0.0f);
  assert(validated(0.5f, 0.0f, 1.0f,
                   std::numeric_limits<float>::quiet_NaN()) == 0.0f);
  return 0;
}
