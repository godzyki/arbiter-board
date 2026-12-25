# Сборка прошивки без IDE: make DEPS=путь/к/deps
# DEPS должен содержать: stm32g4xx_hal_driver, cmsis_device_g4, CMSIS_5 (см. fetch_deps.sh).
DEPS    ?= deps
TOOL    ?= arm-none-eabi-
BUILD   ?= build
TARGET   = $(BUILD)/arbiter

HAL  = $(DEPS)/stm32g4xx_hal_driver
DEV  = $(DEPS)/cmsis_device_g4
CMSIS = $(DEPS)/CMSIS_5/CMSIS/Core/Include

HAL_SRC = hal \
  cortex rcc rcc_ex flash flash_ex pwr pwr_ex gpio dma dma_ex exti tim tim_ex uart uart_ex iwdg
HAL_SRCS = $(foreach m,$(HAL_SRC),$(HAL)/Src/stm32g4xx_hal$(if $(filter hal,$(m)),,_$(m)).c)

SRCS = app/main.c app/port_uart.c app/port_pwm.c app/stm32g4xx_it.c \
       core/arbiter.c core/crsf.c core/sbus.c core/pwm_guard.c \
       $(DEV)/Source/Templates/system_stm32g4xx.c $(HAL_SRCS)
ASRC = $(DEV)/Source/Templates/gcc/startup_stm32g474xx.s

CPU = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
DEF = -DSTM32G474xx -DUSE_HAL_DRIVER
INC = -Iapp -Icore -I$(HAL)/Inc -I$(DEV)/Include -I$(CMSIS)
CFLAGS = $(CPU) $(DEF) $(INC) -Os -g3 -std=gnu11 -ffunction-sections -fdata-sections -Wall -Wextra -MMD -MP
LDFLAGS = $(CPU) -T ld/STM32G474VETx_FLASH.ld --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -Wl,-Map=$(TARGET).map -lc -lm

OBJS = $(addprefix $(BUILD)/,$(SRCS:.c=.o)) $(addprefix $(BUILD)/,$(ASRC:.s=.o))

all: $(TARGET).elf $(TARGET).bin
	$(TOOL)size $(TARGET).elf

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(TOOL)gcc $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	$(TOOL)gcc $(CPU) -x assembler-with-cpp -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(TOOL)gcc $(OBJS) $(LDFLAGS) -o $@

$(TARGET).bin: $(TARGET).elf
	$(TOOL)objcopy -O binary $< $@

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)
.PHONY: all clean
