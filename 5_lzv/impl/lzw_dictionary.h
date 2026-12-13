#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#define SYMBOL_T uint8_t
#define INDEX_T uint16_t
#define ALPHABET_SIZE sizeof(SYMBOL_T) * 8
#define INVALID_INDEX ((INDEX_T)(-1))
#define DICTIONARY_ALLOC_STEP 4096
#define DICTIONARY_PREFILLED_INDEX_WIDTH 8

typedef SYMBOL_T symbol_t;
typedef INDEX_T index_t;

typedef struct Dictionary
{
  size_t capacity;
  size_t count;
  SYMBOL_T* symbol;
  INDEX_T* previous;
} LZWDictionary;

typedef void
with_phrase_callback(size_t count, symbol_t phrase[count], void* arg);

LZWDictionary
lzw_dict_new();

void
lzw_dict_destroy(LZWDictionary* dictionary);

index_t
lzw_dict_lookup(LZWDictionary* const dictionary,
                const symbol_t sym,
                const index_t prev);

index_t
lzw_dict_add(LZWDictionary* const dictionary,
             const symbol_t sym,
             const index_t prev);
void
lzw_dictionary_with_phrase(LZWDictionary* const dictionary,
                           index_t const phrase,
                           with_phrase_callback callback,
                           void* arg);

index_t
lzw_dictionary_phrase_first(LZWDictionary* const dictionary,
                            index_t const phrase);
