# PB626 Linux cleanup — historical checkpoint (PR #37)

This is a historical record, not the current build status. See [Actions](WORKFLOWS.md), [DVFS](DVFS.md) and [hardware qualification](HARDWARE-QUALIFICATION.md) for current procedures.

Ветка: [PR #37](https://github.com/BlackF1re/pb626-linux/pull/37), baseline `91e1eb3`.
Последняя подтверждённая полная успешная сборка до текущих исправлений: [02c6a5c](https://github.com/BlackF1re/pb626-linux/actions/runs/48168440741); [CI](https://github.com/BlackF1re/pb626-linux/actions/runs/48168449673) и [Recovery](https://github.com/BlackF1re/pb626-linux/actions/runs/48168449864) — PASS. Новые изменения требуют новой сборки и аппаратной приёмки.
Практический следующий этап: [пошаговый аппаратный чек-лист (68 сценариев)](HARDWARE-CHECKLIST-RU.md).

## Программная очистка

- Удалены устаревшие скрипты, дублирующие компоненты и неиспользуемые пути.
- Сохранены единые контракты сборки, управления питанием, USB, Wi-Fi, E Ink, FEL/recovery и защиты данных.
- Устранены эвристики OSK для терминалов; Mousepad и LXTerminal прошли реальные AT-SPI тесты на x86 и ARM. Проверены жесты и HID, ожидание HID привязано к дедлайнам.
- Сборка и проверка состава rootfs автоматизированы; расширенный аудит [47897374736](https://github.com/BlackF1re/pb626-linux/actions/runs/47897374736) сохранён. Итоговая расширенная сверка фактического ext4 и внешнего комплекта с baseline остаётся обязательной перед merge.
- Состав пакетов, VTE/X11 PRIMARY, перерисовка интерфейса и настраиваемость прошли программную ревизию и полную ARM-сборку; минимальность состава и физический выигрыш не доказаны. Дальнейшие изменения — по конкретным дефектам, финальному аудиту и измерениям.
- Перенос универсальных изменений в upstream Kaarne отложен владельцем.

## Аппаратные задачи

| Область | Проверка |
| --- | --- |
| Надёжность | Overnight soak; первые отказы MUSB/TPS65185, watchdog/pstore, журнал и recovery |
| Сон и питание | s2idle/deep, RTC, DRAM, зарядка/Bypass, АКБ, светодиод, подсветка, конкуренция операций |
| Сеть/USB | Wi-Fi, SSH, tether, MTP, ACM, HID, hotplug/suspend, реальные configfs/FunctionFS |
| Ввод и UI | XI2, двухпальцевые жесты, курсор HID, OSK, локальные обновления, читаемость |
| E Ink | Waveform/температура, ghosting, DMA, shared DDX, mixed/halo, задержки и потребление |
| Хранилище | FAT/microSD/ext4, штатное выключение, backup/restore, аварийная загрузка |
| Ресурсы | RAM/PSS, CPU, ток и автономность в одинаковой нагрузке; профили ядра и Lima/SPI NOR |

Использовать [аппаратный протокол](HARDWARE-QUALIFICATION.md) и [реестр критериев](PB626_FULL_QUALIFICATION.md). Результаты CI не равны испытаниям железа.

## История

[Исходный подробный реестр задач и доказательств](https://github.com/BlackF1re/pb626-linux/blob/0354746775b1511322db9984da16f86ea6bd4473/docs/CLEANUP-STATUS.md) ·
[Этапы 1–20](https://github.com/BlackF1re/pb626-linux/blob/0354746775b1511322db9984da16f86ea6bd4473/docs/CLEANUP-PLAN.md) · [План](CLEANUP-PLAN.md).
