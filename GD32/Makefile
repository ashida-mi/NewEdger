include build.mk

CC = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy

OPTFLAGS = -O0
CFLAGS = -Wall $(OPTFLAGS) -mcpu=cortex-m4 -mfloat-abi=hard -mfpu=fpv4-sp-d16 -ggdb -ffunction-sections -fdata-sections $(INCLUDES) $(DEFINES) -MMD -MP
LDFLAGS = -Tflash.ld -Wl,--gc-sections -Wl,-Map=map.txt
STARTUP = lib/CMSIS/GD/GD32F4xx/Source/GCC/startup_stm32f429_439xx.o
TARGET = edger.elf
TARGET_HEX = edger.hex
TARGET_BIN = edger.bin

$(TARGET): $(STARTUP) $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) --specs=nosys.specs $^ -o $@
	$(OBJCOPY) -O ihex $(TARGET) $(TARGET_HEX)
	$(OBJCOPY) -O binary $(TARGET) $(TARGET_BIN)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.s
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(STARTUP) $(OBJECTS) $(DEPS) $(TARGET) $(TARGET_HEX) $(TARGET_BIN)

DEPS = $(OBJECTS:.o=.d)
-include $(DEPS)
