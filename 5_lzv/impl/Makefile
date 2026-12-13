OPTIONS += LZW_VARIABLE_INDEX_WIDTH
LIBBIT_STREAM_PATH := ../../3_bit_stream/impl
CFLAGS_WARNINGS += -Wall -Wextra -Wno-old-style-declaration  # GNU GCC vs 6.11.5 C23
CFLAGS_DEFINE_OPTIONS := $(foreach option,$(OPTIONS),-D$(option))
CFLAGS += -std=c23 -D_GNU_SOURCE $(CFLAGS_DEFINE_OPTIONS) $(CFLAGS_WARNINGS)
LIBTRANSFORMS_PATH := ../../6_combination/impl
LIBRS_PATH := ../../7/impl
.PHONY: all clean test
all:: lzw
clean::
	$(RM) -- lzw *.o
lzw: lzw_dictionary.o lzw_encoder.o lzw_decoder.o rs_stream.o \
	$(LIBBIT_STREAM_PATH)/libbit_stream.a \
	$(LIBTRANSFORMS_PATH)/libtransforms.a \
	$(LIBRS_PATH)/librs255_223.a
$(LIBBIT_STREAM_PATH)/libbit_stream.a:
	$(MAKE) -C $(LIBBIT_STREAM_PATH) $(notdir $@)
$(LIBTRANSFORMS_PATH)/libtransforms.a:
	$(MAKE) -C $(LIBTRANSFORMS_PATH) $(notdir $@)
$(LIBRS_PATH)/librs255_223.a:
	$(MAKE) -C $(LIBRS_PATH) $(notdir $@)
lzw: CFLAGS+=\
	-I$(LIBBIT_STREAM_PATH) \
	-I$(LIBTRANSFORMS_PATH) \
	-I$(LIBRS_PATH)
lzw: LDFLAGS+=-L$(LIBBIT_STREAM_PATH)
lzw: LDLIBS+=\
	-l:$(LIBBIT_STREAM_PATH)/libbit_stream.a \
	-l:$(LIBTRANSFORMS_PATH)/libtransforms.a \
	-l:$(LIBRS_PATH)/librs255_223.a
