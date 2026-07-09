/*
 * Host-native unit tests for the hardware-decoupled quadrature encoder
 * decode/debounce logic in src/encoder.c(pp)/h.
 *
 * Run with: pio test -e native
 */

#include <unity.h>
#include "encoder.h"

static int8_t feed_sequence(encoder_state_t *enc, const uint8_t seq[][2], int n)
{
    int8_t total = 0;
    for (int i = 0; i < n; i++)
    {
        total += encoder_update(enc, seq[i][0], seq[i][1]);
    }
    return total;
}

void setUp(void) {}
void tearDown(void) {}

void test_encoder_init_resets_state(void)
{
    encoder_state_t enc;
    enc.last_gray = 0;
    enc.progress = 5;

    encoder_init(&enc);

    TEST_ASSERT_EQUAL_UINT8(0xFF, enc.last_gray);
    TEST_ASSERT_EQUAL_INT8(0, enc.progress);
}

void test_encoder_first_reading_is_baseline_only(void)
{
    encoder_state_t enc;
    encoder_init(&enc);

    /* The very first call after init has no known previous state, so it
     * must never be reported as a detent. */
    TEST_ASSERT_EQUAL_INT8(0, encoder_update(&enc, 0, 0));
}

void test_encoder_no_op_on_unchanged_reading(void)
{
    encoder_state_t enc;
    encoder_init(&enc);
    encoder_update(&enc, 0, 0); /* baseline */

    TEST_ASSERT_EQUAL_INT8(0, encoder_update(&enc, 0, 0));
}

void test_encoder_clean_cw_detent(void)
{
    encoder_state_t enc;
    encoder_init(&enc);
    encoder_update(&enc, 0, 0); /* baseline: A=0 B=0 */

    static const uint8_t seq[][2] = {
        {0, 1}, /* 01 */
        {1, 1}, /* 11 */
        {1, 0}, /* 10 */
        {0, 0}, /* 00 -> completes CW detent */
    };

    TEST_ASSERT_EQUAL_INT8(1, feed_sequence(&enc, seq, 4));
}

void test_encoder_clean_ccw_detent(void)
{
    encoder_state_t enc;
    encoder_init(&enc);
    encoder_update(&enc, 0, 0); /* baseline: A=0 B=0 */

    static const uint8_t seq[][2] = {
        {1, 0}, /* 10 */
        {1, 1}, /* 11 */
        {0, 1}, /* 01 */
        {0, 0}, /* 00 -> completes CCW detent */
    };

    TEST_ASSERT_EQUAL_INT8(-1, feed_sequence(&enc, seq, 4));
}

void test_encoder_no_op_on_non_detent_partial_transitions(void)
{
    encoder_state_t enc;
    encoder_init(&enc);
    encoder_update(&enc, 0, 0); /* baseline */

    /* Only a partial (2-step) turn: not a full detent yet. */
    static const uint8_t seq[][2] = {
        {0, 1}, /* 01 */
        {1, 1}, /* 11 */
    };

    TEST_ASSERT_EQUAL_INT8(0, feed_sequence(&enc, seq, 2));
}

void test_encoder_invalid_jump_is_ignored(void)
{
    encoder_state_t enc;
    encoder_init(&enc);
    encoder_update(&enc, 0, 0); /* baseline: 00 */

    /* Jumping straight from 00 to 11 skips a valid Gray code step; this
     * can only happen due to a glitch and must not be counted in either
     * direction. */
    TEST_ASSERT_EQUAL_INT8(0, encoder_update(&enc, 1, 1));
}

void test_encoder_debounces_noisy_cw_detent(void)
{
    encoder_state_t enc;
    encoder_init(&enc);
    encoder_update(&enc, 0, 0); /* baseline: 00 */

    /* Noisy/bouncing CW turn: partway through the sequence the contacts
     * bounce back to a previous state, and some readings repeat (contact
     * chatter) before the turn completes. None of the bounce/chatter may
     * produce a spurious count, and the eventual completed detent must
     * still be counted exactly once. */
    static const uint8_t seq[][2] = {
        {0, 1}, /* 01: progress towards CW */
        {0, 0}, /* bounces back to 00: cancels progress */
        {0, 1}, /* 01 again */
        {1, 1}, /* 11 */
        {1, 1}, /* chatter: repeated reading, no transition */
        {1, 0}, /* 10 */
        {1, 0}, /* chatter: repeated reading, no transition */
        {0, 0}, /* 00: completes CW detent */
    };

    TEST_ASSERT_EQUAL_INT8(1, feed_sequence(&enc, seq, 8));
}

void test_encoder_multiple_detents_in_a_row(void)
{
    encoder_state_t enc;
    encoder_init(&enc);
    encoder_update(&enc, 0, 0); /* baseline: 00 */

    /* Fast, clean spin covering three full CW detents in a row -
     * regression check for missed/duplicate detents at high turn speed. */
    static const uint8_t seq[][2] = {
        {0, 1}, {1, 1}, {1, 0}, {0, 0}, /* detent 1 */
        {0, 1}, {1, 1}, {1, 0}, {0, 0}, /* detent 2 */
        {0, 1}, {1, 1}, {1, 0}, {0, 0}, /* detent 3 */
    };

    TEST_ASSERT_EQUAL_INT8(3, feed_sequence(&enc, seq, 12));
}

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_encoder_init_resets_state);
    RUN_TEST(test_encoder_first_reading_is_baseline_only);
    RUN_TEST(test_encoder_no_op_on_unchanged_reading);
    RUN_TEST(test_encoder_clean_cw_detent);
    RUN_TEST(test_encoder_clean_ccw_detent);
    RUN_TEST(test_encoder_no_op_on_non_detent_partial_transitions);
    RUN_TEST(test_encoder_invalid_jump_is_ignored);
    RUN_TEST(test_encoder_debounces_noisy_cw_detent);
    RUN_TEST(test_encoder_multiple_detents_in_a_row);

    return UNITY_END();
}
