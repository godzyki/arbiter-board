#!/bin/sh
# Скачивает библиотеки ST и CMSIS в firmware/deps (в git не попадают).
set -e
cd "$(dirname "$0")"
mkdir -p deps && cd deps
for r in stm32g4xx_hal_driver cmsis_device_g4; do
  [ -d $r ] || git clone --depth 1 https://github.com/STMicroelectronics/$r
done
[ -d CMSIS_5 ] || git clone --depth 1 https://github.com/ARM-software/CMSIS_5
