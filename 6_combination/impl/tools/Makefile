include ../Makefile
VPATH = ..
CFLAGS += -I..
LIBTRANSFORMS.A := ../libtransforms.a
all:: mtf unmtf bwt unbwt
mtf: $(LIBTRANSFORMS.A)
unmtf: $(LIBTRANSFORMS.A)
bwt: $(LIBTRANSFORMS.A)
unbwt: $(LIBTRANSFORMS.A)
clean::
	$(RM) -- mtf unmtf bwt unbwt
