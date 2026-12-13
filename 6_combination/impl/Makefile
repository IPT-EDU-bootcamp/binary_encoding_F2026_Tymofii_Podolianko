OPTIONS +=
CFLAGS_WARNINGS += -Wall -Wextra \
	 -Wno-old-style-declaration  # GNU GCC vs 6.11.5 C23
CFLAGS_DEFINE_OPTIONS := $(foreach option,$(OPTIONS),-D$(option))
CFLAGS += -std=c23 -D_GNU_SOURCE $(CFLAGS_DEFINE_OPTIONS) $(CFLAGS_WARNINGS)
.PHONY: all clean
all:: libtransforms.a
clean::
	$(RM) -- *.o *.a
libtransforms.a: ARFLAGS := crUs
libtransforms.a: libtransforms.a(\
	tstream.o \
	bwt_transform.o bwt_tstream.o bwt_inverse_tstream.o \
	mtf_transform.o mtf_tstream.o mtf_inverse_tstream.o \
)
