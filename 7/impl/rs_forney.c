// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "alpha.h"
#include "debug.h"
#include "gf256.h"
#include "gf256_poly.h"
#include "rs.h"
#include "rs_decode_steps.h"
#include <assert.h>
#include <stddef.h>
#include <string.h>

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
bool
rs_compute_error_values(size_t lambda_degree,
                        const gf256_element_binary_t lambda[lambda_degree + 1],
                        const gf256_element_binary_t syndromes[RS_CHECK_SIZE],
                        size_t error_count,
                        const gf256_element_binary_t error_roots[error_count],
                        gf256_element_binary_t error_values[error_count])
{
  assert(lambda_degree >= 1 && lambda_degree <= RS_MAX_CORRECTABLE_ERRORS);
  assert(error_count == lambda_degree);
  assert(lambda != nullptr);
  assert(syndromes != nullptr);
  assert(error_roots != nullptr);
  assert(error_values != nullptr);

  gf256_element_binary_t omega_asc[RS_CHECK_SIZE] = { ALPHA_PNINF };
  for (size_t j = 0; j < RS_CHECK_SIZE; j++) {
    gf256_element_binary_t acc = ALPHA_PNINF;
    const size_t max_i = j < lambda_degree ? j : lambda_degree;
    for (size_t i = 0; i <= max_i; i++) {
      acc ^= gf256_mul(lambda[i], syndromes[j - i]);
    }
    omega_asc[j] = acc;
  }

  gf256_element_binary_t omega_desc[RS_CHECK_SIZE];
  for (size_t i = 0; i < RS_CHECK_SIZE; i++) {
    omega_desc[i] = omega_asc[RS_CHECK_SIZE - 1 - i];
  }

  gf256_element_binary_t lambda_deriv_desc[RS_MAX_CORRECTABLE_ERRORS] = {
    ALPHA_PNINF
  };
  for (size_t i = 1; i <= lambda_degree; i += 2) {
    lambda_deriv_desc[lambda_degree - i] = lambda[i];
  }

  gf256_element_binary_t roots_copy[RS_MAX_CORRECTABLE_ERRORS];
  memcpy(roots_copy, error_roots, error_count * sizeof(gf256_element_binary_t));

  gf256_element_binary_t omega_vals[RS_MAX_CORRECTABLE_ERRORS];
  gf256_element_binary_t deriv_vals[RS_MAX_CORRECTABLE_ERRORS];

  poly_eval(error_count, roots_copy, RS_CHECK_SIZE, omega_desc, omega_vals);
  poly_eval(
    error_count, roots_copy, lambda_degree, lambda_deriv_desc, deriv_vals);

  for (size_t m = 0; m < error_count; m++) {
    if (deriv_vals[m] == ALPHA_PNINF) {
      debug_printf("Forney failed: Lambda'(root[%zu]) == 0\n", m);
      return false;
    }

    const gf256_element_binary_t locator = gf256_inv(error_roots[m]);
    const gf256_element_binary_t ratio = gf256_div(omega_vals[m], deriv_vals[m]);
    error_values[m] = gf256_mul(locator, ratio);
    if (error_values[m] == ALPHA_PNINF) {
      debug_printf("Forney failed: zero error magnitude at root[%zu]\n", m);
      return false;
    }
    debug_printf("Forney error #%zu: Y=%#02x\n", m, error_values[m]);
  }

  return true;
}
