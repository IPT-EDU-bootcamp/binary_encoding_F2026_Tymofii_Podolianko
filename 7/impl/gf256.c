#include "gf256.h"
#include "alpha_bin_from_pow_extended.h"
#include "alpha_pow_from_bin.h"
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
