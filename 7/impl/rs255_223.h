#ifndef RS255_223_H
#define RS255_223_H

#define M 256
#define N (M - 1)
#define K 223
#define T 16
#define G_DEG 33

#include "gf256.h"

extern const gf256_element_binary_t rs255_223_g_poly[G_DEG];

#endif
