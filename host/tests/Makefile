# Host tests. mbedcrypto is built from the Mbed TLS source in the ESP-IDF tree,
# so the tests exercise the same crypto the firmware links against.
MBED_SRC ?= $(HOME)/esp-idf/components/mbedtls/mbedtls
MBED_BUILD ?= /tmp/mbed-build
MBED_LIB := $(MBED_BUILD)/library/libmbedcrypto.a
CFLAGS := -O1 -g -Wall -Wextra -Wno-unused-parameter -Wvla -Werror -fstack-protector-strong \
          -I../../main -I../../components/qareen/src/core -I$(MBED_BUILD)/include -I$(MBED_SRC)/include

SRC := test_crypto.c ../../components/qareen/src/core/hb_manifest.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_boottrust.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_proto.c

mbedcrypto:
	@test -f $(MBED_LIB) || (cmake -S $(MBED_SRC) -B $(MBED_BUILD) -DENABLE_TESTING=Off \
	  -DENABLE_PROGRAMS=Off -DCMAKE_BUILD_TYPE=Release && make -C $(MBED_BUILD) -j8 mbedcrypto)

test: mbedcrypto rsn detect gate
	$(CC) $(CFLAGS) $(SRC) $(MBED_LIB) -o test_crypto
	./test_crypto fixtures

# Sanitizers on: this is the merge gate for the parser contract (fixed buffers,
# checked lengths, no VLA), not a benchmark.
fuzz:
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Wvla -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
	  -I../../components/qareen/src/core fuzz_rsn.c ../../components/qareen/src/core/hb_rsn.c -o fuzz_rsn
	./fuzz_rsn 200000

# The RSN parser is pure C with no dependencies, so it is tested against fixed
# elements instead of only against whatever the air happens to carry.
rsn:
	$(CC) -std=c11 -O1 -Wall -Wextra -Wvla -Werror -I../../components/qareen/src/core test_rsn.c ../../components/qareen/src/core/hb_rsn.c -o test_rsn
	./test_rsn

# The gate is pure C over four facts, so its ordering is tested against fixed
# vectors: the register outranks the image, and the image outranks the scope.
gate:
	$(CC) -std=c11 -O1 -Wall -Wextra -Wvla -Werror -I../../components/qareen/src/core test_gate.c -o test_gate
	./test_gate

# The rule engine is pure C over frames and a clock, so the rules are tested
# against fixed vectors instead of whatever the air happens to carry.
detect:
	$(CC) -std=c11 -O1 -Wall -Wextra -Wvla -Werror -I../../components/qareen/src/core test_detect.c ../../components/qareen/src/core/hb_detect.c -o test_detect
	./test_detect

clean:
	rm -f test_crypto test_rsn fuzz_rsn test_detect test_gate

.PHONY: test mbedcrypto rsn fuzz detect clean
