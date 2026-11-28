DEVKITPRO ?= /opt/devkitpro
LIBOUNCE ?= $(DEVKITPRO)/libounce
include $(LIBOUNCE)/switch2_cpu.mk

TARGET := ns2-lang-tool
BUILD := build
OUT := dist
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIE
CFLAGS := -std=gnu11 -O2 -Wall -Wextra -Werror \
	-Wno-missing-field-initializers -Wno-unused-function -Wno-unused-but-set-variable \
	-ffunction-sections -fdata-sections \
	-D__SWITCH__ -D__SWITCH2__ \
	-Isrc -Ithird_party/kaihen/libkaihen/include -Ithird_party/stb \
	-I$(LIBOUNCE)/include
LDFLAGS := $(ARCH) -specs=$(LIBOUNCE)/switch.specs -Wl,--gc-sections \
	-Wl,-Map,$(BUILD)/$(TARGET).map
LIBS := -L$(LIBOUNCE)/lib -lounce_core -lm
SOURCES := src/main.c src/app.c src/settings.c src/ui.c src/font.c src/debug.c
OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(SOURCES))

all: $(OUT)/$(TARGET).nro

$(BUILD) $(OUT):
	mkdir -p $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-gcc $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/$(TARGET).elf: $(OBJECTS)
	$(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-gcc $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/$(TARGET).nacp: | $(BUILD)
	$(DEVKITPRO)/tools/bin/nacptool --create "NS2 Language Tool" "ns2-lang-tool contributors" "1.0 beta" $@

$(OUT)/$(TARGET).nro: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).nacp assets/icon.jpg | $(OUT)
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(BUILD)/$(TARGET).nacp --icon=assets/icon.jpg
	cd $(OUT) && shasum -a 256 $(TARGET).nro > $(TARGET).nro.sha256

clean:
	rm -rf $(BUILD) $(OUT)

-include $(OBJECTS:.o=.d)
.PHONY: all clean
