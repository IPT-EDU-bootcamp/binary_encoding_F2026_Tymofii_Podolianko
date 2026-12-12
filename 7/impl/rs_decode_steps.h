// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#ifndef RS_DECODE_STEPS_H
#define RS_DECODE_STEPS_H

#include "gf256.h"
#include "rs.h"
#include <stddef.h>
#include <stdint.h>

/**
 * Compute the 2T syndromes of a received RS(255, 223) codeword by evaluating it
 * at \f$\alpha^0, \alpha^1, \dots, \alpha^{2T-1}\f$.
 *
 * \param code_length length of \p code; must be in
 * \c [RS_CHECK_SIZE + 1, RS_BLOCK_SIZE].
 * \param code received codeword bytes (index 0 is highest polynomial degree).
 * \param syndromes[out] array of \c RS_CHECK_SIZE computed syndrome bytes.
 * \returns \c true if any syndrome is non-zero (errors detected), \c false if
 * all syndromes are zero.
 * \pre \p code != nullptr, \p syndromes != nullptr,
 * \c RS_CHECK_SIZE < \p code_length <= \c RS_BLOCK_SIZE.
 */
bool
rs_compute_syndromes(size_t code_length,
                     const uint8_t code[code_length],
                     gf256_element_binary_t syndromes[RS_CHECK_SIZE]);

/**
 * Compute the error-locator polynomial \f$\Lambda(z)\f$ from syndromes using
 * the Berlekamp-Massey algorithm.
 *
 * \param syndromes[in] array of \c RS_CHECK_SIZE syndrome bytes.
 * \param lambda[out] error-locator coefficients in ascending degree order
 * (\f$\Lambda_0, \dots, \Lambda_d\f$).
 * \param out_lambda_degree[out] degree \f$d\f$ of the computed
 * \f$\Lambda(z)\f$.
 * \returns \c true if a valid \f$\Lambda(z)\f$ of degree in
 * \c [1, RS_MAX_CORRECTABLE_ERRORS] matching the LFSR length was found,
 * \c false otherwise.
 * \pre \p syndromes != nullptr, \p lambda != nullptr,
 * \p out_lambda_degree != nullptr.
 */
bool
rs_berlekamp_massey(const gf256_element_binary_t syndromes[RS_CHECK_SIZE],
                    gf256_element_binary_t lambda[RS_MAX_CORRECTABLE_ERRORS + 1],
                    size_t* out_lambda_degree);

/**
 * Find error positions by evaluating \f$\Lambda(z)\f$ at all 256 elements of
 * GF(256).
 *
 * \param lambda_degree degree of \f$\Lambda(z)\f$; must be in
 * \c [1, RS_MAX_CORRECTABLE_ERRORS].
 * \param lambda[in] \f$\Lambda(z)\f$ coefficients in ascending degree order.
 * \param code_length length of the received codeword; must be in
 * \c [RS_CHECK_SIZE + 1, RS_BLOCK_SIZE].
 * \param error_positions[out] byte indices in \p code where errors occurred.
 * \param error_roots[out] corresponding roots \f$z_m = X_m^{-1}\f$ of
 * \f$\Lambda(z)\f$.
 * \returns \c true if the number of roots equals \p lambda_degree and all
 * locations fall within the recorded \p code_length bytes, \c false otherwise.
 * \pre \p lambda != nullptr, \p error_positions != nullptr,
 * \p error_roots != nullptr, 1 <= \p lambda_degree <=
 * \c RS_MAX_CORRECTABLE_ERRORS, \c RS_CHECK_SIZE < \p code_length <=
 * \c RS_BLOCK_SIZE.
 */
bool
rs_find_error_locations(size_t lambda_degree,
                        const gf256_element_binary_t lambda[lambda_degree + 1],
                        size_t code_length,
                        size_t error_positions[lambda_degree],
                        gf256_element_binary_t error_roots[lambda_degree]);

/**
 * Compute error magnitudes at the identified roots using Forney's algorithm for
 * generator roots starting at \f$\alpha^0\f$.
 *
 * \param lambda_degree degree of \f$\Lambda(z)\f$; must be in
 * \c [1, RS_MAX_CORRECTABLE_ERRORS].
 * \param lambda[in] \f$\Lambda(z)\f$ coefficients in ascending degree order.
 * \param syndromes[in] array of \c RS_CHECK_SIZE syndrome bytes.
 * \param error_count number of roots/errors; must equal \p lambda_degree.
 * \param error_roots[in] roots \f$z_m = X_m^{-1}\f$ of \f$\Lambda(z)\f$.
 * \param error_values[out] computed error magnitudes \f$Y_m\f$.
 * \returns \c true if all error values were computed without zero derivative,
 * \c false otherwise.
 * \pre \p lambda != nullptr, \p syndromes != nullptr, \p error_roots != nullptr,
 * \p error_values != nullptr, 1 <= \p lambda_degree <=
 * \c RS_MAX_CORRECTABLE_ERRORS, \p error_count == \p lambda_degree.
 */
bool
rs_compute_error_values(size_t lambda_degree,
                        const gf256_element_binary_t lambda[lambda_degree + 1],
                        const gf256_element_binary_t syndromes[RS_CHECK_SIZE],
                        size_t error_count,
                        const gf256_element_binary_t error_roots[error_count],
                        gf256_element_binary_t error_values[error_count]);

#endif
