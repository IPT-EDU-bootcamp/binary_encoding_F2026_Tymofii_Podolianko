#include "lzw_dictionary.h"
#include "debug.h"
#include <alloca.h>
#include <assert.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

LZWDictionary
lzw_dict_new()
{
  const size_t capacity = DICTIONARY_ALLOC_STEP;
  symbol_t* symbols = calloc(capacity, sizeof(symbol_t));
  assert(symbols);
  index_t* previous = calloc(capacity, sizeof(index_t));
  assert(previous);

  LZWDictionary dictionary = {
    .count = 0,
    .capacity = capacity,
    .symbol = symbols,
    .previous = previous,
  };

  debug_printf("Initialized new dictionary: .count = %lu .capacity = %lu "
               ".symbol = %p .previous = %p; INVALID_INDEX = %lu\n",
               dictionary.count,
               dictionary.capacity,
               dictionary.symbol,
               dictionary.previous,
               (size_t)INVALID_INDEX);

  for (size_t i = 0; i < (1 << sizeof(symbol_t) * 8); i++) {
    lzw_dict_add(&dictionary, (symbol_t)i, INVALID_INDEX);
  }
  return dictionary;
}

void
lzw_dict_destroy(LZWDictionary* dictionary)
{
  assert(dictionary->capacity);
  free(dictionary->previous);
  free(dictionary->symbol);
  dictionary->count = 0;
  dictionary->capacity = 0;
}

index_t
lzw_dict_lookup(LZWDictionary* const dictionary,
                const symbol_t sym,
                const index_t prev)
{
  for (index_t i = 0; i < dictionary->count; i++) {
    if (prev == dictionary->previous[i] && sym == dictionary->symbol[i])
      return i;
  }
  return INVALID_INDEX;
}

index_t
lzw_dict_add(LZWDictionary* const dictionary,
             const symbol_t sym,
             const index_t prev)
{
  const size_t count = dictionary->count;
  const size_t capacity = dictionary->capacity;
  if (!(count < capacity)) {
    const size_t new_capacity =
      capacity + DICTIONARY_ALLOC_STEP; // assume we can't overflow a size_t
    dictionary->symbol = reallocarray(dictionary->symbol,
                                      new_capacity,
                                      sizeof(symbol_t)); // '1
    assert(dictionary->symbol);
    dictionary->previous = reallocarray(dictionary->previous,
                                        new_capacity,
                                        sizeof(index_t)); // '1
    assert(dictionary->previous);
    dictionary->capacity = new_capacity;
  }

  const auto added_idx = dictionary->count;
  dictionary->symbol[added_idx] = sym;
  dictionary->previous[added_idx] = prev;
  dictionary->count += 1;

  debug_printf("%s%lu\n", "Added ", (size_t)added_idx);

  return added_idx;
}

// index_t
void
lzw_dictionary_with_phrase(LZWDictionary* const dictionary,
                           index_t const phrase,
                           with_phrase_callback callback,
                           void* arg)
{
  assert(phrase < dictionary->count);
  size_t count = 1;
  index_t current_entry;

  current_entry = phrase;
  while (INVALID_INDEX != dictionary->previous[current_entry]) {
    current_entry = dictionary->previous[current_entry];
    count += 1;
  }
  debug_printf("With phrase %lu (%lu syms): ", (size_t)phrase, count);

  // const auto first_symbol_entry_index = current_entry;
  symbol_t* buffer = alloca(count * sizeof(symbol_t));

  current_entry = phrase;
  size_t i = count - 1;
  do {
    assert(i < count);
    debug_printf_continue("%c", dictionary->symbol[current_entry]);
    buffer[i] = dictionary->symbol[current_entry];
    current_entry = dictionary->previous[current_entry];
  } while (i-- != 0);
  assert(i == (size_t)-1);
  debug_printf_continue("<-\n");

  callback(count, buffer, arg);
  // return first_symbol_entry_index;
}

index_t
lzw_dictionary_phrase_first(LZWDictionary* const dictionary,
                            index_t const phrase)
{
  assert(phrase < dictionary->count);
  index_t current_entry = phrase;
  while (INVALID_INDEX != dictionary->previous[current_entry]) {
    current_entry = dictionary->previous[current_entry];
  }
  return current_entry;
}
