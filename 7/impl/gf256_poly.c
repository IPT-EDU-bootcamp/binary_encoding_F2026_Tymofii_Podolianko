#include "gf256_poly.h"
#include "gf256.h"
#include <alloca.h>
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// uint8_t and not gf256_element_pow_t
// because we won't need to represent 0 in this matrix
// which would be 511
// const uint8_t power_matrix[32][256];

// void
// init_power_matrix()
// {
//   for (size_t d = 0; d < 2 * T; d++) {
//     for (size_t m = 0; m < POLY_DIMS; m++) {
//     }
//   }
// }

/*
 * \param poly_coeffs Polynomial coefficients are stored most from higher degree
 * to lower.
 */
void
poly_eval(size_t point_count,
          gf256_element_binary_t points[point_count],
          size_t poly_coef_count,
          gf256_element_binary_t const poly_coeffs[poly_coef_count],
          gf256_element_binary_t output[point_count])
{
  const size_t point_array_size = point_count * sizeof(gf256_element_binary_t);
  gf256_element_binary_t* result = alloca(point_array_size);

  assert(poly_coef_count > 0);

  if (poly_coef_count == 1) {
    for (size_t point_idx = 0; point_idx < point_count; point_idx++) {
      result[point_idx] = poly_coeffs[0];
    }
    memmove(output, result, point_array_size);
    return;
  }

  // if (poly_coef_count) {

  for (size_t point_idx = 0; point_idx < point_count; point_idx++) {
    result[point_idx] = gf256_mul(points[point_idx], poly_coeffs[0]);
    debug_printf("r[%lu] =  %#hx * %#hx = %#hx \n",
                 point_idx,
                 points[point_idx],
                 poly_coeffs[0],
                 result[point_idx]);
  }

  for (size_t poly_coef_idx = 1; poly_coef_idx < poly_coef_count - 1;
       poly_coef_idx++) {
    const auto coef = poly_coeffs[poly_coef_idx];
    for (size_t point_idx = 0; point_idx < point_count; point_idx++) {
      debug_printf("r[%lu] = ( ( %#hx", point_idx, result[point_idx]);
      result[point_idx] ^= coef;
      result[point_idx] = gf256_mul(result[point_idx], points[point_idx]);
      debug_printf_continue(") + %#hx ) * %#hx = %#hx \n",
                            coef,
                            points[point_idx],
                            result[point_idx]);
    }
  }

  for (size_t point_idx = 0; point_idx < point_count; point_idx++) {
    result[point_idx] ^= poly_coeffs[poly_coef_count - 1];
  }

  // } else {
  //   memset(result, 0, point_array_size);
  // }

  memmove(output, result, point_array_size);
}