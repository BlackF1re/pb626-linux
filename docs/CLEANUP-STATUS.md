# Статус очистки и оптимизации PB626 Linux

Реестр задач первоначального аудита и последующих связанных улучшений. Сходные
подпункты объединены, но отдельные программные задачи и физические проверки
отмечаются независимо. Связанный документ: [план и история проверок](CLEANUP-PLAN.md).
Рабочая ветка: feature/repository-cleanup, [PR №37](https://github.com/BlackF1re/pb626-linux/pull/37).
Базовая ревизия: 91e1eb37b2b5f5165c21a5048fe7ed8227ebe884.
Последняя подтверждённая полная сборка: 2bbac32b2b6b79c75641df592ad77326f7ae716d (47894356525).
Этап 20: ARM retry 47890372262 PASS, установленный unit graph PASS. Legacy OSK probe 47892263166 PASS для ручного режима, автопоказ отсутствует. Audit 47894356087 на a0fb499: отчёт скачан и проверен по путям, отличия SSH ожидаемы. Полная сборка 47894356525 на 2bbac32 PASS (все выбранные jobs, включая установленную ARM rootfs и Qualification), запрошен расширенный audit этой поставки. Физическая квалификация не выполнена.

- 🟢 — реализовано и подтверждено доступными программными проверками, либо обязательный механизм сохранён. Это не подтверждение физического поведения.
- 🟡 — отложено владельцем, требует аппаратных испытаний/измерений или ожидает завершения проверки реализации.
- 🔴 — дальнейшие программные изменения, исследование или проверка ещё не выполнены.

Не переносить Kaarne в отдельный репозиторий до возобновления этой задачи владельцем.
Не удалять полезную функциональность, независимые защитные проверки или emergency
recovery ради уменьшения числа строк. Зелёный программный пункт не закрывает
связанный жёлтый аппаратный пункт. Если новый commit не прошёл CI, не отмечать
его задачи зелёными. При каждом checkpoint обновлять этот реестр и доказательства
в CLEANUP-PLAN.md; не подменять измерения субъективными процентами.

## 1. Известные дефекты и PR №36

- 🟡 Ночное зависание: установить первый отказавший компонент и причину. b45d9c4: в opt-in soak добавлены begin/end/status отдельных проб, ограничение времени userspace и video runtime PM; fixture, без новых daemon и без изменения sync cadence. Причина требует реального журнала; D-state и потеря буферизованных меток остаются ограничениями. Блокировано отсутствием журнала реального зависания.
- 🟡 MUSB: установить причину самопроизвольных отключений; повторные попытки не являются исправлением причины. Блокировано отсутствием физического fault trace.
- 🟡 Аппаратный watchdog в бодрствовании: совместимость с глубоким сном, abort/reset, физическая квалификация.
- 🟡 pstore: установить возможность сохранения аварийного журнала, резервирование памяти и контракт SPL; реализовать при подтверждении. Контракт retained-DRAM resume запрещает DDR reset/RAM sizing и восстанавливает первые 64 training bytes; это не доказывает сохранность области ramoops при cold/watchdog reboot. Нужно проверить безопасный carveout с CMA и фактическое сохранение после reset, не включать наугад. Source review завершён (board/megi/common.fragment, BT0-uncaged/RESUME.md, docs/RELIABILITY.md): 256 MiB DDR3, 32 MiB reusable CMA; нет подтверждённой области переживающей cold/watchdog boot. Не резервировать память и не включать ramoops без физической проверки; следующий этап — согласованный стенд. Реализация не выполнена.
- 🟡 TPS65185: установить причину six-rail timeout. Нужен журнал/rail state реального отказа.
- 🔴 Автоматический вызов OSK в сторонних приложениях. В GTK исправлено повторное открытие по нажатию на уже сфокусированное поле после перезапуска OSK; xterm fallback сохранён (744d6a5, 27629d9; CI 47861484183, Recovery 47861482638). Dillo/NEdit и реальный touch требуют проверки. 7326811/0310473: изучена архитектура Onboard, общий predicate editable/focused/valid, отложенная сверка AT-SPI focus/caret с X11 ownership, явное скрытие не отменяется caret; GTK/xterm CI 47891406034 PASS. Реальные legacy приложения в dbe2c20 — тест 47892263166 PASS для manual toggle; NEdit/Dillo AT-SPI=no-application automatic-visible=0. Без semantic signal эти клиенты не покрыты; не считать исправленными. Dillo не входит в default runtime.
- 🟡 Самопроизвольное закрытие OSK: ручной режим исправлен, необходимы испытания.
- 🟡 USB HID: рывки курсора; двухпальцевая прокрутка на реальном устройстве. Нужен trace на устройстве и сравнение фактического движения.
- 🟡 Полное электрическое отключение АКБ: подтвердить возможность по схеме и PMIC; не имитировать.
- 🟡 FAT/microSD при штатном выключении: подтвердить сам дефект, отличить от принудительного reset.
- 🟢 PR №36 в main; исправления SSH, таймеров батареи, USB recovery, неизвестных состояний АКБ/Wi-Fi, ограниченных повторных попыток E Ink и инструмент ночной диагностики.
- 🟡 Повторная физическая проверка USB recovery, E Ink recovery и ночной soak.

## 2. Репозиторий и наследие

- 🟢 Сохранить истории веток без force-push; исходная квалифицированная ревизия main 91e1eb3; отдельная ветка PR №37; логические коммиты и bisect.
- 🟡 Временная ветка feature/kaarne-consolidation-export сохранена до решения владельца.
- 🟡 Слить итоговую ветку с main только после review/квалификации.
- 🟢 Удалены display/gtk.css, scripts/apply-live-desktop-fixes.sh, scripts/pb626-network.sh, display/matchbox/xterm.desktop.
- 🟢 Удалены scripts/build-matchbox-themes.py, генерация альтернативных тем и её CI. Штатная тема PB626 сохранена.
- 🟢 Удалены промежуточные *-before.inc, преобразующие Python-скрипты и устаревшие промежуточные патчи.
- 🟢 Исправлены source shebang, устранены преобразования при установке pb626-desktop/pb626-xsession.
- 🟢 Удалены старые фильтры веток сборки, записи Alpine cache и git ls-remote --heads в SPL-сборке.
- 🟢 Сохранены явный запрос полной сборки, ручной запуск и исключения приватных данных.
- 🟢 Финальная инвентаризация всех оставшихся файлов, фактических потребителей, зависимостей и payload. 47878535376 сравнивает rootfs, outer native, Recovery, Windows Installer, diagnostics и список всех Actions artifacts; ни одного исчезнувшего файла внешних комплектов. Проверены реальные установки display/no-color, monitor desktop, matchbox theme, storage/tether providers и overlays в build-debian-rootfs/prepare-kaarne; не удалять по имени. Literal references не доказывают полную динамическую достижимость. Этап 17: source-inventory.jsonl перечисляет все 313 tracked paths, literal references и размеры (47884255591, artifact 16086669845). У 24 путей нет literal basename refs: GitHub conventions/workflows/.gitignore (5), DTS fragments (3, цикл build-megi-variants), rootfs overlay zram/udev (4), KOReader brace expansion (2), Matchbox theme/launchers и native icons/launchers (8, install globs/brace expansion), две инструкции opt-in benchmark (2). Они не являются доказанным мёртвым кодом. Source inventory review завершён; сравнение окончательной поставки остаётся в §15.

## 3. Kaarne

- 🟢 Удалены battery-before.inc, wifi-draw-before.inc, wifi-levels-before.inc и три скрипта apply-kaarne-*; промежуточные изменения сведены к финальному патчу и editable overlays.
- 🟢 Доказана побайтовая эквивалентность итогового дерева прежней последовательности и консолидированного патча (47801474896, дерево 3076e8f9).
- 🟢 Единая подготовка исходников для CI/ARM, включая docks-test, точный pin, порядок патчей и overlays.
- 🟢 Обычная OSK и HID-клавиатура используют один keyboard.c, разные output sinks.
- 🟡 По решению владельца отложить перенос универсального статусбара, клавиатуры, пиктограмм, сети, навигации, быстрых настроек и управления окнами в upstream Kaarne.
- 🟡 Отложить минимизацию downstream-адаптера, новую закреплённую upstream-ревизию и удаление ставших ненужными патчей.
- 🟢 Продолжать оптимизацию текущей закреплённой downstream-интеграции без изменений upstream.

## 4. Системное управление и настройки

- 🟢 Одна привилегированная точка входа; legacy suspend/suspend-idle нормализованы в sleep-now/sleep-idle, прежние имена совместимы.
- 🟢 Единая проверка событий графической сессии в доверенном диспетчере; reader identity и очищенное окружение сохранены.
- 🟢 Исправлено затирание пути power-policy переменной CPUFreq; тест проверяет реальную последовательность восстановления.
- 🟢 Парсинг параметров и слов без split-векторов; поиск допустимых значений, чтение governor один раз на policy.
- 🟢 Чтение скалярных sysfs атрибутов встроенными средствами shell; отклонение неполных/противоречивых значений; live USB online обязательна.
- 🟢 Удалены 14 обёрток кнопок; один каталог и диспетчер; сохранены action IDs, пользовательские привязки, allowlist, проверки аргументов.
- 🟢 Wi-Fi lock отделён от settings; порядок Wi-Fi → USB и sleep → settings; тесты независимости, конкуренции и таймаутов.
- 🟢 Сериализация сна, зарядки и солнечной подсветки; общая блокировка батареи/подсветки намеренно сохранена для связанных операций.
- 🟢 Ревизия глобальных переменных контроллера и оставшихся дублирующихся операций. 50b0ea7: scratch variables atomic_save/desktop_patch изолированы subshell; идентичные scalar preferences не переписываются; CI/Recovery 47868433264 / 47868433325 прошли. 3862c6a: storage aliases направлены в общий SD transaction под lock, без повторного обнаружения и exec; scratch state CPU rollback отделён от постоянных preferences. Проверены контракты read_scalar/read_light/read_battery, touch/LED и subshell outputs. CI 47882183398 / Recovery 47882183368 PASS.

Дополнительно: desktop-platform discover читает catalog за один проход вместо двух; проверен полный ответ, включая отсутствие optional capability, settings/confirm, provider и 0/1/2 touch attributes (12de84b; CI 47856290314, Recovery 47856290523).
- 🟢 CPUFreq, LED, touch и SD: чтение scalar без cat, LED path без subshell, проверка live touch один раз перед записью, проверка результата после записи; malformed LED max отклоняется до изменения trigger (7716a37, 32d3edc; CI 47843337611).
- 🟢 Ревизия оставшихся повторных чтений sysfs, запусков процессов, частоты периодических операций и записи на eMMC. 50b0ea7: устранены идентичные записи scalar preferences (fixture проверяет inode); 3d4eec1: диагностика PSS без awk на каждый PID и единый scalar emitter focused power report; CI/Recovery прошли. cf070e6: строгий scalar read для idle-network и operstate, без cat и без принятия неполных/противоречивых значений за разрешение unattended sleep; CI 47879423093 и Recovery 47879422996 прошли. 3862c6a: временный governor rollback перенесён в /run, e8fa1a0: RTC epoch/event_count/wakealarm readback через строгий decimal parser, ошибка чтения не принимается за пустой alarm. CI 47882846342 / Recovery 47882846634 PASS (11 RTC сценариев). Live hardware readbacks, повторное подтверждение critical battery и измерения во времени сохранены намеренно. Дальнейшее снижение нагрузки — по измерениям §15.
- 🟡 Полная ревизия power/light locks и комбинаций конкурентных аппаратных операций. 50b0ea7: изменения light/LED preference во сне не включают физический выход; awake восстанавливает предпочтения отдельно, существующие lock/policy сохранены. Последовательности sleep/preference/restore/dim/undim/awake проверены на host; физические комбинации остаются. 931acfc: добавлены contention/retry tests sleep → settings, сохранение pending request при занятом settings lock и независимый light-level при занятом sleep lock; CI 47884860977 / Recovery 47884860848 ожидаются. Физические проверки остаются отдельно. CI/Recovery 47885229667/47885229516 PASS; физическое испытание отдельно.
- 🟡 Длительная физическая проверка блокировок и сна.

## 5. АКБ и телеметрия

- 🟢 Общий десятипольный wire format и парсер battery-sample для policy writer, статусбара и ETA; строгие значения и сохранённый формат.
- 🟢 Возраст SOC по awake time, тока/ETA по boottime; MONOTONIC и BOOTTIME различены.
- 🟢 Четыре исхода измерения: новое, отложенное, ошибка чтения/публикации, отсутствие АКБ; сохранение корректной предыдущей точки отсчёта.
- 🟢 Тесты ёмкости, частоты/сброса счётчика, malformed/future/stale sample, ошибок, снятия АКБ.
- 🟡 Физическая проверка заряд/разряд, перезагрузка, замена АКБ, повторное подключение USB, долгосрочная точность SOC и ETA, накопление погрешности.
- 🟢 Независимая raw PMIC защита: повторное подтверждение и live recheck перед poweroff, учёт слабого источника USB, отклонение недостоверных измерений.
- 🟡 Физическая квалификация защит и проверка истинной изоляции батареи.

## 6. Wi-Fi, сеть и USB

- 🟢 Актуальный RSSI из iw с WEXT fallback вместо cached GetOrderedNetworks; интерфейс, BSSID, timestamp и инвалидация при изменении подключения.
- 🟢 Единое чтение RSSI для статусбара и настроек независимо от открытой страницы; parser fixtures.
- 🟢 Именованные KA_LINK_JOB и KA_CONNECTIVITY_JOB; отдельные дедлайны link и HTTP, гистерезис, captive portal, опциональность проверки; HTTP не читает RSSI.
- 🟢 Остальные числовые job IDs в catalog/shell/settings-view заменены именованными константами с прежними значениями; общая классификация disposable jobs (568e723; CI 47843337611).
- 🟢 Дальнейшая ревизия планирования, отмены, приоритетов и частоты запросов; не объединять независимые job slots ценой блокировки операций. 6ebf0c5/d6cb55d: ёмкость буфера helper ограничена фактическим лимитом плюс NUL (512 КиБ/8 МиБ); переполнение и точная граница проверены. Исправлен контекст патча; CI 47878110962 / Recovery 47878110079 прошли. c1b013f: реальные отдельные группы процессов для general/light/lifecycle, settings read/write fixture; проверены независимость слотов, отмена, дедлайны, сохранение lifecycle при settings write и запрет конкурирующего same-slot job. CI 47891406034 / Recovery 47891405961 PASS. Полная ARM-сборка с новым fixture ещё нужна.
- 🟢 Сохранены iwd off/monitor, ручное сканирование, SSH, Console/Charge/MTP/HID/Tethering и согласование Wi-Fi/USB.
- 🟢 Live USB online read перед unattended sleep; тесты malformed/incomplete scalar.
- 🟢 Единая USB lock function с сохранением Wi-Fi→USB lock order и длительности HID lease. UDC status читается один раз, ошибки и противоречивые markers дают Unknown. Матрица 30 переходов контроллера, включая Unknown, lock contention, отсутствие Wi-Fi route и service failures (53f90c6; CI 47851269461, Recovery 47851269733).
- 🟡 Дополнительная проверка отказов реального configfs/FunctionFS, служб MTP/tether и сочетаний suspend/hotplug с USB-транзакцией. Расширены классификация связей/markers, fail-closed UDC read, сохранение idle HID при resume и legacy MTP из Charge; CI/Recovery 05cddc6 и 13013dd прошли. Физический configfs/FunctionFS не подтверждён. Проверка реального устройства, не закрыта.
- 🟡 Реальные Wi-Fi и HTTP-переходы, все USB режимы, boot, unplug/replug, suspend/resume.
- 🟡 Первопричина MUSB. Тот же аппаратный блокер §1; не отдельная программная задача.

## 7. Интерфейс и ввод

- 🟢 Кэш touch state: события, явные изменения, wake и существующий статусный tick вместо чтения на каждой отрисовке.
- 🟢 Общий кэш конфигурации жестов; инвалидация при атомарной замене/удалении и equal-size изменении; точное сопоставление исключений.
- 🟡 Восстановление драйвером физического тачскрина после сна.
- 🟢 Шторка: реальное enabled/disabled состояние, per-cell модель и локальная инвалидация, без искусственного подавления изменений.
- 🟡 Реальные dirty regions всех ячеек, конкурирующие операции.
- 🟢 Frontlight bounds и отрисовка используют один asset; общая геометрия батареи, скрытые slots, динамическая молния, outline unknown, monochrome.
- 🟢 Кэш bounds значков подсветки/тачскрина привязан к записи icon cache и размеру; Wi-Fi bounds к размеру и состоянию. При обычном обновлении часов повторный обход растров не нужен (219d48f; CI 47845818955, Recovery 47845819572).
- 🟢 Wi-Fi masks: единые descriptors для измерения и рисования, заполнение/outline выбираются в цикле; побитово подтверждено включение outline в solid, сохранена стабильная геометрия (876775e; CI 47846327636, Recovery 47846327599).
- 🟢 Общие формулы верхней и нижней границ батареи для layout, renderer и refresh request (aa51bb1; CI 47846747780, Recovery 47846747851). Большой gauge имеет намеренно отдельные пропорции, использует общий body/bolt/terminal renderer.
- 🟡 Проверить комбинации видимости статусбара, повороты и реальные области обновлений.
- 🟢 Единый keyboard.c для normal/HID, layout/render/keys, разные sinks; manual lifetime независим от AT-SPI focus, явные ownership modes, тест ручного режима.
- 🔴 Упростить автоматическое появление OSK и устранить отсутствие автопоказа в сторонних приложениях. Общая coalesced обработка XI2 release, bounded AT-SPI hit test без нового polling, проверка focus/ownership, host GTK restart/xterm/manual fixtures прошли (744d6a5, 91d34b3, 27629d9). Не объявлять универсальный автопоказ без проверок Dillo/NEdit. 7326811/0310473: изучена архитектура Onboard, общий predicate editable/focused/valid, отложенная сверка AT-SPI focus/caret с X11 ownership, явное скрытие не отменяется caret; GTK/xterm CI 47891406034 PASS. Реальные legacy приложения в dbe2c20 — тест 47892263166 PASS для manual toggle; NEdit/Dillo AT-SPI=no-application automatic-visible=0. Без semantic signal эти клиенты не покрыты; не считать исправленными. Dillo не входит в default runtime.
- 🟡 Dillo, NEdit, xterm, GTK и modal settings; проверить отсутствие самопроизвольного закрытия.
- 🟢 HID: pair_delta отдельно от отправки отчётов; чистые тесты scroll/pinch, запаздывающего второго контакта, сохранены pipe report/timing/busy endpoint tests.
- 🟢 Относительное движение HID: чистые функции accumulate/advance/take/restore/pending отделены от USB I/O; сохранены точные коэффициенты и pacing; тесты wrap 32-bit X timestamp, negative/saturated deltas, busy recovery, acceleration (24ada3e; CI 47845926770, Recovery 47845926682).
- 🟢 Опциональная запись touch/tick/physical и воспроизведение через штатную модель жестов без X/USB; приватный новый файл, лимит 20 000 записей, контроль формата и времени (86a6bc5, CI 47849646129, Recovery 47849646059).
- 🟢 Дальнейшая ревизия получения координат и накопления contact frames. Не перенастраивать интерполяцию/ускорение без реальных traces. Архитектурная часть исходного аудита завершена: events → contact frames (timestamp/source, bounded wait) → pad_position/flush_pad_frame → pair_delta/cursor_* → mouse_write. Раздельные pure gesture/motion и USB sink; self-tests + точный replay, в том числе на установленном ARM binary (47857253319). Реальные рывки/прокрутка остаются отдельным дефектом, без подбора коэффициентов вслепую.
- 🟡 Записать реальные XI2/HID contact traces.
- 🟡 Найти и исправить рывки/двухпальцевую прокрутку по записанным физическим последовательностям. Блокировано реальными traces; synthetic replay не заменяет их.
- 🟡 Испытать все HID-жесты на физическом USB.
- 🟢 Накопители: один lsblk snapshot для подписи и mountpoint; generic discovery один процесс; тесты пустых/экранированных полей, неизвестного состояния и числа вызовов.
- 🟢 Устранено скрытое поле operation и изменение device draft; одна динамическая модель списка устройств, прямой асинхронный запрос device/op из mount state, общие правила запуска settings job и повторное чтение. Backend wire protocol сохранён (6dda8f3, 32d3edc, e69e35b; CI 47843337611, Recovery 47843337273).
- 🟢 Сохранены независимая проверка устройства, права, mount identity, синхронизация/безопасное размонтирование и обработка ошибок.
- 🟡 Физическое подключение/извлечение microSD и отказы операций.

## 8. E Ink, X11 и запуск сессии

- 🟡 Сравнить глубины очереди DMA 4/6/8, packed/unpacked transitions, capture strips, Xorg 16/24, shared DDX, mixed waveforms, halo, DMA release.
- 🟡 Выбрать production defaults по измерениям; сохранить режимы совместимости; изолировать исследовательские варианты, удалять только доказанно ненужные.
- 🟢 Сохранены разделение X11 bridge/renderer и full-frame barriers на startup, rotation, sleep/wake, explicit reset.
- 🟢 Частичный XDamage во всех ориентациях с обоими padding offsets; reference full-frame comparisons, 16/24-bit fixtures и disjoint regions.
- 🟢 Инициализировать только marked tiles при gauge scrub; сохранять пересечения и edge tiles; не обнулять весь shared frame.
- 🟢 Удалены always-zero layout deadline и timing calls выключенного capture profiler.
- 🟢 Скрытие fallback pointer обновляет его старую область.
- 🟢 Renderer: подготовка переходов отделена от фиксации предыдущего изображения после STREAMOFF, тесты partial/KEEP/scrub, перехода 256 и повторного кадра; пустые spans не очищаются; profiling-only timing и подсчёт scans пропускаются (08dfd0e, CI 47839843801, Recovery 47839843679).
- 🟢 X11 capture: UI/mono преобразуют текущую строку без lookahead; contrast profiles сохраняют три строки; указатель определяется один раз на capture. Тесты неизменившегося кадра и paused pointer (c549258, CI 47848508246, Recovery 47848508248).
- 🟢 Дальнейшая ревизия планирования обновлений, повторных обходов пикселей и памяти. Сводка dirty/cleanup вычисляется одним проходом при capture/ACK/no-op, а не при каждом событии (a0f458f, renderer job 146774799777; CI 47861484183). Остальные оптимизации — после измерений. 1fefdc9: A2 eligibility определяется при подготовке approximate update, без отдельного обхода подготовленных пикселей. 1024 differential cases сравнивают прежний проход и новый, оттенки/профили/смешанные области, command/bytes/tiles/dirty/no-op. Renderer job 146854700053, CI 47883628389 и Recovery 47883628219 PASS. DU4 classification до формирования preview и ACK по реально переданным tiles остаются необходимыми; количественные оптические/latency/PSS проверки отдельно.
- 🟢 Программный контракт dirty/pending/confirmed: возраст pending и cleanup summary синхронизированы при capture, ACK, no-op и pause (f8196ff, a0f458f). Renderer коммитит transitions после STREAMOFF, bridge — после совпавшего ACK; ошибка не коммитит frame, инвалидирует ready/has_frame и требует полного восстановления. CI 47861484183 и Recovery 47861482638 прошли; электрические отказы, оптическое качество и реальные тайминги остаются отдельной проверкой.
- 🟡 Проверить rollback, TPS65185 recovery, качество частичных обновлений, артефакты и реальную скорость; не менять напряжения/тайминги без доказательств.
- 🟢 Генерация Xorg layout за один проход; промежуточный файл устранён; сохранены физические кнопки, pointer fallback, privilege split.
- 🟢 Группировка проверок Debian, встроенные счётчики bounded manual discovery, ранний cleanup trap и явное владение managed/manual bridge; сохранение exit status (2ff446d, CI 47839995065, Recovery 47839994914).
- 🟢 Дальнейшая ревизия pb626-native-desktop, pb626-desktop, pb626-user-session и промежуточных сценариев; готовность и время жизни процессов. e2df2eb/651cc8b: managed DE exec без resident dispatcher, manual bridge reaped перед выходом, locale без sed/head; PID/exit/teardown fixture прошёл в CI 47869761410. Полная загрузочная транзакция не подтверждена. Source review: managed PID1 RuntimeDirectory/ready, отдельный root bridge и reader session, handoff marker не заменяет frame ACK; exec DE, manual rescue reaps только собственный bridge. Stage 16 full ARM 47880116082 PASS. Реальная загрузка и shutdown отдельно.
- 🟡 Альтернативные DE, реальный запуск, аварийное восстановление и ручная диагностика.

## 9. Ядро и Device Tree

- 🟢 Конечный eKTF2227 binding, 3.3 V и mode GPIO объявлены один раз; удалён промежуточный elan-ektf2227.fragment; MMC0 defaults/profile helpers.
- 🟢 Сохранены варианты normal, FEL, charge, SD; четыре effective DTBs сравнены на одинаковом ядре/config.
- 🟡 Физическая загрузка всех вариантов.
- 🟢 Пять PM/SRAM патчей объединены в sun5i-pm-deep-suspend.patch; pm-sun5i.c и sleep-sun5i.S эквивалентны прежней последовательности.
- 🟢 Сохранены SPL resume contract, rollback, независимые RTC/USB PHY и диагностические патчи, сборка ядра и проверки ABI.
- 🟡 Глубокий сон, abort, watchdog/reset и recovery на устройстве.
- 🟡 Lima/SPI NOR: определить необходимость, возможность opt-in модулей; сохранить поддержку до проверки.
- 🟢 DEBUG_FS, KALLSYMS, PM_DEBUG и диагностическая функциональность сохранены.

## 10. Установка, SPL и Recovery

- 🟢 pb626-layout.json: sector, chunk, eMMC и partition layout общие для install-direct.py, build-direct-image.sh, dump-network.py, windows-fel.py.
- 🟢 Manifest включён в Windows kit и required-file validation; вычисляются размер rootfs, число и длина chunks; точный layout pin в тестах.
- 🟢 Recovery независимо проверяет живое устройство/CID/геометрию, выводит bounds из собственной проверяемой геометрии; секторная арифметика и проверка последнего частичного блока.
- 🟢 Standalone recovery shell и PowerShell выводят extents из независимо проверяемой секторной геометрии; тест последнего eMMC chunk, 1 TiB SD arithmetic, partial SD (67996ad, 8db22d9; CI 47848097647 / 47848254199, Recovery 47848097734 / 47848254296).
- 🟢 Финальная ревизия артефактов и оставшихся protocol constants. b7ec954: проверяются именно загруженные байты BUILD-COMMIT/raw/kernel/DTB, неоднозначные пути manifest отклоняются, CRC и exact pair checks сохранены; CI/Recovery 47869761410 / 47869761474 прошли. Проверены общие host layout/sector/chunk/partition/boot extents в pb626-layout.json; FEL transfer chunk, FAT/EXT_CSD форматы и независимые recovery geometry/bounds являются отдельными контрактами, не дублирующими настройками. Stage 16 full ARM/installer validation 47880116082 PASS; окончательный payload audit отдельно.
- 🟢 Общая pin/hash-verified подготовка FEL для Linux, Windows, SPL kit; раздельная платформенная компиляция и cache keys.
- 🟢 Старый Python Recovery class вынесен в serial-recovery.py; единственный найденный потребитель в baseline — compatibility test. Модуль включён в Windows kit, отдельные PowerShell emergency tools не зависят от него (ded3f21; CI 47848814894, Recovery 47848814951).
- 🟢 Общие host chunk encoding, exact image iteration и boot extent в layout manifest; исключены чтения отсутствующих chunks при backup, повторный SHA-256 при ACK; тесты raw/gzip, exact extent, interrupted backup, restored ACK (36fa47b; CI 47849013721, Recovery 47849013800).
- 🟢 Финальная ревизия оставшейся структуры installer/backup/restore. b7ec954: исключены повторные чтения небольших артефактов между hashing и потреблением, добавлены manifest/verified-bytes fixtures. Recovery geometry/CID checks сохранены; полный цикл на устройстве остаётся. Source review завершён: общая подготовка FEL, host layout, verified bytes, chunk encoding/iteration и ACK; standalone serial compatibility и PowerShell аварийный путь сохранены, recovery не доверяет host geometry. Успешная full build/Installer validation 47880116082, реальный backup/restore остаётся в жёлтом пункте.
- 🟢 Сохранены независимый FEL, serial и TCP recovery, CID/geometry, SHA256/CRC, same-run validation, read-only lock, write bounds, factory calibration и bootloader indication.
- 🟡 Реальное backup/restore и аварийная загрузка текущей прошивки.

## 11. Сборка

- 🟢 Linux, SPL, Kaarne, sunxi-tools pins; единая подготовка; ordered kernel manifest для применения, CI, provenance и cache keys.
- 🟢 Раздельные стадии Debian base, source prep, kernel, native tools, SPL; согласованная упаковка артефактов.
- 🟢 Единый генератор Debian conffiles/md5sums для runtime/settings/x11-clients и repacked KOReader с сохранением двух исходных политик; тесты symlinks и spaces в именах (5add48f; CI 47851500373, Recovery 47851500319).
- 🟢 Окончательная ревизия rootfs/user configuration и оставшихся повторений проверок. 05358cb/5421a6f: общий build-only helper installed package verification, каждый пакет проверяется однократно, ошибки dpkg/dpkg-query не принимаются за пустой успешный вывод. Exact-sequence/failure fixtures прошли в CI 47869761410; Debian rootfs 146832927804 полной сборки 47877323492 прошёл с новым helper; Installer validation и Qualification также прошли. Общие package metadata, installed verification, staged Debian base/native/ARM build и explicit install overlays проверены; повторное объединение независимых стадий не требуется. Stage 16 installed rootfs 146842679233 PASS. Дополнительная проверка unit graph отдельно в §13.
- 🟢 Раздельные kernel/DT/base/native caches; старые Alpine rules удалены; дублирующиеся автоматические сборки сокращены.
- 🟢 Детерминированное переиспользование gzip members нулевых пропущенных chunks; sequential reads; сохранены байты, хэши и offsets, включая короткий хвост.
- 🟢 Проверка каждого shell-файла предназначенным интерпретатором.
- 🟢 Генератор стабильного path/type/mode/UID/GID/symlink inventory из дерева и исторического tar без extraction; тест эквивалентности с hardlink/FIFO и отказа при неоднозначных путях (dd7cc28; CI 47852260320, Recovery 47852260361; обе проверки прошли). Эмиссия pb626-rootfs-payload.jsonl.gz в native artifact требует полной сборки.
- 🟢 Сравнены actual DEBIAN-PACKAGES.txt, архивный payload и SHA256 каждого regular file baseline 91e1eb3 и собранного b8963fa; emitted inventory b8963fa совпадает с архивом (audit 47861802808, artifact 16079595093). 15 ожидаемых удалений, 0 добавлений/изменений metadata, 42 изменённых содержимого; только версии трёх проектных пакетов. Изменения project code, dpkg bookkeeping, fontconfig caches и resolver backup выделены отдельно. Не доказаны ACL/xattrs, hardlink topology, byte equivalence изменённых файлов. Дополнительный audit 47878535376 на d2f90b8: 43 изменённых содержимого, прежние 15 ожидаемых удалений, 0 добавлений/изменений metadata, ни одной добавленной или удалённой группы hardlink; ACL/xattrs всё ещё не подтверждены. Финальный повтор для итогового образа остаётся в разделе 15.

## 12. Диагностика

- 🟢 Memory report объединён с pb626-diagnostics --memory, используется общий PSS reader; старый pb626-profile-memory сохранён как совместимая команда (f0ed822, c824f4a; CI 47840324227, Recovery 47840324519).
- 🟢 Разграничены inspect-live (FEL/Alpine, подробные логи), probe-device (public-shareable allowlist), pb626-diagnostics (Debian on-demand), diag-clock и suspend-test (квалификация). Общий power collector с сохранением поля/формата и privacy fixture (a9f7d3d; CI 47851708605, Recovery 47851708628).
- 🟢 Дальнейшая ревизия повторяющегося сбора proc/sysfs/journal там, где совместимы контракты отчётов. c340b44: единый snapshot meminfo для списка полей и derived unavailable; отсутствующее поле даёт unknown вместо ложного числа. Fixture точного вывода и missing field; CI 47862041336 и Recovery 47862041312 прошли. 3d4eec1: PSS shell read без отдельного awk на PID, проверка malformed/vanished, общий scalar emitter focused power report; full snapshot сохраняет multiline semantics. CI 47870065586 / Recovery 47870065472 прошли. Source review завершён: общий PSS/meminfo/power collection для совместимых отчётов; public privacy allowlist, FEL rescue, timed soak и suspend/bench имеют различные контракты. Объединять независимые snapshots во времени или переносить private data в public report нельзя. Сохранены standalone tools и opt-in, без новых служб.
- 🟢 Добавлен focused --power, общий с --memory и power allowlist полного snapshot. Отдельные режимы не запускают активные тесты, PSS/логи в --power не собираются, смешанные аргументы отклоняются (a9f7d3d).
- 🟢 Дополнительные focused display/inspect modes не нужны без конкретного потребителя: full report, journalctl/V4L2, --power и отдельная opt-in panel qualification покрывают нужные интерфейсы; rescue/public inventory имеют самостоятельные контракты. Решение зафиксировано в diagnostics/README.md.
- 🟢 Тяжёлые бенчмарки функционально отделены opt-in --bench/--panel, не выполняются по умолчанию и в focused modes. Отдельный пакет пока не создан: малый shell-код и общий on-demand timing helper остаются доступными без новых служб; проверить экономию перед изменением состава payload.
- 🟢 Сохранены read-resume-diagnostic, pb626-soak, диагностика сна, питания, SPL; нет нового daemon.
- 🟡 Физический overnight soak; сохранить данные до установления root cause.

## 13. Тесты

- 🟢 systemd-analyze verify, udevadm verify, dpkg --verify и проверка установленного payload.
- 🟢 Проверка графа установленной ARM rootfs: 4f6e614 расширяет systemd-analyze verify на реальные default/multi-user/sleep/suspend/poweroff/reboot targets; отказ при сообщении о разрыве цикла даже при exit 0. CI/Recovery 47883134673 / 47883134772 PASS. Физические boot/wake/shutdown остаются §15. Сохранить функциональные fixtures и policy assertions. 47885218601 FAIL: явное Before=sockets.target из Debian ssh.socket образует цикл через boot-select/basic.target. c4ef6d6 заменяет неработающий drop-in локальным unit, сохраняя socket activation, порт, SSH guard и оба запрета запуска; CI/Recovery 47889972832/47889972856 PASS. Повторная ARM 47890372262 PASS, Debian rootfs 146879205050: Installed boot/suspend/shutdown unit graph: OK; Installer validation и Qualification PASS. Физические сценарии отдельно.
- 🟢 Жесты, config replacement/deletion, manual OSK, pure HID pair, report timing/busy endpoint, actual storage backend.
- 🟢 HID trace replay fixture проверяет точные mouse reports и отказ при нарушении хронологии (86a6bc5; CI 47849646129).
- 🔴 Дополнительные тесты касание→действие вне HID. Host CI теперь выполняет полный keyboard fixture (Xvfb, D-Bus, Openbox, GTK/AT-SPI, xterm), включая restart/focus и manual lifetime; 47861484183 прошёл. Реальные XI2 touch sequences и остальные действия остаются.
- 🟢 Тесты модели storage actions и backend mount/unmount, пустого/недопустимого пути, disabled metadata (CI 47843337611).
- 🟢 Интеграционный fixture прямого асинхронного запроса через установленный backend с mock provider, проверкой busy, refresh и неизменённого draft (db0d34c); обе ориентации прошли в полной сборке 47844206940.
- 🟢 Проверки bounds по пикселям Xvfb для трёх тем, размеров 10/23/40 и всех уровней Wi-Fi/особых состояний (2f95efb; CI 47846525440, Recovery 47846525457).
- 🟢 Интеграционная проверка replacement/missing icon и размера прошла в полной ARM-сборке 47857253319.
- 🟢 Replay HID через установленный ARM binary (5add48f) прошёл в полной ARM-сборке 47857253319.
- 🟡 Реальный статусбар и dirty regions быстрых кнопок на устройстве.
- 🟢 Battery parser/failure/critical sequences, восстановление power policy, buttons, locks, session events/privilege boundary.
- 🟢 Матрица USB mode transaction и отдельные состояния gadget/resume на fixture с обычными файлами (53f90c6, 5add48f).
- 🟡 Оставшиеся fault combinations на configfs/FunctionFS и межсервисных границах. Реальные configfs/FunctionFS и service boundaries под unplug/suspend; host matrix уже выполнена.
- 🟡 Физические отказы и восстановление.
- 🟢 E Ink quantization/transitions/packed/scalar/scan reuse, XDamage, rotation/strip/depth, gauge tiles, prepare/commit, SPL emulation, DT equivalence, CID/bounds/final partial chunk/CRC/SHA/recovery fixtures.
- 🟢 Новые тесты startup exit status/bridge ownership и PSS enumeration пройдены в CI 47839995065 и 47840324227.

## 14. Документация

- 🟢 BOOT.md и BT0-uncaged/README.md: исторически успешные deep-resume trials отделены от полной текущей квалификации.
- 🟢 RELIABILITY.md: SSH socket; power-features.md: Bypass; SESSION-VISUALS.md: события и final-frame; DESKTOP-BOUNDARY.md: состав DE и удалённый theme generator; bug-report journal paths.
- 🟢 CLEANUP-PLAN.md: план, checkpoint history, проверенные ревизии и evidence. Настоящий CLEANUP-STATUS.md: подробный текущий реестр.
- 🟢 Установлено: shutdown.pgm не используется текущим final-frame; пользовательский файл не удаляется.
- 🟢 Установлена история: bc2c2f5 (30 ноября) заменил board-owned picker на optional session PGM; 5ef973b (1 декабря) намеренно заменил provider/PGM на reset панели, исключил событие из адаптера и сократил timeout 90→15 s. Это произошло до baseline; оптическую причину отдельно не утверждать. Ссылки и границы доказательства в SESSION-VISUALS.md.
- 🟡 Решить необходимость восстановления; при необходимости реализовать и проверить итоговую панель.
- 🟢 PB626_FULL_QUALIFICATION.md отделён от PB626_QUALIFICATION_HISTORY.md; все 696 строк таблицы и семь прежних якорей сохранены, исторические PASS не приписаны текущей ветке (62e0fcc; CI 47851940308, Recovery 47851940302).
- 🔴 Сверить остальные документы, ссылки и исторические выводы по мере завершения работ. Проверены обычные относительные inline Markdown-ссылки во всех 38 .md; найдена одна ссылка на удалённый test-resume-diagnostic.py. efa3a2d: файл подтверждён в опубликованной 960b71e и ссылка закреплена на ней; локальная 8042c3d недоступна через API. Историческое утверждение о PASS сохранено; внешние ссылки, anchors и остальные содержательные утверждения не объявлены проверенными. Stage 19: проверены все 38 Markdown на inline anchors, все 7 исторических ID в матрице и архиве существуют; исправлена устаревшая ссылка на halo experiment. Уточнены SSH и OSK, pstore blocker в актуальных docs. Полная сверка всех исторических утверждений не подменяется проверкой ссылок.
- 🟢 Исторические доказательства и точные build/CI references сохранены.

## 15. Физическая квалификация перед main

- 🟢 На cf633e2 полная ARM-сборка 47830849941, CI 47830860524 и Recovery 47830860506 завершились успешно.
- 🟢 Все программные изменения этапа 8 прошли CI и Recovery на c824f4a (47840324227 / 47840324519).
- 🟡 Полная сборка этапа 8: [47840849094](https://github.com/BlackF1re/pb626-linux/actions/runs/47840849094), ревизия bdccfff, отменена при запуске этапа 9 (branch concurrency). CI 47840867349 и Recovery 47840866980 прошли.
- 🟢 Программные изменения этапа 9 до e69e35b прошли CI 47843337611 и Recovery 47843337273.
- 🟢 CI 47844221538 и Recovery 47844221505 на 2338195 прошли.
- 🟢 [Полная сборка этапа 9](https://github.com/BlackF1re/pb626-linux/actions/runs/47844206940) завершилась успешно на 2338195, включая Debian rootfs и установленный storage fixture.
- 🟢 CI и Recovery для 219d48f, 24ada3e, 876775e прошли.
- 🟢 Итоговые CI 47846953008 и Recovery 47846953079 на d11a354 прошли.
- 🟢 CI/Recovery для 67996ad, 8db22d9, c549258, ded3f21, 36fa47b прошли.
- 🟢 CI 47849646129 и Recovery 47849646059 на 86a6bc5 прошли.
- 🟢 Полная сборка объединённых этапов 10–11 [47850139771](https://github.com/BlackF1re/pb626-linux/actions/runs/47850139771) на b983cbf завершилась успешно; не подтверждает более поздние изменения.
- 🟢 Полная сборка этапов 12–13 [47857253319](https://github.com/BlackF1re/pb626-linux/actions/runs/47857253319) на b8963fa завершилась успешно; не включает последующие изменения этапа 14.
- 🔴 Сравнить весь состав финальной прошивки с baseline. Реальные audit b983cbf и b8963fa: 22 878 → 22 863 объектов, 15 ожидаемых удалений, 0 новых/изменённых metadata, 40/42 изменения содержимого; версии трёх проектных пакетов изменились, набор пакетов тот же (47860611144 / 47861802808, artifacts 16078676827 / 16079595093). Emitted manifest b8963fa проверен. d2f90b8: audit 47877328921 и расширенный 47878535376 (artifact 16085877379), 43 content changes, hardlink topology совпала, список 12 опубликованных артефактов совпал. Native 20→21 файл (inventory), Recovery 17→17, Windows Installer 85→87 (layout JSON и serial module), Diagnostics 5→5; 0 удалений внешних файлов. Изменения SHA256 зафиксированы; DTB native, config, modules digest, BT0 menu unchanged, но zImage/raw и recovery binaries изменились. На этих ревизиях ACL/xattrs ещё не проверялись; полный повтор для итоговой ревизии остаётся. 98db528: расширенный audit read-only ext4 (47893440297, artifact 16092497388) успешно сравнил ACL/xattrs по путям и SHA256 бинарных значений: 1 путь в каждом образе, diff пуст; rootfs 15 removals/45 contents changes, hardlinks unchanged. 47894356087 (artifact 16094376056) на a0fb499: 22 878→22 862 путей, 17 удалений (прежние 15 и SSH drop-in с каталогом), 1 новый /etc/systemd/system/ssh.socket, 1 изменение цели multi-user.target.wants/ssh.socket, 45 изменений содержимого. Hardlinks, ACL/xattrs, набор пакетов и имена артефактов совпали; внешние файлы Native 20→21, Recovery 17→17, Windows Installer 85→87, Diagnostics 5→5, удалений нет. Не считать выводы по tar доказательством обычных метаданных/байтов/топологии hardlink именно ext4. 650d30f расширяет существующую процедуру audit для потоковой проверки фактического ext4 и сверки с соответствующим tar; результат ещё нужен. Audit 47897068008 на a0fb499 и новый запрос на 2bbac32. Повторить на финальном образе.
- 🟡 Загрузка текущей прошивки; длительное бодрствование, overnight same-workload soak.
- 🟡 Длительный deep sleep, многократные sleep/wake, RTC, watchdog, abort/reset, аварийное восстановление.
- 🟡 USB все режимы и reconnect; Wi-Fi после boot/wake, интернет-индикатор.
- 🟡 Зарядка/limit/Bypass, solar light, тачскрин после сна, физические кнопки.
- 🟡 OSK, HID, жесты/выделение текста, статусбар, шторка.
- 🟡 Частичные E Ink updates, все ориентации, TPS65185 recovery, физические артефакты.
- 🟡 Штатное poweroff/reboot, состояние FAT/microSD/ext4.
- 🟡 Замеры RAM/PSS, CPU, refresh latency, энергопотребления и автономности в сравнении с baseline.
- 🟡 Финальная функциональная/аппаратная приёмка и merge после решения владельца.

Полная сборка этапа 14 [47862598464](https://github.com/BlackF1re/pb626-linux/actions/runs/47862598464) упала в Debian rootfs (146781334742): xterm fixture не смог выделить PTY (errno 19, отсутствовал devpts в chroot). d2f90b8 исправляет test-only namespace, a950e22 проверяет реальное выделение PTY для четырёх вариантов ptmx и teardown; CI 47868157618 / Recovery 47868157925 прошли. Повторная полная сборка [47867907266](https://github.com/BlackF1re/pb626-linux/actions/runs/47867907266) на d2f90b8 завершилась успешно, включая ARM xterm/GTK/Matchbox, installer validation и Qualification; runtime-изменения этапа 15 в неё не входят. Отдельная полная сборка этапа 15 [47877323492](https://github.com/BlackF1re/pb626-linux/actions/runs/47877323492) на 9a3db28 завершилась успешно (Debian rootfs, Windows installer, Installer validation и Qualification PASS); payload audits 47877328921 и 47878535376 прошли. Изменения stage 16 не входят в неё. Запрошена их полная сборка и расширенный audit 9a3db28.

## 16. Конечные критерии оставшейся работы

Не заводить бессрочные пункты «дальнейшая ревизия». Закрытие source review
не означает измеренную экономию или успешное физическое испытание.

- Jobs: c1b013f — software fixture PASS (47891406034); полная ARM qualification 47894356525 PASS.
- OSK: тест фокусировки Dillo/NEdit с открытием/закрытием; не применять
  эвристику ко всем окнам без проверки. Проверить реальные XI2 touch events.
- pstore: сначала доказать безопасный carveout и сохранность через reset
  с данным SPL; если невозможно, задокументировать отказ, не включать наугад.
- Systemd: 4f6e614 проверяет default/multi-user/sleep/suspend/poweroff/reboot
  и отвергает даже exit 0 с сообщением о разрыве цикла; установленная ARM
  rootfs 47890372262 PASS после исправления SSH. Физический boot/wake/shutdown отдельно.
- Документация: сверить оставшиеся утверждения об актуальной прошивке,
  внутренние anchors и исторические ссылки; не переписывать прошлые PASS.
- Итоговая поставка: успешная полная сборка точной финальной ревизии,
  повтор expanded payload audit, проверка ACL/xattrs или явное обоснование
  их отсутствия; устранить неожиданные различия.
- Аппаратные блокеры: конкретные logs/traces по §1, сравнение измерений
  и физическая матрица §15. Не считать перенос в жёлтый выполнением.

Stage 16: полный run 47880116082 PASS; expanded audit 47880115984 на
9a3db28 и 47884255591 на 347b110 PASS. В обоих 22 878 → 22 863 объектов,
15 запланированных удалений, 0 additions/metadata/hardlink changes,
45 изменённых содержимых, набор пакетов сохранён. Stage 17: запрос
полной сборки вместе с этим checkpoint, не считать её уже успешной.
