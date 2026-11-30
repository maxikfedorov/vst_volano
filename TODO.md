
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
- [x] **Полное дерево APVTS:** 56 параметров — `CORE_PEDAL` (31), `ADV_DRIVE_FAT` (5), `ADV_TAPE_WOW` (5), `ADV_HEAD_MATRIX` (8), `ADV_SPACE_DYNAMICS` (3), `SYS_SETTINGS` (4); проверено совпадение ID с README.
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

### Итерация 2B: Боевой магнитный тракт и закрытие MVP (ЗАВЕРШЕНА)

- [x] **Record/feedback тракт:** `readHeadsBlock -> input + feedback -> SaturationModule -> LoopFilters -> writeBlock`; внутренний блок 64 сэмпла, каждый повтор проходит через магнитную запись.
- [x] **Loop-фильтры:** 12 дБ/окт `P_LOW_CUT` (20…380 Гц) и `P_WEAR` (14 кГц…1.2 кГц, Q 0.85…0.92); `P_SPEED` ×0.65/1.0/1.35; bypass при 0/0 для чистого 2A-регресса.
- [x] **Сатурация:** oversampling 1x/2x/4x/8x, Pre-Tight HPF, асимметричный вейвшейпер + DC Blocker, Post Sub-Bump 75 Гц, Fizz Tame LPF, auto-gain `1/drive`.
- [x] **P_TYPE:** Studio (bias 0.18), Drum (bias 0.38, mid focus +2.5 дБ @900 Гц), Tape (bias 0.25, Head Bump +3.5 дБ @75 Гц).
- [x] **Warm Cloud:** 4 all-pass диффузора, стерео cross-feedback, демпфирование 3.5 кГц, модуляция, `ADV_SMEAR`, `ADV_DUCKING`.
- [x] **FS_ON:** soft bypass входа, dry 1.0 / 0.0 при Kill Dry, wet-silence 0.0; хвост/feedback продолжают работать.
- [x] **FS_FAV:** рампа feedback 400 мс до 106 %, стабильный Hold (std/mean 0.041, peak 0.283), безопасный `tanh`-лимитер.
- [x] **FS_TAP:** обновление `P_TIME` со 2-го клика, усреднение последних 3 интервалов, окно 100…2000 мс, сброс после 2.5 с; тест 500 мс pass.
- [x] **Валидация MVP:** `validate_mvp_2b.py` — THD/чётные гармоники/DC, алиасинг 7 кГц (46.3 дБ), старение повторов (−22 дБ @5 кГц), Warm Cloud, FS_FAV, FS_ON, Tap Tempo, 3 гитарных пресета.
- [x] **Сборка/деплой:** VST3 18.07 MB + Standalone 17.91 MB, `moduleinfo.json` через Wine, per-user deploy, отчёт `/reports/iter_2B_report.md`.

---

### Итерация 2C: DAW UX, Top-Bar, Tempo Sync, Mix и Time Warp (ЗАВЕРШЕНА)

- [x] **Вращение спрайта крутилки:** `knob_clean.png` и векторная риска вращаются вместе на `-135°..+135°` вокруг центра; контактная тень статична и нарисована под спрайтом.
- [x] **Кнопки без паразитных колец:** убраны декоративные окружности вокруг 8 кнопок головок и 3 футсвитчей в обычном режиме; контуры остаются только в `F12 Layout Debug`.
- [x] **Анимация нажатия:** `+2 px` вниз, масштаб `0.96x`, затемнение/внутренняя тень; активное состояние — мягкое радиальное свечение тела кнопки/LED.
- [x] **Размер и масштабирование окна:** дефолт `986×663` (85 %); нативный `ResizableCornerComponent`, фиксированные пропорции, лимиты `60…150 %`; пресеты `75/85/100/125/150 %` в Settings.
- [x] **Top-Bar:** `FEDOROV / VOLANTE`, Undo/Redo (`juce::UndoManager`), Presets (`<`, список, `>`, Save, Save As...), A/B + Copy, SYNC, WARP, ADVANCED, Help `?`, Settings `...`.
- [x] **5 заводских пресетов + Init:** Warm Tape, Fat Drum, Golden Cloud, Silver Ambient, Studio Clean; сохранение/загрузка XML в `Documents/VolanteClone/Presets`.
- [x] **A/B:** независимые снимки состояния APVTS в памяти, мгновенное переключение A/B и Copy.
- [x] **Help Mode:** английские всплывающие карточки с заголовком, описанием и модификаторами для всех контролов; вне Help Mode тултипы отключены.
- [x] **`P_MIX`:** новая ручка Mix `0…100 %` (default 50 %), equal-power Dry/Wet; `P_ECHO_LVL` переведён в мастер/буст `-12…+6 dB` (0 dB = unity).
- [x] **Tempo Sync:** чтение BPM из `getPlayHead()` с fallback 120; `P_SYNC_DIV` (11 длительностей); при SYNC ручка Time переключает ноты (`1/8D` при 120 BPM = 375.0 ms).
- [x] **Time Warp / Whammy:** `P_WARP_ON`, `P_WARP_AMOUNT`, `P_WARP_SPEED`; медленный LFO + envelope-triggered модуляция `±15…80 ms`; демо `data/iteration_2c/guitar_time_warp_whammy.wav`.
- [x] **Шаг крутилок:** по умолчанию музыкальные шаги (`Time` 5 ms, `Repeats` 1 %, остальные 0.1, Mix 1 %); **Alt+Drag** (и Shift+Drag) — плавная тонкая настройка без шага.
- [x] **Педаль v2:** прозрачный `pedal_bg_v2.png` на белом фоне; все 9 крутилок увеличены до радиуса 58 (чуть меньше кольца SPACING).
- [x] **Валидация:** `validate_iter_2c.py` — Tempo Sync 375.0 ms (0 samples), Mix 0/100, Time Warp pitch std 126 Hz, гитарный демо-рендер без клиппинга; 2A/2B регрессы обновлены.
- [x] **Сборка/деплой/отчет:** Windows VST3 + Standalone, `moduleinfo.json`, per-user deploy, `reports/iter_2C_report.md`, скриншоты `reports/iter_2C_plots/ui_2c_*.png`.

---

### Итерация 2D: UI Geometry & Visual Polish (ЗАВЕРШЕНА)

- [x] **Фон и кадрирование:** удалена серая прямоугольная плашка; `pedal_bg_v2.png` композитится на единый белый фон с alpha-silhouette тенью. Bbox педали + ровно 28 px воздуха, design surface `1160 × 842`.
- [x] **Единый ресайз:** весь UI вынесен в `mainContent` и масштабируется одним `AffineTransform::scale()`; Top-Bar, педаль, шрифты и `layout.json` сохраняют геометрию. Default `986 × 716`, corner, fixed aspect, 60…150 %.
- [x] **Центрирование крутилок:** `inspect_assets.py` определяет центр серебристого диска по границе, пересобирает `knob_clean.png` с subpixel-центром `(512,512)`. Автотест 0/90/180/270°: pair drift **0.0014 px**, raw **0.9385 px**.
- [x] **Размер крутилок:** радиус **51** для восьми ручек и **47** для `SPACING`; `TIME` и пунктирное кольцо не перекрываются.
- [x] **Кнопки/тумблеры/футсвитчи:** убраны зелёные квадраты (unclipped radial glow с alpha→0), тумблеры получили нейтральный хромированный рычажок без зелёного пятна, футсвитчи светятся только LED.
- [x] **TIME + нота:** кнопка SYNC убрана из Top-Bar. Иконка `♪` справа от `TIME`: яркая = Tempo Sync (default), 25 % opacity = ms. `SYS_TEMPO_SYNC` default `true`; `Shift+Drag` по TIME или клик по ноте переключает режим.
- [x] **Popup:** `1/4T` / `1/8D` без суффикса `ms`; `ms` только в free-режиме. Автотест `time_label_test.json` pass.
- [x] **Top-Bar:** Undo/Redo — векторные `↶`/`↷`; A/B — `[A] [>] [B]` с copy-current-to-other; Settings — вертикальные `⋮`; ADVANCED — компактная панель под Top-Bar, не закрывает верхний ряд ручек.
- [x] **Снапшоты:** `reports/iter_2D_plots/ui_2d_default.png`, `ui_2d_resized_75pct.png`, `ui_2d_resized_125pct.png`, `ui_2d_help_tooltip.png`.
- [x] **Сборка/деплой/отчет:** Linux + Windows targets, `moduleinfo.json`, per-user deploy, `reports/iter_2D_report.md`, git-коммит.

---

### Итерация 2E: CV-посадка на pedal_bg_v3 и фото-тумблеры (ЗАВЕРШЕНА)

- [x] **Ассеты:** `pedal_bg_v3.png`; `рычаг вверх/середина/вниз.png` → `assets/switch_up/mid/down.png`; добавлены в `VolanteAssets`.
- [x] **Нормализация спрайтов:** `src/scripts/prepare_switch_sprites.py` — холст 768 × 768, центр гайки `(384, 384)`, диаметр гайки 500 px, drift `pass` (`switch_sprite_alignment.json`).
- [x] **CV-калибровка:** `calibrate_v3_layout.py` — 11 колец, 11 зелёных линз, 3 футсвитча; строгие строки/парные колонки, ошибка < `0.01 px`; proof `reports/iter_2E_plots/v3_calibration_proof.png`.
- [x] **Геометрия:** design surface `870 × 637`, Top-Bar `48 px`, default `100 %`, лимиты 740×541…1305×956, масштабы 85/100/115/130/150 %; базовый transform `0.729864`.
- [x] **Тумблеры:** PNG-спрайты вместо вектора; семантика по подписям `TYPE` Studio/Tape/Drum → down/mid/up, `SPEED` Double/Norm/Half → down/mid/up; дрейф базы `0.0 px`.
- [x] **Свет:** OFF — матовая линза без наклеек; ON — core + halo `2.2·r_lens`; LED Δ яркости `82.6…84.7`, гало +`6.8…8.8` зелёного.
- [x] **Top-Bar:** скрыт `ADVANCED`, белая векторная `MIX`, новые `Undo/Redo`, кнопки 28 px / шрифт 13.5 px.
- [x] **Снапшоты:** `ui_2e_default.png`, `ui_2e_switch_down/mid/up.png`, `ui_2e_leds_off/on.png`, `ui_2e_help_tooltip.png`, `ui_2e_debug_mode.png`, `ui_2e_resized_85/150pct.png`, коллаж `ui_2e_switches_states.png`.
- [x] **Валидация:** `src/scripts/validate_ui_2e.py` — 27/27 pass, `ui_2e_validation.json`.
- [x] **Сборка/деплой/отчет:** Linux snapshot + Windows VST3/Standalone (20 MB), `moduleinfo.json`, per-user deploy, `reports/iter_2E_report.md`, git-коммит.

---

## Итерация 3: Алгоритмический «Жир» (Zero-Fizz Fat Saturation Engine) + UI/UX Hotfix (ЗАВЕРШЕНА)

- [x] **3A/3B (единый проход):** реализован полный каскад `Pre-Tight HPF 85…130 Hz -> Pre-Mid Push 450…850 Hz -> topology shaper -> DC 10 Hz -> Post Sub-Bump 68…82 Hz -> Moog 4-pole Ladder 4.5…5.2 kHz -> auto-gain + soft ceiling −0.5 dBFS`.
- [x] **Tape:** Jiles-Atherton / Langevin гистерезис с состоянием домена и bias; подтверждена открытая петля `B/H` (area `0.0194` при rec 2, split `0.044`).
- [x] **Drum:** двухкаскадный асимметричный tube/diode waveshaper; `2f` выше `3f` на `9.7…10 dB`, `4f` выше `5f`.
- [x] **Studio:** кроссовер 160 Hz, компрессор низа 4:1 + лёгкая октава, плотный асимметричный верх со срезом `5.2 kHz`.
- [x] **Auto-gain:** `drive^-0.78` + density lift, рост субъективной плотности `Rec 3→10 = +2.29 dB`, пики без клиппинга.
- [x] **Spectral Zero-Fizz:** улучшение отношения `Low+Even / Fizz >7 kHz` против наивного hard-clipper на `74.8…80.7 dB` (100 Hz) и `13.5…24.8 dB` (1 kHz).
- [x] **Mechanics:** Wow `±6.3 ms`, Flutter `±0.85 ms`, Crinkle с амплитудной модуляцией; **Time Warp** default amount `6.5`, глубина `×1.35` (до `≈108 ms`), отзывчивый envelope; иконка Warp +17 %.
- [x] **UI:** линзы в компонентах `3·r_lens` без квадратного клиппинга; все крутилки `R=58`; `MIX` радиус `8.75 px`; PNG Undo/Redo из `assets/arrow_undo.png` / `arrow_redo.png`; Save — иконка дискеты `assets/save.png`; `time_warp.png` слева от `TIME`; `WARP` убран из Top-Bar; нативный ресайз отключён, леттербокс тёмный, Top-Bar на всю ширину; сравнение контактной тени ON/OFF.
- [x] **Валидация:** `src/scripts/validate_iter_3.py` — **43/43 pass**, `reports/iter_3_plots/ui_3_validation.json`; графики `hysteresis_loops.png`, `zero_fizz_spectrum.png`, `fat_drive_loudness.png`; коллаж `visual_summary_collage.png` (6 панелей).
- [x] **Post-fix:** Jiles-Atherton инициализируется по первому сэмплу (без холодного НЧ-транзиента); PNG-стрелки подключены; музыкальные рендеры перегенерированы.
- [x] **Рендеры:** 4 гитарных файла в `data/iteration_3/` (`tape_hysteresis`, `moog_fat_drum`, `thall_tight_studio`, `time_warp_enhanced`), 0 клипов/NaN.
- [x] **Сборка/деплой/отчет:** Linux VST3 + Standalone + CLI + snapshot, Windows VST3/Standalone 21 MB, `moduleinfo.json`, per-user deploy, `reports/iter_3_report.md`, git-коммит.

---

## Итерация 4: Пространство, Деградация ленты и Динамика (ЗАВЕРШЕНА)

- [x] **4A (EDA) -> 4B (Боевой код):**
  - [x] Loop-safe gain staging: весь положительный makeup вынесен после точки съёма feedback; внутри петли `loopNorm + tanh`; `EnergyGuard` 10 ms RMS, потолок `+6 dBFS`, NaN/Inf/denormal flush.
  - [x] `Clickless TopologySwitcher`: отдельные фильтры/DC/JA-состояния на топологию, прогрев 20 ms, линейный кроссфейд 20 ms, `P_REC_LVL` smoothed 30 ms.
  - [x] Продвинутая физика ленты: `Splice`, `Dropouts`, стерео-азимут `ADV_AZIMUTH` (`0…45 µs` + HF-шелф).
  - [x] `ISpaceModule` расширен: *Warm Cloud*, *Timeline Smear* (4 коротких all-pass + микро-LFO), *Dark Sub-Shimmer* (dual-head −1 oct, Hermite-3, Hann crossfade, HPF/LPF).
  - [x] HiDPI: `SpriteMipCache` (128/160/192/256 px), контактная тень по умолчанию OFF, тумблеры на двух спрайтах (Up = down flipped).
  - [x] Distressor-style `IN`/`OUT` LED-метры (6 LED, 30 Hz, atomics) и `TapeVisualizer` (4 головки, уровни, Wow/Flutter, splice marker).
  - [x] Окно: `setConstrainer(nullptr)`, `setResizable(false,false)`, фиксированные `870×637`.
  - [x] Валидация `validate_iter_4.py` — **18/18 PASS**; регресс `validate_iter_3.py` — **43/43 PASS**.
  - [x] Коллаж `reports/iter_4_plots/visual_summary_collage.png`, отчет `reports/iter_4_report.md`, Linux/Windows сборка и deploy.

---

## Итерация 5: VolanteClone v1.0 — Advanced Drawer, Spotlight и финальная полировка (ЗАВЕРШЕНА)

- [x] **5A/5B (единый релизный проход):**
  - [x] `AdvancedDrawerComponent`: выдвижной нижний док, 4 вкладки, анимация 180 ms / 60 Hz cubic ease, верх `y=358` под чёрной накладкой.
  - [x] **Contextual Spotlight:** затемнение `rgba(10,12,14,0.52)`, окна и кольца вокруг целевых контролов. Линия-лассо отключена и оставлена в коде как запаркованная идея.
  - [x] Neural DSP-контроллеры `ModernKnobComponent` + `SegmentedControl`; все `ADV_*`, `H_PAN_*`, `P_WARP_*`, `P_OUTPUT` подключены.
  - [x] Новый Top-Bar: 3 кластера, Undo/Redo, A/B, пресеты 150 px, Save, морф-иконка Advanced, MIX + OUTPUT + IN/OUT LED + `⋮`; Help Mode перенесён в Settings; статус и TAPE убраны.
  - [x] `P_OUTPUT` (`-24…+12 dB`) и финальный лимитер `-0.1 dBFS`; внутренний `EnergyGuard` петли оставлен на `+6 dBFS`.
  - [x] Toggle Mip Cache `64/96/128/160`, Gaussian blur 0.85 и matte highlights 225; `Up` = flipped down.
  - [x] Геометрия: `SPACING` в центре пунктирного круга (ΔX `-4.3668 px`), левые 4 крутилки сдвинуты; воздух 56 px.
  - [x] Help-карточки: 14.5/13/12 px, radius 8, подробные описания диапазонов и модификаторов.
  - [x] 6 заводских пресетов v1.0 + Init.
  - [x] Валидация `validate_iter_5.py` — **65/65 PASS**; отчёт `reports/iter_5_report.md`; коллаж; Linux/Windows сборка и deploy.
  - [x] Финальный git-коммит v1.0.

---

## Итерация 5B: VolanteClone v1.1.1 — Golden Master (ЗАВЕРШЕНА)

- [x] **Critical DSP fix:** точная zero-point компенсация `f(0, G, bias)` для Tape JA / Moog Fat / Thall Tight + zero-signal bias gate (`-75 dBFS`).
- [x] **Silence sweep test:** `REC LEVEL 0→10→0`, `Repeats 90%`, `Mix 100%`, `Output +12 dB` → пик **< -120 dBFS** на всех трёх топологиях.
- [x] **WaveformPreviewComponent:** высота 72 px до нижней кромки, blueprint grid без подписей осей; 4 разных графика на 40 FPS.
- [x] **Spotlight halos:** `addEllipse` R=63 source px; прямоугольник только для блока 8 кнопок головок; подписи не перечёркнуты.
- [x] **AboutOverlayComponent:** кликабельный логотип, карточка Credits, закрытие `[ × ]` / вне карточки / `Esc`.
- [x] **F12 Debug Layout удалён:** клавиша, меню, отрисовка, drag/wheel, layout save helpers и `SYS_UI_DEBUG`.
- [x] **UX polish:** hover-курсоры, double-click reset всех крутилок; кнопки `OFF/HALF/FULL + FB` из HEAD MATRIX удалены.
- [x] **Time Warp modes:** `Smooth LFO / Snap Back / Random Snap` (`P_WARP_MODE`); при нотке у `TIME` сетка скачков синхронизируется с темпом (`P_WARP_SYNC_DIV`) по PPQ хоста, глубина 2–32 % delay time, а `WARP SPEED` перестраивается в `WARP DIV`.
- [x] **Валидация/коллаж:** `validate_iter_5b.py` — **33/33 PASS**, `reports/iter_5b_plots/visual_summary_collage.png`.
- [x] **Versions:** git tag `v1.0.0`, `backups/v1.0.0/`, `changelog.md`; v1.1.0 в CMake/About/deploy.
- [x] **Сборка/деплой:** Linux CLI + snapshot, Windows VST3/Standalone; per-user deploy (system заблокирован, Ableton запущен).
- [x] **Отчёт:** `reports/iter_5b_report.md`.

---

## Итерация 6: VOLANO v1.2 — ребрендинг, Ping-Pong, производительность (ЗАВЕРШЕНА)

- [x] **6.1 Ребрендинг:** `VOLANO` / `FEDOROV`, `PLUGIN_CODE Vlno`, `VOLANO.vst3` / `VOLANO.exe`, Top-Bar `FEDOROV / VOLANO`, About `VOLANO v1.2 (by FEDOROV)`, пресеты `Documents/FEDOROV/VOLANO/Presets/`.
- [x] **6.1 Калибровка v4:** `calibrate_v4_layout.py` — 11 колец, 11 зелёных линз/LED, 3 футсвитча, dotted SPACING; `layout.json` под `1536×1024`, 56 px воздуха, `v4_calibration_proof.png`, `v4_vs_v3_delta.json`.
- [x] **6.2 Advanced Drawer:** ровно 3 вкладки, HEAD MATRIX удалён из UI; параметры головок в APVTS сохранены.
- [x] **6.2 Ping-Pong:** `P_PPONG_MODE` (`Off / R-L-R-L / L-R-L-R`), иконка справа от ноты, 3 визуальных состояния, hover/help; панорама сглажена 20 ms.
- [x] **6.2 UX:** стрелки пресетов раздвинуты на 4 px; звёздочка `*` изменённого пресета через overlay.
- [x] **6.2 Палитра:** измеренный акцент дисплея v4 `#8CBCEC`; все бледно-зелёные элементы UI перекрашены в небесно-голубую схему `#89BCE6` / `#5FA9E6` / `#CFE8FB`.
- [x] **6A Fast-Math:** Padé `fastTanh` / `fastLangevin`, ошибка ≤ 7.2e-5; гармоники и петля гистерезиса ≤ 0.2 dB.
- [x] **6A SIMD:** стерео-лестница через `juce::dsp::SIMDRegister<float>`, без `-mavx2` / `-march=native`.
- [x] **6A Hibernation:** сон после 2 s ниже −110 dBFS, wake по первому сэмплу > −100 dBFS, 0 дополнительной задержки.
- [x] **6A Strip:** `strip --strip-unneeded` в CMake для Windows VST3/Standalone + проверка экспортов.
- [x] **6B Валидация:** `validate_iter_6.py` — **18/18 PASS**; 33 torture/fuzz кейса, 0 NaN/Inf, peak ≤ 0 dBFS.
- [x] **6B Бенчмарк:** RTF 4x **0.070** (было 0.104), 8x **0.116** (было 0.191); idle **0.014** vs active **0.071** (≈5.1×).
- [x] **UI snapshots:** `ui_6_default`, 3 вкладки, 3 состояния ppong, About, dirty/clean preset.
- [x] **Сборка/деплой:** Windows `VOLANO.vst3` / `VOLANO.exe`, `moduleinfo.json`, per-user deploy, проверка MD5 (`7fe7afbb...`).
- [x] **Финал:** коллаж `reports/iter_6_plots/visual_summary_collage.png`, `reports/iter_6_report.md`, git-коммит и тег `v1.2.0`.

---

## Итерация 7: VOLANO v1.2.1 — релиз для GitHub (ЗАВЕРШЕНА)

- [x] **DSP:** сатурация оставлена на входе/первом проходе, фидбек вводится после шейпера с фиксированным loop gain `0.96`; убрано двойное затухание на каждом круге.
- [x] **REPEATS 65 %:** отношения Повтор #2/#1 и #3/#2 = **0.624** для Studio/Drum/Tape при Rec 5 и Rec 8.
- [x] **REPEATS 95 %:** 12 слышимых повторов, медианное отношение `0.912`.
- [x] **REPEATS 115 %:** стабильная тёплая самоосцилляция, peak `-0.1 dBFS`, 0 NaN/Inf/clipping за 15 s.
- [x] **Мульти-фидбек:** мягкая нормализация `1/sqrt(N)` для 1–4 головок; 4 головы — peak `-0.169 dBFS`.
- [x] **Тишина:** sweep `P_REC_LVL 0→10→0` остаётся строго нулевой.
- [x] **UI:** звездочка `*` сдвинута на 14 px левее шеврона.
- [x] **Версия 1.2.1:** CMake, About, deploy, moduleinfo.
- [x] **Windows:** VST3/Standalone пересобраны, strip, экспорты проверены, per-user deploy.
- [x] **NSIS:** `dist/VOLANO_v1.2.1_Windows_x64_Setup.exe` (18.1 MB), uninstaller + Start-menu.
- [x] **Portable:** `dist/VOLANO_v1.2.1_Windows_x64_Portable.zip` (20.0 MB), `INSTALL.txt`, `SHA256SUMS.txt`.
- [x] **GitHub:** `LICENSE` GPLv3, английский README, `docs/ARCHITECTURE.md`, `docs/images/volano_main.png`, `docs/images/volano_advanced.png`.
- [x] **Валидация:** `validate_iter_7.py` — **8/8 PASS**, `validate_iter_6.py` — **18/18 PASS**.
- [x] **System deploy:** выполнен после закрытия Ableton; `C:\Program Files\Common Files\VST3\VOLANO.vst3`, MD5 `01a66841...`, moduleinfo `1.2.1`.
- [x] **GitHub Release:** https://github.com/maxikfedorov/vst_volano/releases/tag/v1.2.1 — Setup, Portable ZIP, SHA256Sums.
- [x] **Branding:** `volano.ico`, NSIS MUI icon/header/welcome, 1600×900 hero, 1600×1000 detail, 1280×640 social preview.
- [x] **Visual audit:** `audit_visual_assets.py` — **15/15 PASS**; texture помечена как не-seamless.

---

## Бэклог / Идеи и Фиксы

- [ ] Вернуть `TapeVisualizerComponent` как опциональный нижний док в следующем релизе (класс и исходники сохранены; из Top-Bar v1.0 удалён).
- [ ] Проверить плавность питч-шифтинга при резком вращении ручки `Time` в Ableton Live.
- [x] Профилирование CPU на 8x oversampling и длинном Sub-Shimmer хвосте (Iteration 6: RTF 0.116 на 5 s риффе).
