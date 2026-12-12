// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "alpha.h"
#include "alpha_bin_from_pow_extended.h"
#include "gf256.h"
#include "gf256_poly.h"
#include "rs.h"
#include "rs255_223_coder.h"
#include "rs_decode_steps.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * Deterministic PRNG for test payloads and error injection.
 *
 * \param state[in,out] non-zero PRNG state.
 * \returns pseudo-random 32-bit unsigned integer.
 * \pre \p state != nullptr && *\p state != 0.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static uint32_t
next_u32(uint32_t* state)
{
  assert(state != nullptr);
  assert(*state != 0);

  uint32_t x = *state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *state = x;
  return x;
}

/**
 * Test GF(256) inverse, division, and poly_eval on generator polynomial.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static void
test_gf256_and_poly_eval(void)
{
  for (uint16_t a = 1; a < RS_FIELD_SIZE; a++) {
    const gf256_element_binary_t inv = gf256_inv((gf256_element_binary_t)a);
    assert(gf256_mul((gf256_element_binary_t)a, inv) == ALPHA_P0);
    for (uint16_t b = 1; b < RS_FIELD_SIZE; b++) {
      const gf256_element_binary_t prod =
        gf256_mul((gf256_element_binary_t)a, (gf256_element_binary_t)b);
      assert(gf256_div(prod, (gf256_element_binary_t)b) ==
             (gf256_element_binary_t)a);
    }
  }

  // Test constant polynomial (1 coefficient) in poly_eval.
  gf256_element_binary_t pts[3] = { ALPHA_PNINF, ALPHA_P0, ALPHA_P7 };
  const gf256_element_binary_t const_poly[1] = { ALPHA_P42 };
  gf256_element_binary_t out[3];
  poly_eval(3, pts, 1, const_poly, out);
  for (size_t i = 0; i < 3; i++) {
    assert(out[i] == ALPHA_P42);
  }

  // Verify generator polynomial roots are alpha^0 .. alpha^31.
  gf256_element_binary_t g_roots[RS_CHECK_SIZE];
  for (size_t j = 0; j < RS_CHECK_SIZE; j++) {
    g_roots[j] = alpha_bin_from_pow_extended[j];
  }
  gf256_element_binary_t g_eval[RS_CHECK_SIZE];
  poly_eval(RS_CHECK_SIZE, g_roots, RS_GENERATOR_COEF_COUNT, rs255_223_g_poly, g_eval);
  for (size_t j = 0; j < RS_CHECK_SIZE; j++) {
    assert(g_eval[j] == ALPHA_PNINF);
  }

  gf256_element_binary_t non_root[1] = { alpha_bin_from_pow_extended[RS_CHECK_SIZE] };
  gf256_element_binary_t non_root_eval[1];
  poly_eval(1, non_root, RS_GENERATOR_COEF_COUNT, rs255_223_g_poly, non_root_eval);
  assert(non_root_eval[0] != ALPHA_PNINF);
}

/**
 * Test encoding systematic form, zero syndromes, and shortened block parity
 * equivalence with zero-padded full blocks.
 *
 * \param msg_len message length in \c [1, RS_MESSAGE_SIZE].
 * \pre 1 <= \p msg_len <= \c RS_MESSAGE_SIZE.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static void
test_encode_and_shortening(size_t msg_len)
{
  assert(msg_len >= 1 && msg_len <= RS_MESSAGE_SIZE);

  uint8_t msg[RS_MESSAGE_SIZE];
  uint32_t rng = (uint32_t)(0x12345678u ^ msg_len);
  for (size_t i = 0; i < msg_len; i++) {
    msg[i] = (uint8_t)(next_u32(&rng) & 0xFFu);
  }

  uint8_t code[RS_BLOCK_SIZE];
  const size_t code_len =
    rs255_223_encode(msg_len, msg, sizeof(code), code);
  assert(code_len == msg_len + RS_CHECK_SIZE);
  assert(memcmp(code, msg, msg_len) == 0);

  gf256_element_binary_t syndromes[RS_CHECK_SIZE];
  assert(!rs_compute_syndromes(code_len, code, syndromes));

  // Verify shortened block parity matches zero-padded full 223-byte block.
  uint8_t padded_msg[RS_MESSAGE_SIZE] = { 0 };
  const size_t pad = RS_MESSAGE_SIZE - msg_len;
  memcpy(padded_msg + pad, msg, msg_len);

  uint8_t full_code[RS_BLOCK_SIZE];
  const size_t full_len =
    rs255_223_encode(RS_MESSAGE_SIZE, padded_msg, sizeof(full_code), full_code);
  assert(full_len == RS_BLOCK_SIZE);
  assert(memcmp(code + msg_len, full_code + RS_MESSAGE_SIZE, RS_CHECK_SIZE) == 0);

  // Clean decode without errors (with and without verification_info).
  uint8_t decoded[RS_MESSAGE_SIZE];
  RS255_223VerificationInfo info = { .errors = 255 };
  assert(rs255_223_decode(code_len, code, sizeof(decoded), decoded, &info) ==
         msg_len);
  assert(info.errors == 0);
  assert(memcmp(decoded, msg, msg_len) == 0);

  memset(decoded, 0, sizeof(decoded));
  assert(rs255_223_decode(code_len, code, sizeof(decoded), decoded, nullptr) ==
         msg_len);
  assert(memcmp(decoded, msg, msg_len) == 0);
}

/**
 * Test error correction for a given message length and error count across
 * multiple random patterns.
 *
 * \param msg_len message length in \c [1, RS_MESSAGE_SIZE].
 * \param error_count number of byte errors to inject in \c [1, 16].
 * \param trials number of random trials to run.
 * \pre 1 <= \p msg_len <= \c RS_MESSAGE_SIZE, 1 <= \p error_count <= 16,
 * \p trials >= 1.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static void
test_correct_errors(size_t msg_len, size_t error_count, size_t trials)
{
  assert(msg_len >= 1 && msg_len <= RS_MESSAGE_SIZE);
  assert(error_count >= 1 && error_count <= RS_MAX_CORRECTABLE_ERRORS);
  assert(trials >= 1);

  uint32_t rng =
    (uint32_t)(0xCAFEBABEu ^ (msg_len * 131u) ^ (error_count * 17u));

  for (size_t t = 0; t < trials; t++) {
    uint8_t msg[RS_MESSAGE_SIZE];
    for (size_t i = 0; i < msg_len; i++) {
      msg[i] = (uint8_t)(next_u32(&rng) & 0xFFu);
    }

    uint8_t code[RS_BLOCK_SIZE];
    const size_t code_len =
      rs255_223_encode(msg_len, msg, sizeof(code), code);

    uint8_t corrupted[RS_BLOCK_SIZE];
    memcpy(corrupted, code, code_len);

    // Choose error_count distinct positions via Fisher-Yates partial shuffle.
    size_t positions[RS_BLOCK_SIZE];
    for (size_t i = 0; i < code_len; i++) {
      positions[i] = i;
    }
    for (size_t i = 0; i < error_count; i++) {
      const size_t j = i + (next_u32(&rng) % (code_len - i));
      const size_t tmp = positions[i];
      positions[i] = positions[j];
      positions[j] = tmp;

      const uint8_t delta = (uint8_t)(1u + (next_u32(&rng) % 255u));
      corrupted[positions[i]] ^= delta;
    }

    uint8_t corrupted_snapshot[RS_BLOCK_SIZE];
    memcpy(corrupted_snapshot, corrupted, code_len);

    uint8_t decoded[RS_MESSAGE_SIZE];
    RS255_223VerificationInfo info = { .errors = 0 };
    const size_t dec_len = rs255_223_decode(
      code_len, corrupted, sizeof(decoded), decoded, &info);

    assert(dec_len == msg_len);
    assert(info.errors == error_count);
    assert(memcmp(decoded, msg, msg_len) == 0);
    assert(memcmp(corrupted, corrupted_snapshot, code_len) == 0);
  }
}

/**
 * Exhaustively test single-error correction at every byte position of a block.
 *
 * \param msg_len message length in \c [1, RS_MESSAGE_SIZE].
 * \pre 1 <= \p msg_len <= \c RS_MESSAGE_SIZE.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static void
test_all_single_positions(size_t msg_len)
{
  assert(msg_len >= 1 && msg_len <= RS_MESSAGE_SIZE);

  uint8_t msg[RS_MESSAGE_SIZE];
  for (size_t i = 0; i < msg_len; i++) {
    msg[i] = (uint8_t)((i * 37u + 11u) & 0xFFu);
  }

  uint8_t code[RS_BLOCK_SIZE];
  const size_t code_len =
    rs255_223_encode(msg_len, msg, sizeof(code), code);

  for (size_t pos = 0; pos < code_len; pos++) {
    uint8_t corrupted[RS_BLOCK_SIZE];
    memcpy(corrupted, code, code_len);
    corrupted[pos] ^= (uint8_t)(1u + (pos % 255u));

    uint8_t decoded[RS_MESSAGE_SIZE];
    RS255_223VerificationInfo info;
    const size_t dec_len = rs255_223_decode(
      code_len, corrupted, sizeof(decoded), decoded, &info);
    assert(dec_len == msg_len);
    assert(info.errors == 1);
    assert(memcmp(decoded, msg, msg_len) == 0);
  }
}

/**
 * Test rejection of invalid block lengths, >16 errors, and errors whose
 * locator falls into omitted leading zeros of a shortened block.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static void
test_rejections(void)
{
  uint8_t decoded[RS_MESSAGE_SIZE];
  uint8_t dummy[RS_BLOCK_SIZE] = { 0 };
  RS255_223VerificationInfo info = { .errors = 99 };

  // Invalid block lengths 0..32.
  for (size_t len = 0; len <= RS_CHECK_SIZE; len++) {
    info.errors = 99;
    assert(rs255_223_decode(len, dummy, sizeof(decoded), decoded, &info) == 0);
    assert(info.errors == 0);
  }

  // Test > 16 errors rejection on full and shortened blocks.
  uint8_t msg[RS_MESSAGE_SIZE];
  for (size_t i = 0; i < RS_MESSAGE_SIZE; i++) {
    msg[i] = (uint8_t)(i ^ 0x5Au);
  }
  uint8_t code[RS_BLOCK_SIZE];
  const size_t full_len =
    rs255_223_encode(RS_MESSAGE_SIZE, msg, sizeof(code), code);

  for (size_t err_cnt = 17; err_cnt <= 24; err_cnt++) {
    uint8_t corrupted[RS_BLOCK_SIZE];
    memcpy(corrupted, code, full_len);
    for (size_t e = 0; e < err_cnt; e++) {
      corrupted[e * 7] ^= (uint8_t)(0x11u + e);
    }
    assert(rs255_223_decode(full_len, corrupted, sizeof(decoded), decoded, &info) ==
           0);
  }

  // Craft a shortened block (msg_len = 68, code_len = 100) whose parity is
  // corrupted by the parity of an error at x^254 (index 0 of full block),
  // so Lambda(z) has 1 root pointing to omitted leading zero padding.
  const size_t short_msg_len = 68;
  uint8_t short_code[RS_BLOCK_SIZE];
  const size_t short_code_len =
    rs255_223_encode(short_msg_len, msg, sizeof(short_code), short_code);
  assert(short_code_len == 100);

  uint8_t single_leading_msg[RS_MESSAGE_SIZE] = { 0 };
  single_leading_msg[0] = ALPHA_P0;
  uint8_t single_leading_code[RS_BLOCK_SIZE];
  rs255_223_encode(RS_MESSAGE_SIZE,
                   single_leading_msg,
                   sizeof(single_leading_code),
                   single_leading_code);

  // XOR the parity of x^254 into the parity of short_code.
  for (size_t j = 0; j < RS_CHECK_SIZE; j++) {
    short_code[short_msg_len + j] ^=
      single_leading_code[RS_MESSAGE_SIZE + j];
  }

  assert(rs255_223_decode(
           short_code_len, short_code, sizeof(decoded), decoded, &info) == 0);
  assert(info.errors == 0);
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
int
main(void)
{
  test_gf256_and_poly_eval();

  const size_t test_lengths[] = { 1, 2, 16, 32, 68, 127, 222, 223 };
  for (size_t i = 0; i < sizeof(test_lengths) / sizeof(test_lengths[0]); i++) {
    test_encode_and_shortening(test_lengths[i]);
  }

  test_all_single_positions(1);
  test_all_single_positions(17);
  test_all_single_positions(222);
  test_all_single_positions(223);

  const size_t error_counts[] = { 1, 2, 3, 8, 15, 16 };
  for (size_t l = 0; l < sizeof(test_lengths) / sizeof(test_lengths[0]); l++) {
    for (size_t e = 0; e < sizeof(error_counts) / sizeof(error_counts[0]); e++) {
      test_correct_errors(test_lengths[l], error_counts[e], 10);
    }
  }

  test_rejections();

  printf("All RS(255,223) tests passed!\n");
  return 0;
}
