#include "gf256.h"
#include <stdint.h>

#define GF256_BFP_EXT_ZERO_IDX 511
#define GF256_BFP_EXT_IDX(power)                                               \
  (power >= GF256_BFP_EXT_ZERO_IDX ? GF256_BFP_EXT_ZERO_IDX : power)

/**
 * \brief This table maps powers of \f$\alpha\f$ to binary vector
 * representation of the GF(256) element.
 *
 * \details Extended table: range of valid power values to look up is 0...510.
 * Index \c 511 represents power of the element \f$0\f$,
 * \f$\alpha^{-\infty}=0\f$.
 */
extern const gf256_element_binary_t alpha_bin_from_pow_extended[512];
