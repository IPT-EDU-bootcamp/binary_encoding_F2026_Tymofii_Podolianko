#include "lzw_decoder.h"
#include "bit_stream.h"
#include "debug.h"
#include "lzw_dictionary.h"
#include <limits.h>

#if LZW_VARIABLE_INDEX_WIDTH
#define DECODER_INITIAL_INDEX_WIDTH DICTIONARY_PREFILLED_INDEX_WIDTH
#else
#define DECODER_INITIAL_INDEX_WIDTH (sizeof(index_t) * CHAR_BIT)
#endif

LZWDecoder
lzw_decoder_new(LZWDecoderConfiguration* const configuration)
{
  return (LZWDecoder){
    .index_width = DECODER_INITIAL_INDEX_WIDTH,
    .dictionary = lzw_dict_new(),
    .previous_phrase = INVALID_INDEX,
    .configuration = *configuration,
  };
}

void
lzw_decoder_destroy(LZWDecoder* const decoder)
{
  lzw_dict_destroy(&decoder->dictionary);
}

typedef struct
{
  LZWDecoderDecodeCallback* callback;
  void* callback_arg;
  bool* callback_return;
} LZWDecoderDDWPCArgument;

inline static void
lzw_decoder_decode_dictionary_with_phrase_callback(size_t count,
                                                   symbol_t phrase[count],
                                                   void* arg_)
{
  LZWDecoderDDWPCArgument* arg = arg_;
  *arg->callback_return = arg->callback(count, phrase, arg->callback_arg);
}

inline static void
lzw_decoder_clear(LZWDecoder* decoder)
{
  decoder->index_width = DECODER_INITIAL_INDEX_WIDTH;
  decoder->dictionary.count = 1 << sizeof(symbol_t) * CHAR_BIT;
  decoder->previous_phrase = INVALID_INDEX;
}

inline static void
lzw_decoder_dictionary_add(LZWDecoder* decoder, symbol_t symbol, index_t prefix)
{
#if LZW_VARIABLE_INDEX_WIDTH
  const index_t added_index =
#endif
    lzw_dict_add(&decoder->dictionary, symbol, prefix);
#if LZW_VARIABLE_INDEX_WIDTH
  if (added_index == ((1 << decoder->index_width) - 1)) {
    decoder->index_width += 1;
    debug_printf(
      "%s%d\n", "Decoder index_width increased to ", decoder->index_width);
  }
#endif
}

bool
lzw_decoder_decode(LZWDecoder* const decoder,
                   struct BitStream* const input_stream,
                   LZWDecoderDecodeCallback callback,
                   void* callback_arg)
{
  bool callback_return = false;
  LZWDecoderDDWPCArgument arg = {
    .callback = callback,
    .callback_arg = callback_arg,
    .callback_return = &callback_return,
  };

  if (decoder->previous_phrase != INVALID_INDEX) {
    goto initialized;
  }

uninitialized:
  index_t phrase = 0;
  {
    size_t const inital_read =
      ReadBitSequence(input_stream, (void*)&phrase, decoder->index_width);
    if (inital_read != decoder->index_width) {
      debug_printf("%s\n", "Could not read enough bits");
      return inital_read != 0; // it's ok if we read 0 here, maybe we had a
                               // clear and the stream ended
    }
  }
  debug_printf("Read %lu / %d\n", (size_t)phrase, decoder->index_width);

  if (!(phrase <= decoder->dictionary.count)) {
    debug_printf("%s%d\n", "Unexpected phrase index ", phrase);
    return true;
  }

  lzw_dictionary_with_phrase(&decoder->dictionary,
                             phrase,
                             lzw_decoder_decode_dictionary_with_phrase_callback,
                             &arg);
  if (*arg.callback_return) {
    debug_printf("%s%d\n", "Callback returned ", *arg.callback_return);
    return true;
  }

  decoder->previous_phrase = phrase;

#if LZW_VARIABLE_INDEX_WIDTH
  decoder->index_width +=
    1; // spacial in this implementation because first code is always 8 bit, and
       // the next is always 9 bit
  debug_printf(
    "%s%d\n", "Decoder index_width increased to ", decoder->index_width);
#endif
  // looks weird but we have to check and clear here, too, for consistency
  if (decoder->dictionary.count >=
      decoder->configuration.dictionary_size_limit) {
    debug_printf("%s\n", "Decoder dictionary cleared");
    lzw_decoder_clear(decoder);
    goto uninitialized;
  }

initialized:
  bool err = false;

  while (!err && (phrase = 0,
                  decoder->index_width ==
                    ReadBitSequence(
                      input_stream, (void*)&phrase, decoder->index_width))) {
    debug_printf("Read %lu / %d\n", (size_t)phrase, decoder->index_width);
    if (!(phrase <= decoder->dictionary.count)) {
      debug_printf("%s%d\n", "Unexpected phrase index ", phrase);
      err = true;
      break;
    }

    if /* phrase in dictionary */ (phrase < decoder->dictionary.count) {
      index_t phrase_first_idx =
        lzw_dictionary_phrase_first(&decoder->dictionary, phrase);
      assert(decoder->previous_phrase != INVALID_INDEX);
      lzw_decoder_dictionary_add(decoder,
                                 decoder->dictionary.symbol[phrase_first_idx],
                                 decoder->previous_phrase);
    } else /* new index */ {
      const auto previous_phrase_first_sym =
        decoder->dictionary.symbol[lzw_dictionary_phrase_first(
          &decoder->dictionary, decoder->previous_phrase)];
      lzw_decoder_dictionary_add(
        decoder, previous_phrase_first_sym, decoder->previous_phrase);
    }

    decoder->previous_phrase = phrase;
    lzw_dictionary_with_phrase(
      &decoder->dictionary,
      phrase,
      lzw_decoder_decode_dictionary_with_phrase_callback,
      &arg);
    if (callback_return) {
      debug_printf("%s\n", "Callback returned error");
      err = true;
      break;
    }

    if (decoder->dictionary.count >=
        decoder->configuration.dictionary_size_limit) {
      debug_printf("%s\n", "Decoder dictionary cleared");
      lzw_decoder_clear(decoder);
      goto uninitialized;
    }
  }

  return err;
}
