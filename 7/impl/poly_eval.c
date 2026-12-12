#include "alpha.h"
#include "gf256.h"
#include "gf256_poly.h"
#include <stdio.h>

#define POLY_COEF_IDX(deg_total, deg_coef) (deg_total - deg_coef)

int
main(void)
{
  const gf256_element_binary_t g[] = {
    [POLY_COEF_IDX(32, 32)] = 1,   [POLY_COEF_IDX(32, 31)] = 116,
    [POLY_COEF_IDX(32, 30)] = 64,  [POLY_COEF_IDX(32, 29)] = 52,
    [POLY_COEF_IDX(32, 28)] = 174, [POLY_COEF_IDX(32, 27)] = 54,
    [POLY_COEF_IDX(32, 26)] = 126, [POLY_COEF_IDX(32, 25)] = 16,
    [POLY_COEF_IDX(32, 24)] = 194, [POLY_COEF_IDX(32, 23)] = 162,
    [POLY_COEF_IDX(32, 22)] = 33,  [POLY_COEF_IDX(32, 21)] = 33,
    [POLY_COEF_IDX(32, 20)] = 157, [POLY_COEF_IDX(32, 19)] = 176,
    [POLY_COEF_IDX(32, 18)] = 197, [POLY_COEF_IDX(32, 17)] = 225,
    [POLY_COEF_IDX(32, 16)] = 12,  [POLY_COEF_IDX(32, 15)] = 59,
    [POLY_COEF_IDX(32, 14)] = 55,  [POLY_COEF_IDX(32, 13)] = 253,
    [POLY_COEF_IDX(32, 12)] = 228, [POLY_COEF_IDX(32, 11)] = 148,
    [POLY_COEF_IDX(32, 10)] = 47,  [POLY_COEF_IDX(32, 9)] = 179,
    [POLY_COEF_IDX(32, 8)] = 185,  [POLY_COEF_IDX(32, 7)] = 24,
    [POLY_COEF_IDX(32, 6)] = 138,  [POLY_COEF_IDX(32, 5)] = 253,
    [POLY_COEF_IDX(32, 4)] = 20,   [POLY_COEF_IDX(32, 3)] = 142,
    [POLY_COEF_IDX(32, 2)] = 55,   [POLY_COEF_IDX(32, 1)] = 172,
    [POLY_COEF_IDX(32, 0)] = 88,
  };

  const gf256_element_binary_t alpha_p199 = ALPHA_P199;
  gf256_element_binary_t points[] = { alpha_p199 };
  printf("g(%hx)\n", points[0]);
  poly_eval(sizeof(points) / sizeof(*points),
            points,
            sizeof(g) / sizeof(*g),
            g,
            points);
  printf("= %#hx == %#hx\n", points[0], ALPHA_P100);
};
