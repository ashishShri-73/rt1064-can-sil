# i.MX RT1064 FlexCAN demo - GNU Make + arm-none-eabi-gcc
#
#   make                    build build/rt1064_flexcan.elf (+ .bin .hex .map)
#   make LOOPBACK=1         FlexCAN internal loopback
#   make CAN_INSTANCE=1     use FLEXCAN1 instead of FLEXCAN2
#   make run                start Renode with the firmware (UART window + CAN log)
#   make test               headless Renode smoke test
#   make clean
#   make V=1                show full command lines

PROJECT      := rt1064_flexcan
BUILD        := build
PREFIX       ?= arm-none-eabi-
RENODE       ?= renode

CAN_INSTANCE ?= 2
LOOPBACK     ?= 0
CORE_CLOCK   ?= 600000000u

CC      := $(PREFIX)gcc
OBJCOPY := $(PREFIX)objcopy
SIZE    := $(PREFIX)size

SRCS := src/startup_MIMXRT1064.c \
        src/main.c \
        src/flexcan.c \
        src/syscalls.c
OBJS := $(SRCS:src/%.c=$(BUILD)/%.o)
DEPS := $(OBJS:.o=.d)
LDSCRIPT := MIMXRT1064_ram.ld

ARCH    := -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard
DEFINES := -DAPP_CAN_INSTANCE=$(CAN_INSTANCE) -DAPP_CAN_LOOPBACK=$(LOOPBACK) \
           -DAPP_CORE_CLOCK_HZ=$(CORE_CLOCK) $(DEFS)
CFLAGS  := $(ARCH) -std=gnu11 -O2 -g3 -Wall -Wextra \
           -ffunction-sections -fdata-sections -Isrc $(DEFINES) $(EXTRA_CFLAGS)
LDFLAGS := $(ARCH) -T $(LDSCRIPT) -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(PROJECT).map \
           -Wl,--print-memory-usage -specs=nano.specs -specs=nosys.specs

ELF := $(BUILD)/$(PROJECT).elf

ifeq ($(V),1)
  Q :=
else
  Q := @
endif

.PHONY: all clean run test size FORCE

all: $(ELF) $(BUILD)/$(PROJECT).bin $(BUILD)/$(PROJECT).hex
	$(Q)$(SIZE) $(ELF)

# Rebuild everything when the compiler flags (e.g. LOOPBACK=1) change
$(BUILD)/.flags: FORCE
	@mkdir -p $(BUILD)
	@echo '$(CC) $(CFLAGS) $(LDFLAGS)' | cmp -s - $@ || echo '$(CC) $(CFLAGS) $(LDFLAGS)' > $@

$(BUILD)/%.o: src/%.c $(BUILD)/.flags
	@echo "  CC      $<"
	$(Q)$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(ELF): $(OBJS) $(LDSCRIPT)
	@echo "  LD      $@"
	$(Q)$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/%.bin: $(ELF)
	$(Q)$(OBJCOPY) -O binary $< $@

$(BUILD)/%.hex: $(ELF)
	$(Q)$(OBJCOPY) -O ihex $< $@

size: $(ELF)
	$(Q)$(SIZE) -A $(ELF)

run: $(ELF)
	RENODE=$(RENODE) renode/run_renode.sh $(ELF)

test: $(ELF)
	RENODE=$(RENODE) tests/renode_smoke_test.sh $(ELF)

clean:
	rm -rf $(BUILD)

-include $(DEPS)
