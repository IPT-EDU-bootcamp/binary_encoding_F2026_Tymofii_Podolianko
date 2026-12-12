#include "debug.h"
#include "gf256.h"
#include <stddef.h>

void
poly_eval(size_t point_count,
          gf256_element_binary_t points[point_count],
          size_t poly_coef_count,
          gf256_element_binary_t const poly_coeffs[poly_coef_count],
          gf256_element_binary_t output[point_count]);
