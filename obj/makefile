################################################################################
# MRS Version: 2.5.0
# Automatically-generated file. Do not edit!
################################################################################
-include ../makefile.init

RM := rm -rf

# All of the sources participating in the build are defined here
-include sources.mk
-include src/subdir.mk
-include StdPeriphDriver/subdir.mk
-include Startup/subdir.mk
-include RVMSIS/subdir.mk
-include BLE_HID/Profile/subdir.mk
-include BLE_HID/HAL/subdir.mk
-include subdir.mk
-include objects.mk

ifneq ($(MAKECMDGOALS),clean)
ifneq ($(strip $(S_DEPS)),)
-include $(S_DEPS)
endif
ifneq ($(strip $(S_UPPER_DEPS)),)
-include $(S_UPPER_DEPS)
endif
ifneq ($(strip $(ASM_DEPS)),)
-include $(ASM_DEPS)
endif
ifneq ($(strip $(ASM_UPPER_DEPS)),)
-include $(ASM_UPPER_DEPS)
endif
ifneq ($(strip $(C_DEPS)),)
-include $(C_DEPS)
endif
endif

-include ../makefile.defs

# Add inputs and outputs from these tool invocations to the build variables 
SECONDARY_FLASH += \
FW_V42.hex \

SECONDARY_LIST += \
FW_V42.lst \

SECONDARY_SIZE += \
FW_V42.siz \


# All Target
all: 
	$(MAKE) --no-print-directory main-build 

main-build: FW_V42.elf secondary-outputs

# Tool invocations
FW_V42.elf: $(OBJS) $(USER_OBJS_ESCAPE)
	@	riscv-none-embed-gcc -march=rv32imac -mabi=ilp32 -mcmodel=medany -msmall-data-limit=8 -mno-save-restore -fmax-errors=20 -Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common -g -T "d:\keyboard\new_V3\FW_V42\Ld\Link.ld" -nostartfiles -Xlinker --gc-sections -L"d:\keyboard\new_V3\FW_V42\StdPeriphDriver" -L"d:\keyboard\new_V3\FW_V42\BLE_HID\LIB" -Xlinker --print-memory-usage -Wl,-Map,"FW_V42.map" --specs=nano.specs --specs=nosys.specs -o "FW_V42.elf" $(OBJS) $(LIBS)
FW_V42.hex: FW_V42.elf
	@	riscv-none-embed-objcopy -O ihex "FW_V42.elf" "FW_V42.hex"
FW_V42.lst: FW_V42.elf
	@	riscv-none-embed-objdump --source --all-headers --demangle --line-numbers --wide "FW_V42.elf" > "FW_V42.lst"
FW_V42.siz: FW_V42.elf
	riscv-none-embed-size --format=berkeley "FW_V42.elf"

# Other Targets
clean:
	-$(RM) $(DIR_OBJS) $(SECONDARY_FLASH)$(SECONDARY_LIST)$(SECONDARY_SIZE) FW_V42.elf
	-$(RM) $(DIR_EXPANDS) $(CALLGRAPH_DOT)
	-$(RM) $(DIR_DEPS)
secondary-outputs: $(SECONDARY_FLASH) $(SECONDARY_LIST) $(SECONDARY_SIZE)

.PHONY: all clean dependents

-include ../makefile.targets