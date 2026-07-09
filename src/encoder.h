/*
 * encoder.h
 *
 * Hardware-decoupled quadrature (rotary) encoder decode logic.
 *
 * This module contains NO digitalRead()/pinMode()/register access of any
 * kind. The caller is responsible for reading the raw levels of the two
 * encoder pins (e.g. via digitalRead()) and passing them in on every poll
 * or interrupt. This keeps the decode/debounce logic testable on the host
 * (see test/native/test_encoder.c).
 *
 * Decoding uses the standard 2-bit Gray code quadrature sequence:
 *
 *   CW:  00 -> 01 -> 11 -> 10 -> 00 -> ...
 *   CCW: 00 -> 10 -> 11 -> 01 -> 00 -> ...
 *
 * A full detent (a complete 4-transition cycle in a single, consistent
 * direction) must be observed before encoder_update() reports a step.
 * Any transition that doesn't match the expected next Gray code value
 * (a skipped code, which normally only happens due to contact bounce or
 * an implausibly fast read) discards the in-progress cycle instead of
 * emitting a spurious step. This is what prevents missed/duplicate
 * detents when the knob is turned quickly or the contacts bounce.
 */

#ifndef QUPID_ENCODER_H
#define QUPID_ENCODER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

  typedef struct
  {
    /* Last observed 2-bit Gray code reading: bit1 = pin_a, bit0 = pin_b.
     * 0xFF means "unknown" (used right after encoder_init()) so the very
     * first reading is captured as a baseline instead of being treated
     * as a transition. */
    uint8_t last_gray;

    /* Signed count of consecutive, same-direction quarter-step
     * transitions seen since the last emitted detent (or since the last
     * direction reversal / invalid transition reset it to 0). */
    int8_t progress;
  } encoder_state_t;

  /**
   * @brief Reset the decoder state. Call once at startup before the first
   *        encoder_update() call.
   */
  void encoder_init(encoder_state_t *enc);

  /**
   * @brief Feed the current raw levels of the two encoder pins into the
   *        decoder.
   *
   * @param enc   decoder state, previously initialized with encoder_init()
   * @param pin_a current level of the encoder's "A" pin (0 or non-zero)
   * @param pin_b current level of the encoder's "B" pin (0 or non-zero)
   * @return +1 on a completed clockwise detent, -1 on a completed
   *         counter-clockwise detent, 0 otherwise (no detent completed
   *         yet, or the reading is unchanged from the previous call).
   */
  int8_t encoder_update(encoder_state_t *enc, uint8_t pin_a, uint8_t pin_b);

#ifdef __cplusplus
}
#endif

#endif /* QUPID_ENCODER_H */
