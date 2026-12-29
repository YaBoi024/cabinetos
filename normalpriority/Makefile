# libcabinetos-normal-priority.so, 32- and 64-bit, in lib/ and lib64/: the
# names ld.so gives "$LIB" for each (normalpriority.c says what it is). The
# one build command, used by CI (.github/workflows/build-frontend.yml) and by
# hand, in the builder container, which has the 32-bit C library for it.
CFLAGS ?= -O2
CFLAGS += -Wall -Wextra
LIBNAME = libcabinetos-normal-priority.so

all: lib/$(LIBNAME) lib64/$(LIBNAME)

lib/$(LIBNAME): normalpriority.c
	mkdir -p lib
	$(CC) -m32 $(CFLAGS) -shared -fPIC -o $@ normalpriority.c

lib64/$(LIBNAME): normalpriority.c
	mkdir -p lib64
	$(CC) -m64 $(CFLAGS) -shared -fPIC -o $@ normalpriority.c

lib/test: test.c
	mkdir -p lib
	$(CC) -m32 $(CFLAGS) -pthread -o $@ test.c

lib64/test: test.c
	mkdir -p lib64
	$(CC) -m64 $(CFLAGS) -pthread -o $@ test.c

# Each build with its own test program, found by "$LIB" as the console names it.
test: all lib/test lib64/test
	for d in lib lib64; do \
	    entry='$(CURDIR)/$$LIB/$(LIBNAME)'; \
	    WANT_ENTRY="$$entry" LD_PRELOAD="$$entry" ./$$d/test || exit 1; \
	done

clean:
	rm -rf lib lib64

.PHONY: all clean test
