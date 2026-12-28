# arbiter-board

Арбитр управления для RC-платформы: выбирает один из трёх источников газа и формирует PWM для ESC левого и правого борта.

| Приоритет | Источник | Протокол |
|---|---|---|
| 1 (main) | Raspberry Pi (интернет) | CRSF, UART 420000 8N1 |
| 2 (sub1) | ELRS, Radiomaster | CRSF, UART 420000 8N1 |
| 3 (sub2) | HotRC | SBUS, UART 100000 8E2, инвертированный |

Выход: PWM 50 Гц, 1000–2000 мкс, STOP = импульс 1500 мкс, два канала (левый и правый борт).

МК: STM32G474VET6 (HAL, STM32CubeIDE). Прошивка через SWD внешним ST-Link.

## Структура

- `docs/arbiter-spec.md` — ТЗ арбитра (главный экземпляр)
- `docs/pinout.md` — распиновка STM32G474VET6 (принята за основу)
- `docs/pi-task-uk.md` — ТЗ на доработку ПЗ Raspberry Pi (укр.)
- `firmware/` — проект STM32CubeIDE; `firmware/core` — переносимое ядро с тестами (см. `firmware/README.md`)
- `hardware/` — требования к плате (`board-requirements.md`), схема и разводка версии 1 (`board-v1/`)
- `tools/` — скрипты для дампов UART и проверки кадров CRSF и SBUS

## Правила

ТЗ ведётся в этом репозитории. Изменения в ТЗ только через коммит.
