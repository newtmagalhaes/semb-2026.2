# Firmware standalone da versao OTIMIZADA (4-ary Top-Down XOR) para medicao no osciloscopio.
# Usa exatamente o mesmo harness (main_osc.c + seed 42 + PA5 + HAL_Delay(20)) do osc_baseline.

TARGET := osc_otimizado
BUILD_DIR := build

ARM_TOOLCHAIN_DIR := $(shell if command -v arm-none-eabi-gcc >/dev/null 2>&1; then dirname "$$(command -v arm-none-eabi-gcc)"; else echo "$(HOME)/.local/opt/arm-none-eabi/bin"; fi)
PREFIX := $(ARM_TOOLCHAIN_DIR)/arm-none-eabi-

CC  := $(PREFIX)gcc
AS  := $(PREFIX)gcc -x assembler-with-cpp
CP  := $(PREFIX)objcopy
SZ  := $(PREFIX)size

OPT ?= -O2
MCU := -mcpu=cortex-m0 -mthumb -mfloat-abi=soft

DEFS := \
	-DDEBUG \
	-DUSE_HAL_DRIVER \
	-DSTM32F030x8

# -I../Inc antes de -I../osc_baseline garante uso de Inc/heap.h (Otimizado) e osc_input_seed42.h
INCLUDES := \
	-I../Inc \
	-I../osc_baseline \
	-I../Drivers/STM32F0xx_HAL_Driver/Inc \
	-I../Drivers/STM32F0xx_HAL_Driver/Inc/Legacy \
	-I../Drivers/CMSIS/Device/ST/STM32F0xx/Include \
	-I../Drivers/CMSIS/Include

CFLAGS := $(MCU) $(OPT) -g3 -std=gnu11 -Wall -ffunction-sections -fdata-sections --specs=nano.specs $(DEFS) $(INCLUDES)
ASFLAGS := $(MCU) -g3 -x assembler-with-cpp -c
LDSCRIPT := ../STM32F030R8TX_FLASH.ld
LDFLAGS := $(MCU) -T$(LDSCRIPT) --specs=nano.specs --specs=nosys.specs \
	-Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref \
	-Wl,--gc-sections -static \
	-Wl,--start-group -lc -lm -Wl,--end-group

HAL_C := $(sort $(wildcard ../Drivers/STM32F0xx_HAL_Driver/Src/*.c))
SYS_C := \
	../Src/stm32f0xx_hal_msp.c \
	../Src/stm32f0xx_it.c \
	../Src/syscalls.c \
	../Src/sysmem.c \
	../Src/system_stm32f0xx.c

OBJECTS := \
	$(BUILD_DIR)/osc/main_osc.o \
	$(BUILD_DIR)/opt/heap.o \
	$(addprefix $(BUILD_DIR)/sys/,$(notdir $(SYS_C:.c=.o))) \
	$(addprefix $(BUILD_DIR)/hal/,$(notdir $(HAL_C:.c=.o))) \
	$(BUILD_DIR)/startup_stm32f030r8tx.o

DEPS := $(OBJECTS:.o=.d)

.PHONY: all size flash clean

all: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).bin
	@$(SZ) --format=berkeley $(BUILD_DIR)/$(TARGET).elf

$(BUILD_DIR)/osc/main_osc.o: ../osc_baseline/main_osc.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -c $(CFLAGS) -MMD -MP -MF"$(@:.o=.d)" $< -o $@

$(BUILD_DIR)/opt/heap.o: ../Src/heap.c ../Inc/heap.h Makefile
	@mkdir -p $(dir $@)
	$(CC) -c $(CFLAGS) -MMD -MP -MF"$(@:.o=.d)" $< -o $@

$(BUILD_DIR)/sys/%.o: ../Src/%.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -c $(CFLAGS) -MMD -MP -MF"$(@:.o=.d)" $< -o $@

$(BUILD_DIR)/hal/%.o: ../Drivers/STM32F0xx_HAL_Driver/Src/%.c Makefile
	@mkdir -p $(dir $@)
	$(CC) -c $(CFLAGS) -MMD -MP -MF"$(@:.o=.d)" $< -o $@

$(BUILD_DIR)/startup_stm32f030r8tx.o: ../Startup/startup_stm32f030r8tx.s Makefile
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS) $(LDSCRIPT) Makefile
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@

$(BUILD_DIR)/$(TARGET).bin: $(BUILD_DIR)/$(TARGET).elf
	$(CP) -O binary -S $< $@

size: $(BUILD_DIR)/$(TARGET).elf
	@$(SZ) --format=berkeley $<
	@$(SZ) -A $<

flash: $(BUILD_DIR)/$(TARGET).elf
	openocd -f interface/stlink.cfg -f target/stm32f0x.cfg -c "program $< verify reset exit"

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
