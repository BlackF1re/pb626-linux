# PB626 Plus — полный реестр проверок

База: [`main@72e0740b3326c46feba14482575ce401f3d42564`](https://github.com/BlackF1re/pb626-linux/tree/72e0740b3326c46feba14482575ce401f3d42564), заводская система 5.20.1157, дамп первых 68 MiB eMMC. Целевая плата: поздняя ELAN/eMMC, A13, 256 MiB. [Firmware CI](https://github.com/BlackF1re/pb626-linux/actions/runs/46237774058) — успешная сборка, не HW PASS.

**Назначение:** реестр для агента, 680 строк. H — аппаратная инвентаризация (122); F — реализация и работоспособность (433); S — stock parity/UX (72); T — сквозные сценарии (30); A — аудит полноты (23). ID стабильны; `Fxxx.nn` и аналогичные — самостоятельная детализация родителя, а родитель остаётся интеграционной проверкой. H и F не дубликаты: наличие узла не равно его работоспособности.

## Правила для агента

- `P=YES/?/OTHER` — предварительная оценка наличия узла (подтверждено источниками / неизвестно / другая ревизия); для IP SoC не означает наличие внешнего компонента. `I=YES/PART/NO/?/SCOPE` — предварительная оценка реализации (есть / частично / нет / неизвестно / вне предложенного scope). `I=?` у новых подзадач означает необходимость отдельного аудита, не доказанное отсутствие. Scope согласовать; исключение не равно FAIL.
- `V=TODO/PASS/FAIL/BLOCKED/NA/RETEST` — результат именно данной проверки. Изначально везде TODO, включая scope: агент должен проверить основания исключения. PASS только для фактически проверенного критерия, с типом проверки (`source`, `build`, `model`, `HW`), commit/artifact, board и ссылкой на результат в комментарии. Для аппаратного критерия требуется HW; source/CI/model не заменяют его. Исторический PASS не переносить автоматически. При изменении зависимости — RETEST.
- В комментарии после проверки сохраняй ссылки на доказательства, исходную информацию и краткий результат. Отсутствие доступа к устройству — BLOCKED для физической проверки, а не FAIL. Не менять ID; при новых находках добавлять новые строки. Приоритеты P0–P3 и цель — предварительные, не обязательство реализовать все опциональные функции.
- Сначала инвентаризация, проверка независимого recovery, проверенного полного backup и индивидуальной калибровки. Опасные операции (запись boot-областей, управление rails/PMIC, deep suspend, fault injection, eFuse, ELAN IAP) не выполняются автоматически: отдельный безопасный стенд/план и явное разрешение владельца. Не форсировать неизвестные GPIO, напряжения, зарядные лимиты или автоотключение Wi-Fi; не экспортировать mounted root. Не публиковать приватные идентификаторы, калибровки и дампы. Дамп 68 MiB не является полной копией eMMC.
- Ссылки в комментариях: пути относительно зафиксированной main; `kernel:` — [pinned Megi Linux](https://github.com/Arnavion/linux/tree/facc87117511221bb61410e3f92ad8579697f736); `history:` — [исторический commit e50bc838](https://github.com/BlackF1re/pb626-linux/tree/e50bc838723f81d0d8b2d3c815591d002292370f); `stock` — предоставленный pb626-stock-system.tar.gz, `dump` — pb626-emmc-first68MiB.img; [stock manual](https://support.pocketbook-int.com/fw/626-2/cis/5.20.1157/manual/User_Manual_Touch_Lux_3_RU.pdf). Источники stock/FEX — свидетельства, а не доказательство монтажа. Детализация — предложенные критерии, их статус нужно уточнить по коду и железу.
- Основа: PB626_validation_matrix_main_stock.xlsx (листы Узлы, Функции, Заводские функции, Сценарии, Полнота); все 437 исходных ID сохранены. Дополнительные строки — разбиение составных проверок и уточнение функциональности. Полнота ограничена доступной документацией и предыдущим анализом stock; A-пункты предназначены для поиска пропусков. Не требуется переносить проприетарные сервисы, отсутствующее железо или другие ревизии без отдельного решения.

## Единая таблица

| НАЗВАНИЕ | ПОЯСНЕНИЕ | КОММЕНТАРИЙ | СТАТУС |
|---|---|---|---|
| `H01` Allwinner A13 / Cortex-A8, NEON | ARMv7, одно ядро | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H01.01` Cortex-A8 MMU | Проверить виртуальную память, защиту и стабильность. | Детализация H01; самостоятельная проверка. | P=?; V=TODO |
| `H01.02` NEON | Проверить наличие и корректность SIMD. | Детализация H01; самостоятельная проверка. | P=?; V=TODO |
| `H02` DDR3 256 MiB, x16, 1 rank | DRAMC, MBUS | docs/FACTORY-SUSPEND.md; BT0 LBA16: x16 DDR3, 2048 Mbit, 256 MiB; FEX x8/512 MiB ошибочен. | P=YES; V=TODO |
| `H03` SRAM / BootROM | Внутри SoC | docs/STOCK-BOOT-CHAIN.md | P=YES; V=TODO |
| `H03.01` BootROM | Установить поддерживаемые пути старта и FEL. | Детализация H03; самостоятельная проверка. | P=?; V=TODO |
| `H03.02` SRAM A | Сверить использование загрузчиком. | Детализация H03; самостоятельная проверка. | P=?; V=TODO |
| `H03.03` SRAM C | Сверить владельцев и резервирование. | Детализация H03; самостоятельная проверка. | P=?; V=TODO |
| `H03.04` SRAM D | Проверить выделение для MUSB. | Детализация H03; самостоятельная проверка. | P=?; V=TODO |
| `H04` CCU / PLL / reset | Внутри SoC | docs/KERNEL-POLICY.md | P=YES; V=TODO |
| `H04.01` CCU | Проверить активные clocks и зависимости. | Детализация H04; самостоятельная проверка. | P=?; V=TODO |
| `H04.02` PLL | Проверить режимы CPU/DRAM и восстановление. | Детализация H04; самостоятельная проверка. | P=?; V=TODO |
| `H04.03` Reset controller | Проверить владение reset-линиями. | Детализация H04; самостоятельная проверка. | P=?; V=TODO |
| `H05` IRQ / ENMI / timers / watchdog | Внутри SoC | docs/SUSPEND.md | P=YES; V=TODO |
| `H05.01` INTC | Проверить IRQ delivery и счётчики. | Детализация H05; самостоятельная проверка. | P=?; V=TODO |
| `H05.02` ENMI | Проверить маршрут PMIC wake IRQ. | Детализация H05; самостоятельная проверка. | P=?; V=TODO |
| `H05.03` Watchdog | Проверить reset и остановку после восстановления на стенде. | Детализация H05; самостоятельная проверка. | P=?; V=TODO |
| `H06` PIO / pinctrl / GPIO | Внутри SoC | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H07` DMA / MBUS / CMA | Внутри SoC | docs/BOOT.md | P=YES; V=TODO |
| `H07.01` DMA controller | Проверить DMA-операции и ошибки. | Детализация H07; самостоятельная проверка. | P=?; V=TODO |
| `H07.02` MBUS | Проверить адресную трансляцию DMA. | Детализация H07; самостоятельная проверка. | P=?; V=TODO |
| `H08` Mali GPU | DRM/Lima | docs/KERNEL-POLICY.md | P=YES; V=TODO |
| `H09` Видео-декодер / обычный display engine | SoC; DEBE разделяется с E Ink | docs/KERNEL-POLICY.md | P=YES; V=TODO |
| `H09.01` Video engine | Проверить физический IP и решение об отключении. | Детализация H09; самостоятельная проверка. | P=?; V=TODO |
| `H10` I2C0 / I2C1 / I2C2 | PMIC / RTC, TPS / touch | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H10.01` I2C0 | Сверить AXP209 и шину. | Детализация H10; самостоятельная проверка. | P=?; V=TODO |
| `H10.02` I2C1 | Сверить RTC и TPS65185. | Детализация H10; самостоятельная проверка. | P=?; V=TODO |
| `H10.03` I2C2 | Сверить ELAN и шину. | Детализация H10; самостоятельная проверка. | P=?; V=TODO |
| `H11` UART1 (serial0 → ttyS0) | PG UART1 pins; stdout-path; testpads не установлены | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; UART0 — отдельный отключённый IP, не путать с ttyS0. | P=?; V=TODO |
| `H12` Samsung 8WPD3R eMMC ~7.28 GiB | MMC2 PC6–PC11 | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H13` Слот microSD | MMC0 PF0–PF5; PG0 detect; PE4 power | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H14` Возможная SPI NOR MX25U4033 | SPI2; унаследованный DT | docs/HARDWARE-PROFILE.md; FEX spi_board0 panel_spi; stock Kconfig CONFIG_PANEL_SPI_FLASH=m; модуля в архиве нет. NOR физически не доказана. | P=?; V=TODO |
| `H15` ED060XD4, 758×1024, 16 градаций | TCON0 / DEBE / PD GPIO | docs/EINK.md | P=YES; V=TODO |
| `H15.01` TCON0 | Проверить timings и IRQ scanout. | Детализация H15; самостоятельная проверка. | P=?; V=TODO |
| `H15.02` DEBE | Проверить DMA и эксклюзивное владение E Ink. | Детализация H15; самостоятельная проверка. | P=?; V=TODO |
| `H16` TPS65185, термометр панели | I2C1 0x68; PB10 IRQ, PD18 wake, PD19 VCOM, PE7 enable, PE6 good | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts | P=YES; V=TODO |
| `H16.01` TPS65185 VCOM | Проверить индивидуальную калибровку без изменения напряжения. | Детализация H16; самостоятельная проверка. | P=?; V=TODO |
| `H16.02` TPS65185 VPOS/VNEG | Проверить штатную последовательность питания. | Детализация H16; самостоятельная проверка. | P=?; V=TODO |
| `H16.03` TPS65185 VDD | Проверить питание логики. | Детализация H16; самостоятельная проверка. | P=?; V=TODO |
| `H16.04` TPS65185 PGOOD | Проверить сигнал готовности и отказ. | Детализация H16; самостоятельная проверка. | P=?; V=TODO |
| `H17` Фронтальная подсветка | PWM0 PB2; PB4 enable | docs/HARDWARE-PROFILE.md; FEX BACKLIGHT + stock CONFIG_BACKLIGHT_TPS61161=y; маркировку boost IC проверить. | P=YES; V=TODO |
| `H18` ELAN eKTF2227 | I2C2 0x15; PG11 IRQ; PB3 reset; PE5 active low; 3.3 V; PD27/25/26 mode | board/megi/elan-ektf2227.fragment | P=YES; V=TODO |
| `H19` Left / Right | GPIO PG9/PG10 | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H19.01` Left GPIO PG10 | Проверить физическое событие. | Детализация H19; самостоятельная проверка. | P=?; V=TODO |
| `H19.02` Right GPIO PG9 | Проверить физическое событие. | Детализация H19; самостоятельная проверка. | P=?; V=TODO |
| `H20` Home / Menu | LRADC | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H20.01` Home LRADC | Проверить распознавание клавиши. | Детализация H20; самостоятельная проверка. | P=?; V=TODO |
| `H20.02` Menu LRADC | Проверить распознавание клавиши. | Детализация H20; самостоятельная проверка. | P=?; V=TODO |
| `H21` Power key | AXP209 PEK IRQ | docs/SUSPEND.md | P=YES; V=TODO |
| `H22` Power LED | PE8, active low | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts | P=YES; V=TODO |
| `H23` AXP209 PMIC | I2C0 0x34 | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H23.01` AXP209 PEK | Проверить события кнопки и IRQ. | Детализация H23; самостоятельная проверка. | P=?; V=TODO |
| `H23.02` AXP209 ADC | Проверить доступные измерительные каналы. | Детализация H23; самостоятельная проверка. | P=?; V=TODO |
| `H23.03` AXP209 charger | Проверить обнаружение источника и штатную зарядку. | Детализация H23; самостоятельная проверка. | P=?; V=TODO |
| `H23.04` AXP209 data cache | Проверить сохранение и чтение resume record. | Детализация H23; самостоятельная проверка. | P=?; V=TODO |
| `H24` Li-ion аккумулятор / зарядный тракт | AXP209, battery/USB nodes | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H25` PCF8563 RTC | I2C1 0x51; IRQ не описан | docs/HARDWARE-PROFILE.md; Stock kernel содержит pcf8563_set_alarm и request irq failed; libhwconfig пишет rtc0/wakealarm. IRQ и реальное пробуждение не подтверждены. | P=YES; V=TODO |
| `H26` Realtek RTL8188EU(S) | Внутренний USB, 0bda:8179 | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H27` Внутренние EHCI/OHCI / PHY | Wi-Fi | docs/KERNEL-POLICY.md | P=YES; V=TODO |
| `H27.01` EHCI | Проверить binding, обмен и PM. | Детализация H27; самостоятельная проверка. | P=?; V=TODO |
| `H27.02` OHCI | Проверить binding и PM; оценить фактическое использование. | Детализация H27; самостоятельная проверка. | P=?; V=TODO |
| `H28` Внешний Micro-USB / MUSB / PHY | OTG, VBUS, FEL, gadget | docs/HARDWARE-PROFILE.md | P=YES; V=TODO |
| `H28.01` Micro-USB разъём | Проверить связь с ПК и зарядку. | Детализация H28; самостоятельная проверка. | P=?; V=TODO |
| `H28.02` MUSB | Проверить peripheral role и endpoints. | Детализация H28; самостоятельная проверка. | P=?; V=TODO |
| `H28.03` USB PHY | Проверить питание, VBUS и PM. | Детализация H28; самостоятельная проверка. | P=?; V=TODO |
| `H29` FocalTech FT5X/XC3, Cypress TMA4/XD4 | Другие ревизии, не целевая | docs/HARDWARE-PROFILE.md | P=OTHER; V=TODO |
| `H29.01` FocalTech XC3 | Другой профиль; не переносить ELAN-калибровку. | Детализация H29; самостоятельная проверка. | P=?; V=TODO |
| `H29.02` Cypress XD4 | Другой профиль; отдельный driver/DT. | Детализация H29; самостоятельная проверка. | P=?; V=TODO |
| `H30` Ранний внутренний SD вместо eMMC | MMC2, другая ревизия | docs/HARDWARE-PROFILE.md | P=OTHER; V=TODO |
| `H31` Аудио / микрофон / динамик / jack | Наличие на плате не установлено | scripts/probe-device.sh; Все 5 профилей device_626* в libhwconfig: audio=0; FEX audio_used=0. Не считать наличием аудио общие ALSA ресурсы. | P=?; V=TODO |
| `H31.01` Аудиоразъём | Проверить физическое отсутствие. | Детализация H31; самостоятельная проверка. | P=?; V=TODO |
| `H31.02` Динамик / усилитель | Проверить наличие отдельно от SoC codec. | Детализация H31; самостоятельная проверка. | P=?; V=TODO |
| `H31.03` Микрофон | Проверить физическое наличие. | Детализация H31; самостоятельная проверка. | P=?; V=TODO |
| `H32` Датчики ориентации / освещённости / Hall / крышка | Наличие не установлено | scripts/probe-device.sh; Все 5 профилей device_626*: gyro=0, lightsensor=0, slider=0. Hall отдельно неизвестен. | P=?; V=TODO |
| `H32.01` Датчик Холла / обложки | Установить наличие; не выводить из gyro=0. | Детализация H32; самостоятельная проверка. | P=?; V=TODO |
| `H32.02` Датчик ориентации | Проверить отсутствие на конкретной PCB. | Детализация H32; самостоятельная проверка. | P=?; V=TODO |
| `H33` Bluetooth / иные радиомодули | Наличие не установлено | scripts/probe-device.sh; Все 5 профилей: bluetooth=0, gsm=0. FEX bt_used=0, 3g_used=0; общие scripts не доказательство. | P=?; V=TODO |
| `H33.01` Bluetooth | Проверить отсутствие на конкретной PCB. | Детализация H33; самостоятельная проверка. | P=?; V=TODO |
| `H33.02` GSM | Проверить отсутствие на конкретной PCB. | Детализация H33; самостоятельная проверка. | P=?; V=TODO |
| `H34` Тестовые площадки / JTAG / аппаратный reset | Наличие и доступность неизвестны | docs/HARDWARE-PROFILE.md | P=?; V=TODO |
| `H35` Прочие IP SoC (см. H37–H58) | Сверить A13 dtsi, datasheet и разводку | board/megi/; Групповой ID сохранён для совместимости; отдельные IP перечислены ниже. | P=?; V=TODO |
| `H36` Регуляторы, общие линии AVCC, 3.3/1.8 V и питание DRAM | PMIC + GPIO fixed regulators | board/megi/; Функциональные линии разнесены ниже; DT не заменяет измерение. | P=?; V=TODO |
| `H37` System control / SRAM A,C,D | SRAM D: USB OTG; A: boot/suspend | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Физический IP, не вся функциональность квалифицирована. | P=YES; V=TODO |
| `H38` 24 MHz / 32 kHz oscillators | CCU / clocksource | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Проверка источников и drift. | P=YES; V=TODO |
| `H39` SoC GPADC / RTP / thermal | IIO / CPU thermal | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Не путать с ELAN или TPS65185. | P=YES; V=TODO |
| `H40` SID / eFuse / nvmem | SID, read-only | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Не публиковать уникальные значения; не писать. | P=YES; V=TODO |
| `H41` Security System / crypto engine | sun5i crypto | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Наличие IP не означает включённый драйвер; софт AES отдельно. | P=YES; V=TODO |
| `H42` NAND controller | NFC, disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Внешняя NAND не подтверждена. | P=YES; V=TODO |
| `H43` MMC1 | disabled; SDIO-capable IP | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Разводка не установлена. | P=YES; V=TODO |
| `H44` SPI0 | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Разводка не установлена. | P=YES; V=TODO |
| `H45` SPI1 | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Разводка не установлена. | P=YES; V=TODO |
| `H46` SPI2 controller | disabled; possible NOR | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Отдельно H14 внешняя микросхема. | P=YES; V=TODO |
| `H47` UART0 | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Разводка не установлена. | P=YES; V=TODO |
| `H48` UART2 | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Разводка не установлена. | P=YES; V=TODO |
| `H49` UART3 | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Разводка не установлена. | P=YES; V=TODO |
| `H50` IR RX | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Приёмник на PCB не подтверждён. | P=YES; V=TODO |
| `H51` EMAC + MDIO | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; PHY / разъём не подтверждены. | P=YES; V=TODO |
| `H52` TV encoder | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Выход на PCB не подтверждён. | P=YES; V=TODO |
| `H53` Audio codec | disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Внешняя аудиосхема не подтверждена. | P=YES; V=TODO |
| `H54` Display frontend / scaler | FE0; conventional path disabled | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; DEBE/TCON используется отдельно E Ink. | P=YES; V=TODO |
| `H55` High-speed timer | hstimer | kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi; Отдельно от RTC. | P=YES; V=TODO |
| `H56` Прочие IP вне DTS (I2S/CSI и др.) | Сверить полный datasheet / pinout A13 | kernel:arch/arm/boot/dts/allwinner/sun5i-a13.dtsi; Не утверждать наличие конкретной периферии без datasheet. | P=?; V=TODO |
| `H57` DCDC2 CPU | vdd-cpu 1.0–1.4 V в DTS | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; Ограничения DTS, не измерение. | P=YES; V=TODO |
| `H58` DCDC3 core/PLL | vdd-int-pll 1.2 V | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; always-on в DTS. | P=YES; V=TODO |
| `H59` LDO1 RTC | vdd-rtc | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; Физическая цепь внешнего RTC требует сверки. | P=YES; V=TODO |
| `H60` LDO2 AVCC | 3.0 V, LRADC vref | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; Shared reference; проверить счётчики. | P=YES; V=TODO |
| `H61` LDO3 Wi-Fi | 3.3 V, USB1 VBUS, soft-start | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; Не форсировать rail off. | P=YES; V=TODO |
| `H62` Fixed 1.8 V NOR/CTP | PC15 → PC14 NOR, PC13 CTP | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; Унаследованные линии; ELAN 3.3 V; физика требует проверки. | P=?; V=TODO |
| `H63` Fixed 3.3 V / ELAN | vcc3v3 → PE5, eMMC и другие потребители | board/megi/elan-ektf2227.fragment; Проверить физические ветви, общие потребители. | P=YES; V=TODO |
| `H64` DRAM retention rail / pads | PMIC rail mask; DRAM self-refresh | docs/FACTORY-SUSPEND.md; Factory evidence; новая реализация не квалифицирована. | P=YES; V=TODO |
| `H65` Battery NTC / thermal protection | AXP209; внешний NTC не подтверждён | docs/HARDWARE-PROFILE.md; FEX adc_para относится к отдельному ADC-кандидату; не отождествлять с AXP209 battery NTC. | P=?; V=TODO |
| `H66` USB VBUS detect PG1 | stock работает; fallback peripheral | docs/HARDWARE-PROFILE.md; Отдельная линия, не считать отсутствие DT доказательством поломки. | P=YES; V=TODO |
| `H67` Панельный FPC / drive lines | TCON/DEBE, G/S clocks, PD pins | kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; Наблюдать безопасную парковку. | P=YES; V=TODO |
| `H68` Другие Wi-Fi модули в stock archive | Альтернативные vendor modules | history:docs/DEBIAN-MIGRATION.md; Модули dhd.ko wc121/wc160, 8188eu.ko; профили 626 имеют wifi=8. Физический модуль целевой платы по прошлой инвентаризации RTL8188EU. | P=OTHER; V=TODO |
| `H69` TPS61161-кандидат / boost подсветки | PB2 PWM, PB4 enable; BACKLIGHT.bl_adc_detect=1 | stock : boot/script.bin; boot/linux/bImage IKCONFIG; Драйвер и строки tps61161 в ядре; маркировка IC не подтверждена. | P=?; V=TODO |
| `H70` Аппаратный ID / encrypt (I²C) | FEX encrypt_para: I2C1 0x3d | stock : boot/script.bin; IKCONFIG; CONFIG_ENCRYPT_XRZ и CONFIG_ENCRYPT_IO отключены; не считать доказательством IC. | P=?; V=TODO |
| `H71` Аппаратный ID / encryptnew (GPIO) | FEX encrypt_para_new: PE9/PE10/PE11 | stock : boot/script.bin; IKCONFIG; Альтернативный интерфейс; не активировать без схемы. | P=?; V=TODO |
| `H72` Внешняя цепь ADC / термистор | FEX adc_para: 47 kΩ, 10 kΩ, B=4050 | stock : boot/script.bin; IKCONFIG; CONFIG_SUNXI_ADC не включён; назначение и монтаж не доказаны. | P=?; V=TODO |
| `H73` LTR501 ALS-кандидат | FEX ls_para: ls_used=1; I2C1; адрес/IRQ не заданы | stock : boot/script.bin; SquashFS lib/libhwconfig.so; Все 5 device_626* имеют lightsensor=0; низкий приоритет, не заявлять ALS. | P=?; V=TODO |
| `H74` Внешний OTG ID / VBUS drive | FEX usbc0: PG2 ID, PG12 drive; PG1 detect H66 | stock : boot/script.bin; Конфигурация stock, физическое питание host и проводка неизвестны; production gadget-only. | P=?; V=TODO |
| `H75` Touch FPC flash / IAP | PD26 PoweronFPCFlash; ELAN IAPReset | stock : boot/script.bin; ektf2k_elan.ko; Не подтверждает наличие внешней flash; отдельный путь обслуживания контроллера. | P=?; V=TODO |
| `H76` Аппаратные селекторы ревизии / TP, TF | FEX TP_para PE5/PE6; TF_para PE4 | stock : boot/script.bin; Назначения конфликтуют с другими режимами GPIO; не управлять по FEX вслепую. | P=?; V=TODO |
| `F001` Холодная загрузка SPL → kernel → Debian | Три холодных старта без ПК; правильный build, rootfs и консоль | P0; Обязательное; H03,H02,H04; истор. HW; docs/BOOT.md; Историческая автономная загрузка не доказывает Debian или новый AXP209 SPL; отдельно F098. | I=YES; V=TODO |
| `F002` Новый source-built SPL: холодная загрузка | Повторяемый старт нового SPL; отдельно от исторического BT0 | P0; Обязательное; H03; CI/модель; BT0-uncaged/RESUME.md; Firmware main 46237774058: PASS сборки; HW не установлен. | I=YES; V=TODO |
| `F003` Menu → FEL на новом SPL | Повторный cold Menu/FEL; USB ID и RAM rescue | P0; Обязательное; H03,H20,H28; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F004` Восстановление при неисправном SPL | Независимый проверенный путь, не зависящий от записанного SPL | P0; Обязательное; H03,H28; неактивно / ?; истор. FAIL; docs/HARDWARE-PROFILE.md; Не доказан независимый путь: старый отказ SD boot. Не испытывать повреждение SPL на единственном устройстве. | I=NO; V=TODO |
| `F005` RAM recovery без записи eMMC | Старт recovery, правильный DTB; носитель read-only | P0; Обязательное; H03,H28; истор. HW; docs/BOOT.md | I=YES; V=TODO |
| `F006` Инициализация DDR3 / обнаружение объёма | 256 MiB, тест свободной памяти; без затрагивания занятой RAM | P0; Обязательное; H02; истор. HW; docs/FACTORY-SUSPEND.md; BT0 из дампа подтверждает 256 MiB x16; FEX 512 MiB x8 устарел. | I=YES; V=TODO |
| `F007` CPU ARMv7 / NEON / userspace ABI | ARMhf программы и NEON selftest на устройстве | P1; Базовое; H01; истор. HW; docs/KERNEL-POLICY.md | I=YES; V=TODO |
| `F008` Частоты CPU / governor / OPP | Все разрешённые OPP, latency и стабильность без новых напряжений | P1; Базовое; H04; docs/KERNEL-POLICY.md | I=YES; V=TODO |
| `F009` Clock/reset/regulator dependencies | Сопоставить дерево питания; проверить зависимости при boot и PM | P0; Обязательное; H04,H36; активация ?; board/megi/ | I=PART; V=TODO |
| `F010` IRQ и таймеры / monotonic clock | Таймеры, IRQ counters, задержки, отсутствие IRQ storm | P1; Базовое; H05; docs/SUSPEND.md | I=YES; V=TODO |
| `F011` Watchdog и контролируемое восстановление | Контролируемая проверка reset только с независимым recovery | P0; Обязательное; H05; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F012` GPIO/pinmux и безопасные состояния | Сверить FEX/DT и реальные уровни при boot/sleep/off | P0; Обязательное; H06; активация ?; board/megi/ | I=PART; V=TODO |
| `F013` DMA/MBUS address mapping | Корректный scanout под нагрузкой, нет deferred probe | P0; Обязательное; H07; истор. HW; docs/BOOT.md | I=YES; V=TODO |
| `F014` CMA 32 MiB, фрагментация | Повторные allocations под давлением памяти, CmaFree | P1; Базовое; H07; CI/модель; docs/KERNEL-POLICY.md | I=YES; V=TODO |
| `F015` Lima / GPU acceleration | Опциональное включение, рендеринг, unload, память, PM | P2; Дополнительное; H08; opt-in; docs/KERNEL-POLICY.md | I=PART; V=TODO |
| `F016` VPU / обычный display pipeline | Подтвердить намеренное исключение и отсутствие конфликта с E Ink | P3; Вне текущей цели; H09; scope; docs/KERNEL-POLICY.md | I=SCOPE; V=TODO |
| `F017` I2C0 PMIC: операции драйвера | Штатные чтения через драйвер, отсутствие ошибок шины | P0; Обязательное; H10; истор. HW; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F018` I2C1 RTC и TPS: операции драйверов | Чтение времени и температуры через штатные интерфейсы | P1; Базовое; H10; истор. HW; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F019` I2C2 touch: базовые операции | Touch после idle/suspend, нет ошибок I2C | P1; Базовое; H10; истор. HW; docs/SUSPEND.md; Восстановление шины — отдельный тест, не доказано. | I=YES; V=TODO |
| `F020` UART1 → ttyS0, физическая консоль до ядра | Установить доступность UART и безопасный уровень сигнала | P0; Уточнить; H11,H34; неактивно / ?; kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts | I=?; V=TODO |
| `F021` eMMC обнаружение / read | CID сверять приватно, карта разделов, read-only sampling | P0; Обязательное; H12; истор. HW; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F022` eMMC запись / readback | На тестовом носителе или после verified backup, сравнить хеши | P0; Обязательное; H12; CI/модель; docs/WINDOWS-FLASH.md | I=YES; V=TODO |
| `F023` ext4 root, fsck, ro→rw | Корректный mount и reboot без ошибок ФС | P0; Обязательное; H12; истор. HW; docs/BOOT.md; Исторический Linux/Alpine; systemd на e50bc838 отдельно. | I=YES; V=TODO |
| `F024` Backup user/boot0/boot1, EXT_CSD | Полный verified dump и соответствие CID, без публикации данных | P0; Обязательное; H12; CI/модель; docs/FLASH-KIT.md | I=YES; V=TODO |
| `F025` Differential restore / прерванный транспорт | Восстановление после контролируемого обрыва USB; сверка блоков | P0; Обязательное; H12; CI/модель; docs/WINDOWS-FLASH.md | I=YES; V=TODO |
| `F026` Сохранение заводских разделов / калибровок | Хеши неизменяемых extents до/после установки | P0; Обязательное; H12; CI/модель; docs/FLASH-KIT.md | I=YES; V=TODO |
| `F027` Целостность после suspend/reboot | Контрольные файлы и ФС до/после циклов | P0; Обязательное; H12; активация ?; docs/SUSPEND.md | I=PART; V=TODO |
| `F028` In-place обновление и rollback | Отдельная стратегия обновления без уничтожения user data | P2; Дополнительное; H12; неактивно / ?; docs/RELIABILITY.md | I=NO; V=TODO |
| `F028.01` Обновление kernel/DTB | Проверить совместимость ABI и сохранение данных. | Детализация F028; самостоятельная проверка. | I=?; V=TODO |
| `F028.02` Обновление SPL | Проверить согласованность с paired kernel. | Детализация F028; самостоятельная проверка. | I=?; V=TODO |
| `F028.03` Rollback | Определить и проверить восстановление после неудачного обновления. | Детализация F028; самостоятельная проверка. | I=?; V=TODO |
| `F029` microSD card detect / питание | Опциональный DTB; обнаружение карты без записи | P1; Базовое; H13; opt-in; истор. FAIL; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Экспериментальный SD DTB 12.5 MHz, основной MMC0 disabled. | I=PART; V=TODO |
| `F029.01` microSD detect | Проверить вставку/извлечение и PG0. | Детализация F029; самостоятельная проверка. | I=?; V=TODO |
| `F029.02` microSD power gate | Проверить PE4 и штатную последовательность. | Детализация F029; самостоятельная проверка. | I=?; V=TODO |
| `F030` microSD read/write / eject / hotplug | Только disposable карта; read/write hash, повторные вставки | P1; Базовое; H13; opt-in; истор. FAIL; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Не утверждается, что старый I/O stall исправлен. | I=PART; V=TODO |
| `F030.01` microSD read | Чтение без зависаний, только проверенная карта. | Детализация F030; самостоятельная проверка. | I=?; V=TODO |
| `F030.02` microSD write | Запись и readback на расходной карте. | Детализация F030; самостоятельная проверка. | I=?; V=TODO |
| `F030.03` microSD eject | Unmount и повторное подключение. | Детализация F030; самостоятельная проверка. | I=?; V=TODO |
| `F031` Загрузка / recovery с microSD | Независимый путь восстановления; не считать слот доказательством | P0; Обязательное; H13; неактивно / ?; истор. FAIL; docs/HARDWARE-PROFILE.md | I=NO; V=TODO |
| `F032` SPI NOR: наличие и read-only inventory | Физическое подтверждение; диагностический DTB только после проверки | P2; Уточнить; H14; неактивно / ?; docs/HARDWARE-PROFILE.md; FEX panel_spi и CONFIG_PANEL_SPI_FLASH=m, файла panel_spi.ko в архиве нет; физическое наличие не доказано. | I=?; V=TODO |
| `F033` Калибровка WBF / VCOM | Проверить индивидуальные заводские значения и хеш; не подменять | P0; Обязательное; H15,H16; истор. HW; docs/EINK.md | I=YES; V=TODO |
| `F034` INIT / физическая инициализация | Успешный старт и полная очистка при допустимой температуре | P0; Обязательное; H15; истор. HW; docs/EINK.md | I=YES; V=TODO |
| `F035` DU: монохромные обновления | Тест чёрно-белых переходов, partial updates | P1; Базовое; H15; истор. HW; docs/EINK.md | I=YES; V=TODO |
| `F036` GC16: полное обновление / scrub | Все 16 уровней, same-level очистка и ghosting | P1; Базовое; H15; истор. HW; docs/EINK.md | I=YES; V=TODO |
| `F037` GL16: grayscale partial | Все допустимые переходы, точность и ghosting | P1; Базовое; H15; истор. HW; docs/EINK.md | I=YES; V=TODO |
| `F038` A2: binary fast mode | Только допустимые переходы, визуальная оценка | P1; Базовое; H15; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F039` DU4: четыре уровня | 0/5/10/15 и корректный fallback | P1; Базовое; H15; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F040` Температурные интервалы WBF | Проверка доступных безопасных температур; отказ вне диапазона | P0; Обязательное; H15; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F041` Температурный датчик / ошибки чтения | Сверка показаний; отказ без опасного обновления | P0; Обязательное; H16; docs/RELIABILITY.md | I=YES; V=TODO |
| `F042` VDD / VPOS/VNEG / VCOM sequencing | Измерить последовательность и задержки; не менять напряжения | P0; Обязательное; H16; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F043` Runtime PM / отключение clocks и rails | STREAMOFF → autosuspend; следующий scan без артефактов | P0; Обязательное; H15,H16; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F044` DMA queue 8 buffers / restart | Перезапуск при нагрузке, корректный возврат буферов | P0; Обязательное; H15; истор. HW; docs/RELIABILITY.md | I=YES; V=TODO |
| `F045` Idle DMA release (opt-in) | Повторная аллокация; CmaFree и first-frame latency | P2; Дополнительное; H15; opt-in; CI/модель; docs/RELIABILITY.md | I=YES; V=TODO |
| `F046` X11 capture / dirty regions / 16-bit RGB565 | Сравнение полных и частичных кадров, цвет/серый | P1; Базовое; H15; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; RGB565 default, depth 24 fallback; RELIABILITY.md содержит старую политику. | I=YES; V=TODO |
| `F047` Xorg shared DDX (opt-in) | Реальный Xorg, RandR, restart и latency | P2; Дополнительное; H15; opt-in; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F048` HQ/Shadow / ghosting cleanup | A/B оптика; заводский multi-LUT scheduler не воспроизведён | P2; Дополнительное; H15; opt-in; CI/модель; docs/EINK.md | I=PART; V=TODO |
| `F049` Ротация / координаты / RandR | Все реально доступные ориентации и touch mapping | P2; Дополнительное; H15; активация ?; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=PART; V=TODO |
| `F049.01` Поворот 90° | Проверить изображение, доступность RandR и UI. | Детализация F049; самостоятельная проверка. | I=?; V=TODO |
| `F049.02` Поворот 180° | Проверить изображение, доступность RandR и UI. | Детализация F049; самостоятельная проверка. | I=?; V=TODO |
| `F049.03` Поворот 270° | Проверить изображение, доступность RandR и UI. | Детализация F049; самостоятельная проверка. | I=?; V=TODO |
| `F049.04` Координаты touch при повороте | Проверить все ориентации и края. | Детализация F049; самостоятельная проверка. | I=?; V=TODO |
| `F050` Sleep image / convenience lock | Физический ACK, отсутствие артефактов, unlock | P1; Базовое; H15; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F051` Poweroff image / безопасная парковка | Изображение остаётся; rails off после shutdown | P0; Обязательное; H15; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F052` Подсветка on/off | Off без утечки, повторное включение | P1; Базовое; H17; истор. HW; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F052.01` Фронтальная подсветка выключена | Проверить отсутствие свечения и избыточного тока. | Детализация F052; самостоятельная проверка. | I=?; V=TODO |
| `F053` Подсветка полный диапазон 1–100% | Проверка ступеней, мерцания, потребления и min/max | P1; Базовое; H17; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Stock TPS61161 driver; тип физического boost IC требует проверки. | I=YES; V=TODO |
| `F053.01` Фронтальная подсветка минимум | Проверить порог и мерцание. | Детализация F053; самостоятельная проверка. | I=?; V=TODO |
| `F053.02` Фронтальная подсветка максимум | Проверить стабильность и ток. | Детализация F053; самостоятельная проверка. | I=?; V=TODO |
| `F054` Сохранение яркости / восстановление после сна | Restart, sleep, shutdown без перезаписи сохранённого уровня | P1; Базовое; H17; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F054.01` Сохранение яркости после reboot | Проверить восстановление last nonzero и on/off. | Детализация F054; самостоятельная проверка. | I=?; V=TODO |
| `F054.02` Сохранение яркости после sleep | Проверить восстановление без вспышки. | Детализация F054; самостоятельная проверка. | I=?; V=TODO |
| `F055` Touch probe / reset / power | Повторные cold boot; правильный eKTF2227 handshake | P1; Базовое; H18; истор. HW; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F056` Touch координаты / края / жесты | Сетка точек, удержание и release; возможности multitouch уточнить | P1; Базовое; H18; активация ?; истор. HW; docs/HARDWARE-PROFILE.md | I=PART; V=TODO |
| `F056.01` Одиночное касание | Проверить нажатие, движение, отпускание. | Детализация F056; самостоятельная проверка. | I=?; V=TODO |
| `F056.02` Два касания | Проверить tracking и отсутствие залипания. | Детализация F056; самостоятельная проверка. | I=?; V=TODO |
| `F056.03` Pinch-to-zoom | Проверить в выбранной читалке. | Детализация F056; самостоятельная проверка. | I=?; V=TODO |
| `F056.04` Точность touch по краям | Проверить сетку координат. | Детализация F056; самостоятельная проверка. | I=?; V=TODO |
| `F057` Touch suspend/resume | Контакт удерживается до сна; нет залипания; reset после wake | P0; Обязательное; H18; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F058` Touch hotplug / ошибка и восстановление | Проверка bounded timeout и fallback; динамический hotplug отсутствует | P2; Дополнительное; H18; активация ?; docs/RELIABILITY.md; Отложенная регистрация и pointer fallback есть; live dynamic hotplug не реализован. | I=PART; V=TODO |
| `F059` Left / Right GPIO key events | Одиночные, удержание и повтор, evtest | P1; Базовое; H19; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F060` Home / Menu LRADC key events | Все клавиши без перепутывания; одновременные и переходные события | P1; Базовое; H20; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F061` LRADC suspend/resume | Сброс cached key, повторная работа после сна | P1; Базовое; H20; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F062` Короткие / длинные / двойные действия | Все кнопки и назначения; нет ложного double | P1; Базовое; H19,H20; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F063` Power key short / long / emergency hold | Короткое действие, удержание; штатный emergency отдельно | P0; Обязательное; H21; активация ?; docs/SUSPEND.md; Hardware emergency hold не изменён; не считать его проверенным. | I=PART; V=TODO |
| `F063.01` Power короткое нажатие | Проверить выбранную политику lock/sleep/off. | Детализация F063; самостоятельная проверка. | I=?; V=TODO |
| `F063.02` Power длительное нажатие | Проверить штатное действие. | Детализация F063; самостоятельная проверка. | I=?; V=TODO |
| `F063.03` Power аппаратный emergency hold | Проверить на безопасном стенде без активной записи. | Детализация F063; самостоятельная проверка. | I=?; V=TODO |
| `F064` Power key wake / защита от немедленного повторного сна | Удержание при wake и повторные циклы | P0; Обязательное; H21; HW gate; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F065` LED штатный GPIO / пользовательское управление | Состояния idle, activity, shutdown и resume | P1; Базовое; H22; docs/SUSPEND.md | I=YES; V=TODO |
| `F066` SPL LED startup / ошибки Морзе | Оптически проверить последовательности и отсутствие влияния на FEL | P2; Дополнительное; H22; CI/модель; docs/BOOTLOADER-ERRORS.md; Active-low PE8, hooks интегрированы; 4/7 reserved, 1 не гарантирует достижимый caller. | I=YES; V=TODO |
| `F067` Battery capacity / voltage / current | Сравнить при заряде/разряде с эталоном; единицы и знак | P1; Базовое; H23,H24; истор. HW; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F067.01` Battery voltage | Сверить с безопасным внешним измерением. | Детализация F067; самостоятельная проверка. | I=?; V=TODO |
| `F067.02` Battery current | Проверить знак и единицы заряд/разряд. | Детализация F067; самостоятельная проверка. | I=?; V=TODO |
| `F067.03` Battery percentage | Проверить правдоподобие и стабильность. | Детализация F067; самостоятельная проверка. | I=?; V=TODO |
| `F068` Заряд от USB ПК / адаптера | Измерить ток, заряд, нагрев; штатные параметры PMIC | P0; Обязательное; H24; активация ?; docs/CHARGING.md | I=PART; V=TODO |
| `F068.01` Зарядка от ПК | Проверить определение источника и ограничения. | Детализация F068; самостоятельная проверка. | I=?; V=TODO |
| `F068.02` Зарядка от адаптера | Проверить определение источника и ограничения. | Детализация F068; самостоятельная проверка. | I=?; V=TODO |
| `F069` Charge termination / 100% / reconnect | Нормальное завершение и повторное подключение; без форсирования батареи | P0; Обязательное; H24; активация ?; docs/CHARGING.md | I=PART; V=TODO |
| `F069.01` Завершение зарядки | Проверить штатное прекращение заряда. | Детализация F069; самостоятельная проверка. | I=?; V=TODO |
| `F069.02` Возобновление зарядки | Проверить штатный гистерезис без форсирования. | Детализация F069; самостоятельная проверка. | I=?; V=TODO |
| `F070` Low battery warning | Порог, неизвестная телеметрия, без лишнего демона | P1; Базовое; H24; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F071` Critical battery orderly shutdown | Безопасная имитация порога; на железе без глубокого разряда | P0; Обязательное; H24; CI/модель; docs/RELIABILITY.md | I=YES; V=TODO |
| `F072` Boot source: button vs cable | Холодный старт от кнопки/кабеля, кабель уже подключён | P0; Обязательное; H23; CI/модель; docs/CHARGING.md | I=YES; V=TODO |
| `F073` Charger-only boot (opt-in) | Переход в normal target по кнопке; unplug / reconnect | P1; Базовое; H23; opt-in; CI/модель; docs/CHARGING.md | I=YES; V=TODO |
| `F074` Poweroff физическое отключение | Проверить отключение/потребление и повторный старт | P0; Обязательное; H23; docs/CHARGING.md | I=YES; V=TODO |
| `F075` Reboot и reboot при зарядке | Перезапуск без зависаний и ошибочного charge mode | P0; Обязательное; H23; docs/CHARGING.md | I=YES; V=TODO |
| `F076` PCF8563: RTC read/set / время после отключения | Сверка времени после reboot и полного отключения | P1; Базовое; H25; CI/модель; docs/RTC.md; ABI восстановлен: dev/sysfs/proc, HCTOSYS/SYSTOHC rtc0; физика неизвестна. | I=YES; V=TODO |
| `F076.01` RTC read | Проверить чтение времени PCF8563. | Детализация F076; самостоятельная проверка. | I=?; V=TODO |
| `F076.02` RTC write | Проверить установку от достоверного времени. | Детализация F076; самостоятельная проверка. | I=?; V=TODO |
| `F077` RTC alarm / timed wake | Установить физический IRQ и корректную интеграцию; не заявлять wake | P2; Дополнительное; H25; неактивно / ?; docs/RTC.md; Stock libhwconfig device_set_wakealarm @0x5d44 очищает rtc0/wakealarm и пишет +seconds; pcf8563 alarm symbols в ядре. Не доказано, что IRQ разведён. | I=NO; V=TODO |
| `F077.01` RTC alarm | Проверить наличие интерфейса и реального IRQ. | Детализация F077; самостоятельная проверка. | I=?; V=TODO |
| `F077.02` RTC relative timer | Проверить способность заводского и нового драйвера. | Детализация F077; самостоятельная проверка. | I=?; V=TODO |
| `F077.03` RTC wake из сна | Проверить только после установления разводки. | Детализация F077; самостоятельная проверка. | I=?; V=TODO |
| `F077.04` RTC cold wake | Проверить возможность старта из off, если позволяет плата. | Детализация F077; самостоятельная проверка. | I=?; V=TODO |
| `F078` Wi-Fi firmware / enumeration | wlan0, корректный firmware, нет USB ошибок | P1; Базовое; H26,H27; истор. HW; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F079` Wi-Fi scan / rfkill / on-off | Scan, repeated enable/disable | P1; Базовое; H26; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F079.01` Wi-Fi scan | Проверить обнаружение доступных сетей. | Детализация F079; самостоятельная проверка. | I=?; V=TODO |
| `F079.02` Wi-Fi rfkill | Проверить off/on и фактический radio state. | Детализация F079; самостоятельная проверка. | I=?; V=TODO |
| `F080` WPA2 association / DHCP / DNS | Сеть, reconnect, IPv4/IPv6; приватные данные не публиковать | P1; Базовое; H26; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F080.01` Wi-Fi WPA2 | Проверить association и повторное подключение. | Детализация F080; самостоятельная проверка. | I=?; V=TODO |
| `F080.02` Wi-Fi DHCP | Проверить выдачу адреса. | Детализация F080; самостоятельная проверка. | I=?; V=TODO |
| `F080.03` Wi-Fi DNS | Проверить разрешение имён. | Детализация F080; самостоятельная проверка. | I=?; V=TODO |
| `F081` Длительные передачи / throughput | Ping, TCP download, reconnect без потери данных | P1; Базовое; H26; docs/HARDWARE-QUALIFICATION.md | I=YES; V=TODO |
| `F082` Wi-Fi системный suspend/resume | Rebind, iwd reassociate, стабильность соединения | P1; Базовое; H26; активация ?; docs/SUSPEND.md | I=PART; V=TODO |
| `F082.01` Wi-Fi driver suspend | Проверить реальный переход или documented rebind. | Детализация F082; самостоятельная проверка. | I=?; V=TODO |
| `F082.02` Wi-Fi driver resume | Проверить восстановление firmware, URB и соединения. | Детализация F082; самостоятельная проверка. | I=?; V=TODO |
| `F083` Wi-Fi LPS/IPS / USB autosuspend | Реальные PM callbacks и поддержка firmware; не форсировать | P2; Дополнительное; H26; неактивно / ?; docs/SUSPEND.md; Нет callbacks и SUPPORTS_PS; LPS/IPS stock — не доказательство USB runtime autosuspend. | I=NO; V=TODO |
| `F083.01` Wi-Fi LPS | Проверить реализацию power save при association. | Детализация F083; самостоятельная проверка. | I=?; V=TODO |
| `F083.02` Wi-Fi IPS | Проверить power save без association. | Детализация F083; самостоятельная проверка. | I=?; V=TODO |
| `F083.03` mac80211 power saving | Проверить driver capability и фактическую работу. | Детализация F083; самостоятельная проверка. | I=?; V=TODO |
| `F083.04` USB autosuspend радио | Проверить callbacks и стабильность; не форсировать. | Детализация F083; самостоятельная проверка. | I=?; V=TODO |
| `F084` USB MUSB gadget / ACM login | Авторизованный login, unplug/replug, независимость от desktop | P0; Обязательное; H28; истор. HW; docs/HARDWARE-PROFILE.md | I=YES; V=TODO |
| `F085` Windows NCM recovery | Win11, реальный driver binding, transfer / reconnect | P0; Обязательное; H28; CI/модель; docs/WINDOWS-FLASH.md | I=YES; V=TODO |
| `F086` Windows RNDIS recovery | Win10, реальный transport, recovery identity | P0; Обязательное; H28; CI/модель; docs/WINDOWS-FLASH.md | I=YES; V=TODO |
| `F087` USB VBUS / charger detection | Проверить кабель, разные источники, suspend/resume | P0; Обязательное; H28; активация ?; docs/HARDWARE-PROFILE.md | I=PART; V=TODO |
| `F087.01` VBUS detect PG1 | Сверить физический сигнал и драйверную политику. | Детализация F087; самостоятельная проверка. | I=?; V=TODO |
| `F088` USB host / OTG external role | Уточнить аппаратную разводку и scope; штатный DT peripheral-only | P3; Вне текущей цели; H28; scope; docs/KERNEL-POLICY.md; FEX usbc0 OTG ID PG2 / VBUS drive PG12; production периферийный режим; разводка и электрическое питание host неизвестны. | I=SCOPE; V=TODO |
| `F089` USB Mass Storage / MTP для файлов | Определить требование; безопасный обмен без двойного mount | P2; Дополнительное; H28; неактивно / ?; docs/USB-TETHERING.md; MSC намеренно выключен; нельзя экспортировать смонтированный ext4. MTP/безопасный файловый интерфейс не реализован. | I=NO; V=TODO |
| `F089.01` USB Mass Storage | Только отдельный безопасный unmounted volume; решение scope. | Детализация F089; самостоятельная проверка. | I=?; V=TODO |
| `F089.02` USB MTP | Проверить наличие/пригодность файлового обмена; альтернативный путь. | Детализация F089; самостоятельная проверка. | I=?; V=TODO |
| `F090` USB runtime PM / PHY | Отсоединение, reconnect, idle и зарядка | P1; Базовое; H28; docs/SUSPEND.md | I=YES; V=TODO |
| `F091` Working idle WFI / tickless | CPU idle counters, IRQ rate и ток при одинаковой нагрузке | P1; Базовое; H01,H23; docs/SUSPEND.md | I=YES; V=TODO |
| `F092` s2idle, freezer и device PM | PM test stages и реальные циклы после recovery gate | P0; Обязательное; H01,H15,H23; HW gate; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F093` Deep suspend / DRAM self-refresh | Сохранённые RAM signatures, rail cut и resume; независимое recovery | P0; Обязательное; H02,H03,H23; HW gate; CI/модель; BT0-uncaged/RESUME.md; Новый AXP209 cache ABI вместо RTC GP. Полный физический цикл не доказан. | I=YES; V=TODO |
| `F094` Deep abort / stale metadata / watchdog | Контролируемые отказные сценарии только с recovery | P0; Обязательное; H02,H03,H05; HW gate; CI/модель; BT0-uncaged/RESUME.md; Проверки one-shot, CRC, exact address, pad retention, watchdog; разнесены ниже. | I=YES; V=TODO |
| `F095` Периферия после deep resume | Все узлы после циклов: MMC, экран, ввод, RTC, Wi-Fi, USB | P0; Обязательное; H12,H13,H15,H18,H25,H26,H28; HW gate; docs/SUSPEND.md | I=PART; V=TODO |
| `F095.01` eMMC после deep | Проверить I/O и целостность. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.02` Экран после deep | Проверить первый кадр и rails. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.03` Touch после deep | Проверить IRQ и координаты. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.04` Кнопки после deep | Проверить GPIO и LRADC. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.05` Wi-Fi после deep | Проверить связь и transfer. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.06` USB после deep | Проверить gadget enumeration. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.07` RTC после deep | Проверить время и монотонность системных часов. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.08` Подсветка после deep | Проверить saved state. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.09` LED после deep | Проверить saved state. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F095.10` Battery telemetry после deep | Проверить voltage/current/status. | Детализация F095; самостоятельная проверка. | I=?; V=TODO |
| `F096` Автоматический сон / inhibitors | Проверка зарядки, активной сети, inhibited job; opt-in | P1; Базовое; H23; HW gate; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F097` Hibernate / hybrid sleep | Зафиксировать отказ от функции; zram volatile | P3; Вне текущей цели; H23; scope; docs/SUSPEND.md | I=SCOPE; V=TODO |
| `F098` Debian 13 boot / systemd / APT | Нормальный boot, service graph, package install/update | P1; Базовое; H01; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Нативный Debian — активная сборка; Alpine исторический. Не считать CI физическим тестом. | I=YES; V=TODO |
| `F098.01` systemd PID1 | Проверить загрузку, target и failed units. | Детализация F098; самостоятельная проверка. | I=?; V=TODO |
| `F098.02` udev | Проверить события, nodes и ownership. | Детализация F098; самостоятельная проверка. | I=?; V=TODO |
| `F098.03` APT/dpkg | Проверить подписанные пакеты, зависимости и ownership. | Детализация F098; самостоятельная проверка. | I=?; V=TODO |
| `F099` Zram / MGLRU / OOM | PSS, PSI, mm_stat, устойчивость при память-нагрузке | P1; Базовое; H01,H02; CI/модель; docs/KERNEL-POLICY.md | I=YES; V=TODO |
| `F099.01` MGLRU | Проверить enabled state и reclaim. | Детализация F099; самостоятельная проверка. | I=?; V=TODO |
| `F099.02` OOM handling | Проверить controlled memory pressure и восстановление. | Детализация F099; самостоятельная проверка. | I=?; V=TODO |
| `F100` Xorg/Matchbox / клавиатура / desktop | Открытие окон, ввод, restart, независимость USB | P1; Базовое; H01,H15; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Xorg/Matchbox + singleton keyboard в новой ветке; см. отдельные проверки. | I=YES; V=TODO |
| `F101` Чтение PDF/EPUB / навигация | Набор реальных документов; форматы и скорость/память | P1; Базовое; H01,H15; активация ?; scripts/build-debian-base.sh; MuPDF в runtime; EPUB/форматы и полноценный reader UX отдельно. | I=PART; V=TODO |
| `F102` Пользователи / privilege / SSH | Reader unprivileged, root login, helper allowlist, optional SSH | P1; Базовое; H01; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F102.01` Графический пользователь reader | Проверить непривилегированный запуск. | Детализация F102; самостоятельная проверка. | I=?; V=TODO |
| `F102.02` doas allowlist | Проверить разрешённые и отклонённые запросы. | Детализация F102; самостоятельная проверка. | I=?; V=TODO |
| `F102.03` SSH key authentication | Проверить опциональный сервер и запрет root/password. | Детализация F102; самостоятельная проверка. | I=?; V=TODO |
| `F103` Диагностика / логи / воспроизводимость | Сохранить build ID, dmesg, metrics, точный тестовый сценарий | P1; Базовое; H01; CI/модель; docs/HARDWARE-QUALIFICATION.md | I=YES; V=TODO |
| `F104` Crash persistence / pstore | Определить резерв памяти и собрать crash logs | P2; Дополнительное; H01; неактивно / ?; docs/RELIABILITY.md; Проверить поддержку и выделение безопасной persistent RAM; не вводить произвольный адрес. | I=NO; V=TODO |
| `F104.01` pstore backend | Проверить безопасное резервирование и поддержку. | Детализация F104; самостоятельная проверка. | I=?; V=TODO |
| `F104.02` Чтение crash log после reboot | Проверить на безопасном стенде. | Детализация F104; самостоятельная проверка. | I=?; V=TODO |
| `F105` Другие ревизии Touch Lux 3 | Отдельные inventory и qualification, не переносить калибровку | P3; Вне текущей цели; H29,H30; scope; docs/HARDWARE-PROFILE.md; Только отдельная ревизия, не переносить PASS. | I=SCOPE; V=TODO |
| `F106` Неучтённые узлы и функции | Закрыть все пробелы через независимые источники и PCB | P1; Уточнить; H31,H32,H33,H34,H35; неактивно / ?; scripts/probe-device.sh | I=?; V=TODO |
| `F107` Проверка заголовка / CRC payload SPL | В модели неверный заголовок/CRC не передаёт управление; на железе только безопасный стенд. | P0; Обязательное; H03,H12; CI/модель; docs/BOOTLOADER-ERRORS.md; Не повреждать штатную копию. | I=YES; V=TODO |
| `F108` Приоритет Menu/FEL над resume | При вооружённом record Menu приводит к FEL; дальнейшая загрузка безопасна. | P0; Обязательное; H03,H20,H28; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F109` Два стартовых LED импульса → steady | Снять видео холодного старта, отличить штатный сигнал от ошибок. | P1; Базовое; H03,H22; CI/модель; docs/BOOTLOADER-ERRORS.md | I=YES; V=TODO |
| `F110` Morse ошибок DRAM 2/3 и MMC 5/6 | Сверить достижимые ветви в модели; физика только на стенде. | P1; Базовое; H03,H22; CI/модель; docs/BOOTLOADER-ERRORS.md | I=YES; V=TODO |
| `F111` Morse ошибок образа 8–11 | Неверные заголовок/CRC/чтение дают ожидаемый класс без перехода. | P1; Базовое; H03,H22; CI/модель; docs/BOOTLOADER-ERRORS.md | I=YES; V=TODO |
| `F112` Morse ошибок resume 12/13 | Сопоставить LED и PMIC diagnostic; watchdog может оборвать код. | P1; Базовое; H03,H22; HW gate; CI/модель; docs/BOOTLOADER-ERRORS.md | I=YES; V=TODO |
| `F113` Morse 1/4/7: покрытие вызовов | Подтвердить достижимость 1; 4/7 оставить reserved без ложных обещаний. | P2; Дополнительное; H03,H22; активация ?; CI/модель; docs/BOOTLOADER-ERRORS.md | I=PART; V=TODO |
| `F114` Windows installer: preflight / CID / hash | Сверка точной пары артефактов, CID, размеров, калибровок; mismatch отказ. | P0; Обязательное; H03,H12,H28; CI/модель; docs/WINDOWS-FLASH.md | I=YES; V=TODO |
| `F114.01` Installer reject CID mismatch | Проверить отказ на несовпадающем CID в тестовой модели. | Детализация F114; самостоятельная проверка. | I=?; V=TODO |
| `F114.02` Installer reject manifest/hash mismatch | Проверить отказ до записи. | Детализация F114; самостоятельная проверка. | I=?; V=TODO |
| `F115` Установка: rootfs → kernel → BT0 последним | Контроль readback и последовательности; не проверять аварийную запись на единственной книге. | P0; Обязательное; H03,H12; CI/модель; scripts/installer/install-direct.py | I=YES; V=TODO |
| `F115.01` Readback после записи | Проверить совпадение данных каждой области. | Детализация F115; самостоятельная проверка. | I=?; V=TODO |
| `F116` Backup: проверка целостности и restore штатной ОС | Сохранить индивидуальные данные; подтверждённый backup и восстановление на безопасном стенде. | P0; Обязательное; H12,H28; CI/модель; scripts/restore/README.md | I=YES; V=TODO |
| `F116.01` Backup user area | Проверить размер и digest. | Детализация F116; самостоятельная проверка. | I=?; V=TODO |
| `F116.02` Backup eMMC boot0 | Проверить размер и digest. | Детализация F116; самостоятельная проверка. | I=?; V=TODO |
| `F116.03` Backup eMMC boot1 | Проверить размер и digest. | Детализация F116; самостоятельная проверка. | I=?; V=TODO |
| `F116.04` EXT_CSD capture | Проверить сохранение и отсутствие слепого программирования. | Детализация F116; самостоятельная проверка. | I=?; V=TODO |
| `F117` Обновление rootfs / kernel/SPL с сохранением данных | Спроектировать транзакционное обновление/rollback; отдельный от APT путь. | P1; Базовое; H03,H12; неактивно / ?; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Не обязательна копия stock OTA; требуется решение scope. | I=NO; V=TODO |
| `F118` Привязка System.map → exact cpu_resume → SPL | Неверный SHA/адрес/артефакт отвергается; standalone SPL не resume. | P0; Обязательное; H03,H28; HW gate; CI/модель; scripts/pb626-resume-address.py | I=YES; V=TODO |
| `F119` AXP209 cache: запись unarmed payload + readback | Сверить ABI, ошибки TWI приводят к отказу без cut. | P0; Обязательное; H23,H03; HW gate; CI/модель; BT0-uncaged/RESUME.md; 0x04..0x0f; не менять вручную. | I=YES; V=TODO |
| `F120` AXP209 cache: commit byte после context save | Сбой до commit не запускает retained path. | P0; Обязательное; H23,H03; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F121` CRC-8 / точный адрес / DCR / ZQ validation | Модель отвергает corrupted / stale / unpaired payload. | P0; Обязательное; H23,H03; HW gate; CI/модель; BT0-uncaged/RESUME.md; CRC не аутентифицирует RAM. | I=YES; V=TODO |
| `F122` One-shot consume marker + verify | Второе восстановление по тому же record невозможно; I/O fault не скрыт. | P0; Обязательное; H23,H03; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F123` Решение resume до cold PMIC setup | Модель подтверждает порядок; на физике сверить ненарушенные rails. | P0; Обязательное; H23,H03; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F124` PMIC rail cut и сохранение DRAM питания | Измерить ток и retained memory, не полагаться на ACK. | P0; Обязательное; H23,H02,H64; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F125` Pad hold / self-refresh / exit без cold reset | Многократно сохраняются signatures и тот же boot ID. | P0; Обязательное; H02,H03,H64; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F126` DQS training / первые 64 bytes восстановлены | Проверка памяти, отсутствие повреждений, включая обучающую область. | P0; Обязательное; H02,H03; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F127` Resume watchdog / invalid record cold fallback | Модель отказов, независимый recovery; безопасное поведение на стенде. | P0; Обязательное; H03,H05; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F128` Диагностика AXP209 cache 0x05 | Read-only pb626-resume-status; сверка codes 1–21 с фактическим исходом. | P1; Базовое; H23,H03; HW gate; CI/модель; BT0-uncaged/RESUME.md; Код 14 — handoff, не успешный resume. | I=YES; V=TODO |
| `F128.01` Resume diagnostic 14 | Проверить, что handoff не выдаётся за успешный resume. | Детализация F128; самостоятельная проверка. | I=?; V=TODO |
| `F129` Диагностика ошибки cache I/O / missing marker | Различаются ошибки I/O, отсутствующий marker и invalid CRC. | P1; Базовое; H23,H03; CI/модель; BT0-uncaged/RESUME.md; Недоступная диагностика не PASS. | I=YES; V=TODO |
| `F130` Возврат CPU context / CCU / IRQ / SRAM | Тот же boot ID, сохранены задачи, корректные IRQ/таймеры, watchdog stop. | P0; Обязательное; H03,H02,H05; HW gate; CI/модель; BT0-uncaged/RESUME.md | I=YES; V=TODO |
| `F131` Отказ от RTC GP как transport resume | В production используется AXP cache, RTC PCF8563 независим. | P0; Обязательное; H23,H25; HW gate; истор. FAIL; BT0-uncaged/RESUME.md; main docs/SUSPEND.md фиксирует, что прежний RTC-based тест перезагружал устройство вместо resume. | I=YES; V=TODO |
| `F132` Длительный deep sleep / repeated wake | Предлагаемые 20 коротких циклов + ночь; память и storage без ошибок. | P0; Обязательное; H02,H23; HW gate; docs/HARDWARE-QUALIFICATION.md; Порог предложен, не заводская норма. | I=YES; V=TODO |
| `F133` Sleep prepare / ACK / STREAMOFF / restore | Физическая парковка и подтверждённое восстановление, отказ при active/stuck stream. | P0; Обязательное; H15,H16,H17,H18,H19,H20,H21,H22; HW gate; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F134` s2idle wake IRQ / ENMI / PEK edges | Wake от Power, отсутствие storms и повторного suspend. | P0; Обязательное; H21,H23; HW gate; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F135` Suspend во время I/O и сетевого соединения | Активные transfer, USB и eMMC; предсказуемое завершение/отказ. | P0; Обязательное; H26,H28,H12; HW gate; docs/SUSPEND.md | I=PART; V=TODO |
| `F136` Wake при кабеле / unplug / charging | Отдельные переходы, корректная PMIC телеметрия и состояние системы. | P1; Базовое; H23,H24,H21; HW gate; docs/HARDWARE-QUALIFICATION.md | I=PART; V=TODO |
| `F137` Shallow standby platform state | Явное решение scope; не рекламировать неподтверждённый режим. | P3; Вне текущей цели; H05,H23; scope; docs/SUSPEND.md | I=SCOPE; V=TODO |
| `F138` pm_test freezer/devices/platform/processors/core | Все доступные стадии без полного сна проходят, после диагностики pm_test none. | P0; Обязательное; H01,H02; HW gate; docs/SUSPEND.md | I=YES; V=TODO |
| `F138.01` pm_test freezer | Проверить доступную стадию. | Детализация F138; самостоятельная проверка. | I=?; V=TODO |
| `F138.02` pm_test devices | Проверить доступную стадию. | Детализация F138; самостоятельная проверка. | I=?; V=TODO |
| `F138.03` pm_test platform | Проверить доступную стадию. | Детализация F138; самостоятельная проверка. | I=?; V=TODO |
| `F138.04` pm_test processors | Проверить доступную стадию. | Детализация F138; самостоятельная проверка. | I=?; V=TODO |
| `F138.05` pm_test core | Проверить доступную стадию. | Детализация F138; самостоятельная проверка. | I=?; V=TODO |
| `F138.06` pm_test none | Подтвердить восстановление после диагностики. | Детализация F138; самостоятельная проверка. | I=?; V=TODO |
| `F139` WBF 14×6: eligibility / fallback | Все переходы в допустимой таблице; несовместимый fast mode уходит в GC/GL. | P0; Обязательное; H15,H16; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F140` Exact-first vs approximate preview | Текст, изображения, scroll: точный конечный кадр; latency и ghosting A/B. | P1; Базовое; H15,H16; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F141` Mixed waveform planner (opt-in) | Одновременные переходы, cost/eligibility, scrub; сравнить с uniform. | P2; Дополнительное; H15,H16; opt-in; CI/модель; docs/EINK.md; Маркер mixed-waveform-qualified. | I=YES; V=TODO |
| `F142` Mandatory GC16 scrub / ghosting counters | Повторные DU/GL16; счётчики только по ACK, сравнить остаток оптически. | P1; Базовое; H15,H16; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F143` Сбои worker / timeout / reset | Нет двойного владельца panel; bounded restart и восстановление изображения. | P0; Обязательное; H15,H16; CI/модель; docs/RELIABILITY.md | I=YES; V=TODO |
| `F144` WBF отсутствует / неверный hash / температура out-of-range | Безопасный отказ без подачи неподтверждённых сигналов. | P0; Обязательное; H15,H16; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F145` TPS65185 power-good / IRQ / wake ref | Физические rails в правильном порядке; сбой приводит к abort, не unsafe drive. | P0; Обязательное; H15,H16,H67; CI/модель; docs/SUSPEND.md | I=YES; V=TODO |
| `F146` Panel optics: 16 уровней и contrast/dither profiles | Градации 0–15 различимы; фото/текст, mono/balanced/photo. | P1; Базовое; H15,H16; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F146.01` Gray profile mono | Проверить физические уровни и читаемость. | Детализация F146; самостоятельная проверка. | I=?; V=TODO |
| `F146.02` Gray profile balanced | Проверить градации и контраст. | Детализация F146; самостоятельная проверка. | I=?; V=TODO |
| `F146.03` Gray profile photo | Проверить градации изображения. | Детализация F146; самостоятельная проверка. | I=?; V=TODO |
| `F147` Профиль 16/24 bit / fallback XGetImage | Одинаковый кадр при обеих глубинах, SHM fallback, no corruption. | P1; Базовое; H15; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F147.01` X11 RGB565 | Проверить корректность 16-битного capture. | Детализация F147; самостоятельная проверка. | I=?; V=TODO |
| `F147.02` X11 RGBX | Проверить 24-битный fallback. | Детализация F147; самостоятельная проверка. | I=?; V=TODO |
| `F147.03` MIT-SHM | Проверить capture и освобождение буфера. | Детализация F147; самостоятельная проверка. | I=?; V=TODO |
| `F147.04` XGetImage fallback | Проверить эквивалентность при недоступном SHM. | Детализация F147; самостоятельная проверка. | I=?; V=TODO |
| `F148` SIMD / packed waveform / indexed phase | Сравнить результаты и latency Cortex-A8 с эталоном. | P2; Дополнительное; H15,H01; CI/модель; docs/EINK.md | I=YES; V=TODO |
| `F149` Скриншот X11 vs физический E Ink кадр | Определить ожидаемую семантику; X11 screenshot не равен оптическому снимку. | P2; Дополнительное; H15; активация ?; stock manual; Сток умеет screenshot; native desktop utility возможно доступна, специальный UI не подтверждён. | I=PART; V=TODO |
| `F150` Долгое сохранение изображения без питания | После корректного shutdown картинка сохраняется, ток и rails соответствуют off. | P1; Базовое; H15,H16; docs/SUSPEND.md | I=YES; V=TODO |
| `F151` Latency touch-to-pigment / ghosting endurance | Фиксированные условия; внешнее наблюдение, P95 и optical residual отдельно от ACK. | P1; Базовое; H15,H16; diagnostics/README.md | I=YES; V=TODO |
| `F152` ELAN multitouch: количество контактов / tracking | Два пальца, release, edges, без stuck contacts; сверить XI2/evtest. | P1; Базовое; H18; активация ?; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Stock мультисенсорный; жесты приложений отдельно. | I=PART; V=TODO |
| `F153` Touch firmware / reset / mode GPIO 3.3 V | Корректный handshake, IRQ, no unsafe voltage; при сбое bounded retry. | P0; Обязательное; H18; CI/модель; board/megi/elan-ektf2227.fragment | I=YES; V=TODO |
| `F154` Touch dynamic hotplug | После потери устройства — восстановление без рестарта либо явная policy. | P2; Дополнительное; H18; неактивно / ?; docs/RELIABILITY.md | I=NO; V=TODO |
| `F155` Кнопки отдельно: Home | Short/hold, keyboard/Home, отсутствие repeat storm. | P1; Базовое; H19,H20; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F156` Кнопки отдельно: Menu | Menu/Escape и hold full refresh; FEL проверяется отдельно. | P1; Базовое; H19,H20; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Stock long Menu frontlight: отличается от default. | I=YES; V=TODO |
| `F157` Кнопки отдельно: Left/Back | PageUp/Left и hold mapping; поведение в reader. | P1; Базовое; H19; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F158` Кнопки отдельно: Right/Forward | PageDown/Right и hold mapping; поведение в reader. | P1; Базовое; H19; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F159` Fallback pointer при отсутствии touch | Управление кнопками, console остаётся доступной. | P1; Базовое; H18,H19,H20; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F160` Экранная клавиатура: singleton на X server | Запуск несколькими entrypoints не создаёт вторую клавиатуру. | P1; Базовое; H18,H15; CI/модель; display/prepare-keyboard-singleton.py | I=YES; V=TODO |
| `F161` Keyboard layout / Unicode / переключение языка | Русский/английский ввод, спецсимволы, переключение; решить scope. | P2; Дополнительное; H18,H15; активация ?; stock manual; Не считать пакет XKB полным GUI parity. | I=PART; V=TODO |
| `F161.01` Русская раскладка | Проверить кириллицу в GUI. | Детализация F161; самостоятельная проверка. | I=?; V=TODO |
| `F161.02` Английская раскладка | Проверить латиницу в GUI. | Детализация F161; самостоятельная проверка. | I=?; V=TODO |
| `F161.03` Переключение раскладки | Проверить без перезапуска приложения. | Детализация F161; самостоятельная проверка. | I=?; V=TODO |
| `F162` Настройки: scroll tabs / сохранение независимых секций | Все вкладки помещаются, изменения одной секции не затирают другие. | P1; Базовое; H15,H18; CI/модель; display/pb626-debian-settings | I=YES; V=TODO |
| `F163` Taskbar: active apps / close / overflow | Открытие нескольких приложений, закрытие, long labels, low memory. | P1; Базовое; H15,H18; CI/модель; display/pb626-taskbar.c | I=YES; V=TODO |
| `F164` Stock long Menu: переключение frontlight | Определить, нужна ли stock binding; реализовать через разрешённое переназначение. | P2; Дополнительное; H15,H17,H20; активация ?; stock manual; Текущая documented default — full refresh. | I=PART; V=TODO |
| `F165` Масштаб/DPI/темы/вращение интерфейса | Все размеры, клавиатура и Settings; actual RandR modes и touch mapping. | P2; Дополнительное; H15,H18; активация ?; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=PART; V=TODO |
| `F165.01` DPI | Проверить сохранение и доступность интерфейса. | Детализация F165; самостоятельная проверка. | I=?; V=TODO |
| `F165.02` Темы и high contrast | Проверить штатные приложения. | Детализация F165; самостоятельная проверка. | I=?; V=TODO |
| `F166` AXP209 rail dependencies и safe regulator counts | Сверить DTS и реальные rails; AVCC shared; eMMC/DRAM не теряют питание. | P0; Обязательное; H23,H57,H58,H60; активация ?; kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts | I=PART; V=TODO |
| `F167` Battery temperature / NTC / защита | Установить физическое наличие NTC и доступность telemetry; не обходить защиту. | P1; Уточнить; H23,H24,H65; неактивно / ?; docs/HARDWARE-PROFILE.md; Внешний ADC-термистор FEX (H72) не эквивалентен NTC аккумулятора H65. | I=?; V=TODO |
| `F167.01` Battery NTC | Установить физическое наличие. | Детализация F167; самостоятельная проверка. | I=?; V=TODO |
| `F167.02` Температурная защита зарядки | Проверить доступность и штатную политику без обхода защиты. | Детализация F167; самостоятельная проверка. | I=?; V=TODO |
| `F168` AXP209 IIO ADC и charger status consistency | Сверить voltage/current/status с измерителем и источником питания. | P1; Базовое; H23,H24; scripts/configure-megi-kernel.sh | I=YES; V=TODO |
| `F169` Battery health / capacity estimate / charging time | Полный безопасный цикл, ошибка gauge; определить accuracy без глубокого разряда. | P2; Дополнительное; H24; активация ?; docs/HARDWARE-QUALIFICATION.md | I=PART; V=TODO |
| `F169.01` Battery health | Проверить доступную оценку состояния. | Детализация F169; самостоятельная проверка. | I=?; V=TODO |
| `F169.02` Время до полного заряда | Проверить наличие достоверной оценки. | Детализация F169; самостоятельная проверка. | I=?; V=TODO |
| `F170` Charge-only: source latch / fallback normal boot | Button/cable, cable present, missing telemetry; безопасный fallback. | P0; Обязательное; H23,H24; CI/модель; docs/CHARGING.md | I=YES; V=TODO |
| `F171` Charge-only: Power takeover / unplug debounce | Переход в обычный desktop; unplug/replug; 0/100/unknown. | P1; Базовое; H23,H24,H21; CI/модель; docs/CHARGING.md | I=YES; V=TODO |
| `F172` Charge-only: display update on capacity change | Корректный процент, частичный refresh и shutdown screen. | P1; Базовое; H23,H24,H15; CI/модель; docs/CHARGING.md | I=YES; V=TODO |
| `F173` Critical battery: second sample / charger recheck | Без ложного отключения при противоречивом status; контролируемая имитация. | P0; Обязательное; H23,H24; CI/модель; docs/RELIABILITY.md | I=YES; V=TODO |
| `F174` RTC interfaces: /dev, sysfs, proc | rtc0 PCF8563, корректные time/date/hctosys и /proc/driver/rtc. | P1; Базовое; H25; CI/модель; docs/RTC.md | I=YES; V=TODO |
| `F175` HCTOSYS / SYSTOHC, UTC retention | Корректный cold start offline после корректной установки RTC. | P1; Базовое; H25; CI/модель; docs/RTC.md | I=YES; V=TODO |
| `F176` NTP sync / manual time / timezone | NTP on/off, valid timestamp, часовые пояса; RTC UTC. | P1; Базовое; H25,H26; CI/модель; docs/RTC.md | I=YES; V=TODO |
| `F176.01` NTP | Проверить синхронизацию сети. | Детализация F176; самостоятельная проверка. | I=?; V=TODO |
| `F176.02` Ручное время | Проверить валидацию и взаимодействие с NTP. | Детализация F176; самостоятельная проверка. | I=?; V=TODO |
| `F176.03` Часовой пояс | Проверить UI и UTC RTC. | Детализация F176; самостоятельная проверка. | I=?; V=TODO |
| `F177` RTC IRQ / alarm / CLKOUT wiring | PCB/схема подтверждает соединения; не выдумывать interrupt. | P2; Уточнить; H25; неактивно / ?; kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts; Stock pcf8563_set_alarm/pcf8563_set_timer и request irq failed в bImage; не гарантируют реальный IRQ на ELAN. | I=?; V=TODO |
| `F178` CPU thermal sensor / thermal throttling | Чтение температуры, корректные limits; без принудительного перегрева. | P1; Базовое; H39,H01; scripts/configure-megi-kernel.sh | I=YES; V=TODO |
| `F179` LED state сохранение / off при suspend | PE8 on/off, reboot restore, отсутствие свечения при off. | P1; Базовое; H22,H23; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F180` Подсветка PB2 high-Z и PB4 gate | При zero PWM disconnected, фактическое off без ghost glow. | P0; Обязательное; H17,H63; CI/модель; patches/pwm-backlight-disconnect-when-off.patch | I=YES; V=TODO |
| `F181` USB tether: RNDIS + ACM composite enumeration | Windows и Linux: оба интерфейса, ACM login после re-enumeration. | P1; Базовое; H28,H26; opt-in; CI/модель; docs/USB-TETHERING.md; Experimental, physical MUSB endpoints untested. | I=YES; V=TODO |
| `F181.01` RNDIS Windows | Проверить enumeration и сетевой интерфейс. | Детализация F181; самостоятельная проверка. | I=?; V=TODO |
| `F181.02` RNDIS Linux | Проверить enumeration и сетевой интерфейс. | Детализация F181; самостоятельная проверка. | I=?; V=TODO |
| `F181.03` ACM в composite | Проверить login одновременно с сетью. | Детализация F181; самостоятельная проверка. | I=?; V=TODO |
| `F182` USB tether: DHCP и DNS | Host получает IPv4/gateway/DNS, запросы работают. | P1; Базовое; H28,H26; opt-in; CI/модель; docs/USB-TETHERING.md | I=YES; V=TODO |
| `F182.01` Tether DHCP | Проверить выдачу IPv4. | Детализация F182; самостоятельная проверка. | I=?; V=TODO |
| `F182.02` Tether DNS | Проверить запросы с USB peer. | Детализация F182; самостоятельная проверка. | I=?; V=TODO |
| `F183` USB tether: IPv4 forwarding/NAT | Доступ к сети только через выбранный Wi-Fi uplink; external peer тест. | P1; Базовое; H28,H26; opt-in; CI/модель; docs/USB-TETHERING.md | I=YES; V=TODO |
| `F184` USB tether: isolation / nftables firewall | Peer имеет доступ только к DHCP/DNS; не публикуются прочие службы. | P0; Обязательное; H28,H26; opt-in; CI/модель; docs/USB-TETHERING.md | I=YES; V=TODO |
| `F185` USB tether: stop / failed start rollback | Возвращается ACM-only; правила/forwarding восстановлены, нет stale state. | P0; Обязательное; H28,H26; opt-in; CI/модель; docs/USB-TETHERING.md | I=YES; V=TODO |
| `F186` USB tether: unplug/replug / Wi-Fi loss / uplink change | Переподключение и stop при iwd/USB stop; смена uplink требует restart. | P1; Базовое; H28,H26; opt-in; docs/USB-TETHERING.md | I=PART; V=TODO |
| `F186.01` Tether unplug/replug | Проверить повторное подключение. | Детализация F186; самостоятельная проверка. | I=?; V=TODO |
| `F186.02` Tether потеря Wi-Fi | Проверить предсказуемый отказ или восстановление. | Детализация F186; самостоятельная проверка. | I=?; V=TODO |
| `F186.03` Tether смена uplink | Проверить documented restart и очистку state. | Детализация F186; самостоятельная проверка. | I=?; V=TODO |
| `F187` USB tether: sleep inhibitor / collision with route | Обычный sleep блокируется; overlap и отсутствие Wi-Fi дают отказ. | P1; Базовое; H28,H26; opt-in; CI/модель; docs/USB-TETHERING.md | I=YES; V=TODO |
| `F188` USB tether: IPv6 sharing | Явно не поддерживается текущей функцией; не рекламировать. | P3; Вне текущей цели; H28,H26; scope; docs/USB-TETHERING.md | I=SCOPE; V=TODO |
| `F189` USB charge-only vs data mode (stock UX) | Определить безопасное поведение в рабочем режиме и при cable attach. | P2; Дополнительное; H28,H66; активация ?; stock manual; Stock settings connections.json USB mode; Android mass_storage script экспортирует stock p1/SD. Не экспортировать native root. | I=PART; V=TODO |
| `F190` USB file transfer: безопасный SFTP или MTP workflow | Копирование книг без экспорта смонтированного root; аутентификация. | P1; Базовое; H28; активация ?; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Stock developer RNDIS: DHCP + tinysmbd + dropbear; текущий tether NAT не равен file transfer. | I=PART; V=TODO |
| `F191` Wi-Fi radio rfkill / off power / LDO3 | Сравнить ток on/off, сохранение состояния, безопасное повторное включение. | P1; Базовое; H26,H61; активация ?; docs/SUSPEND.md | I=PART; V=TODO |
| `F192` Wi-Fi open / WPA2 / WPA3 support | Тест матрицы security; WPA3 как отдельная возможность, не обещать. | P1; Базовое; H26; активация ?; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=PART; V=TODO |
| `F192.01` Wi-Fi открытая сеть | Проверить association без пароля. | Детализация F192; самостоятельная проверка. | I=?; V=TODO |
| `F192.02` Wi-Fi WPA3 | Проверить фактическую поддержку; не обещать заранее. | Детализация F192; самостоятельная проверка. | I=?; V=TODO |
| `F193` Wi-Fi IPv6 / DHCP lease renewal / DNS | IPv4/IPv6 и DNS на реальной сети, renew/reconnect. | P1; Базовое; H26; scripts/configure-megi-kernel.sh | I=YES; V=TODO |
| `F193.01` IPv6 | Проверить адресацию и соединение. | Детализация F193; самостоятельная проверка. | I=?; V=TODO |
| `F193.02` DHCP renewal | Проверить обновление lease. | Детализация F193; самостоятельная проверка. | I=?; V=TODO |
| `F194` Wi-Fi range / disconnect / reboot persistence | Слабый сигнал, потери AP, reconnect и сохранение credentials. | P1; Базовое; H26; docs/HARDWARE-QUALIFICATION.md | I=YES; V=TODO |
| `F195` VPN WireGuard / TUN / IPsec | Модули доступны; проверить выбранное приложение и туннель; не предустановлен VPN. | P2; Дополнительное; H26; активация ?; scripts/configure-megi-kernel.sh | I=PART; V=TODO |
| `F195.01` WireGuard | Проверить модуль и выбранный пользовательский клиент. | Детализация F195; самостоятельная проверка. | I=?; V=TODO |
| `F195.02` TUN/OpenVPN | Проверить TUN и выбранный клиент. | Детализация F195; самостоятельная проверка. | I=?; V=TODO |
| `F195.03` IPsec/XFRM | Проверить модуль и выбранный клиент. | Детализация F195; самостоятельная проверка. | I=?; V=TODO |
| `F196` nftables stateful filtering IPv4/IPv6 | Проверить правила и counters; не предполагать готовый default firewall. | P1; Базовое; H26; scripts/configure-megi-kernel.sh | I=YES; V=TODO |
| `F197` Внутренний USB host EHCI/OHCI / PHY resume | Сохранение radio enumeration, no URB errors, корректное питание. | P1; Базовое; H26,H27; HW gate; docs/SUSPEND.md | I=YES; V=TODO |
| `F198` eMMC 4-bit / 25 MHz / MMC2 identification | Верный host, capacity, root device; без ошибок под нагрузкой. | P0; Обязательное; H12; CI/модель; board/megi/elan-emmc-native.fragment | I=YES; V=TODO |
| `F199` ext4 / persistence / fsync / unclean shutdown | На безопасном стенде проверить согласованность и сохранение данных, fsck. | P0; Обязательное; H12; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Не выдёргивать питание на единственной книге. | I=YES; V=TODO |
| `F200` MMC0 экспериментальный DTB / 12.5 MHz | Подтвердить корректный MMC0 host; базовый DTB по-прежнему disabled. | P1; Базовое; H13; opt-in; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md; Ранее I/O stall; не считать исправленным. | I=YES; V=TODO |
| `F201` microSD FAT32 / exFAT / ext4 mount/eject | На disposable backed-up SD; read сначала, затем write/readback; без automount. | P1; Базовое; H13; opt-in; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=PART; V=TODO |
| `F201.01` microSD FAT32 | Проверить mount/read/write на расходной карте. | Детализация F201; самостоятельная проверка. | I=?; V=TODO |
| `F201.02` microSD exFAT | Проверить mount/read/write на расходной карте. | Детализация F201; самостоятельная проверка. | I=?; V=TODO |
| `F201.03` microSD ext4 | Проверить mount/read/write и ownership. | Детализация F201; самостоятельная проверка. | I=?; V=TODO |
| `F202` microSD hotplug / remove / suspend | Повторные insert/eject после unmount, wake, отсутствие MMC I/O stalls. | P1; Базовое; H13; opt-in; истор. FAIL; docs/HARDWARE-QUALIFICATION.md | I=PART; V=TODO |
| `F203` SPI2 NOR: diagnostic DTB и read-only probe | Физическое наличие, маркировка и rail; отдельный DTB лишь после проверки. | P2; Дополнительное; H14,H46,H62; активация ?; scripts/configure-megi-kernel.sh; Не писать NOR. | I=PART; V=TODO |
| `F204` Debian APT signed install/upgrade runtime | Обновление тестового пакета, dependency/ABI, нет неявной замены kernel/SPL. | P1; Базовое; H01,H02; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F205` systemd / udev delayed video/touch / independent console | Отсутствие video не блокирует USB login; delayed device triggers expected service. | P0; Обязательное; H01,H02; CI/модель; docs/RELIABILITY.md | I=YES; V=TODO |
| `F206` OOM / cgroup v2 / renderer isolation | PSS, PSI, memory.events; при pressure renderer recovery, no dual owner. | P1; Базовое; H01,H02,H07; CI/модель; docs/RELIABILITY.md | I=YES; V=TODO |
| `F207` Zram 128 MiB logical LZ4 / no backing disk | mm_stat, /proc/swaps, memory pressure; eMMC writeback отсутствует. | P1; Базовое; H01,H02; CI/модель; scripts/configure-megi-kernel.sh | I=YES; V=TODO |
| `F208` Idle IRQ/timer rate, CPUFreq, WFI power | Замеры фиксированного idle и workloads, отсутствие ненужных wakeups. | P1; Базовое; H01,H04,H05; scripts/configure-megi-kernel.sh | I=YES; V=TODO |
| `F209` Thumb-2 compiler candidate | Изолированный build; cold boot, recovery, module ABI, display, deep wake. | P2; Дополнительное; H01,H02,H03; opt-in; CI/модель; scripts/configure-megi-kernel.sh; Не production. | I=PART; V=TODO |
| `F209.01` Thumb-2 boot | Проверить изолированный candidate, не production. | Детализация F209; самостоятельная проверка. | I=?; V=TODO |
| `F210` Dead code elimination / Cortex-A8 tuning | Отдельные A/B; размеры, реальная память, функциональная регрессия. | P2; Дополнительное; H01,H02,H03; opt-in; CI/модель; scripts/configure-megi-kernel.sh; Не production. | I=PART; V=TODO |
| `F210.01` Dead-code elimination | Изолированное сравнение и регрессии. | Детализация F210; самостоятельная проверка. | I=?; V=TODO |
| `F210.02` Cortex-A8 compiler tuning | Изолированное сравнение и регрессии. | Детализация F210; самостоятельная проверка. | I=?; V=TODO |
| `F211` User isolation / root login / SSH key only | Нет unauth root shell, desktop reader, correct Xauthority; optional SSH keys. | P0; Обязательное; H01,H12; CI/модель; docs/NATIVE-SYSTEM.md; history:docs/DEBIAN-MIGRATION.md | I=YES; V=TODO |
| `F212` Persistent logs / bounded journal / diagnostics privacy | Логи после reboot в рамках policy; no secrets/IDs в публичном отчёте. | P1; Базовое; H01,H12; CI/модель; diagnostics/README.md; Не гарантирует pstore. | I=YES; V=TODO |
| `F213` MuPDF open representative PDF/EPUB | Открытие/scroll/zoom/крупный документ без OOM; формат по фактическому тесту. | P1; Базовое; H01,H02,H15; scripts/build-debian-base.sh; MuPDF пакет есть; полноценный reader UX отдельно. | I=YES; V=TODO |
| `F214` Browser / network application | Выбрать лёгкий браузер, TLS, memory budget; проверить фактическую установку. | P2; Дополнительное; H01,H02,H15; активация ?; scripts/build-debian-base.sh; В runtime package list браузер не указан. | I=PART; V=TODO |
| `F215` Базовые desktop utilities / documents chooser | MC, xterm, editor, calculator, taskbar, picker; запуск под reader. | P1; Базовое; H01,H02,H15; CI/модель; display/pb626-open-document | I=YES; V=TODO |
| `F215.01` Терминал xterm | Проверить ввод, запуск и закрытие. | Детализация F215; самостоятельная проверка. | I=?; V=TODO |
| `F215.02` Файловый менеджер MC | Проверить навигацию и копирование. | Детализация F215; самостоятельная проверка. | I=?; V=TODO |
| `F215.03` Редактор NEdit | Проверить создание и сохранение файла. | Детализация F215; самостоятельная проверка. | I=?; V=TODO |
| `F215.04` Калькулятор | Проверить запуск и операции. | Детализация F215; самостоятельная проверка. | I=?; V=TODO |
| `F215.05` Document picker | Проверить выбор и открытие файла. | Детализация F215; самостоятельная проверка. | I=?; V=TODO |
| `F216` SRAM A/C/D allocation & OTG ownership | Сверка адресов и reserved regions; no collision between boot/suspend/USB. | P0; Обязательное; H37,H03; активация ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=PART; V=TODO |
| `F217` Clock sources 24 MHz/32 kHz / hstimer | clocksource, drift, IRQ counters, сохранение монотонности. | P1; Базовое; H38,H55,H05; активация ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=PART; V=TODO |
| `F218` GPADC/RTP и IIO / thermal channel inventory | Сверка driver binding и read-only exposed channels. | P1; Базовое; H39; активация ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=PART; V=TODO |
| `F219` SID/nvmem read-only inventory | Установить driver и use case; не публиковать unique ID и не программировать fuse. | P2; Уточнить; H40; неактивно / ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=?; V=TODO |
| `F220` Hardware crypto engine vs software NEON crypto | Проверить resolved config и /proc/crypto; функциональные selftests и benchmark. | P2; Уточнить; H41; неактивно / ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=?; V=TODO |
| `F221` NAND controller / внешняя NAND | DTS disabled; доказать наличие/отсутствие chip отдельно, eMMC не NAND host. | P3; Вне текущей цели; H42,H12; scope; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=SCOPE; V=TODO |
| `F222` MMC1 / SDIO routing | Проверить pinout, PCB; исключить либо назначить реальную функцию. | P3; Уточнить; H43; неактивно / ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=?; V=TODO |
| `F223` SPI0 / SPI1 routing | Disabled; PCB / pinout сверка, не активировать без основания. | P3; Уточнить; H44,H45; неактивно / ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=?; V=TODO |
| `F224` UART0/2/3 routing | Сверить test pads и pin conflicts; не путать с UART1. | P3; Уточнить; H47,H48,H49; неактивно / ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=?; V=TODO |
| `F225` IR RX / external receiver | SoC IP disabled, подтвердить отсутствие внешнего приёмника. | P3; Вне текущей цели; H50; scope; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=SCOPE; V=TODO |
| `F226` EMAC / MDIO / external Ethernet PHY | SoC IP disabled; проверить PCB; stock eth0 может быть Wi-Fi. | P3; Вне текущей цели; H51; scope; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=SCOPE; V=TODO |
| `F227` Analog TV encoder / connector | IP disabled, внешняя разводка не подтверждена. | P3; Вне текущей цели; H52; scope; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=SCOPE; V=TODO |
| `F228` Audio codec / amplifier / speaker / jack | Не включать без подтверждения внешней цепи; stock TTS reference не доказывает audio hardware. | P3; Вне текущей цели; H53,H31; scope; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=SCOPE; V=TODO |
| `F229` FE0 scaler / DEBE ownership | Conventional KMS disabled; E Ink владеет TCON/DEBE, не допускать двойной привязки. | P3; Вне текущей цели; H54,H09; scope; scripts/configure-megi-kernel.sh | I=SCOPE; V=TODO |
| `F230` Полный перечень IP по datasheet, не только DTS | Сопоставить все блоки datasheet/pinout с реестром; добавить пропущенные. | P2; Уточнить; H56; неактивно / ?; kernel:arch/arm/boot/dts/allwinner/sun5i.dtsi | I=?; V=TODO |
| `F231` Hall / orientation / light sensor / cover | Физический осмотр и stock inventory; disabled drivers не доказательство отсутствия. | P2; Уточнить; H32; неактивно / ?; scripts/configure-megi-kernel.sh; Все пять 626 profiles: gyro=0, ALS=0, slider=0; Hall не установлен. | I=?; V=TODO |
| `F232` Bluetooth / дополнительные радио | Осмотр PCB и stock firmware; решение scope. | P3; Уточнить; H33; неактивно / ?; docs/HARDWARE-PROFILE.md; FEX bt_used=0, 3g_used=0; пять device_626* имеют Bluetooth=0/GSM=0. Общий netmgr не доказывает наличие. | I=?; V=TODO |
| `F233` Test pads / reset / JTAG / UART access | Независимо идентифицировать интерфейс и документировать безопасный recovery. | P0; Уточнить; H34,H11; неактивно / ?; docs/HARDWARE-PROFILE.md | I=?; V=TODO |
| `F234` RTC rail / retention on poweroff | Проверить RTC при длительном off и питание; не разряжать батарею глубоко. | P1; Базовое; H59,H25; активация ?; kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts | I=PART; V=TODO |
| `F235` Fixed rail topology / touch mode selection | Сверить 1.8/3.3 V, зависимые потребители и mode GPIO с физикой. | P0; Обязательное; H62,H63; активация ?; kernel:arch/arm/boot/dts/allwinner/sun5i-a13-pocketbook-touch-lux-3.dts | I=PART; V=TODO |
| `F236` Альтернативные board profiles | Не переносить PASS между ревизиями; отдельные DT, firmware и calibration. | P3; Вне текущей цели; H68,H29,H30; scope; docs/HARDWARE-PROFILE.md | I=SCOPE; V=TODO |
| `F237` Идентификация boost IC и ADC-детекта подсветки | Проверить маркировку и связь с PWM; не изменять драйвер без подтверждения. | P2; Уточнить; H69,H17; неактивно / ?; stock : FEX BACKLIGHT; IKCONFIG; CONFIG_BACKLIGHT_TPS61161=y; bl_adc_detect=1. | I=?; V=TODO |
| `F238` Кривая яркости / нижний порог / отсутствие мерцания | Сравнить 1–100%, минимальную стабильную яркость, физический off, равномерность и ток. | P1; Базовое; H17,H69; docs/NATIVE-SYSTEM.md; Stock driver TPS61161; текущая pwm-backlight реализация отличается. | I=YES; V=TODO |
| `F239` Определение наличия аппаратного encrypt / ID IC | PCB и пассивный инвентарь: выбрать фактически установленный вариант или исключить. | P3; Уточнить; H70,H71; неактивно / ?; stock : FEX encrypt_para, encrypt_para_new; IKCONFIG; Не выполнять активное обращение к неизвестным GPIO/адресам. | I=?; V=TODO |
| `F240` Отдельная ADC цепь термистора | Идентифицировать ADC канал и датчик по PCB; отличить от температуры SoC, панели и батареи. | P2; Уточнить; H72,H39; неактивно / ?; stock : adc_para; CONFIG_SUNXI_ADC is not set | I=?; V=TODO |
| `F241` ALS / автоматическая яркость | Проверить PCB; stock profile lightsensor=0; при отсутствии закрыть как N/A. | P3; Уточнить; H73,H32; неактивно / ?; stock : ls_para; libhwconfig.so +0x32c | I=?; V=TODO |
| `F242` OTG ID / физическая возможность питания внешнего USB host | Проверить разводку, электрические ограничения и роль без принудительного включения VBUS. | P2; Уточнить; H74,H28; неактивно / ?; stock : usbc0; Stock FEX имеет GPIO ID/drive; main отключает host role. | I=?; V=TODO |
| `F243` ELAN rough calibration / калибровка touch | Проверить нужна ли аппаратная калибровка; не путать с X11 coordinate transform. | P2; Дополнительное; H18,H75; неактивно / ?; stock : ektf2k_elan.ko symbols elan_ktf2k_ts_rough_calibrate, calibrate_store | I=NO; V=TODO |
| `F243.01` Touch rough calibration | Проверить необходимость и доступность; не запускать вслепую. | Детализация F243; самостоятельная проверка. | I=?; V=TODO |
| `F244` Обслуживание прошивки ELAN / IAP / FPC flash | Инвентаризировать версии и требования; не прошивать контроллер без подтверждённой необходимости. | P3; Уточнить; H18,H75; неактивно / ?; stock : ektf2k_elan.ko firmware_binary_read/write, IAPReset; FEX PB_PLATFORM | I=?; V=TODO |
| `F245` Ревизионные GPIO-селекторы TP/TF | Сверить назначение PE4/5/6 по физической ревизии, исключить конфликт режимов. | P2; Уточнить; H76,H18,H13; неактивно / ?; stock : FEX TP_para/TF_para | I=?; V=TODO |
| `F246` RTC: штатная relative alarm API и timed shutdown wake | Установить существование IRQ/wake линии и раздельно оценить wake из сна и полного off. | P2; Дополнительное; H25; неактивно / ?; stock : libhwconfig.so device_set_wakealarm; stock IKCONFIG; Не добавлять вымышленный IRQ; F077/F177 остаются открыты. | I=NO; V=TODO |
| `F247` Различие зарядной политики active / early suspend / deep / shutdown | Снять фактическую телеметрию по состояниям и сравнить со stock; не копировать FEX токи. | P1; Уточнить; H23,H24; активация ?; stock : pmu_para; CONFIG_AXP_CHGCHANGE; Сохранить безопасные аппаратные ограничения. | I=PART; V=TODO |
| `F247.01` Зарядная политика active | Сопоставить фактическую политику stock/native. | Детализация F247; самостоятельная проверка. | I=?; V=TODO |
| `F247.02` Зарядная политика early suspend | Установить соответствие состояний stock/native. | Детализация F247; самостоятельная проверка. | I=?; V=TODO |
| `F247.03` Зарядная политика deep | Проверить безопасное поведение на стенде. | Детализация F247; самостоятельная проверка. | I=?; V=TODO |
| `F247.04` Зарядная политика shutdown | Проверить поведение выключенной книги. | Детализация F247; самостоятельная проверка. | I=?; V=TODO |
| `F248` Coulomb counter / battery capacity calibration | Сравнить SOC с полным циклом и внешним измерением, проверить устойчивость оценок. | P1; Базовое; H23,H24; активация ?; stock : CONFIG_AW_AXP20_COU; pmu_bat_para1..16 | I=PART; V=TODO |
| `F249` Разделение USB PC / adapter current limiting | Проверить источники питания и текущие лимиты без программного форсирования. | P0; Обязательное; H23,H24; активация ?; stock : pmu_para usbvol/usbcur/pc; native AXP policy | I=PART; V=TODO |
| `F250` Предзаряд, таймаут зарядки и аппаратные защиты | Документировать PMIC defaults и observed status; безопасные измерения, без искусственного глубокого разряда. | P0; Обязательное; H23,H24; активация ?; stock : pmu_para pretime/csttime/chgend; main docs/CHARGING.md | I=PART; V=TODO |
| `F250.01` Предзаряд | Проверить штатную функцию без глубокого разряда. | Детализация F250; самостоятельная проверка. | I=?; V=TODO |
| `F250.02` Таймаут зарядки | Проверить documented policy без изменения регистров. | Детализация F250; самостоятельная проверка. | I=?; V=TODO |
| `F251` Аппаратные пороги выключения / brownout vs userspace shutdown | Разделить штатный orderly shutdown и аппаратную защиту; тестировать на безопасном стенде. | P0; Обязательное; H23,H24; активация ?; stock : pmu_para pwroff/pwron/suspendpwroff; boot_extend | I=PART; V=TODO |
| `F251.01` Brownout | Проверить безопасное поведение на лабораторном стенде. | Детализация F251; самостоятельная проверка. | I=?; V=TODO |
| `F251.02` Аппаратный cutoff | Проверить documented threshold и отделить от userspace. | Детализация F251; самостоятельная проверка. | I=?; V=TODO |
| `F252` Низкий заряд при cold boot: запрет старта / low-power image | Установить реальное поведение stock/native на безопасном уровне заряда; не провоцировать переразряд. | P0; Обязательное; H03,H12,H15; активация ?; dump : FAT low_pwr.bmp; stock : boot.axf; В native есть battery policy после старта; pre-kernel parity не доказана. | I=PART; V=TODO |
| `F252.01` Low battery boot inhibit | Проверить наличие предзагрузочной политики. | Детализация F252; самостоятельная проверка. | I=?; V=TODO |
| `F252.02` Low battery boot image | Проверить наличие предзагрузочного изображения. | Детализация F252; самостоятельная проверка. | I=?; V=TODO |
| `F253` Заводская цепочка обновления sprite.axf и резервные boot.axf | Исследовать назначение сохранённых образов и доказать совместимость rollback; не исполнять неизвестный код. | P2; Уточнить; H03,H12; неактивно / ?; dump : FAT root entries SPRITE.AXF, BOOT~1..6.AXF | I=?; V=TODO |
| `F254` Сохранение полного FAT16 p2, stock boot assets и calibration | Сверить original p2 hash до/после установки и при полном восстановлении. | P0; Обязательное; H03,H12; docs/FLASH-KIT.md; Проверенные FAT файлы совпали с архивом. | I=YES; V=TODO |
| `F255` Две копии BT1: сохранение и возможность factory fallback | Сохранить обе области; fallback оригинального BT0 не считать доказанным. | P0; Обязательное; H03,H12; активация ?; dump : LBA38192, 38704; checksum и SHA-256 совпадают | I=PART; V=TODO |
| `F256` Безопасная файловая передача по USB без Wi-Fi uplink | Спроектировать отдельный режим файлового обмена через USB; проверить ACL/аутентификацию. | P2; Дополнительное; H28,H12,H13; неактивно / ?; stock : rootfs/lib/modules/ins_usbnet.sh; docs/USB-TETHERING.md; Stock developer SMB без пароля не переносить; native tether требует Wi-Fi. | I=NO; V=TODO |
| `F257` Выбор USB: charge / PC link / ask и безопасное отключение | Проверить UX выбора, отмену, reconnect; не экспортировать смонтированный root. | P2; Дополнительное; H28,H12,H13; активация ?; stock : connections.json; ins_usb_mod.sh | I=PART; V=TODO |
| `F258` Автоблокировка отдельно от системного сна | Определить idle lock policy, независимую от suspend и poweroff; проверить ввод. | P2; Дополнительное; H01,H15,H18; активация ?; stock : settings/power.json keylock | I=PART; V=TODO |
| `F259` Автовыключение по бездействию отдельно от suspend | Согласовать UX и inhibitors; проверить предупреждение и сохранение данных. | P2; Дополнительное; H23,H15; неактивно / ?; stock : settings/power.json auto_power_off | I=NO; V=TODO |
| `F260` Контекстное переназначение клавиш (global/EPUB/PDF) | Проверить глобальные и reader-specific actions отдельно, long/double bindings. | P2; Дополнительное; H19,H20,H21; активация ?; stock : settings/global_key.json, epub_key.json, pdf_key.json | I=PART; V=TODO |
| `F261` Резервирование пользовательских настроек отдельно от образа eMMC | Определить список настроек и восстановление на чистой установке. | P2; Дополнительное; H12,H13; неактивно / ?; stock : settings/system.json backup_cfg/restore_cfg; backup.sh/restore.sh | I=NO; V=TODO |
| `F261.01` Backup пользовательских настроек | Проверить экспорт отдельно от образа eMMC. | Детализация F261; самостоятельная проверка. | I=?; V=TODO |
| `F261.02` Restore пользовательских настроек | Проверить импорт на чистой системе. | Детализация F261; самостоятельная проверка. | I=?; V=TODO |
| `F262` Безопасный factory reset / очистка пользовательских данных | Решить scope; отдельная операция без затрагивания калибровки/загрузчиков. | P2; Дополнительное; H12,H13; неактивно / ?; stock : settings/system.json clean_state; settings/privace.json | I=NO; V=TODO |
| `F262.01` Factory reset | Проверить сброс без повреждения калибровки и загрузчика. | Детализация F262; самостоятельная проверка. | I=?; V=TODO |
| `F262.02` Очистка пользовательских данных | Установить семантику и проверить на тестовых данных. | Детализация F262; самостоятельная проверка. | I=?; V=TODO |
| `F263` Инверсия обновления / антисглаживание как UX-настройки | Согласовать режимы с текущими gray profiles и физическим WBF. | P2; Дополнительное; H15; активация ?; stock : settings/reading_preferances.json invertupdate_reader, antialiasing_reader | I=PART; V=TODO |
| `F264` Диагностика panel temp offset / waveform metadata / LUT state | Сопоставить безопасный read-only diagnostic output; не переносить writable raw voltage controls. | P2; Дополнительное; H15,H16; активация ?; stock : epdc.ko temperature_show, temp_offset_show, waveform_info_show, log_updates_show | I=PART; V=TODO |
| `F265` Отрицательная инвентаризация профилей 626: audio/gyro/ALS/BT/GSM/slider | Подтвердить по целевой PCB; при отсутствии закрыть кандидаты как N/A. | P3; Уточнить; H31,H32,H33,H73; неактивно / ?; stock : libhwconfig.so device_626*; FEX; device.cfg.gen; 5 профилей со значениями 0; не выдавать программный профиль за физический осмотр. | I=?; V=TODO |
| `F266` Поддерживаемые форматы по фактической матрице приложений | Раздельный corpus EPUB/PDF/FB2/DJVU/CBZ/DOCX/HTML/RTF и др.; выбрать scope. | P2; Дополнительное; H01,H12; активация ?; stock : ebrmain/config/extensions.cfg; scripts/build-debian-base.sh | I=PART; V=TODO |
| `F266.01` Формат EPUB | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.02` Формат FB2 | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.03` Формат MOBI | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.04` Формат PRC | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.05` Формат PDB | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.06` Формат TCR | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.07` Формат TXT | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.08` Формат CHM | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.09` Формат PDF | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.10` Формат DJVU | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.11` Формат DJV | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.12` Формат DOC | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.13` Формат DOCX | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.14` Формат DOCM | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.15` Формат RTF | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.16` Формат HTML | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.17` Формат CBR | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.18` Формат CBZ | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.19` Формат JPEG | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.20` Формат PNG | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.21` Формат BMP | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `F266.22` Формат TIFF | Открыть репрезентативный файл; проверить чтение и ошибки. | F266; stock extensions.cfg / перечень v3; сверить фактическую ассоциацию. | I=?; V=TODO |
| `S01` Загрузка и выключение, Power hold | Холодный старт, нормальное отключение и forced hold отдельно. | Системная; Обязательно; F001,F063,F074,F075; stock manual | I=YES; V=TODO |
| `S02` Блокировка, разблокировка, автовыключение | Lock, idle sleep, auto-off policy отдельно; не считать lock авторизацией. | Системная; Базовое; F050,F096; stock manual | I=PART; V=TODO |
| `S03` Подсветка: яркость и long Menu | Яркость и switch; решить отличие назначений кнопки. | Аппаратная; Базовое; F052–F054,F062; stock manual | I=PART; V=TODO |
| `S04` Переназначение физических кнопок | Проверить реальные short/long и сохранение. | Аппаратная; Базовое; F059–F062; stock manual | I=YES; V=TODO |
| `S05` Multi-touch, pinch-to-zoom, gestures | Аппаратный multitouch отдельно от жестов reader. | Аппаратная/UX; Базовое; F055,F056,F049; stock manual | I=PART; V=TODO |
| `S06` USB: накопитель ПК / внешняя SD | Безопасный файловый обмен вместо экспорта root; не требовать MSC. | Системная; Решение scope; F089,F084; stock manual | I=NO; V=TODO |
| `S07` USB: режим зарядка / связь с ПК / спросить | Отличать cold charge mode от running USB selection. | Системная; Решение scope; F068,F073,F087; stock manual | I=PART; V=TODO |
| `S08` microSD / SDHC до 32 GB | Подтвердить read/write, eject, filesystem. | Аппаратная; Базовое; F029–F031; stock manual | I=PART; V=TODO |
| `S09` Wi-Fi 802.11 b/g/n, сети и сохранение | Scan/connect/reconnect и реальные режимы сети. | Аппаратная; Базовое; F078–F083; stock manual | I=YES; V=TODO |
| `S10` Дата/время, timezone, sync | RTC/NTP и timezone, без обещания RTC alarm. | Системная; Базовое; F076,F077; stock manual | I=YES; V=TODO |
| `S11` Показ заряда, индикатор, энергосбережение | Телеметрия, физический charge и сон отдельно. | Аппаратная; Обязательно; F065–F075,F091–F096; stock manual | I=YES; V=TODO |
| `S12` Библиотека: каталог, сортировка, поиск, коллекции | Определить нужен ли библиотечный UI поверх обычных файлов. | Приложение; Решение scope; F101; stock manual | I=NO; V=TODO |
| `S12.01` Библиотека книг | Проверить наличие каталога и обновления индекса. | Детализация S12; самостоятельная проверка. | I=?; V=TODO |
| `S12.02` Поиск книг | Проверить поиск по каталогу. | Детализация S12; самостоятельная проверка. | I=?; V=TODO |
| `S12.03` Сортировка книг | Проверить автора, серию, название, жанр. | Детализация S12; самостоятельная проверка. | I=?; V=TODO |
| `S12.04` Коллекции книг | Проверить создание и хранение коллекций. | Детализация S12; самостоятельная проверка. | I=?; V=TODO |
| `S13` Чтение PDF / EPUB / TXT / FB2 / DJVU / прочих форматов | Матрица форматов фактически выбранного reader; не обещать полный stock список. | Приложение; Решение scope; F101; stock manual | I=PART; V=TODO |
| `S14` Прогресс чтения, последние книги, bookmarks | Проверить persistence в выбранном reader. | Приложение; Решение scope; F101; stock manual | I=?; V=TODO |
| `S14.01` Прогресс чтения | Проверить восстановление позиции после перезапуска. | Детализация S14; самостоятельная проверка. | I=?; V=TODO |
| `S14.02` Недавние книги | Проверить историю открытия. | Детализация S14; самостоятельная проверка. | I=?; V=TODO |
| `S14.03` Закладки | Проверить создание и сохранение. | Детализация S14; самостоятельная проверка. | I=?; V=TODO |
| `S15` Заметки, выделения, словарь, поиск текста | Не считать функции reader драйверной задачей. | Приложение; Решение scope; F101; stock manual | I=?; V=TODO |
| `S15.01` Заметки | Проверить сохранение и просмотр. | Детализация S15; самостоятельная проверка. | I=?; V=TODO |
| `S15.02` Выделение текста | Проверить выбор и сохранение. | Детализация S15; самостоятельная проверка. | I=?; V=TODO |
| `S15.03` Словарь | Проверить поиск выделенного слова. | Детализация S15; самостоятельная проверка. | I=?; V=TODO |
| `S15.04` Поиск внутри книги | Проверить результаты и навигацию. | Детализация S15; самостоятельная проверка. | I=?; V=TODO |
| `S16` Zoom/reflow, поля, ориентация, ссылки/сноски | Проверить поддержку форматов и gestures. | Приложение; Решение scope; F049,F101; stock manual | I=PART; V=TODO |
| `S16.01` Масштабирование PDF | Проверить zoom и pan. | Детализация S16; самостоятельная проверка. | I=?; V=TODO |
| `S16.02` PDF reflow | Проверить наличие и качество. | Детализация S16; самостоятельная проверка. | I=?; V=TODO |
| `S16.03` Настройка шрифта | Проверить в reflowable книгах. | Детализация S16; самостоятельная проверка. | I=?; V=TODO |
| `S16.04` Настройка полей | Проверить отображение и сохранение. | Детализация S16; самостоятельная проверка. | I=?; V=TODO |
| `S16.05` Межстрочный интервал | Проверить изменение и сохранение. | Детализация S16; самостоятельная проверка. | I=?; V=TODO |
| `S16.06` Сноски | Проверить переход и возврат. | Детализация S16; самостоятельная проверка. | I=?; V=TODO |
| `S16.07` Внутренние ссылки | Проверить переход и возврат. | Детализация S16; самостоятельная проверка. | I=?; V=TODO |
| `S17` Adobe DRM / ACSM | Не переносить ключи/проприетарные binaries; отдельная законная интеграция. | Приложение; Вне текущей цели; F101; stock manual | I=SCOPE; V=TODO |
| `S18` PocketBook Cloud / Send-to-PocketBook / Dropbox | Не требовать proprietary services для hardware parity. | Сервисы; Вне текущей цели; stock manual | I=SCOPE; V=TODO |
| `S19` Store / ReadRate / RSS | Отдельные приложения по запросу. | Сервисы; Вне текущей цели; stock manual | I=SCOPE; V=TODO |
| `S20` Браузер / загрузка книг | Подбор браузера, TLS, RAM; не считать предустановленным. | Приложение; Решение scope; F080,F101; stock manual | I=PART; V=TODO |
| `S20.01` Загрузка книг браузером | Проверить сохранение и открытие файла. | Детализация S20; самостоятельная проверка. | I=?; V=TODO |
| `S21` Галерея JPEG/BMP/PNG/TIFF, Scribble | Отдельное приложение; проверить E Ink UX. | Приложение; Решение scope; F101; stock manual | I=?; V=TODO |
| `S21.01` Галерея | Проверить открытие и просмотр изображений. | Детализация S21; самостоятельная проверка. | I=?; V=TODO |
| `S21.02` Scribble / рисование | Проверить ввод и сохранение рисунка. | Детализация S21; самостоятельная проверка. | I=?; V=TODO |
| `S22` Калькулятор / игры / словари | Утилиты Debian; игры не обязательны. | Приложение; Вне текущей цели; F100; stock manual | I=SCOPE; V=TODO |
| `S23` Экранная клавиатура / языки | Проверить layouts/Unicode и singleton. | Системная; Базовое; F100,F160; stock manual | I=PART; V=TODO |
| `S24` Task manager, screenshot, notifications | Taskbar есть; screenshot и уведомления — отдельный UX. | Системная; Решение scope; F100; stock manual | I=PART; V=TODO |
| `S24.01` Менеджер задач | Проверить переключение и закрытие приложений. | Детализация S24; самостоятельная проверка. | I=?; V=TODO |
| `S24.02` Уведомления | Проверить вывод и обработку системных событий. | Детализация S24; самостоятельная проверка. | I=?; V=TODO |
| `S24.03` Скриншот | Проверить сохранение изображения с определённой семантикой. | Детализация S24; самостоятельная проверка. | I=?; V=TODO |
| `S25` Профили, темы, шрифты, язык интерфейса | Настройки Debian; не обещать полный stock UI. | Системная; Решение scope; F100; stock manual | I=PART; V=TODO |
| `S25.01` Профили пользователя | Проверить наличие; согласовать scope. | Детализация S25; самостоятельная проверка. | I=?; V=TODO |
| `S25.02` Язык интерфейса | Проверить локализацию и сохранение выбора. | Детализация S25; самостоятельная проверка. | I=?; V=TODO |
| `S26` Backup настроек на SD / factory reset | Полный offline backup есть; in-place settings backup/reset не подтверждены. | Системная; Решение scope; F024,F025,F028; stock manual | I=PART; V=TODO |
| `S27` Обновление заводской ОС по сети/файлу | APT не обновляет безопасно paired firmware; отдельный механизм. | Системная; Решение scope; F028,F098; stock manual | I=NO; V=TODO |
| `S28` Информация о системе / свободная память / диагностика | Сверить значения Settings и диагностического отчёта. | Системная; Базовое; F103; stock manual | I=YES; V=TODO |
| `S29` Аппаратная rough calibration touchscreen | Проверить необходимость; X11 transform не тождественен firmware calibration. | Аппаратная; Решение scope; F243; stock : ektf2k_elan.ko | I=NO; V=TODO |
| `S30` Обслуживание прошивки touch / IAP | Определить наличие firmware interface; не прошивать вслепую. | Аппаратная; Решение scope; F244; stock : ektf2k_elan.ko | I=?; V=TODO |
| `S31` Автоблокировка и таймер выключения независимо от сна | Отдельные таймеры, предупреждение, inhibitors. | Системная; Решение scope; F258,F259; stock : power.json | I=PART; V=TODO |
| `S32` RTC wakealarm: относительный таймер | Проверить фактическую поддержку stock на целевой PCB; отличить UI API от hardware wake. | Аппаратная/UX; Решение scope; F246,F077,F177; stock : libhwconfig.so @0x5d44; bImage | I=NO; V=TODO |
| `S33` Контекстные keymaps для глобального меню, EPUB/FB и PDF/DJVU | Согласовать команды чтения, одиночные/длительные/двойные нажатия. | Системная; Решение scope; F260; stock : global_key.json, epub_key.json, pdf_key.json | I=PART; V=TODO |
| `S34` Developer USB RNDIS + локальный файловый обмен | Безопасный независимый от Wi-Fi USB network workflow; не копировать открытый SMB. | Системная; Решение scope; F256,F190; stock : rootfs/lib/modules/ins_usbnet.sh | I=NO; V=TODO |
| `S35` Запуск после low battery / low-power logo | Проверить штатное поведение без искусственного глубокого разряда. | Системная; Обязательно; F252; dump : FAT low_pwr.bmp | I=PART; V=TODO |
| `S36` Отдельное сохранение / восстановление настроек | Определить перечень сохраняемых настроек. | Системная; Решение scope; F261; stock : settings/system.json; backup.sh/restore.sh | I=NO; V=TODO |
| `S37` Password protection / factory reset / очистка данных | Различать screen lock, root login и protection пользовательских данных. | Системная; Решение scope; F262,F211; stock : settings/privace.json, system.json | I=NO; V=TODO |
| `S37.01` Парольная блокировка | Проверить наличие реальной аутентификации; lock не считается. | Детализация S37; самостоятельная проверка. | I=?; V=TODO |
| `S38` Настройки инверсии и сглаживания текста | Согласовать gray profiles и физические режимы. | Приложение; Решение scope; F263; stock : reading_preferances.json | I=PART; V=TODO |
| `S39` OPDS, RSS, browser / bookstore connectors | Отдельно выбрать общие клиенты; не считать наличие vendor binaries обязательством. | Сервисы; Вне текущей цели; F214,F266; stock : SquashFS bin/opds.app, pocketnews.app, browser.app | I=SCOPE; V=TODO |
| `S39.01` OPDS | Проверить выбранный клиент и загрузку книг. | Детализация S39; самостоятельная проверка. | I=?; V=TODO |
| `S39.02` RSS | Проверить выбранный клиент; согласовать scope. | Детализация S39; самостоятельная проверка. | I=?; V=TODO |
| `S40` Заводские форматы по extensions.cfg | Список типов: TXT FB2 HTML CHM RTF DOC DOCX DOCM PRC PDB MOBI TCR PDF EPUB ACSM DJVU DJV CBR CBZ, изображения и app/run. | Приложение; Решение scope; F266; stock : ebrmain/config/extensions.cfg | I=PART; V=TODO |
| `S40.01` Физические кнопки в читалке | Проверить перелистывание и contextual bindings. | Детализация S40; самостоятельная проверка. | I=?; V=TODO |
| `S41` Калибровка / вариант панели / заводские ресурсы E Ink | Сохранить индивидуальные WBF/VCOM, проверять панель и оптику. | Аппаратная; Обязательно; F033,F264,F254; stock : epdc.ko; dump : FAT p2 | I=PART; V=TODO |
| `S42` Автоматическая яркость, цвет подсветки, датчики ориентации | Общие API есть, но пять профилей 626 отключают ALS и gyro; не считать целевыми без PCB. | Аппаратная/UX; Решение scope; F241,F265; stock : libhwconfig.so, libinkview.so | I=?; V=TODO |
| `T01` Off → normal cold boot | 3 холодных старта; build ID, boot time, login, first frame | P0; F001–F003,F006,F098; Проверенный backup, прежний FEL | V=TODO |
| `T02` Off → Menu/FEL → RAM recovery | FEL/ACM IDs, recovery ID, read-only storage | P0; F003–F005,F024; До установки кандидата; повторить после неё | V=TODO |
| `T03` Recovery independent of candidate SPL | Документированная независимая процедура, успешный тест | P0; F004,F031,F020; Не повреждать SPL; требуется независимый путь | V=TODO |
| `T04` Native → orderly poweroff → cold boot | Файловая система, rails, image, boot | P0; F023,F051,F074; Backup; normal profile | V=TODO |
| `T05` Native → reboot (USB attached / detached) | Нормальная загрузка и login | P1; F075,F084,F087; Без активной записи | V=TODO |
| `T06` Working idle (Wi-Fi off/on, light off/on) | Два snapshots, average power, PSS, IRQ, CMA | P1; F043,F067,F091,F099; Одинаковый SoC load, температура, battery state | V=TODO |
| `T07` Native → convenience lock → unlock | Кадр, LED/brightness, key release, no freezer | P1; F050,F054,F062,F063; Сон не включать | V=TODO |
| `T08` PM test stages (no real deep) | freezer/devices/platform/processors/core; restore pm_test none | P0; F092,F093,F094; Независимый recovery; controlled qualification | V=TODO |
| `T09` s2idle → power wake | Повторные циклы, boot ID, IRQ, touch, keys, E Ink, eMMC | P0; F092,F095,F057,F061; Отдельная qualification; verified recovery | V=TODO |
| `T10` Deep → wake | Same boot ID, retained memory signatures, rails, eMMC, all peripherals | P0; F093,F094,F095; F119,F120,F124,F128; Independent rescue + matched full build + supervised test | V=TODO |
| `T11` Deep/standby failure / abort | Marker handling, rollback, watchdog, no false resume | P0; F094,F011; F119,F120,F124,F128; Fault model first; hardware only on safe bench | V=TODO |
| `T12` Sleep / wake during Wi-Fi transfers | Ping, TCP download, reconnect; no filesystem errors | P1; F082,F095; After basic sleep success | V=TODO |
| `T13` Sleep with USB / charger plugged | Gadget reconnect, charging status, power key wake | P1; F087,F090,F095; After basic sleep success | V=TODO |
| `T14` Sleep with touch held / wake key held | No stuck contacts, no immediate repeated sleep | P1; F057,F061,F064; After basic sleep success | V=TODO |
| `T15` Charge from off → charging target → unplug | Source latch, no desktop, percentage, normal shutdown | P1; F072,F073,F051; Separate charge gate; controlled test | V=TODO |
| `T16` Charge-only → Power → normal target | No reboot if normal takeover; restored services | P1; F073,F063,F075; After charge mode tests | V=TODO |
| `T17` Low battery / contradictory telemetry | No false shutdown; graceful poweroff at defined safe threshold | P0; F070,F071; Fake sysfs first; supervised battery test | V=TODO |
| `T18` Opt-in SD insert/read/eject/write | Hash readback, no stall, no accidental root write | P1; F029–F031; Disposable SD, backup, proven MMC0 identity | V=TODO |
| `T19` E Ink 6 modes / repeated text + scroll / temp | ACK + optical evidence, latency, ghosting | P1; F033–F049; Original WBF/VCOM; no voltage changes | V=TODO |
| `T20` Worker failure / restart / pressure | Bounded timeout, no dual panel owner, correct recovery | P1; F044,F045,F099; One change at time; console independent | V=TODO |
| `T21` USB tether → DHCP/DNS/NAT → stop | ACM+RNDIS, rollback, firewall; Linux/Windows | P1; F084,F090; F181,F182,F183,F184,F185,F186,F187,F188; Wi-Fi connected; opt-in; physical host | V=TODO |
| `T22` Installer preflight / readback / backup restore | CID, manifest, calibration, region hashes, restore evidence | P0; F024–F028; Verify backup, independent recovery; no destructive testing live root | V=TODO |
| `T23` RTC offline retention / NTP | Correct time after cold off, sysfs/proc/hwclock | P1; F076,F077; Clock set from trusted time; not alarm | V=TODO |
| `T24` GPU / renderer opt-in A/B | Latency/PSS/optics; revert; baseline compare | P2; F015,F045,F047,F048; Only after base passes; one experiment at time | V=TODO |
| `T25` Daily use soak / memory pressure / APT | Representative books and network, no OOM loop, logs and PSS | P1; F098–F103; Stable baseline; backup | V=TODO |
| `T26` Stock vs native — зарядные состояния | Измерить ток, SOC, состояния charger; документировать отличия и безопасный shutdown. | P0; F247,F248,F249,F250,F251,F252; Безопасные уровни заряда, одинаковые источники; без изменения регистров; Не провоцировать глубокий разряд. | V=TODO |
| `T27` Пассивная идентификация спорных узлов | Каждый кандидат подтверждён, исключён или оставлен unknown с причиной. | P2; F237,F239,F240,F241,F242,F245,F265; PCB/BOM или фото; read-only stock logs; FEX не равен BOM. | V=TODO |
| `T28` RTC: alarm / power-state semantics | Сопоставить stock alarm capability с физическим wake из s2idle/deep/off отдельно. | P2; F077,F177,F246; Только после определения реального IRQ; проверенное recovery; API wakealarm не доказывает wake. | V=TODO |
| `T29` USB file exchange отдельно от tether | Проверить локальный обмен, auth, reconnect, отсутствие повреждения FS. | P2; F089,F190,F256,F257; Без экспорта mounted root; disposable data; Нужен выбранный механизм. | V=TODO |
| `T30` Сохранность factory p2 и BT1 при установке | Сравнение hash p2 и обеих BT1 до/после; при restore подтвердить восстановление. | P0; F026,F116,F254,F255; Full verified same-CID backup; независимый recovery; 68 MiB dump не является полным backup. | V=TODO |
| `A01` Схема/BOM/PCB и маркировки | Все физические IC, разъёмы, пассивные power gates, тестпады | Сверить с Узлы; неизвестное не удалять | V=TODO |
| `A02` SoC datasheet + sun5i-a13.dtsi | Все IP blocks: clocks/reset/IRQ/DMAs/buses/power | Pinned sun5i.dtsi просмотрен; полный datasheet и pinout не сверены; H56 остаётся открытым. | V=TODO |
| `A03` Заводской FEX + bootloader | Pinmux, GPIO, rails, IRQ, DRAM, MMC, wake sources | FEX 71 раздел; BT0/BT1 checksum и DRAM сверены; PCB/IRQ/wake физически открыты. | V=TODO |
| `A04` Стоковый Linux: read-only inventory | sysfs, /proc, input, storage, network, modules, dmesg | Расширить probe-device.sh; приватные логи локально | V=TODO |
| `A05` Стоковые бинарники, UI, руководство | Все пользовательские функции, скрытые режимы, sleep/charging | Архив, SquashFS, IKCONFIG, ELF symbols и выборочная ARM-дизассемблировка исследованы; полный call graph и runtime UI не проверены. | V=TODO |
| `A06` Эффективный DTB для каждого профиля | enabled/disabled, compatible, phandle dependencies | DTS + fragments + build checks; нужны фактические DTB (native/recovery/SD) и dtbs_check. | V=TODO |
| `A07` Kconfig / драйверы / firmware | Связать DT nodes с драйверами и реальным binding | Проверен скрипт Kconfig policy; нужны resolved .config и фактические module/driver bindings. | V=TODO |
| `A08` Реальное дерево устройств нового Linux | Сравнить со stock и предыдущим known-good | kselftest devices/exist, DT и error log | V=TODO |
| `A09` Режимы и переходы | cold boot, idle, charge, off, s2idle/deep, resume, recovery | Сценарии T01–T25; дополнить после испытаний. | V=TODO |
| `A10` Ошибки / конкуренция / нагрузка | Обрыв связи, memory pressure, fail probe, timeout, hotplug | Отдельные negative tests; не рисковать единственным устройством | V=TODO |
| `A11` Ревизии | ELAN/eMMC отдельно; FocalTech/Cypress/SD отдельно | Не наследовать физический PASS между ревизиями | V=TODO |
| `A12` Release gate и provenance | Каждый P0 имеет актуальный PASS или блокирует релиз | Независимое recovery обязательно до опасных тестов | V=TODO |
| `A13` Аудит неизвестных | H31–H36 и любой unmatched node/function | Каждый неподтверждённый физический узел и IP вне DTS должен получить доказательство / решение scope. | V=TODO |
| `A14` Согласованность документации и кода | RTC GP vs AXP209; старый RGB565/Alpine/USB описания | Источник истины: paired ABI, активные build scripts, current config; историческое отдельно. | V=TODO |
| `A15` Артефакты актуальной main 72e0740b | Полная сборка, manifest, hashes, System.map, .config | Firmware 46237774058 PASS; сверить manifest, hashes, .config и paired System.map. | V=TODO |
| `A16` Stock + native feature diff | Функции из руководства, реально поставляемые пакеты и UI | Согласовать цель generic Linux vs полная stock parity; неизвестное не превращать в баг. | V=TODO |
| `A17` Покрытие тестов реальным железом | История по экземпляру/commit/артефакту, фото и лог | Все актуальные PASS должны иметь доказательство; исторические PASS не наследуются автоматически. | V=TODO |
| `A18` Board BOM / variants | Схема/маркировка, ELAN/eMMC vs ранние SD/другие touch/radio | Физическая PCB revision не известна; отдельная квалификация каждой. | V=TODO |
| `A19` FEX: классификация всех секций | Установить применимость к ELAN/eMMC, не путать template и wiring | Все 71 секция перечислены в листе FEX; неизвестные/disabled закрыть по PCB и фактическим драйверам. | V=TODO |
| `A20` Stock SquashFS и ELF ABI | Профили device_626, реальные модули, settings guards, скрытые функции | 948 regular entries в SquashFS; символы/отдельные функции изучены. Полный анализ приложений и runtime guards ещё нужен. | V=TODO |
| `A21` Сырой дамп и архив: согласованность | FAT p2, BT0, BT1, DRAM, дополнительные boot assets | eGON checksums подтверждены; выбранные FAT files совпадают. Не полный eMMC и не полный boot-chain reverse engineering. | V=TODO |
| `A22` Отрицательные аппаратные доказательства | ALS/gyro/BT/audio/slider/GSM, альтернативные конфиги | 5 device_626 profiles изучены; физический осмотр и read-only enumeration остаются. | V=TODO |
| `A23` Заводская зарядная политика | ADC, coulomb counter, charging states / limits / protections | FEX и IKCONFIG свидетельствуют о политике; измерения и stock driver paths нужны. | V=TODO |
