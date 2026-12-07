LVGL := ../../components/lvgl
SRC_LVGL := $(shell find $(LVGL)/src -name '*.c')
SRC_HB := $(filter-out ../../components/qareen/src/ui/hb_display.c,$(wildcard ../../components/qareen/src/ui/*.c)) $(wildcard ../../components/qareen/src/apps/*.c) \
          ../../components/qareen/src/core/hb_app.c ../../components/qareen/src/core/hb_scope.c ../../components/qareen/src/core/hb_claim.c ../../components/qareen/src/core/hb_claims.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_caps.c \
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

claims: render
	./render claims

clean:
	rm -rf obj render

-include $(OBJ:.o=.d)
