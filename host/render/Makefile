LVGL := ../../components/lvgl
SRC_LVGL := $(shell find $(LVGL)/src -name '*.c')
SRC_HB := $(filter-out ../../main/ui/hb_display.c,$(wildcard ../../main/ui/*.c)) $(wildcard ../../main/apps/*.c) \
          ../../main/core/hb_app.c ../../main/core/hb_scope.c ../../main/core/hb_claim.c ../../main/core/hb_claims.c ../../main/core/hb_rsn.c \
          ../../main/hal/hb_hal_host.c
SRC_HOST := stubs.c main_render.c
OBJ := $(patsubst %.c,obj/%.o,$(notdir $(SRC_LVGL) $(SRC_HB) $(SRC_HOST)))
vpath %.c $(shell find $(LVGL)/src -type d) ../../main/ui ../../main/apps ../../main/core ../../main/hal .

CFLAGS := -O1 -g -w -MMD -MP -DHB_HOST_BUILD -DLV_CONF_INCLUDE_SIMPLE \
  -I. -I../port/include -I../../main -I../../main/core -I../../main/net -I../../main/hal -I../../main/ui -I../../main/apps -I$(LVGL)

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
