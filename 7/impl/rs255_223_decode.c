// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "debug.h"
#include "gf256.h"
#include "rs.h"
#include "rs255_223_coder.h"
#include "rs_decode_steps.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
size_t
rs255_223_decode(size_t code_length,
                 uint8_t code[code_length],
                 size_t message_buffer_size,
                 uint8_t message_buffer[message_buffer_size],
                 RS255_223VerificationInfo* verification_info)
{
  assert(code_length <= RS_BLOCK_SIZE);

  if (verification_info != nullptr) {
    verification_info->errors = 0;
  }

  if (code_length <= RS_CHECK_SIZE) {
    debug_printf("Invalid or empty block length: %zu\n", code_length);
    return 0;
  }

  assert(code != nullptr);
  assert(message_buffer != nullptr);

  const size_t message_length = code_length - RS_CHECK_SIZE;
  assert(message_buffer_size >= message_length);

  gf256_element_binary_t syndromes[RS_CHECK_SIZE];
  if (!rs_compute_syndromes(code_length, code, syndromes)) {
    memmove(message_buffer, code, message_length);
    return message_length;
  }

  gf256_element_binary_t lambda[RS_MAX_CORRECTABLE_ERRORS + 1];
  size_t lambda_degree = 0;
  if (!rs_berlekamp_massey(syndromes, lambda, &lambda_degree)) {
    return 0;
  }

  size_t error_positions[RS_MAX_CORRECTABLE_ERRORS];
  gf256_element_binary_t error_roots[RS_MAX_CORRECTABLE_ERRORS];
  if (!rs_find_error_locations(
        lambda_degree, lambda, code_length, error_positions, error_roots)) {
    return 0;
  }

  gf256_element_binary_t error_values[RS_MAX_CORRECTABLE_ERRORS];
  if (!rs_compute_error_values(lambda_degree,
                               lambda,
                               syndromes,
                               lambda_degree,
                               error_roots,
                               error_values)) {
    return 0;
  }

  uint8_t corrected[RS_BLOCK_SIZE];
  memcpy(corrected, code, code_length);
  for (size_t m = 0; m < lambda_degree; m++) {
    corrected[error_positions[m]] ^= error_values[m];
  }

  gf256_element_binary_t verify_syndromes[RS_CHECK_SIZE];
  if (rs_compute_syndromes(code_length, corrected, verify_syndromes)) {
    debug_printf("Post-correction syndromes remain non-zero\n");
    return 0;
  }

  memmove(message_buffer, corrected, message_length);
  if (verification_info != nullptr) {
    verification_info->errors = (uint8_t)lambda_degree;
  }

  debug_printf("Decoded block: msg_len=%zu, corrected_errors=%zu\n",
               message_length,
               lambda_degree);

  return message_length;
}
