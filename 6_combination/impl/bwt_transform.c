#include "bwt_transform.h"
#include <alloca.h>
#include <assert.h>
#include <limits.h>
#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void
bwt_eprint_bwm(size_t side_length, uint8_t* bwm)
{
  size_t row = 0;
  do {
    size_t col = 0;
    do {
      fprintf(stderr, "%c ", bwm[row * side_length + col]);
    } while (++col != side_length);
    fprintf(stderr, "\n");
  } while (++row != side_length);
}

static void
bwt_eprintf_rows(size_t row_count, uint8_t* rows[row_count])
{
  for (size_t row = 0; row < row_count; row++) {
    for (size_t col = 0; col < row_count; col++) {
      fprintf(stderr, "%c ", rows[row][col]);
    }
    fprintf(stderr, "\n");
  }
}

static void
bwt_count_sort_rows(size_t row_count,
                    uint8_t* rows[const row_count],
                    uint8_t* out_rows[row_count],
                    size_t column)
{
  assert(column < row_count);
  size_t counters[UINT8_MAX + 1] = {};

  for (size_t i = 0; i < row_count; i++) {
    counters[rows[i][column]] += 1;
  }

  for (size_t i = 1; i <= UINT8_MAX; i++) {
    counters[i] += counters[i - 1];
  }

  uint8_t** results = alloca(sizeof(*rows) * row_count);

  for (size_t s = 1; s <= row_count; s++) {
    const auto i = row_count - s;
    const auto counter_decremented = --counters[rows[i][column]];
    results[counter_decremented] = rows[i];
  }

  fprintf(stderr, "Results:\n");
  bwt_eprintf_rows(row_count, results);
  fprintf(stderr, "\n");

  memcpy(out_rows, results, row_count * sizeof(*out_rows));
}

static void
bwt_radix_sort(size_t row_count,
               uint8_t* rows[row_count],
               uint8_t* output_rows[row_count])
{
  for (size_t s = 1; s <= row_count; s++) {
    fprintf(stderr, "Sorting by column %lu\n", row_count - s);
    bwt_count_sort_rows(row_count, rows, output_rows, row_count - s);
    fprintf(stderr, "\n");
    bwt_eprintf_rows(row_count, output_rows);
  }
}

size_t
bwt_transform(size_t length, uint8_t input[length], uint8_t output[length])
{
  assert(length > 0);

  // Build ~~BMW~~ BWM?
  size_t bwm_size = 0;
  assert(!ckd_mul(&bwm_size, length, length));
  uint8_t* bwm = alloca(bwm_size);

  uint8_t** rows = alloca(sizeof(uint8_t*) * length);

  size_t shift = 0;
  {
    size_t row = 0;
    do {
      size_t col = 0;
      rows[row] = &bwm[row * length];
      do {
        bwm[row * length + col] = input[(col + shift) % length];
      } while (++col != length);
      shift += 1;
    } while (++row != length);
  }

  fprintf(stderr, "Matrix: \n");
  bwt_eprint_bwm(length, bwm);
  fprintf(stderr, "\n");
  fprintf(stderr, "Rows: \n");
  bwt_eprintf_rows(length, rows);
  fprintf(stderr, "\n");
  bwt_radix_sort(length, rows, rows);
  fprintf(stderr, "\n   \\| |/\n\n");
  bwt_eprintf_rows(length, rows);

  size_t index = 0;
  for (size_t i = 0; i < length; i++) {
    const auto row = rows[i];
    output[i] = row[length - 1];
    if (row == &bwm[0])
      index = i;
  }

  return index;
}

static void
btw_build_t(size_t length, uint8_t array[length], size_t t[length])
{
  size_t counters[UINT8_MAX + 1] = {};

  for (size_t i = 0; i < length; i++) {
    counters[array[i]] += 1;
  }

  for (size_t i = 1; i <= UINT8_MAX; i++) {
    counters[i] += counters[i - 1];
  }

  for (size_t s = 1; s <= length; s++) {
    const auto i = length - s;
    const auto counter_decremented = --counters[array[i]];
    t[counter_decremented] = i;
  }
}

void
bwt_transform_inverse(size_t length,
                      uint8_t input[length],
                      uint8_t output[length],
                      size_t index)
{
  size_t* t = alloca(sizeof(size_t) * length);
  btw_build_t(length, input, t);

  uint8_t* temp = alloca(sizeof(*output) * length);
  size_t pos = index;

  fprintf(stderr, "T:\n   ");
  for (size_t i = 0; i < length; i++)
    fprintf(stderr, "%lu ", i);
  fprintf(stderr, "\n   ");
  for (size_t i = 0; i < length; i++)
    fprintf(stderr, "%lu ", t[i]);
  fprintf(stderr, "\n");

  fprintf(stderr, "pos T[pos] res[i]\n");
  for (size_t i = 0; i < length; i++) {
    fprintf(stderr, "%-3lu ", pos);
    pos = t[pos];
    temp[i] = input[pos];
    fprintf(stderr, "%6lu %6lu\n", pos, (size_t)temp[i]);
  }

  memcpy(output, temp, length);
}