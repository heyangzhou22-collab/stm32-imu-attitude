##############################################################################
# LED_Blink - STM32F103C8T6 (Blue Pill) HAL bare-metal project
# Toolchain: arm-none-eabi-gcc (STM32CubeIDE 13.3)
# Usage: make / make -j8 / make clean
##############################################################################

TARGET        := LED_Blink
BUILD_DIR     := build

# --- sources ---
C_SOURCES     := $(wildcard Core/Src/*.c) \
                 $(filter-out %_template.c,$(wildcard Drivers/STM32F1xx_HAL_Driver/Src/*.c))
ASM_SOURCES   := Drivers/CMSIS/Device/ST/STM32F1xx/Source/Templates/gcc/startup_stm32f103xb.s

# --- include paths ---
C_INCLUDES    := -ICore/Inc \
                 -IDrivers/STM32F1xx_HAL_Driver/Inc \
                 -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy \
                 -IDrivers/CMSIS/Device/ST/STM32F1xx/Include \
                 -IDrivers/CMSIS/Include

# --- defines ---
C_DEFS        := -DUSE_HAL_DRIVER -DSTM32F103xB -DHSE_VALUE=8000000U

# --- mcu flags ---
MCU           := -mcpu=cortex-m3 -mthumb -mfloat-abi=soft

OPT           := -Og -g3
WARN          := -Wall -fmessage-length=0

# Toolchain: prefer the CubeIDE bundled GNU Arm toolchain (absolute path),
# fall back to whatever arm-none-eabi-* is on PATH.
TOOLCHAIN_BIN := D:/STM32/CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.13.3.rel1.win32_1.0.0.202411081344/tools/bin
ifeq ($(wildcard $(TOOLCHAIN_BIN)/arm-none-eabi-gcc.exe),)
CC            := arm-none-eabi-gcc
OBJCOPY       := arm-none-eabi-objcopy
SIZE          := arm-none-eabi-size
else
CC            := $(TOOLCHAIN_BIN)/arm-none-eabi-gcc.exe
OBJCOPY       := $(TOOLCHAIN_BIN)/arm-none-eabi-objcopy.exe
SIZE          := $(TOOLCHAIN_BIN)/arm-none-eabi-size.exe
endif
AS            := $(CC) -x assembler-with-cpp

CFLAGS        := $(MCU) $(C_DEFS) $(C_INCLUDES) $(OPT) $(WARN) -ffunction-sections -fdata-sections
ASFLAGS       := $(MCU) $(OPT) $(WARN)
LDSCRIPT      := STM32F103C8TX_FLASH.ld
LDFLAGS       := $(MCU) -T$(LDSCRIPT) --specs=nano.specs --specs=nosys.specs \
                 -u _printf_float \
                 -Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref -Wl,--gc-sections \
                 -Wl,--print-memory-usage

LDLIBS        := -lm

OBJECTS       := $(addprefix $(BUILD_DIR)/,$(notdir $(C_SOURCES:.c=.o)))
vpath %.c $(sort $(dir $(C_SOURCES)))
OBJECTS       += $(addprefix $(BUILD_DIR)/,$(notdir $(ASM_SOURCES:.s=.o)))
vpath %.s $(sort $(dir $(ASM_SOURCES)))

all: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).hex $(BUILD_DIR)/$(TARGET).bin

$(BUILD_DIR)/%.o: %.c Makefile | $(BUILD_DIR)
	$(CC) -c $(CFLAGS) -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" -o "$@" "$<"

$(BUILD_DIR)/%.o: %.s Makefile | $(BUILD_DIR)
	$(AS) -c $(ASFLAGS) -o "$@" "$<"

$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS) Makefile $(LDSCRIPT)
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@ $(LDLIBS)
	$(SIZE) $@

$(BUILD_DIR)/%.hex: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O ihex $< $@

$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O binary -S $< $@

$(BUILD_DIR):
	mkdir "$(BUILD_DIR)"

clean:
	-cmd /c "if exist $(BUILD_DIR) rmdir /S /Q $(BUILD_DIR)"

-include $(wildcard $(BUILD_DIR)/*.d)

.PHONY: all clean