LVGL := ../../components/lvgl
SRC_LVGL := $(shell find $(LVGL)/src -name '*.c')
SRC_HB := $(filter-out ../../components/qareen/src/ui/hb_display.c,$(wildcard ../../components/qareen/src/ui/*.c)) $(wildcard ../../components/qareen/src/apps/*.c) \
          ../../components/qareen/src/core/hb_log.c ../../components/qareen/src/core/hb_app.c ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_token.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_claim.c ../../components/qareen/src/core/hb_claims.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_caps.c ../../components/qareen/src/core/hb_detect.c \
          ../../components/qareen/interfaces/hb_hal_host.c ../../components/qareen/interfaces/hb_hal_pins.c
SRC_HOST := stubs.c main_render.c
OBJ := $(patsubst %.c,obj/%.o,$(notdir $(SRC_LVGL) $(SRC_HB) $(SRC_HOST)))
vpath %.c $(shell find $(LVGL)/src -type d) ../../components/qareen/src/ui ../../components/qareen/src/apps ../../components/qareen/src/core ../../components/qareen/interfaces .

HOST_INCS := -I. -I../port/include -I../../components/qareen -I../../components/qareen/src/core -I../../components/qareen/src/net -I../../components/qareen/interfaces -I../../components/qareen/src/ui -I../../components/qareen/src/apps -I../../components/qareen/boards -I$(LVGL)
# -w used to hide every warning here, so the host gate could not see a class the
# device build fails on. It is gone: the warnings that appear now are real.
CFLAGS := -O1 -g -MMD -MP -DHB_HOST_BUILD -DLV_CONF_INCLUDE_SIMPLE $(HOST_INCS)

render: $(OBJ)
	$(CC) -o render $(OBJ) -lm

obj/%.o: %.c
	@mkdir -p obj
	$(CC) $(CFLAGS) -c $< -o $@

# Host tests. The gate vectors are pure policy; the token vectors are the format,
# the window and the "not a blanket yes" rule. Run on every push.
tests:
	@mkdir -p /tmp/hb-tests
	$(CC) -O1 -g -Wall -Wextra -DHB_HOST_BUILD -I../../components/qareen -I../../components/qareen/src/core -o /tmp/hb-tests/t-gate ../tests/test_gate.c
	@/tmp/hb-tests/t-gate
	$(CC) -O1 -g -Wall -Wextra -DHB_HOST_BUILD -I../../components/qareen -I../../components/qareen/src/core -o /tmp/hb-tests/t-token ../tests/test_token.c ../../components/qareen/src/core/hb_token.c
	@/tmp/hb-tests/t-token
	$(CC) -O1 -g -Wall -Wextra -DHB_HOST_BUILD -I../../components/qareen -I../../components/qareen/src/core -o /tmp/hb-tests/t-detect ../tests/test_detect.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c
	@/tmp/hb-tests/t-detect
	$(CC) -O1 -g -Wall -Wextra -DHB_HOST_BUILD -I../../components/qareen -I../../components/qareen/src/core -o /tmp/hb-tests/t-rsn ../tests/test_rsn.c ../../components/qareen/src/core/hb_rsn.c
	@/tmp/hb-tests/t-rsn
	$(CC) -O1 -g -Wall -Wextra -DHB_HOST_BUILD -I../port/include -I../../components/qareen -I../../components/qareen/src/core -o /tmp/hb-tests/t-log ../tests/test_log.c ../../components/qareen/src/core/hb_log.c
	@/tmp/hb-tests/t-log
	$(CC) -O1 -g -Wall -Wextra -DHB_HOST_BUILD -I../port/include -I../../components/qareen -I../../components/qareen/src/core -o /tmp/hb-tests/t-lock ../tests/test_lock_backoff.c
	@/tmp/hb-tests/t-lock
	$(CC) -O1 -g -Wall -Wextra -DHB_HOST_BUILD -I../port/include -I../../components/qareen -I../../components/qareen/interfaces -I../../components/qareen/boards -I../../components/qareen/src/core -o /tmp/hb-tests/t-pins ../tests/test_pins.c ../../components/qareen/interfaces/hb_hal_pins.c
	@/tmp/hb-tests/t-pins

claims: render
	./render claims

# The register page is generated, so a hand edit to it is a defect and the check
# is mechanical: regenerate into a scratch file and refuse to pass if the
# committed page differs. This is what keeps "generated rather than written
# twice" a property of the tree instead of a habit.
docs-check: render
	@cp ../../docs/CLAIMS.md /tmp/claims-before.md
	@cp ../../docs/FEATURE-INVENTORY.md /tmp/inventory-before.md
	@./render claims >/dev/null
	@if ! diff -q /tmp/claims-before.md ../../docs/CLAIMS.md >/dev/null; then \
	  echo "docs/CLAIMS.md is stale: run 'make docs'"; \
	  diff /tmp/claims-before.md ../../docs/CLAIMS.md | head -20; \
	  cp /tmp/claims-before.md ../../docs/CLAIMS.md; exit 1; \
	fi
	@if ! diff -q /tmp/inventory-before.md ../../docs/FEATURE-INVENTORY.md >/dev/null; then \
	  echo "docs/FEATURE-INVENTORY.md is stale: run 'make docs'"; \
	  diff /tmp/inventory-before.md ../../docs/FEATURE-INVENTORY.md | head -20; \
	  cp /tmp/inventory-before.md ../../docs/FEATURE-INVENTORY.md; exit 1; \
	fi
	@echo "docs/CLAIMS.md and the inventory's claim counts match the register"

docs: render
	@./render claims

# The whole surface: every scene and every app on every panel. Run before a push
# that touches the UI.
# A buffer that cannot hold what is written into it passes every host gate and
# fails the ESP-IDF build after a push: that is how a 64-byte line holding four
# counts reached main (Q54 fix-up). The device build carries
# -Werror=format-truncation and the host build does not, and the analysis only
# runs where GCC optimises: at -O1 it is silent and -fsyntax-only skips it
# entirely, so this compiles our own sources at -O2 and nothing else changes.
# What the host build compiles, one path per line: check_srcset.py compares this
# against components/qareen/CMakeLists.txt so the gate cannot drift from the
# device build the way hb_sys.c did.
print-src:
	@for f in $(SRC_HB); do echo $$f; done

# Fails when a device source is neither compiled here nor excluded with a reason.
srclist:
	@python3 check_srcset.py

# The launch path itself: launch, relaunch while running, Home, launch again.
# A second timer or a radio Home did not give back fails here.
lifecycle: render
	@set -e; for a in wifi ble csi; do ./render lifecycle $$a | tail -1; done


warn: srclist
	@set -e; n=0; for f in $(SRC_HB); do \
	  cc -O2 -c -o /dev/null -Wformat-truncation=2 -Werror=format-truncation \
	     -DHB_HOST_BUILD -DLV_CONF_INCLUDE_SIMPLE $(HOST_INCS) $$f || { \
	     echo "warn: $$f does not fit -Werror=format-truncation"; exit 1; }; \
	  n=$$((n+1)); \
	done; echo "warn: $$n sources fit their buffers"

# The radio has one owner. A mode change made behind the arbiter's back changes
# the radio under a capture that believes it owns it, which is what hb_netmgr did
# from four call sites (N2). Only components/qareen/interfaces/ may touch the
# driver; everything else asks the arbiter.
radio:
	@bad=$$(grep -rn -E "esp_wifi_(set_mode|start|stop)" ../../components --include=*.c | grep -v "/interfaces/"); \
	if [ -n "$$bad" ]; then \
	  echo "radio: the radio has one owner, and this file is not it:"; echo "$$bad"; exit 1; \
	fi; echo "radio: every Wi-Fi mode change goes through the arbiter"

# A pin belongs to the board. Only the HAL layer may configure or drive one; a
# feature asks for a role and gets a refusal with the holder's name (N1).
pin:
	@bad=$$(grep -rn -E "(^|[^_[:alnum:]])gpio_(config|set_level|get_level)\(" ../../components --include=*.c | grep -v "/interfaces/"); \
	if [ -n "$$bad" ]; then \
	  echo "pin: a pin belongs to the board, and this file is not the board:"; echo "$$bad"; exit 1; \
	fi; echo "pin: no pin is driven outside the HAL"

sweep: render warn radio pin
	@./sweep.sh

clean:
	rm -rf obj render

-include $(OBJ:.o=.d)

# The layout assertions from docs/LAYOUT.md section 5, on every panel we claim
# to support, at 1x. A board whose frame cannot be asserted is a board we cannot
# say anything about.
layout: render
	@for b in t-deck t-watch-s3 t-embed; do \
	  HB_BOARD=$$b ./render >/dev/null 2>&1; \
	  cp /tmp/hb-render/01-launcher.ppm /tmp/lay-$$b.ppm; \
	  cp /tmp/hb-render/01-launcher.layout /tmp/lay-$$b.json; \
	  python3 check_layout.py /tmp/lay-$$b.json /tmp/lay-$$b.ppm || exit 1; \
	done
