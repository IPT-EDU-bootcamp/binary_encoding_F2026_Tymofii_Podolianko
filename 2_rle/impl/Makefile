CFLAGS += -std=c23 -Wall
.PHONY: all clean test
all: rle
rle: rle.c
clean:
	$(RM) rle
test: rle
	RLE_PATH='$(realpath rle)' python3 tests/test.py
