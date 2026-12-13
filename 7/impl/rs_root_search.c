// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "alpha.h"
#include "alpha_pow_from_bin.h"
#include "debug.h"
#include "gf256.h"
#include "gf256_poly.h"
#include "rs.h"
#include "rs_decode_steps.h"
#include <assert.h>
#include <stddef.h>

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
bool
rs_find_error_locations(size_t lambda_degree,
                        const gf256_element_binary_t lambda[lambda_degree + 1],
                        size_t code_length,
                        size_t error_positions[lambda_degree],
                        gf256_element_binary_t error_roots[lambda_degree])
{
  assert(lambda_degree >= 1 && lambda_degree <= RS_MAX_CORRECTABLE_ERRORS);
  assert(lambda != nullptr);
  assert(code_length > RS_CHECK_SIZE && code_length <= RS_BLOCK_SIZE);
  assert(error_positions != nullptr);
  assert(error_roots != nullptr);

  gf256_element_binary_t lambda_desc[RS_MAX_CORRECTABLE_ERRORS + 1];
  for (size_t i = 0; i <= lambda_degree; i++) {
    lambda_desc[i] = lambda[lambda_degree - i];
  }

  gf256_element_binary_t all_elements[RS_FIELD_SIZE];
  for (size_t i = 0; i < RS_FIELD_SIZE; i++) {
    all_elements[i] = (gf256_element_binary_t)i;
  }

  gf256_element_binary_t eval_results[RS_FIELD_SIZE];
  poly_eval(
    RS_FIELD_SIZE, all_elements, lambda_degree + 1, lambda_desc, eval_results);

  size_t found_roots = 0;
  for (size_t i = 0; i < RS_FIELD_SIZE; i++) {
    if (eval_results[i] != ALPHA_PNINF) {
      continue;
    }

    const gf256_element_binary_t root = all_elements[i];
    if (root == ALPHA_PNINF) {
      debug_printf("Unexpected zero root in Lambda(z)\n");
      return false;
    }

    const gf256_element_binary_t locator = gf256_inv(root);
    const gf256_element_pow_t power = alpha_pow_from_bin[locator];

    if (power >= code_length) {
      debug_printf("Root points to omitted zero byte: power=%u >= len=%zu\n",
                   power,
                   code_length);
      return false;
    }

    if (found_roots >= lambda_degree) {
      debug_printf("Found more roots than lambda_degree (%zu)\n",
                   lambda_degree);
      return false;
    }

    error_roots[found_roots] = root;
    error_positions[found_roots] = code_length - 1 - power;
    debug_printf("Found error #%zu at pos=%zu (power=%u, root=%#02x)\n",
                 found_roots,
                 error_positions[found_roots],
                 power,
                 root);
    found_roots++;
  }

  if (found_roots != lambda_degree) {
    debug_printf("Root count mismatch: found=%zu, expected=%zu\n",
                 found_roots,
                 lambda_degree);
    return false;
  }

  return true;
}
