################################################################################
# MRS Version: 2.5.0
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../BLE_HID/Profile/battservice.c \
../BLE_HID/Profile/devinfoservice.c \
../BLE_HID/Profile/hiddev.c \
../BLE_HID/Profile/hidkbdservice.c \
../BLE_HID/Profile/scanparamservice.c 

C_DEPS += \
./BLE_HID/Profile/battservice.d \
./BLE_HID/Profile/devinfoservice.d \
./BLE_HID/Profile/hiddev.d \
./BLE_HID/Profile/hidkbdservice.d \
./BLE_HID/Profile/scanparamservice.d 

OBJS += \
./BLE_HID/Profile/battservice.o \
./BLE_HID/Profile/devinfoservice.o \
./BLE_HID/Profile/hiddev.o \
./BLE_HID/Profile/hidkbdservice.o \
./BLE_HID/Profile/scanparamservice.o 

DIR_OBJS += \
./BLE_HID/Profile/*.o \

DIR_DEPS += \
./BLE_HID/Profile/*.d \

DIR_EXPANDS += \
./BLE_HID/Profile/*.234r.expand \


# Each subdirectory must supply rules for building sources it contributes
BLE_HID/Profile/%.o: ../BLE_HID/Profile/%.c
	@	riscv-none-embed-gcc -march=rv32imac -mabi=ilp32 -mcmodel=medany -msmall-data-limit=8 -mno-save-restore -fmax-errors=20 -Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common -g -DDEBUG=1 -I"d:/keyboard/new_V3/FW_V42/StdPeriphDriver/inc" -I"d:/keyboard/new_V3/FW_V42/RVMSIS" -I"d:/keyboard/new_V3/FW_V42/src" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/HAL/include" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/LIB" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/Profile/include" -std=gnu99 -MMD -MP -MF"$(@:%.o=%.d)" -MT"$(@)" -c -o "$@" "$<"

