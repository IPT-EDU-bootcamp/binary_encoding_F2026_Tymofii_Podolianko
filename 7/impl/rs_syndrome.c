// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "alpha.h"
#include "alpha_bin_from_pow_extended.h"
#include "debug.h"
#include "gf256.h"
#include "gf256_poly.h"
#include "rs.h"
#include "rs_decode_steps.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
bool
rs_compute_syndromes(size_t code_length,
                     const uint8_t code[code_length],
                     gf256_element_binary_t syndromes[RS_CHECK_SIZE])
{
  assert(code_length > RS_CHECK_SIZE && code_length <= RS_BLOCK_SIZE);
  assert(code != nullptr);
  assert(syndromes != nullptr);

  gf256_element_binary_t eval_points[RS_CHECK_SIZE];
  for (size_t j = 0; j < RS_CHECK_SIZE; j++) {
    eval_points[j] = alpha_bin_from_pow_extended[j];
  }

  poly_eval(RS_CHECK_SIZE, eval_points, code_length, code, syndromes);

  bool has_error = false;
  for (size_t j = 0; j < RS_CHECK_SIZE; j++) {
    if (syndromes[j] != ALPHA_PNINF) {
      has_error = true;
    }
  }

  debug_printf("Computed %d syndromes for code_length=%zu: has_error=%d\n",
               RS_CHECK_SIZE,
               code_length,
               has_error);

  return has_error;
}
