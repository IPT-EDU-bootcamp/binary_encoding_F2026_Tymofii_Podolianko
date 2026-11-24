#include "lzw_decoder.h"
#include "bit_stream.h"
#include "debug.h"
#include "lzw_dictionary.h"
#include <limits.h>

LZWDecoder
lzw_decoder_new(LZWDecoderConfiguration* const _)
{
  return (LZWDecoder){
#if LZW_VARIABLE_INDEX_WIDTH
    .index_width = 8,
#else
    .index_width = sizeof(index_t) * CHAR_BIT,
#endif
    .dictionary = lzw_dict_new(),
    .previous_phrase = INVALID_INDEX,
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

inline static bool
lzw_decoder_decode_initialized(LZWDecoder* const decoder,
                               struct BitStream* const input_stream,
                               LZWDecoderDecodeCallback callback,
                               void* callback_arg)
{
  bool err = false;
  index_t phrase;
  bool callback_return = false;
  LZWDecoderDDWPCArgument arg = {
    .callback = callback,
    .callback_arg = callback_arg,
    .callback_return = &callback_return,
  };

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
#if LZW_VARIABLE_INDEX_WIDTH
      {
        const index_t added_index =
          lzw_dict_add(&decoder->dictionary,
                       decoder->dictionary.symbol[phrase_first_idx],
                       decoder->previous_phrase);
        if (added_index == ((1 << decoder->index_width) - 1)) {
          decoder->index_width += 1;
          debug_printf("%s%d\n",
                       "Decoder index_width increased to ",
                       decoder->index_width);
        }
      }
#else
      lzw_dict_add(&decoder->dictionary,
                   decoder->dictionary.symbol[phrase_first_idx],
                   decoder->previous_phrase);
#endif
    } else /* new index */ {
      const auto previous_phrase_first_sym =
        decoder->dictionary.symbol[lzw_dictionary_phrase_first(
          &decoder->dictionary, decoder->previous_phrase)];
#if LZW_VARIABLE_INDEX_WIDTH
      {
        const index_t added_index = lzw_dict_add(&decoder->dictionary,
                                                 previous_phrase_first_sym,
                                                 decoder->previous_phrase);
        if (added_index == ((1 << decoder->index_width) - 1)) {
          decoder->index_width += 1;
          debug_printf("%s%d\n",
                       "Decoder index_width increased to ",
                       decoder->index_width);
        }
      }
#else
      lzw_dict_add(&decoder->dictionary,
                   previous_phrase_first_sym,
                   decoder->previous_phrase);
#endif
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
  }

  return err;
}

inline static bool
lzw_decoder_decode_uninitialized(LZWDecoder* const decoder,
                                 struct BitStream* const input_stream,
                                 LZWDecoderDecodeCallback callback,
                                 void* callback_arg)
{
  index_t phrase = 0;
  bool callback_return = false;
  LZWDecoderDDWPCArgument arg = {
    .callback = callback,
    .callback_arg = callback_arg,
    .callback_return = &callback_return,
  };

  if (decoder->index_width !=
      ReadBitSequence(input_stream, (void*)&phrase, decoder->index_width)) {
    debug_printf("%s\n", "Could not read enough bits");
    return true;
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

  return lzw_decoder_decode_initialized(
    decoder, input_stream, callback, callback_arg);
}

bool
lzw_decoder_decode(LZWDecoder* const decoder,
                   struct BitStream* const input_stream,
                   LZWDecoderDecodeCallback callback,
                   void* callback_arg)
{
  return (decoder->previous_phrase == INVALID_INDEX)
           ? lzw_decoder_decode_uninitialized(
               decoder, input_stream, callback, callback_arg)
           : lzw_decoder_decode_initialized(
               decoder, input_stream, callback, callback_arg);
}
