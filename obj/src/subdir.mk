################################################################################
# MRS Version: 2.5.0
# Automatically-generated file. Do not edit!
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../src/Adc.c \
../src/AppConfig.c \
../src/BleKbd.c \
../src/Board.c \
../src/Consumer.c \
../src/Debounce.c \
../src/DevMgr.c \
../src/Flash.c \
../src/Hid.c \
../src/Kbd.c \
../src/Keymap.c \
../src/Led.c \
../src/Main.c \
../src/Module.c \
../src/Sleep.c \
../src/Slider.c \
../src/UsbHid.c \
../src/Vial.c 

C_DEPS += \
./src/Adc.d \
./src/AppConfig.d \
./src/BleKbd.d \
./src/Board.d \
./src/Consumer.d \
./src/Debounce.d \
./src/DevMgr.d \
./src/Flash.d \
./src/Hid.d \
./src/Kbd.d \
./src/Keymap.d \
./src/Led.d \
./src/Main.d \
./src/Module.d \
./src/Sleep.d \
./src/Slider.d \
./src/UsbHid.d \
./src/Vial.d 

OBJS += \
./src/Adc.o \
./src/AppConfig.o \
./src/BleKbd.o \
./src/Board.o \
./src/Consumer.o \
./src/Debounce.o \
./src/DevMgr.o \
./src/Flash.o \
./src/Hid.o \
./src/Kbd.o \
./src/Keymap.o \
./src/Led.o \
./src/Main.o \
./src/Module.o \
./src/Sleep.o \
./src/Slider.o \
./src/UsbHid.o \
./src/Vial.o 

DIR_OBJS += \
./src/*.o \

DIR_DEPS += \
./src/*.d \

DIR_EXPANDS += \
./src/*.234r.expand \


# Each subdirectory must supply rules for building sources it contributes
src/%.o: ../src/%.c
	@	riscv-none-embed-gcc -march=rv32imac -mabi=ilp32 -mcmodel=medany -msmall-data-limit=8 -mno-save-restore -fmax-errors=20 -Os -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -fno-common -g -DDEBUG=1 -I"d:/keyboard/new_V3/FW_V42/StdPeriphDriver/inc" -I"d:/keyboard/new_V3/FW_V42/RVMSIS" -I"d:/keyboard/new_V3/FW_V42/src" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/HAL/include" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/LIB" -I"d:/keyboard/new_V3/FW_V42/BLE_HID/Profile/include" -std=gnu99 -MMD -MP -MF"$(@:%.o=%.d)" -MT"$(@)" -c -o "$@" "$<"

