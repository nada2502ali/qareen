# Host tests. There is one runner: host/render/Makefile's `tests` target loops over
# the suites runlist.py reports, reads each suite's `// deps:` line, builds it with
# -DHB_HOST_BUILD and runs it. This Makefile used to hand-compile four suites itself,
# and that second path drifted: `make -C host/tests detect` failed with an undefined
# reference to hb_rsn_parse while the runner built and passed the same suite, because
# only the runner reads the deps line. Two build paths for one suite is the same
# defect as two lists (Q84's neighbour, and the eighth hand-written list of the night).
#
# What stays here is what the runner cannot build: the crypto suite links mbedcrypto
# from the ESP-IDF tree, and the RSN fuzzer needs the sanitizers and a runtime budget.
# test_crypto is listed in host/tests/excluded.txt for that reason.

MBED_SRC ?= $(HOME)/esp-idf/components/mbedtls/mbedtls
MBED_BUILD ?= /tmp/mbed-build
MBED_LIB := $(MBED_BUILD)/library/libmbedcrypto.a
CFLAGS := -O1 -g -Wall -Wextra -Wno-unused-parameter -Wvla -Werror -fstack-protector-strong \
          -I../../main -I../../components/qareen/src/core -I$(MBED_BUILD)/include -I$(MBED_SRC)/include

CRYPTO_SRC := test_crypto.c ../../components/qareen/src/core/hb_manifest.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_boottrust.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_proto.c

test:
	$(MAKE) -C ../render tests

mbedcrypto:
	@test -f $(MBED_LIB) || (cmake -S $(MBED_SRC) -B $(MBED_BUILD) -DENABLE_TESTING=Off \
	  -DENABLE_PROGRAMS=Off -DCMAKE_BUILD_TYPE=Release && make -C $(MBED_BUILD) -j8 mbedcrypto)

CRYPTO_LIB_SRC := ../../components/qareen/src/core/hb_manifest.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_boottrust.c

crypto: mbedcrypto
	$(CC) $(CFLAGS) -DHB_HOST_BUILD $(CRYPTO_SRC) stub_log.c $(MBED_LIB) -o test_crypto
	./test_crypto fixtures
	$(CC) $(CFLAGS) -DHB_HOST_BUILD test_signfresh.c stub_log.c $(CRYPTO_LIB_SRC) $(MBED_LIB) -o test_signfresh
	./test_signfresh fixtures

# Sanitizers on: this is the merge gate for the parser contract (fixed buffers,
# checked lengths, no VLA), not a benchmark.
fuzz:
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Wvla -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
	  -I../../components/qareen/src/core fuzz_rsn.c ../../components/qareen/src/core/hb_rsn.c -o fuzz_rsn
	./fuzz_rsn 200000

clean:
	rm -f test_crypto test_signfresh fuzz_rsn

.PHONY: test crypto mbedcrypto fuzz clean
