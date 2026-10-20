# VolanteClone — Iteration 3 report

**Date:** 2026-10-20  
**Status:** COMPLETE — Zero-Fizz Fat Saturation engine, UI/UX hotfix, 43/43 numeric checks, Linux + Windows artifacts built and deployed.  
**Baseline commit:** `2E` (CV-calibrated v3 pedal, committed at the start of this session)  
**Previous report:** `reports/iter_2E_report.md`

---

## 1. Executive Summary

Iteration 3 объединила 3A (математика/калибровка) и 3B (боевой код) в один инженерный проход.

1. **`SaturationModule` переписан полностью:** pre-tight HPF, pre-mid push, три физические топологии, DC blocker, post sub-bump, Moog-style 4-pole ladder и музыкальный auto-gain с мягким потолком `−0.5 dBFS`.
2. **`Tape`** использует Jiles-Atherton / Langevin модель магнитного домена с bias и реальной петлёй гистерезиса; **`Drum`** — двухкаскадный асимметричный tube/diode waveshaper с усиленными `2f/4f`; **`Studio`** — Thall-кроссовер 160 Hz, компрессия низа + октавная плотность и плотный верх.
3. **Zero-Fizz доказан цифрами:** отношение `Low+Even / Fizz >7 kHz` выросло против наивного hard-clipper на **74.8…80.7 dB** на 100 Hz и на **13.5…24.8 dB** на 1 kHz.
4. **Auto-gain:** при `P_REC_LVL 3 → 10` субъективная плотность выросла на **+2.29 dB** без клиппинга и без NaN.
5. **UI/UX:** убраны зелёные квадраты вокруг линз, увеличены bounds до `3·r_lens`; все 9 крутилок унифицированы до `R = 58 px`; `MIX` уменьшен до радиуса `8.75 px`; Undo/Redo используют подготовленные PNG-стрелки из `assets/`; две кнопки Save заменены одной дискетой `assets/save.png`; `WARP` убран из Top-Bar, `time_warp.png` (+17 %) стоит слева от `TIME`; нативный ресайз отключён, поля леттербокса тёмные, Top-Bar на всю ширину. Подготовлены варианты контактной тени ON/OFF.
6. **Mechanics / Time Warp усилены:** Wow до `±6.3 ms`, Flutter до `±0.85 ms`, Crinkle с амплитудной модуляцией; `P_WARP_AMOUNT` default `6.5`, глубина `×1.35` (до `≈108 ms`), envelope отзывчивее.
7. **Валидатор:** `src/scripts/validate_iter_3.py` — **43/43 PASS** (`reports/iter_3_plots/ui_3_validation.json`).
8. **Сборка/деплой:** Linux VST3 + Standalone + CLI + snapshot; Windows VST3 + Standalone (21 MB), `moduleinfo.json`, per-user deploy.
9. **Post-report micro-fixes:** подготовленные PNG-стрелки Undo/Redo подключены из `assets/`, Jiles-Atherton инициализируется по первому сэмплу (устранён холодный НЧ-транзиент), собран вертикальный коллаж `reports/iter_3_plots/visual_summary_collage.png`.
10. **Отчётность:** обновлены `README.md`, `TODO.md`, `assets/layout.json`, сделан git-коммит.

Визуальных просмотров PNG за сессию: **0**. Все проверки графики, геометрии, альфы и свечения выполнены Python/Pillow/numpy по пикселям.

---

## 2. Архитектурные и технические решения

### 2.1. Каскад сатурации

Все нелинейные и tone-стадии работают внутри существующего oversampling-домена (`1x/2x/4x/8x`, default `4x`):

```
Pre-Tight HPF 12 dB/oct, 85..130 Hz
  -> Pre-Mid Push +2..+4 dB, 450..850 Hz
  -> topology waveshaper
       Tape:   Jiles-Atherton hysteresis + bias
       Drum:   two-stage asymmetric tube/diode
       Studio: 160 Hz crossover + compressed low + tight high
  -> DC blocker 10 Hz
  -> Post Sub-Bump 68..82 Hz, +4..+12 dB
  -> Moog-style nonlinear 4-pole ladder 4.5..5.2 kHz
  -> auto-gain + -0.5 dBFS soft ceiling
```

Ключевые решения:

- **Pre-emphasis** убирает инфра-муть до нелинейности: HPF `85…130 Hz` и mid push `450…850 Hz`; параметр `ADV_PRE_TIGHT` теперь имеет дефолт `95 Hz`.
- **Post Sub-Bump** поднимает фундаментальный низ уже после перегруза, поэтому бас остаётся монолитным, а не «пердит» в вейвшейпере.
- **Ladder** реализован как 4 каскадных TPT-полюса с мягкой обратной связью и компенсацией DC-потери (`1 + 0.8·k`), чтобы резонанс не «съедал» низ.
- **Auto-gain:** классическая компенсация `drive^-0.78` умножена на density lift `drive^0.70` и мягкий `driveLift`, чтобы при росте `Rec Level` сигнал наливался телом и сустейном, а не становился тише. Выход ограничен `−0.5 dBFS` через `ceiling·tanh(y/ceiling)`.

### 2.2. Топологии

**Tape (P_TYPE=2 / topology 2).** Дифференциальная Jiles-Atherton модель: `Man = Langevin(H/a)`, направленная задержка домена `Mirr`, смесь `c·Man + (1−c)·Mirr`, bias `0.28 ± asym`. Это даёт настоящую память домена, мягкое сглаживание атак и открытую петлю `B/H`.

**Drum (P_TYPE=1 / topology 1).** Два каскада:
`y1 = (tanh(G1·(x + 0.55·b) + b) − tanh(b)) / (1 − tanh²(b))`,
`y2 = (tanh(G2·y1 + b2) − tanh(b2)) / (1 − tanh²(b2))`.
Асимметрия `b = 0.42 + 0.30·ADV_SAT_ASYM`; смещение внутри драйва сохраняет сильный `2f` даже при высоком гейне. Измерено: `2f` выше `3f` на `9.7…10 dB`.

**Studio (P_TYPE=0 / topology 0).** Кроссовер 160 Hz (два биквада LP/HP). Низ: мягкий компрессор 4:1 (`threshold 0.18`, attack 4 ms, release 120 ms) + лёгкая октава. Верх: асимметричный сатуратор с bias, затем общий ladder со срезом `5.2 kHz`.

### 2.3. UI

- `HeadButtonComponent` / `LedComponent` получают компонентный квадрат `3.0·r_lens` от центра; `hitTest` остаётся круговым `1.15·r_lens`.
- Halo: `addColour(0.75, …)`, `addColour(0.95, transparentBlack)`, диаметр `4.4·r_lens`; `Graphics` unclipped.
- `PedalCanvas` выставляет `lensRadiusFraction = 1/3`, поэтому lens radius вычисляется из bounds корректно.
- Окно: `setResizable(false, false)`; размеры только через `Window Scale`; `paint()` заливает `#181A1D`, `drawTopBar()` работает в физических координатах и растягивается на `getWidth()`.
- `GlyphButton`: Undo/Redo используют подготовленные белые PNG-стрелки из `assets/arrow_undo.png` и `assets/arrow_redo.png` (256×256, white-on-transparent); Save — белая дискета `assets/save.png`. Предусмотрен векторный Lucide-fallback. Иконки вписываются в кнопку с сохранением пропорций; disabled-состояние — opacity 0.45.
- `TimeWarpComponent`: PNG из `BinaryData::time_warp_png`, размер увеличен на `17 %` (30.5 px design space), opacity `1.0 / 0.28`, клик пишет `P_WARP_ON`, таймер 12 Hz синхронизирует состояние с пресетами.
- `KnobComponent`: единый радиус `58 px`; контактная тень вынесена в переключаемый флаг `setContactShadowVisible()` — для сравнения ON/OFF без изменения остальной геометрии.
- `VolanteEngine`: базовая глубина Time Warp снижена с `×1.5` до `×1.35` (максимум `≈108 ms` вместо `120 ms`).
- `TapeModulation`: Wow `6.3 ms`, Flutter `0.85 ms`, Crinkle `0.55 ms` + amplitude modulation; `MultiHeadDelayLine` применяет амплитудную модуляцию к wet и feedback.

---

## 3. Инспекция и метрики

### 3.1. Zero-Fizz / гармоники

Тест: `sine_100hz.wav` и `sine_1khz.wav`, `P_REC_LVL=7`, `4x`, один playback head, `MIX=100`, без loop-фильтров и модуляции. Fizz считается как per-bin RMS выше `7 kHz`; сравнение — с наивным hard-clipper при том же драйве.

| Тон | Режим | Fizz >7 kHz, dB | Low+Even / Fizz, dB | Наивный clipper, dB | Улучшение |
|---|---|---:|---:|---:|---:|
| 100 Hz | Studio | −107.05 | 185.95 | 105.44 | **+80.51 dB** |
| 100 Hz | Drum | −107.07 | 185.77 | 105.06 | **+80.71 dB** |
| 100 Hz | Tape | −100.16 | 180.76 | 106.04 | **+74.72 dB** |
| 1 kHz | Studio | −9.82 | 89.78 | 75.20 | **+14.58 dB** |
| 1 kHz | Drum | −8.41 | 87.96 | 74.49 | **+13.47 dB** |
| 1 kHz | Tape | −21.08 | 101.08 | 76.30 | **+24.78 dB** |

Чётные гармоники (100 Hz, Rec 7):

| Режим | Fundamental | 2f | 3f | 4f | 2f−3f |
|---|---:|---:|---:|---:|---:|
| Studio | 78.9 | 42.1 | 52.9 | 25.3 | −10.8 dB |
| Drum | 78.1 | 69.8 | 60.1 | 46.7 | **+9.7 dB** |
| Tape | 80.6 | 65.1 | 55.0 | 53.1 | **+9.9 dB** |

Studio намеренно оставлен более «tight low-dist»: чётные там лёгкие, низ плотный, верх срезан.

### 3.2. Петля гистерезиса

`Tape`, `sine_100hz`, `MECH=0`, один head, `MIX=100`. Выход выровнен с входом по кросс-корреляции.

| Состояние | Loop area (норм.) | Split в x=0 |
|---|---:|---:|
| Tape, Rec 2 | **0.020576** | — |
| Tape, Rec 7 | **0.002428** | **0.044179** |
| Bypass / linear | **0.0** | 0.0 |

Петля реально открыта и исчезает при линейном bypass. График: `reports/iter_3_plots/hysteresis_loops.png`.

### 3.3. Громкость и стабильность

| Rec Level | RMS, dBFS | Peak, dBFS |
|---:|---:|---:|
| 3 | −14.83 | −9.94 |
| 10 | −12.54 | −8.21 |
| Δ | **+2.29 dB** | +1.73 dB |

Проверка всех режимов oversampling на гитарном рифе (5 s):

| Режим | Render time | Realtime factor | Peak | NaN | Clips |
|---|---:|---:|---:|---:|---:|
| 1x | 200 ms | 0.040 | −9.79 | 0 | 0 |
| 2x | 292 ms | 0.058 | −8.81 | 0 | 0 |
| 4x | 520 ms | 0.104 | −9.11 | 0 | 0 |
| 8x | 954 ms | 0.191 | −9.05 | 0 | 0 |

Даже `8x` работает быстрее реального времени в `~5.2×`.

### 3.4. UI-метрики

| Проверка | Результат |
|---|---|
| Квадратный ореол головок | green delta на `1.2·r`: axis 15.5…16.3, diag 16.0…16.75; `diag/axis = 1.03…1.05` |
| Time Warp icon | luminance off `51.56` → on `81.99`, mean abs diff `30.78` |
| MIX radius | `8.75 px` (белое кольцо в Top-Bar) |
| Крутилки | все 9 × `58 px`, включая `P_SPACING` |
| Воздух до white ring / dots | основные `6.59…9.86 px`; `SPACING` до пунктирного кольца `3.19 px` |
| Контактная тень ON/OFF | mean abs diff `0.79`, изменено `497` px (`>3`) вокруг `REC LEVEL` |
| Save | белая дискета `assets/save.png` в Top-Bar, одна кнопка вместо `Save` + `Save As…` |
| Воздух до надписей | ≥ `11 px` |
| Letterbox `1100×637` | левая/правая полосы mean `25.8`, Top-Bar на всю ширину |
| Undo/Redo assets | `arrow_undo.png` / `arrow_redo.png`, 256×256 RGBA, белые, alpha bbox `176×125` |
| Размеры снапшотов | `870×637`, letterbox `1100×637` |

Снапшоты: `reports/iter_3_plots/ui_3_default.png`, `ui_3_timewarp_on/off.png`, `ui_3_heads_on/off.png`, `ui_3_letterbox.png`.  
Сводный вертикальный коллаж всех визуальных изменений: **`reports/iter_3_plots/visual_summary_collage.png`** (генерируется `src/scripts/compose_iter3_collage.py`).

### 3.5. Музыкальные рендеры

| Файл | Peak | RMS | NaN/clips | Latency |
|---|---:|---:|---:|---:|
| `iter3_guitar_tape_hysteresis.wav` | −7.52 | −26.08 | 0 / 0 | 61 |
| `iter3_guitar_moog_fat_drum.wav` | −8.25 | −26.73 | 0 / 0 | 61 |
| `iter3_guitar_thall_tight_studio.wav` | −7.18 | −22.98 | 0 / 0 | 61 |
| `iter3_guitar_time_warp_enhanced.wav` | −7.63 | −25.98 | 0 / 0 | 61 |

Все файлы: `data/iteration_3/`.

### 3.6. Сборка и деплой

| Артефакт | Размер | Статус |
|---|---:|---|
| Linux `VolanteClone.vst3` (.so) | 17 MB | собран |
| Linux `VolanteClone` Standalone | 16 MB | собран |
| Linux `volante_cli`, `volante_ui_snapshot` | — | собраны |
| Windows `VolanteClone.vst3` | 21 MB | собран MinGW x64 |
| Windows `VolanteClone.exe` | 21 MB | собран MinGW x64 |
| `moduleinfo.json` | 1.4 KB | сгенерирован под Wine |
| Deploy | `%LOCALAPPDATA%\Programs\Common\VST3\VolanteClone.vst3` | выполнен |

Для Linux VST3 добавлен `POSITION_INDEPENDENT_CODE ON` для `volante_dsp`, `volante_ui`, `VolanteAssets` — иначе shared module не линковался.

---

## 4. Проблемы и обходные пути (Edge Cases)

1. **Квадратное гало.** Простое `setPaintingIsUnclipped` не помогало, потому что клиппинг происходил по bounds компонента. Решение: bounds `3·r_lens`, lens radius через `setLensRadiusFraction(1/3)`, круговой hit-test. Проверка изотропии на `1.2·r` доказывает отсутствие квадрата.
2. **Просвечивающие посадочные кольца.** При унифицированном `R=58` ближайший белый элемент artwork для основных ручек находится на `64.6…67.9 px`; зазор `6.6…9.9 px`. Для `SPACING` пунктирное кольцо на `61.2 px`, поэтому зазор `3.2 px` — сознательный компромисс ради единого и большего размера; печатная надпись `SPACING` не перекрывается (она дальше).
3. **Чётные гармоники при высоком драйве.** Первоначальная модель `tanh(G·x + b)` при `G ≫ b` давала почти 50 % duty cycle и слабый `2f` (`2f` на 15 dB ниже `3f`). Решение: bias внесён внутрь драйва (`G·(x + k·b)`), что сохраняет асимметрию на любом гейне. Для Drum/Tape получено `2f` выше `3f` на ~10 dB.
4. **Просадка низа на резонансе ladder.** 4-pole ladder с feedback снижал DC-усиление на `~2.5 dB`. Добавлена компенсация `1 + 0.8·k`, низ остался монолитным.
5. **Fizz на 1 kHz.** После первого замера улучшение было всего `6 dB`; снижен потолок ladder для Drum/Tape (`0.61/0.55`) и Studio (`5.2 kHz`). Итог — `13.5…24.8 dB`.
6. **Auto-gain.** Первый вариант `drive^-0.78` давал падение громкости при росте Rec. Добавлен density lift; после калибровки `Rec 3→10 = +2.29 dB`.
7. **Linux VST3.** Static-библиотеки собирались без `-fPIC`, shared module падал на линковке. Исправлено свойством `POSITION_INDEPENDENT_CODE ON`.
8. **Окно в Ableton.** Нативный ресайз отключён; чтобы не терять функцию масштаба, оставлено меню `Window Scale` строго в пропорции `870:637`. При навязанном хосте размере поля тёмные, Top-Bar не обрывается.
9. **Time Warp default.** `P_WARP_AMOUNT` поднят с `0.0` до `6.5`; эффект заметен сразу при включении иконки, но `P_WARP_ON` по-прежнему выключен по умолчанию.

---

## 5. Готовность к следующему шагу

- [x] `SaturationModule` 3 режима + pre/post каскад + ladder + auto-gain.
- [x] `TapeModulation` усилен, Crinkle и amplitude modulation добавлены.
- [x] Time Warp усилен, default `6.5`, глубина `×1.35`, иконка +17 % на педали.
- [x] UI hotfix: линзы, окно, единые крутилки `R=58`, MIX, PNG Undo/Redo, дискета Save, Time Warp, варианты тени.
- [x] `validate_iter_3.py` — 43/43 pass.
- [x] Linux + Windows сборки, `moduleinfo.json`, per-user deploy.
- [x] `README.md`, `TODO.md`, `reports/iter_3_report.md`.
- [x] Git-коммит.

---

## 6. Post-report micro-fixes (перед Итерацией 4)

Эти правки сделаны после первого финального отчёта по замечаниям живого прослушивания и подготовки ассетов.

### 6.1. Подготовленные PNG-стрелки Undo/Redo

- `assets/arrow_undo.png` и `assets/arrow_redo.png` — 256×256 RGBA, чисто белые (`RGB = 255,255,255`) с прозрачным фоном; alpha bbox `176×125`.
- Оба файла добавлены в `VolanteAssets` и подключены в `GlyphButton::paintButton`. Рисуются с сохранением пропорций, белым цветом; disabled-состояние — opacity `0.45`.
- Векторный Lucide-путь оставлен как fallback на случай отсутствия BinaryData.
- Валидатор получил отдельную проверку `prepared_arrow_assets`; итог — **43/43 PASS**.

### 6.2. Низкочастотный стартовый «кик»

- Причина холодного старта Tape: состояние Jiles-Atherton начиналось с `M = 0`, а первый сэмпл сразу попадал на смещённую кривую, создавая переходный процесс в низкой середине.
- Исправление: при первом сэмпле состояние инициализируется на ангистерезисной кривой (`M = Man`, `H_prev = H`), поэтому холодный старт не даёт переключательного щелчка.
- Проверка musical-рендеров: низкополосная огибающая `25…120 Hz` в первые 1.5 s повторяет атаки рифа и эхо-повторы, а не периодический синтетический «бочку»; `non_finite = 0`, `clipped = 0`, DC/NaN отсутствуют. Все 4 файла перегенерированы после фикса.

### 6.3. Сводный коллаж

- Новый скрипт: `src/scripts/compose_iter3_collage.py` (Pillow, запуск через `.venv/bin/python`, без vision).
- Склеивает 6 панелей в один вертикальный лист:
  1. общий вид окна `870×637`;
  2. увеличенный кроп головок 1–4 (доказательство отсутствия квадратов);
  3. `TIME` в состояниях ON/OFF — `time_warp` (+17 %) слева, нота справа, единые крутилки `R=58`;
  4. Top-Bar с PNG-стрелками Undo/Redo, дискетой Save и уменьшенным MIX;
  5. сравнение контактной тени ON/OFF на одном и том же кропе;
  6. график петли гистерезиса Tape.
- Результат: **`reports/iter_3_plots/visual_summary_collage.png`** (`1300×3605`). Отдельное сравнение тени: **`reports/iter_3_plots/knob_shadow_compare.png`**.

### 6.4. Второй проход полировки (по свежему просмотру)

- **Единый размер крутилок:** все 9 ручек, включая `P_SPACING`, переведены на `R = 58 px` (было 56 / 50). Для основных ручек зазор до белых элементов artwork `6.6…9.9 px`; для `SPACING` до пунктирного кольца `3.2 px` — цена единого большего размера, текст не перекрывается.
- **Контактная тень:** добавлен переключаемый флаг `KnobComponent::setContactShadowVisible()`; в коллаж включено прямое сравнение ON/OFF (`mean abs diff 0.79`, 497 изменённых пикселей), отдельный файл `knob_shadow_compare.png`. По умолчанию тень остаётся включённой до решения Архитектора.
- **Иконка Warp:** увеличена на `17 %` (`30.5 px` design space). Замер яркости зоны: OFF `51.56`, ON `81.99`, mean abs diff `30.78`.
- **Save:** две текстовые кнопки (`Save`, `Save As…`) заменены одной иконкой дискеты `assets/save.png`; клик — контекстное сохранение, Shift-click — принудительный Save As.
- **Time Warp:** базовая глубина уменьшена с `×1.5` до `×1.35` (максимум `≈108 ms`); `P_WARP_AMOUNT` остаётся `6.5`.
- Валидатор расширен до **43/43 PASS**; коллаж пересобран (6 панелей, `1300×3605`).

**Вопросы к Архитектору:**

1. `Tape` при `Rec 7` намеренно тёмный (`ladder ≈ 4.5 kHz`). Оставить такую «винтажную» плотность или поднять до `5.2…5.5 kHz` для чуть большего воздуха?
2. Контактная тень крутилок: оставить включённой, выключить совсем или сделать переключателем в Settings?
3. `SPACING` при `R=58` оставляет `3.2 px` до пунктирного кольца. Оставить единый размер или вернуть `SPACING` к `56` для большего воздуха?
4. `MIX` радиус `8.75 px` — оставить или ещё уменьшить до `8.5 px`?
