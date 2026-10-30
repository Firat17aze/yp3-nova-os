# NOVA OS Windows simulator. Build: mingw32-make -C sim  (run from the repo root)
ROOT   := ..
LVGL   := $(ROOT)/third_party/lvgl
OUT    := $(ROOT)/build/sim
CC     := gcc
CFLAGS := -O2 -g -std=gnu11 -Wall -Wno-unused-parameter -DLV_CONF_INCLUDE_SIMPLE -DLV_COLOR_16_SWAP=0 \
          -I$(ROOT)/src -I$(LVGL) -I$(ROOT)/src/ui
CFLAGS += $(EXTRA)
LDLIBS := -lgdi32 -luser32 -lwinmm -mwindows

LV_SRC  := $(wildcard $(LVGL)/src/*/*.c $(LVGL)/src/*/*/*.c $(LVGL)/src/*/*/*/*.c $(LVGL)/src/*/*/*/*/*.c)
LV_OBJ  := $(patsubst $(LVGL)/src/%.c,$(OUT)/lvgl/%.o,$(LV_SRC))

APP_SRC := $(wildcard $(ROOT)/src/core/*.c) $(wildcard $(ROOT)/src/app/*.c) \
           $(wildcard $(ROOT)/src/ui/*.c) $(wildcard $(ROOT)/src/ui/fonts/*.c) $(wildcard *.c)
APP_OBJ := $(foreach s,$(APP_SRC),$(OUT)/app/$(subst /,_,$(subst ../,,$(s:.c=.o))))

all: $(OUT)/NOVA\ OS.exe

$(OUT)/NOVA\ OS.exe: $(OUT)/nova_sim.exe
	cp $< "$@"

$(OUT)/liblvgl.a: $(LV_OBJ)
	ar rcs $@ $^

$(OUT)/lvgl/%.o: $(LVGL)/src/%.c $(ROOT)/src/lv_conf.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

define app_rule
$(OUT)/app/$(subst /,_,$(subst ../,,$(1:.c=.o))): $(1) $(wildcard $(ROOT)/src/*/*.h) $(wildcard *.h)
	@mkdir -p $(OUT)/app
	$(CC) $(CFLAGS) -c $(1) -o $$@
endef
$(foreach s,$(APP_SRC),$(eval $(call app_rule,$(s))))

$(OUT)/nova_sim.exe: $(APP_OBJ) $(OUT)/liblvgl.a
	$(CC) -o $@ $(APP_OBJ) $(OUT)/liblvgl.a $(LDLIBS)

clean:
	rm -rf $(OUT)

.PHONY: all clean
