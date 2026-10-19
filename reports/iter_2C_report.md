# VolanteClone — Отчет по итерации 2C

**Дата:** 2026-10-20
**Статус:** Итерация 2C завершена. DAW/UX-пакет, Tempo Sync, Mix и Time Warp внедрены.
**База:** MVP 2B + живой тест в Ableton Live.

---

## 1. Executive Summary

- Новый UI-дизайн на **прозрачном `pedal_bg_v2.png`** с белым студийным фоном; все 9 крутилок увеличены до радиуса **58** (диаметр 116), чуть меньше пунктирного кольца `SPACING`.
- Спрайт `knob_clean.png` теперь **физически вращается** вместе с рисковой; мягкая контактная тень остаётся статичной.
- Крутилки по умолчанию двигаются музыкальными шагами; **Alt+Drag** (и Shift+Drag) отключает шаг для плавной тонкой настройки.
- Убраны декоративные кольца вокруг кнопок головок и футсвитчей; добавлена анимация нажатия (`+2 px`, `0.96x`, внутренняя тень) и мягкое радиальное свечение активного состояния.
- Окно по умолчанию — **986 × 663** (85 %), с нативным `ResizableCornerComponent`, фиксированными пропорциями и лимитами **60…150 %**.
- Полностью перестроен **студийный Top-Bar**: `FEDOROV / VOLANTE`, Undo/Redo, Presets (`<`, список, `>`, Save, Save As…), A/B + Copy, SYNC, WARP, ADVANCED, Help `?`, Settings `...`.
- Добавлены **5 заводских пресетов + Init**, сохранение/загрузка XML в `Documents/VolanteClone/Presets/`, A/B-снимки состояния APVTS, Undo/Redo через `juce::UndoManager`.
- Реализован **Help Mode**: английские карточки с заголовком, описанием и модификаторами; вне режима подсказки отключены.
- Добавлена ручка **`P_MIX`** (`0…100 %`, default 50 %) в топ-бар; `P_ECHO_LVL` переведён в мастер/буст **−12…+6 dB** (0 dB = unity).
- Добавлен **Tempo Sync**: BPM читается из `getPlayHead()` с fallback 120; `P_SYNC_DIV` содержит 11 длительностей. При 120 BPM `1/8D` даёт ровно **375.0 ms**.
- Реализован **Time Warp / Whammy**: `P_WARP_ON`, `P_WARP_AMOUNT`, `P_WARP_SPEED`; медленный LFO + envelope-triggered «нырки» времени до ±80 ms. Демо: `data/iteration_2c/guitar_time_warp_whammy.wav`.
- Все проверки пройдены: Tempo Sync `0.0` samples error, Mix `0/100` корректен, Time Warp pitch std `126.0 Hz`, demo без клиппинга/NaN.

---

## 2. UI/UX: что изменилось

### 2.1. Педаль v2 и белый фон

`assets/pedal_bg_v2.png` — RGBA 1254×1254 с прозрачным фоном. `PedalCanvas` теперь:

- заливает холст **белым** (`juce::Colours::white`);
- рисует v2-педаль с альфа-каналом и лёгкой нейтральной тенью;
- использует обновлённый `layout.json` с `pedal_body_bbox = [40, 220, 1208, 966]`;
- сохраняет все координаты `layout.json` при масштабировании.

### 2.2. Крутилки

- Радиус всех девяти крутилок: **58 design px** (диаметр 116), у `SPACING` тот же размер.
- `KnobComponent::paint`:
  - статичная мягкая тень рисуется до спрайта;
  - `g.addTransform(AffineTransform::rotation(angle, centre))` вращает **и PNG-спрайт, и риску**;
  - риска остаётся вектором с подсветкой и точкой на конце.
- Шаги по умолчанию:
  - `P_TIME` — 5 ms;
  - `P_REPEATS` — 1 %;
  - `P_MIX` — 1 %;
  - остальные — 0.1 (dB/units);
  - `P_SPACING` — 1 шаг сетки.
- **Alt+Drag** или **Shift+Drag** — `snapValue()` возвращает плавное значение без шага. Подсказки обновлены на `Alt+Drag: Fine Tune`.

### 2.3. Кнопки и футсвитчи

- В обычном режиме у `HeadButtonComponent` и `FootswitchComponent` нет декоративных колец/обводок.
- Нажатие: `+2 px` по Y, масштаб `0.96x`, затемнение/внутренняя тень.
- Активное состояние: мягкий радиальный градиент по телу кнопки/пэда; у футсвитча — зелёное гало над металлической кнопкой.
- Контуры и debug-подписи остаются **только** в `F12 Layout Debug`.
- `ToggleComponent` также получил press-анимацию и убрал внешние кольца.

### 2.4. Окно и масштаб

- Default: **986 × 663** (85 % от 1160 × 780).
- `setResizable(true, true)`, `setResizeLimits(696, 468, 1740, 1170)`.
- `ComponentBoundsConstrainer` с `setFixedAspectRatio(1160/780)`.
- `ResizableCornerComponent` в правом нижнем углу; при ресайзе пересчитываются Top-Bar, шрифты, кнопки, canvas и координаты педали.
- Settings → Window Scale: **75 / 85 (Default) / 100 / 125 / 150 %**.

### 2.5. Top-Bar (English only)

Слева направо:

1. **FEDOROV** + субтитр **VOLANTE**.
2. **Undo / Redo** — `juce::UndoManager`, кнопки активны по `canUndo()/canRedo()`.
3. **Presets** — `<`, список, `>`, **Save**, **Save As...**.
4. **A / B / Copy** — два независимых состояния APVTS в памяти.
5. **SYNC** + текущая длительность (`FREE` или `1/8D`, `1/4` и т.д.).
6. **WARP** — toggle `P_WARP_ON`.
7. **ADVANCED** — компактная панель `Warp Amount`, `Warp Speed`, `Sat Asymmetry`, `Space Mode`.
8. **`?`** — Help Mode.
9. **MIX** — крутилка `P_MIX`.
10. **`...`** — Settings.

### 2.6. Presets

- В коде: **Init** + 5 заводских:
  - Warm Tape
  - Fat Drum
  - Golden Cloud
  - Silver Ambient
  - Studio Clean
- Пользовательские пресеты: `Documents/VolanteClone/Presets/*.xml`.
- Save перезаписывает текущий пользовательский пресет; для заводского открывает Save As.
- Пресет — полное XML-состояние APVTS.

### 2.7. Help Mode

- Включается кнопкой `?`; наведение на любой контрол педали или Top-Bar показывает карточку:
  - заголовок (например, `SPACING - Head Timing Geometry`);
  - краткое описание;
  - модификаторы `Double-click: Reset | Alt+Drag: Fine Tune`.
- В обычном режиме tooltip-строки очищаются, поэтому подсказки не мешают работе.
- Кастомный `PedalLookAndFeel::drawTooltip` рисует полупрозрачную тёмную карточку с зелёным акцентом.

Скриншоты:

![UI 2C default](iter_2C_plots/ui_2c_default.png)

![UI 2C Help Mode и Settings](iter_2C_plots/ui_2c_help_tooltip.png)

---

## 3. DSP: Mix, Tempo Sync, Time Warp

### 3.1. `P_MIX` и `P_ECHO_LVL`

- `P_MIX`: `0…100 %`, default **50 %**.
- Equal-power law:
  - `Dry = cos(Mix · π/2)`
  - `Wet = sin(Mix · π/2)`
  - `SYS_KILL_DRY` обнуляет Dry.
- `P_ECHO_LVL`: `−12…+6 dB`, default **0 dB** (unity).
  - `−12 dB` — тихая посылка;
  - `0 dB` — unity;
  - `+6 dB` — буст секции эха.
- Итог: `out = DryGain·dry + WetGain·echoGain·wet`.

### 3.2. Tempo Sync

- `processBlock` читает `getPlayHead()->getPosition()->getBpm()`.
- Fallback — 120 BPM.
- `P_SYNC_DIV`:
  `1/16, 1/8T, 1/8, 1/8D, 1/4T, 1/4, 1/4D, 1/2T, 1/2, 1/2D, 1/1`.
- При `SYS_TEMPO_SYNC = On` ручка `Time` перепривязывается к `P_SYNC_DIV`; её popup показывает нотную длительность.
- При `Off` — свободные миллисекунды `50…2000`.
- Формула: `ms = beats(division) × 60000 / BPM`.
- Проверка: 120 BPM, `1/8D` → **375.0 ms**, измеренная задержка **375.0 ms**, ошибка **0 samples**.

### 3.3. Time Warp / Whammy

- `P_WARP_ON`, `P_WARP_AMOUNT` (0…10), `P_WARP_SPEED` (0.05…2 Hz).
- Глубина: `depthMs = 15 + 6.5·amount` (15…80 ms).
- Модуляция:
  `offset = depthMs · amount/10 · (0.65·sin(phase) + 0.35·envelope)`.
- Envelope срабатывает от входного пика > `0.035`, создавая музыкальные «нырки» на атаках; LFO даёт медленный дрейф.
- Offset добавляется к `getEffectiveTimeMs()` и подаётся в `setTimeMs()`; существующий one-pole ~70 ms обеспечивает инерцию, Лагранж — плавный питч-сдвиг.
- `WARP` в Top-Bar включает/выключает режим; Amount/Speed — в `ADVANCED`.

---

## 4. Инспекция и метрики

### 4.1. Валидация 2C

`src/scripts/validate_iter_2c.py` → `reports/iter_2C_plots/validation_summary.json`.

| Проверка | Результат |
|---|---|
| Tempo Sync 120 BPM / 1/8D | effective **375.0 ms**, measured **375.0 ms**, error **0.0 samples** |
| `P_MIX = 0 %` | peak **0.501187** = входной peak, dry path чистый |
| `P_MIX = 100 %` | wet присутствует, peak **0.354393** (центр-пан −3 дБ) |
| Time Warp OFF | pitch std **0.0 Hz** |
| Time Warp ON | pitch std **126.005 Hz**, диапазон **839.84…1281.28 Hz** |
| Guitar demo | peak **−8.041 dBFS**, clipped **0**, non-finite **0** |
| RTF guitar demo | **0.0386** (~3.9 % ядра) |

![Time Warp pitch](iter_2C_plots/time_warp_modulation.png)

![Guitar Time Warp demo](iter_2C_plots/guitar_time_warp_demo.png)

Демо: `data/iteration_2c/guitar_time_warp_whammy.wav` (5 с риффа + 4 с хвоста, 32-bit float).

### 4.2. Регрессы 2A / 2B

- `validate_delay_2a.py`: **ALL PASS** после обновления нейтральных параметров под `P_MIX=100`, `P_ECHO_LVL=0`:
  - timing max error **0.7472 samples**;
  - pan center **0.707107/0.707107**;
  - feedback ratio **0.600**;
  - 4 s delay error **0 samples**.
- `validate_mvp_2b.py`: **ALL PASS** после перевода тестов на новую Mix/Echo-семантику:
  - DC < 1e-4, чётные гармоники присутствуют;
  - aliasing improvement **46.3 dB**;
  - loop aging 5 kHz **−22.1 dB**;
  - FS_FAV / FS_ON / Tap Tempo pass.
- Исторический отчет 2B сохранён как снимок предыдущей семантики `P_ECHO_LVL`; актуальные тесты используют dB-мастер и `P_MIX`.

### 4.3. Tap Tempo / Step

- `reports/iter_2C_plots/tap_tempo_test.json`: 500 ms после 2-го и 4-го клика, сброс после паузы — **pass**.
- Step/Alt: реализовано в `KnobComponent::snapValue`; Alt/Shift отключает шаг.

### 4.4. Сборка и деплой

| Артефакт | Размер |
|---|---:|
| `volante_cli` | **4 058 448 B** |
| `volante_ui_snapshot` | **14 229 064 B** |
| `VolanteClone.vst3` | **18 852 631 B** |
| `VolanteClone_Standalone.exe` | **18 698 183 B** |
| `moduleinfo.json` | **1 351 B** |

- Windows VST3/Standalone собраны MinGW-w64 POSIX, `-static`.
- `moduleinfo.json` сгенерирован через Wine helper.
- Deploy: `C:\Users\maxik\AppData\Local\Programs\Common\VST3\VolanteClone.vst3`.
- Standalone проходит 6-секундный Wine smoke-test без падения; VST3 экспортирует `GetPluginFactory`, `InitDll`, `ExitDll`.
- Минимальные зависимости — системные Windows DLL, без MinGW runtime.

---

## 5. Проблемы и обходные пути

| Проблема | Решение |
|---|---|
| Старый `P_ECHO_LVL` был аддитивным wet-уровнем, неудобным в DAW | Введён `P_MIX` (equal-power dry/wet), `P_ECHO_LVL` переведён в dB-мастер −12…+6 |
| Кнопки/футсвитчи имели векторные кольца, не совпадающие с фото | Кольца убраны; в обычном режиме только мягкое свечение; контуры — в F12 debug |
| Спрайт крутилки был статичным | PNG и риска вращаются одной `AffineTransform`; тень статична |
| Окно 1160×780 слишком большое в Ableton | Default 986×663, fixed-aspect corner, 60…150 %, пресеты масштаба |
| Tooltip-карточки не попадали в offscreen snapshot | Добавлен `prepareSnapshotDemo()` и отдельный overlay-рисунок карточки + Settings-меню |
| `presetBox.getNumItems()` / `setFont` несовместимы с JUCE 7 | Использованы доступные API; шрифт ComboBox — через LookAndFeel |
| `P_MIX` сломал старые 2A/2B тесты | Тесты обновлены: `P_MIX=100`, `P_ECHO_LVL=0`; 2A/2B снова ALL PASS |
| Time Warp мог бы быть статичным | LFO + input envelope + one-pole smoothing; измерен pitch std 126 Hz |
| Ambient Cloud клиповала после нового Mix/Echo | 2B-регресс: `P_ECHO_LVL=-3 dB`, `P_MIX=55 %`, clipped 0 |

---

## 6. Готовность и следующие шаги

### 6.1. Что закрыто в 2C

- [x] Вращение спрайта крутилки и статичная тень.
- [x] Удаление паразитных колец + press-анимация + glow.
- [x] Масштабирование окна, corner, 60…150 %, меню масштаба.
- [x] Top-Bar: FEDOROV, Undo/Redo, Presets, A/B, SYNC, WARP, ADVANCED, Help, Mix, Settings.
- [x] Help Mode с английскими карточками.
- [x] `P_MIX` + dB-мастер `P_ECHO_LVL`.
- [x] Tempo Sync с `P_SYNC_DIV` и отображением долей.
- [x] Time Warp / Whammy + демо-рендер.
- [x] Шаг крутилок по умолчанию и Alt/Shift fine-tune.
- [x] Прозрачный `pedal_bg_v2.png` на белом фоне; увеличенные крутилки.
- [x] Snapshot UI, 2C-валидация, Windows сборка, deploy, отчет.

### 6.2. Открытые вопросы к Архитектору

1. **Preset Scope:** сохранять ли в пресет только CORE/ADV параметры или также Window Scale / Help Mode? Сейчас сохраняется полный APVTS, UI-масштаб — нет.
2. **A/B и Undo:** сейчас переключение A/B заменяет состояние APVTS; нужно ли добавлять A/B в Undo-историю или делать его «вне Undo»?
3. **Time Warp depth:** при Amount 10 питч-диапазон 1 кГц-тона 840…1281 Гц — это очень глубоко; оставляем как «extreme», или ограничиваем 60 ms?
4. **Tempo Sync и Tap:** при SYNC On тап выбирает ближайшую нотную длительность; нужно ли дополнительно обновлять `P_TIME` для перехода в Free?
5. **`P_ECHO_LVL` dB:** 0 dB = unity; проверяем ли +6 dB на живом материале, или лучше ограничить +3 dB?
6. **Knob size:** радиус 58 покрывает часть printed labels у верхнего ряда; оставляем или уменьшаем до 54?

### 6.3. Следующая итерация

**3A/3B — Zero-Fizz Fat Saturation:** Giles-Atherton hysteresis, Moog-ladder, Thall low-dist, калибровка `ADV_SAT_TOPOLOGY`, 8x aliasing regression и финальный «жир» сатуратора.

---

## 7. Воспроизведение

```bash
cd /home/maxim/projects/sandbox/vst_volante

cmake --build build_linux --target volante_cli volante_ui_snapshot -j 4
.venv/bin/python src/scripts/validate_iter_2c.py
.venv/bin/python src/scripts/validate_delay_2a.py
.venv/bin/python src/scripts/validate_mvp_2b.py

./build_linux/volante_ui_snapshot reports/iter_2C_plots
./build_linux/volante_ui_snapshot --tap-test

cmake --build build_win --target VolanteClone_VST3 VolanteClone_Standalone juce_vst3_helper -j 4
./src/scripts/deploy_vst3.sh
```

**Итог:** Итерация 2C закрыта: плагин стал полноценным DAW-инструментом с масштабируемым студийным UI, пресетами, A/B, Help Mode, Tempo Sync, Mix и управляемым Time Warp.
