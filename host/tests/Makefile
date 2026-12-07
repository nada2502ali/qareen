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

# Same defaults as host/render: the vendored tree `make -C host/render vendor` fetches,
# overridable for a machine that already has an ESP-IDF checkout.
MBED_SRC ?= ../../host/vendor/mbedtls
MBED_BUILD ?= /tmp/hb-mbed-$(notdir $(abspath $(MBED_SRC)))
MBED_LIB := $(MBED_BUILD)/library/libmbedcrypto.a
CFLAGS := -O1 -g -Wall -Wextra -Wno-unused-parameter -Wvla -Werror -fstack-protector-strong \
          -I../../main -I../../components/qareen/src/core -I$(MBED_BUILD)/include -I$(MBED_SRC)/include

test:
	$(MAKE) -C ../render tests

mbedcrypto:
	@test -f $(MBED_LIB) || (cmake -S $(MBED_SRC) -B $(MBED_BUILD) -DENABLE_TESTING=Off \
	  -DENABLE_PROGRAMS=Off -DCMAKE_BUILD_TYPE=Release && make -C $(MBED_BUILD) -j8 mbedcrypto)

# The crypto suites are ordinary suites now: they declare `// libs: mbedcrypto` and the
# tests loop in host/render builds them with everything else. This target only makes sure
# the archive exists, so a run without ESP-IDF checked out says SKIP instead of failing.
crypto: mbedcrypto
	$(MAKE) --no-print-directory -C ../render tests

# The operator's tool, and the thing that makes the ALLOW branch of a gated effect
# testable: a token the device's own verifier accepts, signed with the development key
# the tests already use. It is a tool, not a suite, so it has its own target.
token-mint: mbedcrypto
	$(CC) $(CFLAGS) -DHB_HOST_BUILD ../tools/hb-token-mint.c stub_log.c \
	  ../../components/qareen/src/core/hb_crypto.c $(MBED_LIB) -o hb-token-mint

# Sanitizers on: this is the merge gate for the parser contract (fixed buffers,
# checked lengths, no VLA), not a benchmark.
fuzz:
	$(CC) -std=c11 -O1 -g -Wall -Wextra -Wvla -Werror -fsanitize=address,undefined -fno-sanitize-recover=all \
	  -I../../components/qareen/src/core fuzz_rsn.c ../../components/qareen/src/core/hb_rsn.c -o fuzz_rsn
	./fuzz_rsn 200000

clean:
	rm -f hb-token-mint fuzz_rsn

.PHONY: test crypto mbedcrypto token-mint fuzz clean
