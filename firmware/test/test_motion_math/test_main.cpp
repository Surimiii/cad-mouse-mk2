// Host-side tests for MotionMath.h. Run with: pio test -e native
#include <unity.h>

#include "MotionMath.h"

using namespace MotionMath;

void setUp() {}
void tearDown() {}

static void test_deadzone_stays_zero_below_engage_threshold() {
  DeadZone dz;
  // dead = 16, ratio 1.25 -> engages above 20
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dz.apply(10.0f, 16.0f, 1.25f, 350.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dz.apply(19.0f, 16.0f, 1.25f, 350.0f));
  TEST_ASSERT_FALSE(dz.engaged);
}

static void test_deadzone_hysteresis() {
  DeadZone dz;
  dz.apply(25.0f, 16.0f, 1.25f, 350.0f);  // engage
  TEST_ASSERT_TRUE(dz.engaged);
  // Between dead and dead*ratio: stays engaged, small positive output.
  const float out = dz.apply(18.0f, 16.0f, 1.25f, 350.0f);
  TEST_ASSERT_TRUE(dz.engaged);
  TEST_ASSERT_TRUE(out > 0.0f && out < 3.0f);
  // Below dead: releases.
  TEST_ASSERT_EQUAL_FLOAT(0.0f, dz.apply(15.0f, 16.0f, 1.25f, 350.0f));
  TEST_ASSERT_FALSE(dz.engaged);
}

static void test_deadzone_progressive_and_full_scale() {
  DeadZone dz;
  // Onset is small (no jump to `dead`), sign is preserved, limit maps to limit.
  const float onset = dz.apply(-21.0f, 16.0f, 1.25f, 350.0f);
  TEST_ASSERT_TRUE(onset < 0.0f && onset > -7.0f);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, -350.0f, dz.apply(-350.0f, 16.0f, 1.25f, 350.0f));
}

static void test_one_euro_first_sample_passthrough() {
  OneEuroFilter f;
  TEST_ASSERT_EQUAL_FLOAT(42.0f, f.update(42.0f, 0.002f, 2.0f, 0.005f, 1.0f));
}

static void test_one_euro_converges_to_constant() {
  OneEuroFilter f;
  f.update(0.0f, 0.002f, 2.0f, 0.005f, 1.0f);
  float y = 0.0f;
  for (int i = 0; i < 2000; i++) {  // 4 s at 500 Hz
    y = f.update(100.0f, 0.002f, 2.0f, 0.005f, 1.0f);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 100.0f, y);
}

static void test_one_euro_reduces_noise() {
  OneEuroFilter f;
  float maxAbs = 0.0f;
  for (int i = 0; i < 1000; i++) {
    const float noisy = (i % 2 == 0) ? 5.0f : -5.0f;  // +-5 jitter around 0
    const float y = f.update(noisy, 0.002f, 2.0f, 0.005f, 1.0f);
    if (i > 100 && fabsf(y) > maxAbs) maxAbs = fabsf(y);
  }
  TEST_ASSERT_TRUE(maxAbs < 1.0f);
}

static void test_one_euro_faster_with_beta() {
  OneEuroFilter slow, fast;
  float ys = 0, yf = 0;
  slow.update(0.0f, 0.002f, 2.0f, 0.0f, 1.0f);
  fast.update(0.0f, 0.002f, 2.0f, 0.05f, 1.0f);
  for (int i = 0; i < 25; i++) {  // 50 ms step response
    ys = slow.update(300.0f, 0.002f, 2.0f, 0.0f, 1.0f);
    yf = fast.update(300.0f, 0.002f, 2.0f, 0.05f, 1.0f);
  }
  TEST_ASSERT_TRUE(yf > ys);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_deadzone_stays_zero_below_engage_threshold);
  RUN_TEST(test_deadzone_hysteresis);
  RUN_TEST(test_deadzone_progressive_and_full_scale);
  RUN_TEST(test_one_euro_first_sample_passthrough);
  RUN_TEST(test_one_euro_converges_to_constant);
  RUN_TEST(test_one_euro_reduces_noise);
  RUN_TEST(test_one_euro_faster_with_beta);
  return UNITY_END();
}
