/*
 * encoder.cpp
 *
 * See encoder.h for the algorithm description. This file is intentionally
 * hardware-free (no Arduino.h, no register/GPIO access) so it can be
 * compiled and unit tested on the host.
 */

#include "encoder.h"

#define ENCODER_UNKNOWN 0xFFu

/* Index of a raw 2-bit reading (bit1=A, bit0=B) within the CW Gray code
 * cycle 00 -> 01 -> 11 -> 10 -> 00. Indexed by the raw binary value
 * (0=00, 1=01, 2=10, 3=11); note that 10 and 11 are transposed relative
 * to their binary order because only one bit may change per step. */
static const int8_t GRAY_CYCLE_INDEX[4] = {
    0, /* raw 00 -> cycle position 0 */
    1, /* raw 01 -> cycle position 1 */
    3, /* raw 10 -> cycle position 3 */
    2, /* raw 11 -> cycle position 2 */
};

void encoder_init(encoder_state_t *enc)
{
  if (enc == 0)
  {
    return;
  }

  enc->last_gray = (uint8_t)ENCODER_UNKNOWN;
  enc->progress = 0;
}

int8_t encoder_update(encoder_state_t *enc, uint8_t pin_a, uint8_t pin_b)
{
  if (enc == 0)
  {
    return 0;
  }

  const uint8_t gray = (uint8_t)(((pin_a ? 1u : 0u) << 1) | (pin_b ? 1u : 0u));

  /* First reading after encoder_init(): just capture the baseline, don't
   * treat it as a transition (we don't know what came before it). */
  if (enc->last_gray == (uint8_t)ENCODER_UNKNOWN)
  {
    enc->last_gray = gray;
    enc->progress = 0;
    return 0;
  }

  /* No change since last poll: nothing to do. */
  if (gray == enc->last_gray)
  {
    return 0;
  }

  const int8_t prev_idx = GRAY_CYCLE_INDEX[enc->last_gray];
  const int8_t cur_idx = GRAY_CYCLE_INDEX[gray];
  const int8_t step = (int8_t)(((cur_idx - prev_idx) + 4) % 4);

  enc->last_gray = gray;

  if (step == 1)
  {
    /* Valid forward (CW) quarter-step. */
    enc->progress++;
  }
  else if (step == 3)
  {
    /* Valid backward (CCW) quarter-step. */
    enc->progress--;
  }
  else
  {
    /* step == 2: a Gray code position was skipped. This only happens on
     * contact bounce or an implausibly fast transition; discard the
     * in-progress cycle rather than emit a spurious count. */
    enc->progress = 0;
    return 0;
  }

  if (enc->progress >= 4)
  {
    enc->progress = 0;
    return 1;
  }

  if (enc->progress <= -4)
  {
    enc->progress = 0;
    return -1;
  }

  return 0;
}
