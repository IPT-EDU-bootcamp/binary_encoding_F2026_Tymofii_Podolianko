#include "gf256.h"
#include "alpha_bin_from_pow_extended.h"
#include "alpha_pow_from_bin.h"
#include <assert.h>
#include <stdint.h>

gf256_element_binary_t
gf256_mul(gf256_element_binary_t a, gf256_element_binary_t b)
{
  const gf256_element_pow_t a_pow = alpha_pow_from_bin[a];
  const gf256_element_pow_t b_pow = alpha_pow_from_bin[b];
  const gf256_element_binary_t result_binary =
    alpha_bin_from_pow_extended[GF256_BFP_EXT_IDX(a_pow + b_pow)];
  return result_binary;
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
gf256_element_binary_t
gf256_inv(gf256_element_binary_t element)
{
  assert(element != 0);

  const gf256_element_pow_t element_pow = alpha_pow_from_bin[element];
  assert(element_pow < 255);
  return alpha_bin_from_pow_extended[255 - element_pow];
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
gf256_element_binary_t
gf256_div(gf256_element_binary_t dividend, gf256_element_binary_t divisor)
{
  assert(divisor != 0);

  return gf256_mul(dividend, gf256_inv(divisor));
}
