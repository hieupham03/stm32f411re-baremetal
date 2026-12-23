CC        := arm-none-eabi-gcc
OBJCOPY   := arm-none-eabi-objcopy
SIZE      := arm-none-eabi-size
HOST_CC   := gcc

TARGET    := app
OTA_TGT   := app_ota
BOOT_TGT  := bootloader
BUILD     := build

INCS      := -Iapp/inc -Ibsp/inc -Icore/inc

APP_SRCS  := app/src/main.c \
             app/src/protocol.c \
             app/src/crc32.c \
             bsp/src/bsp.c \
             bsp/src/gpio.c \
             bsp/src/systick.c \
             bsp/src/button.c \
             bsp/src/fault.c \
             bsp/src/uart.c \
             bsp/src/dma.c \
             bsp/src/adc.c \
             bsp/src/profiler.c \
             bsp/src/tim2.c \
             bsp/src/tim1_pwm.c \
             bsp/src/i2c.c \
             bsp/src/oled_ssd1306.c \
             bsp/src/mpu6050.c \
             bsp/src/bme280.c \
             bsp/src/power.c \
             bsp/src/flash.c \
             core/src/startup_stm32f411xe.c \
             core/src/system_stm32f4xx.c

BOOT_SRCS := bootloader/src/main.c \
             app/src/crc32.c \
             bsp/src/gpio.c \
             bsp/src/systick.c \
             bsp/src/button.c \
             bsp/src/uart.c \
             bsp/src/flash.c \
             core/src/startup_stm32f411xe.c \
             core/src/system_stm32f4xx.c

MCU_FLAGS := -mcpu=cortex-m4 \
             -mthumb \
             -mfloat-abi=hard \
             -mfpu=fpv4-sp-d16

CFLAGS    := $(MCU_FLAGS) \
             -g3 \
             -O2 \
             -Wall \
             -Wextra \
             -ffunction-sections \
             -fdata-sections \
             -fno-builtin \
             -fno-tree-loop-distribute-patterns \
             -DSTM32F411xE \
             $(INCS)

ifdef APP_MODE
CFLAGS    += -DAPP_MODE=$(APP_MODE)
endif

LDFLAGS_COMMON := $(MCU_FLAGS) \
                  -nostartfiles \
                  -nostdlib \
                  -Wl,--gc-sections \
                  -Wl,--cref

APP_OBJS  := $(patsubst %.c,$(BUILD)/app/%.o,$(APP_SRCS))
BOOT_OBJS := $(patsubst %.c,$(BUILD)/boot/%.o,$(BOOT_SRCS))

ifeq ($(OS),Windows_NT)
    MKDIR = if not exist "$(subst /,\,$(1))" mkdir "$(subst /,\,$(1))"
    TEST_BIN := $(BUILD)/test_runner.exe
else
    MKDIR = mkdir -p $(1)
    TEST_BIN := $(BUILD)/test_runner
endif

.PHONY: all build ota-app bootloader test flash flash-boot flash-ota size clean

all: build size

build: $(BUILD)/$(TARGET).hex $(BUILD)/$(TARGET).bin

ota-app: $(BUILD)/$(OTA_TGT).hex $(BUILD)/$(OTA_TGT).bin
	@echo "[SIZE] $(BUILD)/$(OTA_TGT).elf"
	@$(SIZE) $(BUILD)/$(OTA_TGT).elf

bootloader: $(BUILD)/$(BOOT_TGT).hex $(BUILD)/$(BOOT_TGT).bin
	@echo "[SIZE] $(BUILD)/$(BOOT_TGT).elf"
	@$(SIZE) $(BUILD)/$(BOOT_TGT).elf

# --- Standalone Application (0x08000000) ---
$(BUILD)/$(TARGET).elf: $(APP_OBJS)
	@echo "[LD] $@"
	@$(CC) $(APP_OBJS) -Tf411re.ld $(LDFLAGS_COMMON) -Wl,-Map=$(BUILD)/$(TARGET).map -lgcc -o $@

# --- OTA Application (0x08004000, Sector 1..6) ---
$(BUILD)/$(OTA_TGT).elf: $(APP_OBJS)
	@echo "[LD] $@"
	@$(CC) $(APP_OBJS) -Tapp_f411.ld $(LDFLAGS_COMMON) -Wl,-Map=$(BUILD)/$(OTA_TGT).map -lgcc -o $@

# --- Custom Bootloader (0x08000000, Sector 0 <= 16 KB) ---
$(BUILD)/$(BOOT_TGT).elf: $(BOOT_OBJS)
	@echo "[LD] $@"
	@$(CC) $(BOOT_OBJS) -Tbootloader/boot_f411.ld $(LDFLAGS_COMMON) -Wl,-Map=$(BUILD)/$(BOOT_TGT).map -lgcc -o $@

%.bin: %.elf
	@echo "[OBJCOPY] $@"
	@$(OBJCOPY) -O binary $< $@

%.hex: %.elf
	@echo "[OBJCOPY] $@"
	@$(OBJCOPY) -O ihex $< $@

$(BUILD)/app/%.o: %.c
	@echo "[CC] $<"
	@$(call MKDIR,$(dir $@))
	@$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/boot/%.o: %.c
	@echo "[CC] $<"
	@$(call MKDIR,$(dir $@))
	@$(CC) $(CFLAGS) -Os -c $< -o $@

# --- Host-PC Unit Tests (Unity-style) ---
test:
	@$(call MKDIR,$(BUILD))
	@echo "[HOST-CC] $(TEST_BIN)"
	@$(HOST_CC) -Wall -Wextra -DHOST_TEST -Iapp/inc -Ibsp/inc -Itests \
		tests/test_main.c app/src/protocol.c app/src/crc32.c -o $(TEST_BIN)
	@echo "[RUN] $(TEST_BIN)"
	@./$(TEST_BIN)

flash: $(BUILD)/$(TARGET).elf
	@echo "[FLASH] $<"
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program $< verify reset exit"

flash-boot: $(BUILD)/$(BOOT_TGT).elf
	@echo "[FLASH-BOOT] $<"
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program $< verify reset exit"

flash-ota: $(BUILD)/$(OTA_TGT).elf
	@echo "[FLASH-OTA] $<"
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program $< verify reset exit"

size: $(BUILD)/$(TARGET).elf
	@echo "[SIZE] $<"
	@$(SIZE) $<

clean:
	@echo "[CLEAN]"
ifeq ($(OS),Windows_NT)
	@if exist "$(subst /,\,$(BUILD))" rmdir /S /Q "$(subst /,\,$(BUILD))"
else
	@rm -rf $(BUILD)
endif
