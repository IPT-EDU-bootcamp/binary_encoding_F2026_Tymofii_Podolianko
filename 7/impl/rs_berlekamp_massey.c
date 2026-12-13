// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "alpha.h"
#include "debug.h"
#include "gf256.h"
#include "rs.h"
#include "rs_decode_steps.h"
#include <assert.h>
#include <stddef.h>
#include <string.h>

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
bool
rs_berlekamp_massey(const gf256_element_binary_t syndromes[RS_CHECK_SIZE],
                    gf256_element_binary_t lambda[RS_MAX_CORRECTABLE_ERRORS + 1],
                    size_t* out_lambda_degree)
{
  assert(syndromes != nullptr);
  assert(lambda != nullptr);
  assert(out_lambda_degree != nullptr);

  gf256_element_binary_t cur_lambda[RS_CHECK_SIZE + 1] = { ALPHA_P0 };
  gf256_element_binary_t prev_lambda[RS_CHECK_SIZE + 1] = { ALPHA_P0 };
  gf256_element_binary_t temp_lambda[RS_CHECK_SIZE + 1];

  size_t lfsr_len = 0;
  size_t shift = 1;
  gf256_element_binary_t prev_discrepancy = ALPHA_P0;

  for (size_t step = 0; step < RS_CHECK_SIZE; step++) {
    gf256_element_binary_t discrepancy = syndromes[step];
    for (size_t i = 1; i <= lfsr_len; i++) {
      discrepancy ^= gf256_mul(cur_lambda[i], syndromes[step - i]);
    }

    if (discrepancy == ALPHA_PNINF) {
      shift++;
      continue;
    }

    memcpy(temp_lambda, cur_lambda, sizeof(cur_lambda));
    const gf256_element_binary_t scale =
      gf256_div(discrepancy, prev_discrepancy);

    for (size_t i = 0; i + shift <= RS_CHECK_SIZE; i++) {
      cur_lambda[i + shift] ^= gf256_mul(scale, prev_lambda[i]);
    }

    if (2 * lfsr_len <= step) {
      lfsr_len = step + 1 - lfsr_len;
      memcpy(prev_lambda, temp_lambda, sizeof(prev_lambda));
      prev_discrepancy = discrepancy;
      shift = 1;
    } else {
      shift++;
    }
  }

  size_t actual_degree = 0;
  for (size_t i = RS_CHECK_SIZE; i > 0; i--) {
    if (cur_lambda[i] != ALPHA_PNINF) {
      actual_degree = i;
      break;
    }
  }

  debug_printf("BM finished: lfsr_len=%zu, actual_degree=%zu\n",
               lfsr_len,
               actual_degree);

  if (lfsr_len > RS_MAX_CORRECTABLE_ERRORS ||
      actual_degree > RS_MAX_CORRECTABLE_ERRORS || actual_degree != lfsr_len ||
      actual_degree == 0) {
    return false;
  }

  memcpy(lambda,
         cur_lambda,
         (actual_degree + 1) * sizeof(gf256_element_binary_t));
  *out_lambda_degree = actual_degree;
  return true;
}
