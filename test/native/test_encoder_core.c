/**
 * @file test_encoder_core.c
 * @brief Host-side unit tests for src/encoder_core.c.
 *
 * Pure C, no Arduino/PlatformIO framework or hardware required. Build and
 * run e.g. with:
 *
 *   cc -std=c99 -Wall -Wextra -o test_encoder_core \
 *      test/native/test_encoder_core.c src/encoder_core.c && ./test_encoder_core
 *
 * Exits with status 0 and prints "ALL TESTS PASSED" on success, or aborts
 * via assert() with a non-zero exit status on the first failure.
 */

#include <assert.h>
#include <stdio.h>

#include "../../src/encoder_core.h"

/* Drive the decoder through one (pinA, pinB) sample and return the new
 * state, asserting that no direction bit is set unless expect_dir says so.
 * expect_dir may be 0 (expect no direction), DIR_CW, or DIR_CCW. */
static unsigned char step(unsigned char state, unsigned char pinA, unsigned char pinB,
                           unsigned char expect_dir)
{
  unsigned char new_state = encoder_process(state, pinA, pinB);
  unsigned char dir = (unsigned char)(new_state & (DIR_CW | DIR_CCW));
  assert(dir == expect_dir);
  return new_state;
}

/* Forward declaration: defined further down, used by
 * test_partial_reversal_before_detent_is_silent() below. */
static unsigned char R_CW_1_NODE(void);

/* A clean, bounce-free full CW detent: (1,1) rest -> (1,0) -> (0,0) -> (0,1) -> (1,1). */
static void test_clean_cw_rotation(void)
{
  unsigned char s = R_START;
  s = step(s, 1, 1, 0); /* still resting, no-op */
  s = step(s, 1, 0, 0);
  s = step(s, 0, 0, 0);
  s = step(s, 0, 1, 0);
  s = step(s, 1, 1, DIR_CW); /* completes the detent: setpoint should increase */
  assert((s & 0x0F) == R_START);
}

/* A clean, bounce-free full CCW detent: (1,1) rest -> (0,1) -> (0,0) -> (1,0) -> (1,1). */
static void test_clean_ccw_rotation(void)
{
  unsigned char s = R_START;
  s = step(s, 1, 1, 0);
  s = step(s, 0, 1, 0);
  s = step(s, 0, 0, 0);
  s = step(s, 1, 0, 0);
  s = step(s, 1, 1, DIR_CCW); /* completes the detent: setpoint should decrease */
  assert((s & 0x0F) == R_START);
}

/* Repeated identical readings at rest (classic contact-bounce noise on an
 * idle encoder) must never produce a direction bit. */
static void test_bounce_at_rest_is_silent(void)
{
  unsigned char s = R_START;
  for (int i = 0; i < 10; i++)
  {
    s = step(s, 1, 1, 0);
  }
  assert((s & 0x0F) == R_START);
}

/* Bounce that repeats the *same* pin combination mid-rotation must not
 * advance past where it should, and must not fire a direction bit. */
static void test_bounce_mid_rotation_is_silent(void)
{
  unsigned char s = R_START;
  s = step(s, 1, 0, 0); /* CW step 1 */
  /* contact bounce: several repeats of the same reading */
  s = step(s, 1, 0, 0);
  s = step(s, 1, 0, 0);
  s = step(s, 1, 0, 0);
  /* now genuinely continue the rotation */
  s = step(s, 0, 0, 0);
  s = step(s, 0, 0, 0); /* more bounce */
  s = step(s, 0, 1, 0);
  s = step(s, 0, 1, 0); /* more bounce */
  s = step(s, 1, 1, DIR_CW);
  assert((s & 0x0F) == R_START);
}

/* A partial rotation that reverses direction before completing a full
 * detent (the encoder is nudged one way then bounces back) must NOT
 * produce a direction bit -- this is exactly the "jump by 2 / reverse"
 * bug the naive edge-count ISR was prone to. */
static void test_partial_reversal_before_detent_is_silent(void)
{
  unsigned char s = R_START;
  s = step(s, 1, 0, 0); /* start of a CW rotation */
  s = step(s, 1, 1, 0); /* bounces straight back to rest before completing */
  assert((s & 0x0F) == R_START);

  s = step(s, 1, 0, 0); /* start of CW again */
  s = step(s, 0, 0, 0); /* second step */
  s = step(s, 1, 0, 0); /* bounces back to the first step */
  assert((s & 0x0F) == R_CW_1_NODE());

  s = step(s, 1, 1, 0); /* and now bounces all the way back to rest: no dir */
  assert((s & 0x0F) == R_START);
}

/* Helper exposing the numeric value of the "first CW step" node without
 * hard-coding a magic number at the call site above. Kept local to the
 * test file; production code only needs R_START/DIR_CW/DIR_CCW. */
static unsigned char R_CW_1_NODE(void)
{
  /* Re-derive it empirically: from R_START, a (pinA=1,pinB=0) sample
   * always lands on the "first CW step" node. */
  return encoder_process(R_START, 1, 0) & 0x0F;
}

/* Two consecutive genuine CW detents must each independently report
 * DIR_CW exactly once, at their respective completions, and nowhere in
 * between (guards against the "jumps by 2+" bug). */
static void test_two_consecutive_cw_detents(void)
{
  unsigned char s = R_START;
  s = step(s, 1, 0, 0);
  s = step(s, 0, 0, 0);
  s = step(s, 0, 1, 0);
  s = step(s, 1, 1, DIR_CW); /* detent #1 */

  s = step(s, 1, 0, 0);
  s = step(s, 0, 0, 0);
  s = step(s, 0, 1, 0);
  s = step(s, 1, 1, DIR_CW); /* detent #2 */
}

/* An "impossible" 2-bit-at-once jump (both pins flipping between reads)
 * must resync without ever setting a direction bit. */
static void test_impossible_jump_is_silent(void)
{
  unsigned char s = R_START;
  s = step(s, 1, 0, 0);  /* CW step 1 */
  s = step(s, 0, 1, 0);  /* impossible jump: both bits flipped at once */
  assert((s & 0x0F) == R_START);
}

/* Defensive path: an out-of-range/corrupt state byte (low nibble beyond
 * the 7 valid state-machine nodes) must resync to R_START rather than
 * indexing out of bounds or ever setting a direction bit, and decoding
 * must continue normally afterwards. */
static void test_out_of_range_state_resyncs(void)
{
  unsigned char s = step(0x0F, 1, 1, 0); /* corrupt/foreign state byte */
  assert((s & 0x0F) == R_START);

  s = step(0x09, 1, 1, 0); /* another out-of-range node value */
  assert((s & 0x0F) == R_START);

  /* decoding continues to work correctly afterwards */
  s = step(s, 1, 0, 0);
  s = step(s, 0, 0, 0);
  s = step(s, 0, 1, 0);
  s = step(s, 1, 1, DIR_CW);
}

int main(void)
{
  test_clean_cw_rotation();
  test_clean_ccw_rotation();
  test_bounce_at_rest_is_silent();
  test_bounce_mid_rotation_is_silent();
  test_partial_reversal_before_detent_is_silent();
  test_two_consecutive_cw_detents();
  test_impossible_jump_is_silent();
  test_out_of_range_state_resyncs();

  printf("ALL TESTS PASSED\n");
  return 0;
}
