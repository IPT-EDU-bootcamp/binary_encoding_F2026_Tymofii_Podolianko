// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "debug.h"
#include "gf256.h"
#include "rs.h"
#include "rs255_223_coder.h"
#include "rs_decode_steps.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
bool
rs255_223_verify(size_t code_length, uint8_t code[code_length])
{
  assert(code_length <= RS_BLOCK_SIZE);

  if (code_length <= RS_CHECK_SIZE) {
    debug_printf("Invalid RS block length for verification: %zu\n",
                 code_length);
    return false;
  }

  assert(code != nullptr);

  gf256_element_binary_t syndromes[RS_CHECK_SIZE];
  const bool has_error = rs_compute_syndromes(code_length, code, syndromes);
  debug_printf("Verified RS block (len=%zu): ok=%d\n", code_length, !has_error);
  return !has_error;
}
