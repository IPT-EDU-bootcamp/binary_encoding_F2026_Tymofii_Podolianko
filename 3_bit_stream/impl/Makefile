CFLAGS += -std=c23 -D_POSIX_C_SOURCE -Wall -fPIC
.PHONY: all clean test
all:: libbit_stream.a(bit_stream.o) libbit_stream.so
clean::
	$(RM) -- *.a *.o *.so
libbit_stream.a: libbit_stream.a(bit_stream.o)
libbit_stream.so: libbit_stream.a(bit_stream.o)
	$(LD) -shared -o $@ $^
tests: libbit_stream.so
	PYTHONPATH='$(CURDIR)' python3 -m tests
