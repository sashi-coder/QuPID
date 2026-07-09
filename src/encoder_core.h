/**
 * @file encoder_core.h
 * @brief Hardware-independent, debounced quadrature rotary encoder decoder.
 *
 * Pure C, no Arduino/ESP8266/HAL dependencies whatsoever, so it can be
 * compiled and unit tested on the host (see test/native/test_encoder_core.c)
 * as well as inside the firmware build.
 *
 * This implements the classic "full-step" gray-code state machine: a
 * genuine detent click only produces a direction flag once all four
 * quadrature states of a rotation have been observed *in order* and the
 * encoder has returned to its rest position. Contact bounce -- repeated
 * identical pin readings, or a partial back-and-forth that reverses before
 * completing a full detent -- always lands back on an intermediate state
 * (or R_START) with no direction bit set.
 *
 * Usage:
 *   static unsigned char encoder_state = R_START;
 *   ...
 *   encoder_state = encoder_process(encoder_state, pinA, pinB);
 *   if (encoder_state & DIR_CW)  { ... setpoint++ ... }
 *   if (encoder_state & DIR_CCW) { ... setpoint-- ... }
 *
 * The direction bits live in the high nibble of the returned state byte;
 * the low nibble holds the state-machine node to feed back in on the next
 * call. encoder_process() clears any stale direction bits from the
 * previous call before computing the next state, so callers never need to
 * mask them off themselves.
 */

#ifndef ENCODER_CORE_H
#define ENCODER_CORE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Direction flags, OR'd into the high bits of the returned state byte only
 * on the exact transition where a full detent completes. */
#define DIR_CW 0x10
#define DIR_CCW 0x20

/* Initial / rest state of the decoder. Pass this in before the first call
 * (or whenever the caller wants to force a resync). */
#define R_START 0x0

/**
 * @brief Advance the quadrature decoder state machine by one sample.
 *
 * @param state Previous state byte returned by encoder_process() (or
 *              R_START on first use). Only the low nibble (state-machine
 *              node) is consulted; any direction flag left over from the
 *              previous call is cleared before processing this sample.
 * @param pinA  Current sampled level of the encoder's A/CLK pin (0 or 1).
 * @param pinB  Current sampled level of the encoder's B/DT pin (0 or 1).
 *
 * @return The new state byte. Feed this back in as `state` on the next
 *         call. DIR_CW or DIR_CCW will be set in the high bits if and
 *         only if this sample completed a full detent rotation.
 */
unsigned char encoder_process(unsigned char state, unsigned char pinA, unsigned char pinB);

#ifdef __cplusplus
}
#endif

#endif /* ENCODER_CORE_H */
