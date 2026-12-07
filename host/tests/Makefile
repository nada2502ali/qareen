# Host tests. mbedcrypto is built from the Mbed TLS source in the ESP-IDF tree,
# so the tests exercise the same crypto the firmware links against.
MBED_SRC ?= $(HOME)/esp-idf/components/mbedtls/mbedtls
MBED_BUILD ?= /tmp/mbed-build
MBED_LIB := $(MBED_BUILD)/library/libmbedcrypto.a
CFLAGS := -O1 -g -Wall -Wextra -Wno-unused-parameter -Wvla -Werror -fstack-protector-strong \
          -I../../main -I../../main/core -I$(MBED_BUILD)/include -I$(MBED_SRC)/include

SRC := test_crypto.c ../../main/core/hb_manifest.c ../../main/core/hb_crypto.c ../../main/core/hb_chain.c

mbedcrypto:
	@test -f $(MBED_LIB) || (cmake -S $(MBED_SRC) -B $(MBED_BUILD) -DENABLE_TESTING=Off \
	  -DENABLE_PROGRAMS=Off -DCMAKE_BUILD_TYPE=Release && make -C $(MBED_BUILD) -j8 mbedcrypto)

test: mbedcrypto
	$(CC) $(CFLAGS) $(SRC) $(MBED_LIB) -o test_crypto
	./test_crypto fixtures

clean:
	rm -f test_crypto

.PHONY: test mbedcrypto clean
