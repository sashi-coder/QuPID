/**
 * @file encoder_core.c
 * @brief Full-step gray-code quadrature decoder implementation.
 *
 * Pure C - deliberately free of Arduino.h / ESP8266 register headers so it
 * can be built and unit tested on the host (see
 * test/native/test_encoder_core.c).
 *
 * State machine layout
 * ---------------------
 * Pin readings are packed into a 2-bit "pinstate":
 *
 *     pinstate = (pinA << 1) | pinB
 *
 * pinA is the encoder's CLK line, pinB is the DT line (matching the wiring
 * used by the firmware's encoder ISR: ENC_CLK_PIN / ENC_DT_PIN). With both
 * lines pulled high at rest, pinstate == 0b11 (3) is the rest position.
 *
 * A genuine, bounce-free clockwise rotation walks the pin readings through
 * the sequence (A,B): 11 -> 10 -> 00 -> 01 -> 11, and a genuine
 * counter-clockwise rotation walks: 11 -> 01 -> 00 -> 10 -> 11. This
 * matches the polarity of the setpoint-increasing/decreasing rotation
 * documented next to the (previous, naive) encoder ISR: CLK rising with DT
 * high means "increase" (CW), CLK rising with DT low means "decrease"
 * (CCW).
 *
 * There are 7 reachable state-machine nodes (R_START plus 3 steps on each
 * of the CW/CCW paths); each node has one table row of 4 columns, one per
 * pinstate value, giving the classic 7x4 transition table:
 *
 *   - Any repeated / identical pinstate reading (contact bounce sitting on
 *     one level) simply re-enters the same node.
 *   - Any reversal before the third step re-enters the previous node
 *     (or R_START), never sets a direction bit.
 *   - Any "impossible" 2-bit-at-once jump (which can happen if bounce is
 *     sampled coarsely) is treated conservatively and resyncs to R_START,
 *     again with no direction bit.
 *   - Only the transition that completes the fourth/final step of a
 *     genuine rotation (returning to pinstate 3, i.e. rest) ORs in
 *     DIR_CW or DIR_CCW.
 */

#include "encoder_core.h"

/* Internal state-machine node IDs (low nibble only; must stay below 0x10
 * so they never collide with DIR_CW/DIR_CCW in the high bits). */
#define R_CW_1 0x1
#define R_CW_2 0x2
#define R_CW_3 0x3
#define R_CCW_1 0x4
#define R_CCW_2 0x5
#define R_CCW_3 0x6

/* ttable[state][pinstate] -> new state (direction bit OR'd in only on the
 * exact step that completes a detent). pinstate columns are ordered
 * 0=00, 1=01, 2=10, 3=11 (pinA is the high bit, pinB the low bit). */
static const unsigned char ttable[7][4] = {
    /* R_START  */ {R_START, R_CCW_1, R_CW_1, R_START},
    /* R_CW_1   */ {R_CW_2, R_START, R_CW_1, R_START},
    /* R_CW_2   */ {R_CW_2, R_CW_3, R_CW_1, R_START},
    /* R_CW_3   */ {R_CW_2, R_CW_3, R_START, R_START | DIR_CW},
    /* R_CCW_1  */ {R_CCW_2, R_CCW_1, R_START, R_START},
    /* R_CCW_2  */ {R_CCW_2, R_CCW_1, R_CCW_3, R_START},
    /* R_CCW_3  */ {R_CCW_2, R_START, R_CCW_3, R_START | DIR_CCW},
};

unsigned char encoder_process(unsigned char state, unsigned char pinA, unsigned char pinB)
{
  /* Clear any direction flag left over from the previous call; only the
   * state-machine node (low nibble) feeds into the lookup. */
  unsigned char node = state & 0x0F;

  unsigned char pinstate = (unsigned char)(((pinA & 0x01u) << 1) | (pinB & 0x01u));

  if (node > R_CCW_3)
  {
    /* Defensive: an out-of-range node (corrupt/foreign state byte) resyncs
     * to R_START rather than indexing out of bounds. */
    node = R_START;
  }

  return ttable[node][pinstate];
}
