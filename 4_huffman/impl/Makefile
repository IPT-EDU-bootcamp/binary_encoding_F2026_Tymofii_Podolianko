LIBBIT_STREAM_PATH := ../../3_bit_stream/impl
CFLAGS += -std=c23 -Wall -D_GNU_SOURCE

ifdef DEBUG
	CFLAGS += -DDEBUG
endif

ifeq "$(TABLE_ENCODING)" "counters"
	CFLAGS += -DTABLE_ENCODING=1
else ifeq "$(TABLE_ENCODING)" "map"
	CFLAGS += -DTABLE_ENCODING=2
else
$(error "Unknown table encoding")
endif

.PHONY: all clean test
all:: huffman
clean::
	$(RM) huffman
huffman: $(LIBBIT_STREAM_PATH)/libbit_stream.a
$(LIBBIT_STREAM_PATH)/libbit_stream.a:
	$(MAKE) -C $(LIBBIT_STREAM_PATH) libbit_stream.a
huffman: CFLAGS+=-I$(LIBBIT_STREAM_PATH)
huffman: LDFLAGS+=-L$(LIBBIT_STREAM_PATH)
huffman: LDLIBS+=-l:$(LIBBIT_STREAM_PATH)/libbit_stream.a
