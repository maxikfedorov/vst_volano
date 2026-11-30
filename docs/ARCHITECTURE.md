# VOLANO — Internal Architecture & Parameter Reference

This document preserves the detailed engineering specification that used to live in the root README. It covers the full parameter registry, DSP graph, calibration history and iteration notes.

---


# VOLANO (by FEDOROV) — Прогрессивный Магнитный Мультиголовочный Дилей и Сатуратор

## 1. Концепция и Звуковая Цель

Плагин сочетает в себе архитектуру магнитного мультиголовочного эха **Strymon Volante**, физику деградации ленты **Strymon El Capistan / Timeline** и бескомпромиссный модуль аналоговой сатурации в духе **FabFilter Saturn 2 / Soundtoys Decapitator / Moog Ladder / Thall Amp**.

**Ключевые столпы звучания:**

1. **Бархатный «Жир» без песка (Zero-Fizz Fat Saturation):** Высокое содержание четных гармоник (2-я, 4-я) за счет управляемого асимметричного вейвшейпинга и гистерезиса в сочетании с жесткой пре-фильтрацией басовой мути (Pre-HPF) и пост-накачкой фундаментального низа (Post Sub-Bump + крутой срез верхнего «песка» в стиле фильтра Муга).
2. **Ностальгическая, депрессивная флуктуация:** Сложная многослойная модуляция времени задержки (Wow, Flutter, Tape Crinkle, Dropouts), создающая живое, «плывущее» аналоговое пространство.
3. **Матрица 4 головок (4-Head Magnetic Architecture):** Четыре независимые считывающие головки с гибкой геометрией ритмической сетки (*Even, Triplet, Golden Ratio, Silver Ratio*) и индивидуальным посылом в петлю обратной связи.
4. **Модуль «Тёплого Облака» (Space / Bloom вместо обычной пружины):** Каскад мягких модулированных диффузоров (Smear / Warm Cloud), размывающий повторы в густой эмбиент-пэд.

---

## 2. Реестр Параметров и Функциональных Блоков (Parameter IDs)

Все параметры регистрируются в едином `juce::AudioProcessorValueTreeState` (APVTS) со строгими строковыми ID.

### Блок А: Лицевая панель педали (`CORE_PEDAL` — База MVP)

| ID Параметра    | Название на UI     | Тип и Диапазон                      | Описание и физика работы                                                                                                                                                                                                                                                                  |
| :----------------------- | :--------------------------- | :---------------------------------------------- | :------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `P_REC_LVL`            | **Rec Level**          | Knob (`0.0 .. 10.0`, default `3.0`)         | Входной гейн в секцию магнитной записи и нелинейной сатурации (с автоматической компенсацией громкости).                                                                                                              |
| `P_MECH`               | **Mechanics**          | Knob (`0.0 .. 10.0`, default `2.5`)         | Макро-ручка глубины механических дефектов ленты (Wow + Flutter + случайные флуктуации).                                                                                                                                                           |
| `P_WEAR`               | **Wear**               | Knob (`0.0 .. 10.0`, default `4.0`)         | Старение ленты: регулирует частоту среза фильтра низких частот (LPF) в петле повторов (от `12 кГц` до `1.2 кГц`).                                                                                                            |
| `P_LOW_CUT`            | **Low Cut**            | Knob (`0.0 .. 10.0`, default `2.0`)         | Срез низких частот (HPF) в петле обратной связи (от `20 Гц` до `400 Гц`), предотвращающий гул на басах.                                                                                                                                |
| `P_TIME`               | **Time**               | Knob (`50.0 .. 2000.0 ms`, default `500.0`) | Базовое время задержки 4-й головки (при изменении плавно интерполируется с аналоговым питч-шифтом).                                                                                                                          |
| `P_SPACING`            | **Spacing**            | Knob (`0.0 .. 3.0`, continuous/steps)         | Геометрия 4 головок: `0=Even` (0.25, 0.5, 0.75, 1.0), `1=Triplet` (0.333, 0.5, 0.666, 1.0), `2=Golden` (0.236, 0.382, 0.618, 1.0), `3=Silver` (0.293, 0.414, 0.707, 1.0). Поддерживает плавный морфинг между сетками!                            |
| `P_SPEED`              | **Speed**              | 3-Way Switch (`0=Half, 1=Norm, 2=Double`)     | Скорость движения носителя: меняет масштаб времени в 2 раза и сдвигает потолок высоких частот фильтра `Wear`.                                                                                                           |
| `P_TYPE`               | **Type**               | 3-Way Switch (`0=Studio, 1=Drum, 2=Tape`)     | Характер носителя: *Studio* (широкая полоса, мягкий жир), *Drum* (магнитный барабан Binson, выраженные четные гармоники и компрессия), *Tape* (темный винтажный пленочный тракт). |
| `P_REPEATS`            | **Repeats**            | Knob (`0.0 .. 120.0 %`, default `45.0 %`)   | Глубина обратной связи (выше 95% уходит в управляемую теплую самоосцилляцию без цифрового взрыва).                                                                                                                             |
| `P_SPRING`             | **Spring (Bloom)**     | Knob (`0.0 .. 10.0`, default `2.0`)         | Уровень пространственного диффузора / теплого эмбиент-ревербератора (`Warm Cloud / Smear`) на выходе дилея.                                                                                                                         |
| `P_ECHO_LVL`           | **Echo Level**         | Knob (`-12.0 .. +6.0 dB`, default `0.0 dB`) | Мастер-уровень и буст секции эха: `0 dB` = unity, `-12 dB` = тихо, `+6 dB` = буст.                                                                                                                                                                                          |
| `P_MIX`                | **Mix**                | Knob (`0.0 .. 100.0 %`, default `50.0 %`)   | Классический Dry/Wet-баланс: `0 %` — чистый Dry, `100 %` — чистый Wet. Отдельная ручка `MIX` в топ-баре.                                                                                                                                                                    |
| `P_OUTPUT`             | **Output**             | Knob (`-24.0 .. +12.0 dB`, default `0.0 dB`) | Финальный мастер-трим после `MIX`. Мягкий защитный лимитер на `-0.1 dBFS` не даёт клипнуть мастер-шину DAW даже при `+12 dB`. Отдельная ручка `OUTPUT` в топ-баре.                                                                                                         |
| `P_SYNC_DIV`           | **Sync Division**      | Choice (`1/16, 1/8T, 1/8, 1/8D, 1/4T, 1/4, 1/4D, 1/2T, 1/2, 1/2D, 1/1`) | Нотная длительность для `SYS_TEMPO_SYNC`; при включённом SYNC ручка `Time` переключает эти значения.                                                                                                      |
| `P_WARP_ON`            | **Time Warp**          | Bool (`Off / On`, default `Off`)            | Включает модулятор времени Time Warp / Whammy.                                                                                                                                                                                                                              |
| `P_WARP_AMOUNT`        | **Warp Amount**        | Knob (`0.0 .. 10.0`, default `6.5`)         | Глубина «нырков»/«подтяжек» времени: от `20 ms` до `108 ms` (усиленный в 1.35 раза диапазон).                                                                                                                                                                                  |
| `P_WARP_SPEED`         | **Warp Speed**         | Knob (`0.05 .. 2.0 Hz`, default `0.28 Hz`)  | Скорость медленного LFO Time Warp.                                                                                                                                                                                                                                           |
| `P_WARP_MODE`          | **Warp Mode**          | Choice (`Smooth LFO / Snap Back / Random Snap`, default `Smooth LFO`) | `Smooth LFO` — классический плавный Whammy-изгиб. `Snap Back` — резкий скачок времени задержки с плавным экспоненциальным возвратом; глубина скачка 2–32 % текущего времени задержки (лимит 180 ms). `Random Snap` — тот же жест со случайным направлением и пропуском части шагов сетки (в free-режиме — со случайными интервалами). При нотке у `TIME` скачки идут по сетке выбранного деления и выравниваются по PPQ хоста. |
| `P_WARP_SYNC_DIV`      | **Warp Sync Division** | Choice (`1/16 … 1/1`, default `1/4`) | Делитель сетки Time Warp при активной нотке у `TIME` (`SYS_TEMPO_SYNC`). Крутилка `WARP SPEED` автоматически превращается в `WARP DIV` и показывает нотные значения. |
| `P_PPONG_MODE`         | **Ping-Pong Mode**     | Choice (`Off / R-L-R-L / L-R-L-R`, default `Off`) | Трёхрежимный стерео-пинг-понг: `R-L-R-L` даёт `+0.85/-0.85/+0.85/-0.85`, `L-R-L-R` — зеркальную панораму. Смена панорамы сглаживается 20 ms, поэтому клик во время игры не даёт щелчка. Иконка `ppong` справа от ноты `♪`: Off — 28 % opacity, RLRL — белая, LRLR — небесно-голубая `#89BCE6`. |
| `H_PB_1`..`H_PB_4`   | **Head 1–4 Play**     | 4x Toggle (`Off / Half / Full`)               | Включение считывающей головки на выход (клик: Вкл/Выкл, Shift+клик: половинная громкость `-6 dB`).                                                                                                                                       |
| `H_FB_1`..`H_FB_4`   | **Head 1–4 Feedback** | 4x Toggle (`Off / On`)                        | Подача сигнала конкретной головки обратно в цепь записи (создает сложные полиритмы).                                                                                                                                                    |
| `H_PAN_1`..`H_PAN_4` | **Head 1–4 Pan**      | 4x Knob (`-1.0 L .. +1.0 R`)                  | Положение каждой из 4 головок в стереополе.                                                                                                                                                                                                                                 |
| `FS_ON`                | **On (Bypass)**        | Footswitch (`On / Bypass`)                    | Активность эффекта (Soft Bypass с сохранением хвостов или True Bypass).                                                                                                                                                                                                 |
| `FS_FAV`               | **Hold / Infinite**    | Footswitch (`Momentary / Latch`)              | Бесконечное замораживание/осцилляция текущего буфера ленты.                                                                                                                                                                                               |
| `FS_TAP`               | **Tap Tempo**          | Footswitch / Trigger                            | Набивание темпа кликами мыши или привязка к сетке.                                                                                                                                                                                                                   |

---

### Блок Б: Выдвижная панель тонкой настройки (`ADV_DRAWER`)

Открывается кнопкой `ADVANCED` в топ-баре или правым кликом по соответствующей ручке на педали. При выборе категории педаль сверху слегка затемняется (диммируется), а связанная ручка на педали подсвечивается фокусным кольцом (**Contextual Spotlight**).

#### Вкладка 1: `[DRIVE & FAT]` (Привязана к `P_REC_LVL` и `P_TYPE`)

- `ADV_SAT_TOPOLOGY` — Топология перегруза: `0 = El Cap Tape Hysteresis`, `1 = Moog Ladder Warm Fat`, `2 = Thall Tight Low-Dist`.
- `ADV_SAT_ASYM` (`0.0 .. 1.0`) — **Even Harmonics (Asymmetry / Bias):** Уровень четных гармоник (2f, 4f) для бархатной плотности.
- `ADV_PRE_TIGHT` (`20 .. 300 Hz`, default `95 Hz`) — **Pre-Drive Tight Cut:** Срез рыхлого суб-низа ДО входа в сатуратор (убирает «пердеж» на басовых нотах).
- `ADV_POST_BUMP` (`0.0 .. +12.0 dB` @ `65-90 Hz`) — **Post Sub-Weight (Head Bump):** Резонансная накачка плотного фундаментального низа ПОСЛЕ сатуратора.
- `ADV_FIZZ_TAME` (`3.0 .. 16.0 kHz`) — **Ladder Fizz Filter:** Крутой фильтр (24 дБ/окт в духе Moog) после сатуратора, полностью срезающий высокочастотный песок.

#### Вкладка 2: `[TAPE & WOW]` (Привязана к `P_MECH`, `P_WEAR`, `P_LOW_CUT`)

- `ADV_WOW_DEPTH` & `ADV_WOW_RATE` — Медленная детонация вала (`0.2 .. 2.0 Hz`).
- `ADV_FLUTTER_DEPTH` — Быстрое порхание ленты (`6.0 .. 18.0 Hz` + модулированный шум).
- `ADV_CRINKLE` — Замятия ленты, микро-дропауты громкости и щелчок склейки (`Splice`).
- `ADV_AZIMUTH` (`0.0 .. 10.0`) — Фазовый и микро-временной сдвиг между левым и правым каналами для широкого аналогового стерео.

#### Вкладка 3: `[HEAD MATRIX]` (Привязана к кнопкам головок `1-4` и `P_SPACING`)

- `ADV_H1_GAIN` .. `ADV_H4_GAIN` (`-24.0 .. +6.0 dB`) — Точная громкость каждой головки.
- `ADV_H1_OFFSET` .. `ADV_H4_OFFSET` (`-25.0 .. +25.0 ms`) — Микро-сдвиг времени каждой головки для живого грува.

#### Вкладка 4: `[SPACE & DYNAMICS]` (Привязана к `P_SPRING`, `P_REPEATS`, `P_ECHO_LVL`)

- `ADV_SPACE_MODE` — Режим ручки Spring: `0 = Warm Cloud (Diffuser)`, `1 = Timeline Smear (Attack Softener)`, `2 = Dark Sub-Shimmer (-1 Oct)`.
- `ADV_SMEAR` (`0.0 .. 10.0`) — Размытие транзиентов внутри самой петли обратной связи.
- `ADV_DUCKING` (`0.0 .. 10.0`) — Динамическое приглушение хвоста дилея, пока звучит сухой входной сигнал.

---

### Блок В: Системные настройки и Топ-бар (`SYS_SETTINGS`)

- `SYS_OVERSAMPLE` — Оверсэмплинг нелинейного блока: `0 = 1x (Off)`, `1 = 2x`, `2 = 4x (Default)`, `3 = 8x (Ultra)`.
- `SYS_KILL_DRY` — Полное отключение сухого сигнала (для Send/Return шин в Ableton).
- `SYS_TEMPO_SYNC` — Синхронизация `P_TIME` с BPM хоста (`Free ms` vs `Note Divisions`).

---

## 3. Архитектура DSP-ядра (C++20 / JUCE)

Цепочка прохождения сигнала (`VolanteProcessor::processBlock`):

1. **Input Stage & Dry Tap:** Забор входного стерео-буфера, детектор огибающей для `ADV_DUCKING`.
2. **Feedback Mixer:** Сумма входного сигнала с матрицей возврата от 4 головок (`H_FB_1..4`), умноженная на `P_REPEATS`.
3. **Oversampled Saturation Engine (`ISaturationModule`):**
   - Upsampling (`2x/4x/8x`) -> `Pre-Drive Tight HPF` -> Асимметричный вейвшейпер с моделью гистерезиса -> `DC Blocker` -> `Post Sub-Weight Bump` + `Moog Ladder Low-Pass` -> Downsampling.
4. **Loop Conditioning Filters:** Последовательные `StateVariableTPTFilter` для `P_LOW_CUT` (HPF) и `P_WEAR` (LPF с зависимостью от `P_SPEED`).
5. **Modulated Delay Line (Ring Buffer):**
   - Запись в кольцевой буфер.
   - Чтение 4 независимыми тапами (`Head 1..4`) с интерполяцией Лагранжа 3-го порядка (или кубической Эрмита) и индивидуальными генераторами модуляции времени (`Mechanics`: Wow + Flutter + Crinkle + Azimuth).
6. **Playback Matrix & Space Engine (`ISpaceModule`):**
   - Суммирование активных головок (`H_PB_1..4`) с учетом их панорамы (`H_PAN_1..4`).
   - Обработка диффузором/ревербератором (`P_SPRING` / `Warm Cloud`).
   - Применение `Ducking` и микширование с `Dry` сигналом: `Dry = cos(Mix·π/2)`, `Wet = sin(Mix·π/2) · P_ECHO_LVL(dB)`, с учетом `SYS_KILL_DRY`.
   - **Time Warp:** медленный LFO + envelope-triggered модулятор базового времени задержки (±15…80 ms) с плавной инерцией; даёт эффект сжимающегося/растягивающегося времени в духе Whammy.
   - **Tempo Sync:** `P_TIME` заменяется на длительность `P_SYNC_DIV`, рассчитанную от BPM хоста (`1/8D` при 120 BPM = ровно `375.0 ms`).


---

## 4. UI/UX Итераций 2C / 2D / 2E / 3 (Studio Surface + Geometry Polish)

### Итерация 2E: точная CV-посадка на `pedal_bg_v3.png`

- **Ассеты:** `pedal_bg_v3.png` (1254 × 1254, RGBA) + три фото-спрайта тумблеров, переименованных в латиницу (`switch_up/mid/down.png`). Нормализованные `switch_*_clean.png` — общий холст **768 × 768**, центр гайки строго `(384, 384)`, диаметр гайки **500 px** (`0.65104167` стороны).
- **CV-калибровка:** `src/scripts/calibrate_v3_layout.py` находит **11** посадочных колец (9 ручек + 2 тумблера), **8** зелёных линз головок + **3** LED, **3** металлических футсвитча. Строгая сетка: `Y_top = 362.5885`, `Y_bottom = 538.1420`, парные колонки совпадают с точностью < `0.01 px`. Доказательство — `reports/iter_2E_plots/v3_calibration_proof.png`, метрики — `v3_calibration.json`.
- **Design surface:** **870 × 637** = Top-Bar **48 px** + педаль **870 × 589** (crop bbox + 28 px воздуха, aspect `1.4771`). Default = `100 %`, лимиты `740 × 541 … 1305 × 956`; масштабы в Settings: **85 / 100 / 115 / 130 / 150 %**. Один `AffineTransform` на `mainContent`, коэффициент базового рендера **0.729864**.
- **Тумблеры:** вместо вектора рендерятся PNG-спрайты. Семантика привязана к печатным подписям: `TYPE` — `Studio=down`, `Tape=mid`, `Drum=up`; `SPEED` — `Double=down`, `Norm=mid`, `Half=up`. База неподвижна: измеренный дрейф центра **0.0 px**, ширина **0.0 px**, отклонение от кольца **≤ 0.04 px**.
- **Линзы/LED:** OFF — только матовый тёмный градиент внутри `r_lens`, без «наклеек». ON — core ignition `#E6FFB8 → #52E038 → alpha 0` на `1.0·r_lens` + halo `#7CFF50` до `2.2·r_lens` с alpha `0.18…0.22`. Измерено: яркость линзы OFF `90…92`, ON `173…177` (`Δ 82.6…84.7`), прирост зелёного в гало `6.8…8.8`.
- **Top-Bar:** `ADVANCED` и панель скрыты (`setVisible(false)`), `MIX` — белое векторное кольцо 1.8 px с белой подписью, Undo/Redo — `addCentredArc` радиусом 6 px с наконечником. Кнопки 28 px, шрифт 13.5 px.
- **Снапшоты/валидация:** `ui_2e_default.png`, `ui_2e_switch_down/mid/up.png`, `ui_2e_leds_off/on.png`, `ui_2e_help_tooltip.png`, `ui_2e_debug_mode.png`, `ui_2e_resized_85/150pct.png`, коллаж `ui_2e_switches_states.png`. Числовой валидатор `src/scripts/validate_ui_2e.py` — **27/27 pass** (`ui_2e_validation.json`).
- **Сборка/деплой:** Linux `volante_ui_snapshot`, Windows VST3 + Standalone (**сжатые strip-сборки**), `moduleinfo.json`, per-user deploy в `%LOCALAPPDATA%\Programs\Common\VST3\VOLANO.vst3`.

- Педаль `pedal_bg_v2.png` рисуется **на прозрачном фоне**; плагин подкладывает единый белый студийный фон и alpha-silhouette тень без серой прямоугольной плашки.
- Все 9 крутилок имеют **единый радиус 60** (включая `SPACING`), sprite центрирован по серебристому диску с точностью до десятых пикселя. Спрайт `knob_clean.png` и векторная риска **вращаются вместе**; мягкая контактная тень в Итерации 4 по умолчанию **выключена** (`setContactShadowVisible(false)`), но остаётся доступной как опция.
- По умолчанию крутилки двигаются музыкальными шагами: `Time` — 5 ms, `Repeats` — 1 %, остальные — 0.1 (Mix — 1 %). **Alt+Drag** (а также Shift+Drag) отключает шаг для плавной тонкой настройки.
- Кнопки головок и футсвитчи не имеют декоративных векторных колец/зелёных квадратов; контуры в релизе отсутствуют: разметка `layout.json` зафиксирована. Нажатие даёт смещение +2 px, масштаб 0.96x и внутреннюю тень. Светится только LED над футсвитчем; тумблеры имеют хромированный рычажок без зелёного свечения.
- Дефолтное окно — **870 × 637** (100 %). Нативный ресайз системной рамки отключён (`setResizable(false, false)`), чтобы Ableton не растягивал аспект; размер меняется только пресетами Settings → Window Scale (`85/100/115/130/150 %`) с сохранением пропорции `870:637`. При навязанном хостом нестандартном размере поля вокруг педали заливаются тёмным `#181A1D`, а Top-Bar растягивается на всю ширину `getWidth()`. **Один `AffineTransform` на `mainContent`** масштабирует педаль, Top-Bar, шрифты и координаты `layout.json` как единое целое.
- Студийный Top-Bar v1.0 в стиле Neural DSP: три кластера с воздухом. Слева — **FEDOROV / VOLANO** с зелёной чертой ровно по ширине отрендеренного слова и Undo/Redo. В центре — A/B (`A > B` / `A < B`), пресеты (`< [150 px] >` + дискета) и кнопка-трансформер Advanced с морфингом `pedal_icon.png ↔ pedal_icon_adv.png`. Справа — минималистичные векторные `MIX` и `OUTPUT`, Distressor `IN`/`OUT` и `⋮`. Help Mode переехал в меню Settings; текстовый статус и кнопка `TAPE` убраны.
- Кнопки `SYNC` в Top-Bar нет. Режим времени переключается иконкой **♪** рядом с надписью `TIME`: яркая нота — нотные длительности от BPM Ableton, полупрозрачная (25 %) — свободные миллисекунды. `Shift+Drag` по `TIME` также переводит в ms. Popup показывает `1/4T` без суффикса `ms`; `ms` появляется только в режиме миллисекунд.
- Settings: Oversampling (`1x Off`, `2x`, `4x Default`, `8x Ultra`), Window Scale (`85/100/115/130/150 %`), Kill Dry, Help Mode. F12-редактор разметки удалён в v1.1.
- Help Mode: включается через `⋮ → Help Mode (Tooltips)`. При наведении карточка показывает заголовок, физическое описание диапазона и модификаторы. Тултипы отключены вне Help Mode.
- Пресеты сохраняются в `Documents/FEDOROV/VOLANO/Presets/*.xml` как полное состояние APVTS; папка создаётся автоматически.
- `ADVANCED` открывает полноценный нижний `AdvancedDrawer` с 4 вкладками и анимацией 180 ms / 60 Hz (cubic ease). Верх панели останавливается на `y=358`, сразу под чёрной накладкой; все 9 крутилок, 2 тумблера и 8 кнопок головок остаются доступны.
- `src/scripts/inspect_assets.py` определяет центр серебристого диска по границе и пересобирает `knob_clean.png` с subpixel-центрированием `(512, 512)`; `reports/iter_2D_plots/knob_centering_test.json` проверяет вращения 0/90/180/270°.

### Итерация 3: Zero-Fizz Fat Saturation + точечная доводка UI/UX

- **Геометрия линз:** компоненты `HeadButtonComponent` и `LedComponent` получают квадрат `3.0 × r_lens` от центра (диаметр `6·r_lens`), поэтому гало `2.2·r_lens` гарантированно не обрезается. Хит-тест кнопок остаётся круговым (`1.15·r_lens`). Численно подтверждено: зелёный прирост на `1.2·r_lens` одинаков по осям и диагоналям (`diag/axis = 1.03…1.05`), квадратных скачков нет.
- **Окно:** `setResizable(false, false)`, масштаб только через меню `Window Scale` (85/100/115/130/150 %); поля леттербокса — тёмные `#181A1D`, фон Top-Bar растянут на всю `getWidth()`. Снапшот `ui_3_letterbox.png` при навязанных `1100 × 637` показывает среднюю яркость боковых полос `25.8`.
- **Крутилки:** единый радиус **60 px** для всех 9 ручек, включая `P_SPACING`. Воздух до ближайшего белого элемента artwork: `6.59 … 9.86 px` для основных ручек, `3.19 px` до пунктирного кольца `SPACING`; до печатных надписей — не менее `11 px`. Белые посадочные кольца не просвечивают через выемки.
- **Save:** две текстовые кнопки заменены одной иконкой дискеты `assets/save.png`; клик перезаписывает текущий user-preset или открывает Save As для factory, Shift-click — принудительный Save As.
- **MIX в Top-Bar:** белое векторное кольцо уменьшено до радиуса **8.75 px** (измерено по снапшоту), с воздухом сверху и снизу; подпись `MIX` сохранена.
- **Undo/Redo:** подключены подготовленные белые PNG-стрелки `assets/arrow_undo.png` / `arrow_redo.png` (256×256, white-on-transparent), вписанные с сохранением пропорций; векторный Lucide-путь оставлен fallback. Отступ 6 px, disabled — opacity 0.45.
- **Time Warp:** кнопка `WARP` убрана из Top-Bar. Иконка `assets/time_warp.png` стоит слева от печатного `TIME`, симметрично ноте `♪` справа. ON — opacity 1.0, OFF — 0.28. Измерено: средняя яркость зоны `51.7 → 82.6`, mean abs diff `31.2`.
- **Mechanics:** Wow до `±6.3 ms`, Flutter до `±0.85 ms`, добавлен медленный Crinkle (плавные просадки питча + амплитудная модуляция до `≈2.5 dB`), масштабы усилены в `1.8× / 2.0×`.
- **Time Warp:** дефолт `P_WARP_AMOUNT = 6.5`, глубина модуляции `×1.35` (до `≈108 ms`), более отзывчивый envelope (`threshold 0.02`, attack `0.18` за блок). Иконка `time_warp.png` увеличена на `17 %` (30.5 px design space).
- **Zero-Fizz Fat Saturation:** полный pre/post каскад и три топологии:
  - `Tape` — Jiles-Atherton гистерезис (Langevin + направленная задержка домена) с bias, настоящая петля `B/H`.
  - `Drum` — двухкаскадный асимметричный tube/diode waveshaper с усиленными `2f/4f`.
  - `Studio` — кроссовер 160 Hz, компрессия/октавная плотность низа + плотный асимметричный верх.
  - Pre: HPF `85…130 Hz` (12 dB/oct) + mid push `+2…+4 dB` `450…850 Hz`. Post: DC blocker 10 Hz, Sub-Bump `68…82 Hz` `+4…+12 dB`, Moog-style 4-pole ladder `4.5…5.2 kHz` (24 dB/oct) с резонансом. Auto-gain: `drive^-0.78` + density lift, потолок `−0.5 dBFS`.
- **Валидация:** `src/scripts/validate_iter_3.py` — **43/43 pass** (`reports/iter_3_plots/ui_3_validation.json`). Zero-Fizz улучшение против наивного hard-clipper: `56.2…61.7 dB` на 100 Hz и `13.3…24.4 dB` на 1 kHz (регресс после loop-safe рефакторинга Итерации 4). Петля гистерезиса: area `0.0190` (rec 2) / `0.0014` (rec 7), split в нуле `0.0445`, у линейного bypass `0.0`. Рост громкости `Rec 3 → 10`: `+2.50 dB`. Сводный коллаж: `reports/iter_3_plots/visual_summary_collage.png`; отдельное сравнение тени: `knob_shadow_compare.png` (`src/scripts/compose_iter3_collage.py`, 6 панелей).
- **Артефакты:** `reports/iter_3_plots/{hysteresis_loops,zero_fizz_spectrum,fat_drive_loudness}.png`, `ui_3_default/timewarp_on/timewarp_off/heads_on/heads_off/letterbox.png`; музыкальные рендеры `data/iteration_3/iter3_guitar_{tape_hysteresis,moog_fat_drum,thall_tight_studio,time_warp_enhanced}.wav` (peak `−7.2…−8.3 dBFS`, 0 клипов, 0 NaN).


### Итерация 4: Space Engine, физика ленты и защита петли

- **Loop-safe saturation:** все положительные `Makeup` вынесены из рекурсивной петли. Внутри петли остаётся строго диссипативный каскад: `loopNorm = 1 / (drive · 1.25 · midGain · bumpGain · ladderDc)`, после чего сигнал ограничивается `tanh` и умножается на `loopNorm`. Wet-makeup применяется **после** точки съёма feedback: `wet = delayTap · density/loopNorm`. Это устраняет лавинообразный рост и сохраняет музыкальную плотность.
- **EnergyGuard:** 10 ms RMS-окно внутри feedback-тракта, мягкий потолок `+6 dBFS`, обнуление `NaN/Inf` и denormal-флеш. Финальный выходной soft-ceiling `+6 dBFS` страхует wet-makeup.
- **Clickless TopologySwitcher:** у каждой топологии (`Studio`, `Drum`, `Tape`) собственные фильтры, DC blocker 10 Hz, ladder и JA-состояние. При смене `P_TYPE` новая топология прогревается **20 ms** живым сигналом, затем **20 ms** линейного кроссфейда (не equal-power). `P_REC_LVL` сглаживается по сэмплам за **30 ms**. На тишине измеренный пик переключения — `−240 dBFS`.
- **Timeline Smear:** 4 коротких взаимно простых all-pass секции (`1.7/2.1`, `3.1/3.7`, `5.2/6.2`, `8.5/10.3 ms` L/R), `g = ±0.45…0.62`, микро-LFO `±0.15 ms` (0.23/0.37 Hz) с декорреляцией каналов. Режим размывает транзиент, не строя длинный хвост.
- **Dark Sub-Shimmer:** dual-head time-domain pitch shifter на `−1 октаву` (`r = 0.5`), grain 72 ms, две головки со сдвигом 0.5, Hermite-3 и комплементарные окна Ханна. Вход HPF 100 Hz / LPF 3.5 kHz, выход LPF 2.5 kHz; суб-хвост подмешивается в delay-output и с низким коэффициентом в feedback.
- **Физика ленты:** `ADV_AZIMUTH` даёт субсэмпловый сдвиг до `45 µs` между L/R + динамический HF-шелф; `Splice` привязан к виртуальной петле и даёт 2–5 ms провал с чирпом; `Dropouts` — пуассоновский процесс (15–35 ms, −2…−8 dB) с первоочередным срезом верхов `16 → 3 kHz`.
- **HiDPI:** `SpriteMipCache` прогрессивно готовит `128/160/192/256 px` копии `knob_clean.png`; `KnobComponent::paint` берёт ближайший уровень, поэтому финальный даунскейл — `1.0…1.5:1`, без ресэмплинга 1024 px в `paint()`.
- **Тумблеры:** используются только `switch_down_clean.png` и `switch_mid_clean.png`; положение `Up` — down-спрайт, отражённый вертикально вокруг центра гайки.
- **Top-Bar:** два Distressor-style LED-ряда `IN`/`OUT` по 6 светодиодов (4.5 px, шаг 7 px, пороги `−24/−12/−6/−2/0/+3 dBFS`, атака 1 ms, спад 300 ms, 30 Hz GUI). Данные идут через `std::atomic<float>` без мьютексов и аллокаций в аудио-потоке.
- **TapeVisualizer:** класс и исходники сохранены, но в v1.0 визуализатор убран из Top-Bar и записан в бэклог как будущий нижний док. Это освободило место для `OUTPUT` и морф-иконки Advanced.
- **Окно:** `setConstrainer(nullptr)`, `setResizable(false, false)`, `setSize(870, 637)`; масштаб — только `Settings → Window Scale`.
- **Валидация:** `src/scripts/validate_iter_4.py` — **18/18 pass** (`reports/iter_4_plots/ui_4_validation.json`). Feedback-стабильность при `Repeats=110 %`, `Rec=10` во всех трёх топологиях: peak `< 2.0` (0 NaN/Inf); rec-sweep ceiling `+6.0 dBFS`; clickless peak `−240 dBFS`; Smear early-tail `+12.5 dB`; Sub-Shimmer `500 Hz/1 kHz = +6.5 dB`; azimuth HF-ratio `0.717`; splice dip `−1.63 dB`.
- **Артефакты:** `reports/iter_4_plots/{visual_summary_collage,topology_switch_click,space_modes,sub_shimmer,feedback_stability}.png`, снапшоты `ui_4_default/tape_visualizer/switch_up/mid/down.png`, рендеры `data/iteration_4/validation/*.wav`.


---

### Итерация 5: VolanteClone v1.0 — Advanced Drawer, Spotlight и финальная полировка

- **Advanced Drawer:** нижняя панель `AdvancedDrawerComponent` (4 вкладки: `DRIVE & FAT`, `TAPE & WOW`, `HEAD MATRIX`, `SPACE & TIME`). Выезжает снизу вверх за **180 ms** с cubic easing на **60 Hz**; верхняя граница — `y = 358`, ровно под чёрной накладкой педали. Фон `rgba(22,25,29,0.92)`, верхняя линия `#3A4048` 1.5 px.
- **Neural DSP controls:** собственные `ModernKnobComponent` (тёмное стекло, светящаяся дуга `#89BCE6`, название сверху, точное значение снизу) и `SegmentedControl` для топологий/алгоритмов. Все 28 параметров панели подключены к APVTS и DSP.
- **Spotlight:** при открытой панели педаль затемняется на `rgba(10,12,14,0.52)`; в маске вырезаны окна и светящиеся кольца вокруг целевых контролов активной вкладки. Линия-лассо от панели к ручкам отключена (`drawAdvancedLasso = false`) и оставлена в коде как запаркованная идея.
- **Фон витрины:** тёплый `#E3DAC9`; для выбора доступны 7 цветовых вариантов в `background_options_collage.png`.
- **Новый Top-Bar:** левый кластер Logo + Undo/Redo (18/4 px air), центральный A/B + пресеты (150 px) + Save + морфящая иконка Advanced (`180 ms`), правый `MIX` + `OUTPUT` + `IN/OUT` LED + `⋮`. Кнопки `?`, `TAPE`, статус и старая `ADVANCED` удалены.
- **Выходной лимитер:** `P_OUTPUT` (`-24…+12 dB`) после `MIX`; финальная мягкая кривая с коленом `0.80` и потолком **`0.9885531` (-0.1 dBFS)**. Внутренний `EnergyGuard` петли остаётся на `+6 dBFS`.
- **Тумблеры:** подключены к `SpriteMipCache` (`64/96/128/160 px`); `prepare_switch_sprites.py` применяет `GaussianBlur(0.85)` и сжимает блики `>240` к `225`. `Up` — отражённый `down`.
- **Геометрия:** `P_SPACING` выставлен по X в центр пунктирного круга (`903.7877`; ΔX `-4.3668 px`), правая четвёрка выровнена в прямоугольник, конгруэнтный левой, левые 4 крутилки сдвинуты на тот же ΔX. Отступ воздуха вокруг корпуса увеличен до **56 px** в координатах исходника; `PedalCanvas` использует `getSourceCrop(56)`.
- **Help Mode:** перенесён в `⋮ → Help Mode (Tooltips)`. Карточки: заголовок **14.5 px bold**, текст **13 px**, хоткеи **12 px**, радиус **8 px**, прозрачные углы. Тексты описывают изменение звука от минимума к максимуму и модификаторы `Shift+Click`, `Alt+Drag`, `Double-click`.
- **Пресеты v1.0:** `Warm Tape`, `Moog Fat Drum`, `Thall Tight Studio`, `Golden Cloud`, `Dark Sub-Shimmer`, `Whammy Time Warp` (+ `Init`), все используют новые параметры.
- **Валидация:** `validate_iter_5.py` — **65/65 PASS**: 28/28 параметров реально меняют аудио, лимитер `-0.100 dBFS`, 0 клипов/NaN, `SPACING` optical X error `0.00 px`, right quartet congruent to the left, воздух `56 px`, 4 вкладки, spotlight и мини-осциллограммы присутствуют, ширина зелёной черты = ширине `VOLANTE` (`71 px`), углы Help-карточки скруглены.
- **Артефакты:** `reports/iter_5_plots/{visual_summary_collage,parameter_matrix,dead_control_audit}.png`, `ui_5_default.png`, `ui_5_advanced_1…4.png`, `ui_5_help.png`, `ui_5_bg_*` 2× showroom renders, `background_options_collage.png`, `ui_5_validation.json`; финальный отчет `reports/iter_5_report.md`.

---

### Итерация 5B: VolanteClone v1.1.1 — Golden Master (ЗАВЕРШЕНА)

- **Critical DSP fix:** точная компенсация нуля `f(0, G, bias)` во всех топологиях сатуратора + zero-signal bias gate ниже `-75 dBFS`; свип `REC LEVEL 0→10→0` на абсолютной тишине при `Repeats 90%`, `Mix 100%`, `Output +12 dB` даёт пик **< -120 dBFS** без щелчков.
- **Advanced Drawer plots:** высота миниатюры **72 px** до нижней кромки, чертёжная сетка без дублирующихся подписей осей; 4 разных инженерных графика (бегущая волна, лента/детонация, 4 головки, эхо-облако) на 40 FPS.
- **Spotlight:** круглые ореолы `addEllipse` (R = 63 source px) вокруг ручек/тумблеров; прямоугольник оставлен только для единого блока 8 кнопок головок; подписи `LOW CUT`, `WEAR`, `REPEATS`, `SPRING` больше не перечёркиваются.
- **About / Credits:** кликабельный логотип `FEDOROV / VOLANTE`, модальная карточка v1.1, закрытие `[ × ]` / клик вне / `Esc`.
- **UX polish:** `F12` debug layout полностью удалён (вместе с `SYS_UI_DEBUG`); hover-курсоры, double-click reset всех крутилок. Кнопки `OFF/HALF/FULL + FB` из HEAD MATRIX убраны — состояние головок видно на педали.
- **Time Warp modes:** `P_WARP_MODE` = `Smooth LFO / Snap Back / Random Snap`; Snap Back делает резкий скачок времени задержки и плавно возвращается, Random Snap рандомизирует направление. При активной нотке у `TIME` частота скачков синхронизируется с хост-темпом через `P_WARP_SYNC_DIV`, а `WARP SPEED` перестраивается в `WARP DIV` с нотными значениями.
- **Release:** `validate_iter_5b.py` — **33/33 PASS**; коллаж `reports/iter_5b_plots/visual_summary_collage.png`; отчёт `reports/iter_5b_report.md`; версии ведутся в `changelog.md`, бэкап v1.0 — `backups/v1.0.0/`.


---

### Итерация 6: VOLANO v1.2 — ребрендинг, Ping-Pong, fast-math и hibernation (ЗАВЕРШЕНА)

- **Rebrand:** `VOLANO` / `FEDOROV`, `PLUGIN_CODE Vlno`, артефакты `VOLANO.vst3` и `VOLANO.exe`;
  Top-Bar `FEDOROV / VOLANO` с подчёркиванием по фактической ширине слова; About
  `VOLANO v1.2 (by FEDOROV)`; пресеты в `Documents/FEDOROV/VOLANO/Presets/`.
- **Новый корпус `pedal_bg_v4.png`:** CV-калибровка 11 колец, 11 зелёных линз/LED,
  3 футсвитчей и пунктирного кольца SPACING; layout пересчитан под `1536×1024`,
  сохранены 56 px воздуха. Доказательство: `reports/iter_6_plots/v4_calibration_proof.png`.
- **Advanced Drawer:** ровно 3 вкладки (`DRIVE & FAT`, `TAPE & WOW`, `SPACE & TIME`);
  HEAD MATRIX удалён из UI, параметры головок в APVTS сохранены.
- **Ping-Pong:** `P_PPONG_MODE` + иконка `ppong` справа от ноты; три состояния
  (Off / белый / небесно-голубой `#89BCE6`), hover/help, DSP-панорама через
  `SmoothedValue` 20 ms.
- **Dirty preset:** звёздочка `*` в поле пресета появляется при любом изменении
  параметров и исчезает после `Save`, загрузки пресета или возврата значений.
- **Палитра:** доминирующий цвет дисплея v4 измерен как `#8CBCEC`; все
  бледно-зелёные акценты заменены на небесно-голубые `#89BCE6` / `#5FA9E6` /
  `#CFE8FB` (Top-Bar, вкладки, кнопки, spotlight, LED, графики, Ping-Pong).
- **Performance:** Padé `fastTanh/fastLangevin` (ошибка ≤ 7.2e-5), стерео-лестница
  на `SIMDRegister<float>`, Zero-Idle Hibernation после 2 s ниже −110 dBFS,
  `strip --strip-unneeded` для Windows-релизов.
- **Валидация:** `validate_iter_6.py` — **18/18 PASS**; коллаж
  `reports/iter_6_plots/visual_summary_collage.png`; отчёт `reports/iter_6_report.md`.
