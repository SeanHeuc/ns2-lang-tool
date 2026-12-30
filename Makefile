DEVKITPRO ?= /opt/devkitpro
LIBOUNCE ?= $(DEVKITPRO)/libounce
include $(LIBOUNCE)/switch2_cpu.mk

TARGET := ns2-lang-tool
PLUGIN := ns2-lang-auto
BUILD := build
OUT := dist
CC := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-gcc
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIE
CFLAGS := -std=gnu11 -O2 -Wall -Wextra -Werror \
	-Wno-missing-field-initializers -Wno-unused-function -Wno-unused-but-set-variable \
	-ffunction-sections -fdata-sections \
	-D__SWITCH__ -D__SWITCH2__ \
	-Isrc -I$(BUILD) -Ithird_party/kaihen/libkaihen/include -Ithird_party/stb \
	-I$(LIBOUNCE)/include
LDFLAGS := $(ARCH) -specs=$(LIBOUNCE)/switch.specs -Wl,--gc-sections \
	-Wl,-Map,$(BUILD)/$(TARGET).map
LIBS := -L$(LIBOUNCE)/lib -lounce_core -lm
SOURCES := src/main.c src/app.c src/settings.c src/ui.c src/font.c src/debug.c src/auto_lang.c
OBJECTS := $(patsubst src/%.c,$(BUILD)/%.o,$(SOURCES))

PLUGIN_BUILD := $(BUILD)/plugin
PLUGIN_NSO := $(PLUGIN_BUILD)/$(PLUGIN).nso
PLUGIN_ELF := $(PLUGIN_BUILD)/$(PLUGIN).elf
PLUGIN_OBJS := $(PLUGIN_BUILD)/main.o
PLUGIN_CFLAGS := -std=gnu11 -O2 -Wall -Wextra -Werror \
	-ffunction-sections -fdata-sections $(ARCH) \
	-D__SWITCH__ -D__SWITCH2__ -Isrc \
	-I$(DEVKITPRO)/portlibs/switch2/include -I$(LIBOUNCE)/include
PLUGIN_LDFLAGS := $(ARCH) -specs=$(LIBOUNCE)/switch.specs -Wl,--gc-sections
PLUGIN_LIBS := -L$(DEVKITPRO)/portlibs/switch2/lib -lkaihen_plugin \
	-L$(LIBOUNCE)/lib -lounce_core -lm

all: $(OUT)/$(TARGET).nro

$(BUILD) $(OUT) $(PLUGIN_BUILD):
	mkdir -p $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/auto_lang.o: $(BUILD)/plugin_nso.h

$(BUILD)/plugin_nso.h: $(PLUGIN_NSO) | $(BUILD)
	python3 -c 'import sys; d=open(sys.argv[1],"rb").read(); h="static const unsigned char kPluginNso[] = {"+",".join(str(b) for b in d)+"};\nstatic const unsigned int kPluginNsoSize = "+str(len(d))+"u;\n"; open(sys.argv[2],"w").write(h)' $(PLUGIN_NSO) $@

$(PLUGIN_BUILD)/main.o: plugin/main.c src/auto_lang_cfg.h | $(PLUGIN_BUILD)
	$(CC) $(PLUGIN_CFLAGS) -MMD -MP -c $< -o $@

$(PLUGIN_ELF): $(PLUGIN_OBJS)
	$(CC) $(PLUGIN_LDFLAGS) $^ $(PLUGIN_LIBS) -o $@

$(PLUGIN_NSO): $(PLUGIN_ELF)
	$(DEVKITPRO)/tools/bin/elf2nso $< $@

$(BUILD)/$(TARGET).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LIBS) -o $@

$(BUILD)/$(TARGET).nacp: | $(BUILD)
	$(DEVKITPRO)/tools/bin/nacptool --create "NS2 Language Tool" "ns2-lang-tool contributors" "1.2.0 beta" $@

$(OUT)/$(TARGET).nro: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).nacp assets/icon.jpg | $(OUT)
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --nacp=$(BUILD)/$(TARGET).nacp --icon=assets/icon.jpg
	cd $(OUT) && shasum -a 256 $(TARGET).nro > $(TARGET).nro.sha256

clean:
	rm -rf $(BUILD) $(OUT)

-include $(OBJECTS:.o=.d)
-include $(PLUGIN_OBJS:.o=.d)
.PHONY: all clean
