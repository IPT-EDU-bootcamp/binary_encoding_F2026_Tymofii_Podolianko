#include "mtf_transform.h"
#include <alloca.h>
#include <assert.h>
#include <stddef.h>
#include <stdint.h>

static inline uint8_t
mtf_encode(uint8_t state[UINT8_MAX + 1], uint8_t symbol)
{
  const auto code = state[symbol];
  if (code)
    for (size_t i = 0; i <= UINT8_MAX; i++) {
      if (state[i] < code) {
        state[i] += 1;
      }
    }
  state[symbol] = 0;
  return code;
}

void
mtf_transform(size_t length, uint8_t input[length], uint8_t output[length])
{
  uint8_t* state = alloca(sizeof(uint8_t) * (UINT8_MAX + 1));
  for (size_t i = 0; i <= UINT8_MAX; i++) {
    state[i] = i;
  }

  for (size_t i = 0; i < length; i++) {
    output[i] = mtf_encode(state, input[i]);
  }
}

typedef struct
{
  uint8_t symbol;
  uint8_t next;
} MTFDecoderStateListEntry;

static inline uint8_t
mtf_decode(MTFDecoderStateListEntry state[UINT8_MAX + 1], uint8_t code)
{
  uint8_t moved_entry_idx = 0;
  uint8_t moved_entry_parent_idx = 0;
  for (size_t i = code; i > 0; i--) {
    moved_entry_parent_idx = moved_entry_idx;
    moved_entry_idx = state[moved_entry_idx].next;
  }
  const auto symbol = state[moved_entry_idx].symbol;
  if (code) {
    assert(moved_entry_idx == state[moved_entry_parent_idx].next);
    const auto moved_entry = state[moved_entry_idx];
    const auto head_entry = state[0];

    // update lead of the list
    state[0] = (MTFDecoderStateListEntry){
      .symbol = moved_entry.symbol,
      .next = moved_entry_idx,
    };

    if (/* swapping with list head */ moved_entry_idx == head_entry.next) {
      state[moved_entry_idx] = (MTFDecoderStateListEntry){
        .symbol = head_entry.symbol,
        .next = moved_entry.next,
      };
    } else {
      state[moved_entry_idx] = (MTFDecoderStateListEntry){
        .symbol = head_entry.symbol,
        .next = head_entry.next,
      };
      state[moved_entry_parent_idx].next = moved_entry.next;
    }
  }
  return symbol;
}

void
mtf_transform_inverse(size_t length,
                      uint8_t input[length],
                      uint8_t output[length])
{
  MTFDecoderStateListEntry* state =
    alloca(sizeof(MTFDecoderStateListEntry) * (UINT8_MAX + 1));

  for (size_t i = 0; i <= UINT8_MAX; i++) {
    state[i] = (MTFDecoderStateListEntry){
      .symbol = i,
      .next = i + 1,
    };
  }

  for (size_t i = 0; i < length; i++) {
    output[i] = mtf_decode(state, input[i]);
  }
}