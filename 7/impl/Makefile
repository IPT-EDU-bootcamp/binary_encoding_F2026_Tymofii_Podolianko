OPTIONS +=
CFLAGS_WARNINGS += -Wall -Wextra \
	 -Wno-old-style-declaration  # GNU GCC vs 6.11.5 C23
CFLAGS_DEFINE_OPTIONS := $(foreach option,$(OPTIONS),-D$(option))
CFLAGS += -std=c23 -D_GNU_SOURCE $(CFLAGS_DEFINE_OPTIONS) $(CFLAGS_WARNINGS)
.PHONY:: all clean test
all:: librs255_223.a test_rs255_223 rs255_223
clean::
	$(RM) -- *.o librs255_223.a test_rs255_223 rs255_223
test:: test_rs255_223
	./test_rs255_223
librs255_223.a: ARFLAGS := crUs
librs255_223.a: librs255_223.a( \
    alpha_bin_from_pow_extended.o \
    alpha_pow_from_bin.o \
    gf256.o \
    gf256_poly.o \
    rs255_223.o \
    rs255_223_encode.o \
    rs255_223_decode.o \
    rs255_223_verify.o \
    rs_syndrome.o \
    rs_berlekamp_massey.o \
    rs_root_search.o \
    rs_forney.o \
)
test_rs255_223: librs255_223.a
rs255_223: rs255_223_cli.o librs255_223.a
