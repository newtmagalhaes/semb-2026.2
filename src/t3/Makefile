# Makefile para STM32F030R8Tx (NUCLEO-F030R8) - src/t3
# Configurado a partir de src/t3/.cproject (STM32CubeIDE)

TARGET := t3
BUILD_DIR := build

# Toolchain (usa PATH ou ~/.local/opt/arm-none-eabi/bin)
ARM_TOOLCHAIN_DIR := $(shell if command -v arm-none-eabi-gcc >/dev/null 2>&1; then dirname "$$(command -v arm-none-eabi-gcc)"; else echo "$(HOME)/.local/opt/arm-none-eabi/bin"; fi)
PREFIX := $(ARM_TOOLCHAIN_DIR)/arm-none-eabi-

CC      := $(PREFIX)gcc
AS      := $(PREFIX)gcc -x assembler-with-cpp
CP      := $(PREFIX)objcopy
SZ      := $(PREFIX)size
GDB     := $(PREFIX)gdb

# Nivel de otimizacao (Debug padrao = -O0; use make OPT=-Os ou OPT=-O2 para Release/testes)
OPT ?= -O0

MCU := -mcpu=cortex-m0 -mthumb -mfloat-abi=soft

DEFS := \
	-DDEBUG \
	-DUSE_HAL_DRIVER \
	-DSTM32F030x8

INCLUDES := \
	-IInc \
	-IDrivers/STM32F0xx_HAL_Driver/Inc \
	-IDrivers/STM32F0xx_HAL_Driver/Inc/Legacy \
	-IDrivers/CMSIS/Device/ST/STM32F0xx/Include \
	-IDrivers/CMSIS/Include

CFLAGS := $(MCU) $(OPT) -g3 -std=gnu11 -Wall -ffunction-sections -fdata-sections --specs=nano.specs $(DEFS) $(INCLUDES)
ASFLAGS := $(MCU) -g3 -x assembler-with-cpp -c
LDSCRIPT := STM32F030R8TX_FLASH.ld
LDFLAGS := $(MCU) -T$(LDSCRIPT) --specs=nano.specs --specs=nosys.specs \
	-Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref \
	-Wl,--gc-sections -static \
	-Wl,--start-group -lc -lm -Wl,--end-group

C_SOURCES := \
	$(sort $(wildcard Src/*.c)) \
	$(sort $(wildcard Drivers/STM32F0xx_HAL_Driver/Src/*.c))

ASM_SOURCES := \
	Startup/startup_stm32f030r8tx.s

OBJECTS := \
	$(addprefix $(BUILD_DIR)/,$(C_SOURCES:.c=.o)) \
	$(addprefix $(BUILD_DIR)/,$(ASM_SOURCES:.s=.o))

DEPS := $(OBJECTS:.o=.d)

.PHONY: all size flash flash-stlink debug clean

all: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).bin $(BUILD_DIR)/$(TARGET).hex
	@$(SZ) --format=berkeley $(BUILD_DIR)/$(TARGET).elf

$(BUILD_DIR)/%.o: %.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -c $(CFLAGS) -MMD -MP -MF"$(@:.o=.d)" $< -o $@

$(BUILD_DIR)/%.o: %.s Makefile
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS) $(LDSCRIPT) Makefile
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@

$(BUILD_DIR)/$(TARGET).bin: $(BUILD_DIR)/$(TARGET).elf
	$(CP) -O binary -S $< $@

$(BUILD_DIR)/$(TARGET).hex: $(BUILD_DIR)/$(TARGET).elf
	$(CP) -O ihex $< $@

size: $(BUILD_DIR)/$(TARGET).elf
	@$(SZ) --format=berkeley $<
	@$(SZ) -A $<

flash: $(BUILD_DIR)/$(TARGET).elf
	openocd -f interface/stlink.cfg -f target/stm32f0x.cfg -c "program $< verify reset exit"

flash-stlink: $(BUILD_DIR)/$(TARGET).bin
	st-flash --reset write $< 0x08000000

debug: $(BUILD_DIR)/$(TARGET).elf
	openocd -f interface/stlink.cfg -f target/stm32f0x.cfg

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
