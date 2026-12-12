################################################################################
# MRS Version: 2.5.0
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../BLE_HID/HAL/MCU.c \
../BLE_HID/HAL/RTC.c \
../BLE_HID/HAL/SLEEP.c 

C_DEPS += \
./BLE_HID/HAL/MCU.d \
./BLE_HID/HAL/RTC.d \
./BLE_HID/HAL/SLEEP.d 

OBJS += \
./BLE_HID/HAL/MCU.o \
./BLE_HID/HAL/RTC.o \
./BLE_HID/HAL/SLEEP.o 

DIR_OBJS += \
./BLE_HID/HAL/*.o \

DIR_DEPS += \
./BLE_HID/HAL/*.d \

DIR_EXPANDS += \
./BLE_HID/HAL/*.234r.expand \


# Each subdirectory must supply rules for building sources it contributes
BLE_HID/HAL/%.o: ../BLE_HID/HAL/%.c
	@	riscv-none-embed-gcc -march=rv32imac -mabi=ilp32 -mcmodel=medany -msmall-data-limit=8 -mno-save-restore -fmax-errors=20 -Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common -g -DDEBUG=1 -I"d:/keyboard/new_V3/FW_V42/StdPeriphDriver/inc" -I"d:/keyboard/new_V3/FW_V42/RVMSIS" -I"d:/keyboard/new_V3/FW_V42/src" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/HAL/include" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/LIB" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/Profile/include" -std=gnu99 -MMD -MP -MF"$(@:%.o=%.d)" -MT"$(@)" -c -o "$@" "$<"

