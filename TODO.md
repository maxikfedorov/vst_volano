
# План разработки и трекер итераций (TODO)

Статусы: `[ ]` — Ожидает, `[~]` — В работе, `[x]` — Готово.

---

## Итерация 1: Инфраструктура, Каркас JUCE и Интерактивный UI Педали (Skeleton)

### Итерация 1A: Разведка окружения, CMake/MinGW и RFC-архитектура (ЗАВЕРШЕНА)

- [x] **Аудит и унификация ассетов:** `педаль.png` -> `pedal_bg.png`, `крутилка.png` -> `knob.png`; измерены разрешения 1254x1254, альфа-канал, ориентация риски (отсутствует — UI рисует векторную риску), создан центрированный `knob_clean.png` 1024x1024.
- [x] **Калибровка сборочного окружения WSL2:** проверены/установлены `cmake` 3.22.1, `ninja-build` 1.10.1, `mingw-w64` (GCC 10-posix), нативный `g++` 11.4.0, Python-библиотеки в локальном `.venv` (`numpy`, `scipy`, `matplotlib`, `soundfile`, `Pillow`).
- [x] **Локализация JUCE:** `JUCE 7.0.12` закреплён git-сабмодулем в `/external/JUCE` (JUCE 8.x не поддерживает MinGW — см. отчет 1A).
- [x] **Генерация эталонных тестовых аудиофайлов (`/data/test_inputs/`):** `impulse.wav`, `sine_100hz.wav`, `sine_1khz.wav`, `sweep_20_20k.wav`, `dry_guitar_riff.wav` (48 кГц / 24-bit PCM).
- [x] **Проектирование архитектуры C++ классов и `layout.json`:** координаты 9 крутилок, 2 тумблеров, 8 кнопок головок, 3 футсвитчей и 3 LED сохранены в `/assets/layout.json`; сетка-оверлей в `/reports/iter_1A_plots/pedal_grid_overlay.png`.
- [x] **Отчет:** `/reports/iter_1A_report.md` сформирован, git-коммит сделан.

### Итерация 1B: Боевой каркас плагина, UI педали и Headless-рендерер (ЗАВЕРШЕНА)

- [x] **CMake-каркас:** `volante_dsp` (static), `VolanteAssets` (BinaryData), `volante_ui`, `VolanteClone` (VST3 + Standalone), `volante_cli`, `volante_ui_snapshot`; toolchain `cmake/toolchain-mingw-w64-x86_64.cmake`.
- [x] **Полное дерево APVTS:** 51 параметр — `CORE_PEDAL` (26), `ADV_DRIVE_FAT` (5), `ADV_TAPE_WOW` (5), `ADV_HEAD_MATRIX` (8), `ADV_SPACE_DYNAMICS` (3), `SYS_SETTINGS` (4); проверено совпадение ID с README.
- [x] **DSP-заглушки:** `ISaturationModule`, `IMultiHeadDelayLine`, `ISpaceModule` + pass-through реализации; `VolanteEngine` с мягким байпасом и сглаживанием; сквозной тракт проверен.
- [x] **UI педали:** кадрирование фона, антрацитовый фон `pedal_bg_dark.png`, 9 крутилок с векторной рисковой (`-135°..+135°`), 2 тумблера, 8 кнопок головок, 3 футсвича, 3 LED, топ-бар с Oversampling и `F12`.
- [x] **Debug Layout Mode:** сетка 50 px, контуры/ID, drag мышью, колесо = радиус, `Save Layout`/`Ctrl+S`, запись в `Documents/VolanteClone/layout.json` + буфер обмена; round-trip 25 контролов проверен.
- [x] **Snapshot UI:** `reports/iter_1B_plots/ui_snapshot_default.png`, `ui_snapshot_debug_mode.png`.
- [x] **Headless CLI:** `volante_cli` собран, все 5 сигналов отрендерены в `/data/iteration_1/` (32-bit float), Null Test = цифровой ноль, анализ сохранён.
- [x] **Windows-сборка и деплой:** `VolanteClone_VST3` (15.7 MB) и `VolanteClone_Standalone` (17.1 MB) собраны MinGW, задеплоены в per-user VST3; `deploy_vst3.sh --system` добавлен для UAC-варианта.
- [x] **Отчет:** `/reports/iter_1B_report.md` сформирован, git-коммит сделан.

---

## Итерация 2: MVP DSP — Мультиголовочный Дилей и Базовая Сатурация

### Итерация 2A: EDA, математика и импульсная валидация линии задержки (ЗАВЕРШЕНА)

- [x] **Кольцевой буфер:** `nextPowerOfTwo(ceil(sr * 5.0))` = `262144` (@48 кГц), `524288` (@96 кГц); адресация `index & mask`; проверена задержка 4-й головки 4000 мс при `P_TIME=2000` + `P_SPEED=Half`.
- [x] **4-точечная кубическая интерполяция Лагранжа:** коэффициенты при `frac=0` ровно `[0,1,0,0]`, сумма коэффициентов 1 ±1.45e-7, непрерывность на границах целых задержек.
- [x] **HeadMatrix:** канонические сетки Even/Triplet/Golden/Silver + непрерывный линейный морфинг `P_SPACING`; `P_SPEED` Half/Norm/Double (×2/×1/×0.5); constant-power pan; `H_PB` Off/Half/Full; `ADV_H*_GAIN/OFFSET`.
- [x] **TapeModulation:** Wow (0.5–1.2 Гц, два некратных синуса, до ±3.5 мс), Flutter (7–14 Гц + отфильтрованный шум, до ±0.4 мс), фазовые сдвиги по головам.
- [x] **Сглаживание времени:** по-сэмпловый one-pole (τ = 70 мс) + линейная рампа цели внутри блока; устранены staircase-сайдбенды на свипе `P_TIME`.
- [x] **Dry/Wet:** dry всегда 1.0 (0.0 при `SYS_KILL_DRY`); `P_ECHO_LVL` 0→0.0, 7→1.0, 10→2.0 linear; soft bypass закрывает вход в ленту, хвост/фидбэк доигрывают.
- [x] **Feedback:** `H_FB_1..4` + `P_REPEATS` с мягким лимитером при >95%; измеренный коэффициент повторов 0.600, 110% не взрывается.
- [x] **CLI:** `--param ID=VALUE`, `--sweep ID=START:END`, `--tail`, `--warmup`, `--selftest-lagrange`; стерео-выход для панорамирования.
- [x] **Валидация:** 48/48 измерений тайминга в пределах ±1 сэмпла (max 0.7472), 22 WAV в `/data/iteration_2/`, графики и JSON в `/reports/iter_2A_plots/`.
- [x] **Moduleinfo:** `juce_vst3_helper` собран под MinGW, `deploy_vst3.sh` генерирует `moduleinfo.json` под Wine с безопасным fallback.
- [x] **Отчет:** `/reports/iter_2A_report.md` сформирован, git-коммит сделан.

- [ ] **2B (Боевой код — ЗАКРЫТИЕ MVP):**
  - [x] Линия задержки с 4 головками (`H_PB_1..4`, `H_FB_1..4`, `H_PAN_1..4`, `P_TIME`, `P_SPACING`, `P_SPEED`) — ядро готово в 2A.
  - [x] Базовая модуляция `P_MECH` (Wow + Flutter) — ядро готово в 2A.
  - [ ] Фильтры в петле (`P_WEAR`, `P_LOW_CUT`) и зависимость потолка `Wear` от `P_SPEED`.
  - [ ] Базовый мягкий сатуратор `P_REC_LVL`, фильтры `ADV_PRE_TIGHT/POST_BUMP/FIZZ_TAME`, оверсэмплинг.
  - [ ] Базовый диффузор `P_SPRING` (*Warm Cloud*), `ADV_SMEAR`, `ADV_DUCKING`.
  - [ ] Футсвитчи `FS_ON` (tails), `FS_FAV` (Hold/Infinite), `FS_TAP` (tap tempo 100–2000 мс, 2–4 нажатия).
  - [ ] Tap Tempo -> обновление `P_TIME` в APVTS; синхронизация LED.
  - [ ] Прогон через `volante_cli`, аудио-примеры, сборка/деплой VST3 и отчет `/reports/iter_2B_report.md`.

---

## Итерация 3: Алгоритмический «Жир» (Zero-Fizz Fat Saturation Engine)

- [ ] **3A (EDA/Калибровка):** Анализ референсных кривых (Saturn 2 / Decapitator / El Capistan / Thall Amp), математическое моделирование каскада `Pre-HPF -> Asymmetric Hysteresis WaveShaper -> Post Sub-Bump + Moog Ladder LPF`.
- [ ] **3B (Боевой код):**
  - [ ] Внедрение `juce::dsp::Oversampling` (`2x/4x/8x`).
  - [ ] Реализация 3 режимов `ADV_SAT_TOPOLOGY` (*El Cap Tape*, *Moog Ladder Fat*, *Thall Low-Chug*) и параметров `ADV_SAT_ASYM`, `ADV_PRE_TIGHT`, `ADV_POST_BUMP`, `ADV_FIZZ_TAME`.
  - [ ] Спектральный тест гармоник (проверка доминирования четных гармоник 2f/4f и отсутствия алиасинга выше 8 кГц). Отчет `/reports/iter_3B_report.md`.

---

## Итерация 4: Пространство, Деградация ленты и Динамика (El Capistan / Timeline)

- [ ] **4A (EDA) -> 4B (Боевой код):**
  - [ ] Продвинутая физика ленты: `Crinkle`, `Dropouts`, `Splice`, стерео-азимут (`ADV_AZIMUTH`).
  - [ ] Расширение слота `P_SPRING` до полноценного модуля `ISpaceModule`: *Warm Cloud*, *Timeline Smear* (размытие атаки внутри петли) и *Dark Sub-Shimmer (-1 Oct)*.
  - [ ] Реализация динамического дакинга (`ADV_DUCKING`). Отчет `/reports/iter_4B_report.md`.

---

## Итерация 5: Выдвижная панель Advanced UI, Пресеты и Финальная полировка

- [ ] **5A (UX Layout) -> 5B (Боевой код):**
  - [ ] Реализация выдвижного дока `ADV_DRAWER` в нижней части окна с 4 категориальными табами слева.
  - [ ] Эффект **Contextual Spotlight**: при открытии вкладки в Advanced-панели или правом клике по крутилке педаль плавно диммируется, подсвечивая активные органы управления на корпусе педали.
  - [ ] Топ-бар с менеджером пресетов (XML/JSON), кнопками `Kill Dry`, `Oversampling` и заводским банком пресетов (*Nostalgic Tape*, *Moog Fat Lead*, *Thall Ambient Clean*, *Golden Cloud*).
  - [ ] Профилирование нагрузки на CPU и финальный отчет `/reports/iter_5B_report.md`.

---

## Бэклог / Идеи и Фиксы (Заполняется по ходу разработки)

- [ ] Проверить плавность питч-шифтинга при резком вращении ручки `Time` в Ableton Live.
- [ ] Калибровка точных координат `layout.json` после первого запуска UI.
