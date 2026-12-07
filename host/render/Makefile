LVGL := ../../components/lvgl
SRC_LVGL := $(shell find $(LVGL)/src -name '*.c')
SRC_HB := $(filter-out ../../components/qareen/src/ui/hb_display.c,$(wildcard ../../components/qareen/src/ui/*.c)) $(wildcard ../../components/qareen/src/apps/*.c) \
          ../../components/qareen/src/core/hb_app.c ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_gate.c ../../components/qareen/src/core/hb_token.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_claim.c ../../components/qareen/src/core/hb_claims.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_caps.c ../../components/qareen/src/core/hb_detect.c \
          ../../components/qareen/interfaces/hb_hal_host.c
SRC_HOST := stubs.c main_render.c
OBJ := $(patsubst %.c,obj/%.o,$(notdir $(SRC_LVGL) $(SRC_HB) $(SRC_HOST)))
vpath %.c $(shell find $(LVGL)/src -type d) ../../components/qareen/src/ui ../../components/qareen/src/apps ../../components/qareen/src/core ../../components/qareen/interfaces .

CFLAGS := -O1 -g -w -MMD -MP -DHB_HOST_BUILD -DLV_CONF_INCLUDE_SIMPLE \
  -I. -I../port/include -I../../components/qareen -I../../components/qareen/src/core -I../../components/qareen/src/net -I../../components/qareen/interfaces -I../../components/qareen/src/ui -I../../components/qareen/src/apps -I../../components/qareen/boards -I$(LVGL)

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
sweep: render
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
