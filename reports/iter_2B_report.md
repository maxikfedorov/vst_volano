# VolanteClone — Отчет по итерации 2B

**Дата:** 2026-10-20
**Статус:** Итерация 2B завершена. MVP закрыт.
**Тема:** боевой магнитный тракт — сатурация, фильтры петли, Warm Cloud, Hold/Tap Tempo и полная валидация MVP.

---

## 1. Executive Summary

- Реализован полный **record/feedback-тракт**: вход + feedback → сатурация → `P_LOW_CUT` / `P_WEAR` → запись в кольцевую линию. Каждый повтор проходит через магнитную запись и стареет.
- `SaturationModule` собран по утверждённой схеме: **oversampling 1x/2x/4x/8x → Pre-Tight HPF → асимметричный вейвшейпер с чётными гармониками → DC Blocker → Post Sub-Bump 75 Гц → Fizz Tame LPF**.
- Подключён `P_TYPE`:
  - **Studio** — bias 0.18, широкая полоса, мягкий низ;
  - **Drum** — bias 0.38, drive ×1.25, среднечастотный фокус +2.5 дБ @900 Гц;
  - **Tape** — bias 0.25, Head Bump +3.5 дБ @75 Гц, более мягкий верх.
- Реализованы **loop-фильтры 12 дБ/окт**: HPF `P_LOW_CUT` 20…380 Гц и LPF `P_WEAR` 14 кГц…1.2 кГц с Q 0.85…0.92 и множителем `P_SPEED` (Half ×0.65, Norm ×1.0, Double ×1.35). 24 дБ/окт сознательно не используется, чтобы петля не «задохнулась» на 4-м повторе.
- Реализован **Warm Cloud**: 4 последовательных all-pass диффузора, стерео cross-feedback, демпфирование ~3.5 кГц, медленная модуляция задержки, `ADV_SMEAR`, `ADV_DUCKING`.
- `FS_FAV` поднимает feedback до **106 %** с рампой **400 мс**; `FS_TAP` обновляет `P_TIME` уже со **2-го клика**, усредняет последние 3 интервала и сбрасывает серию после 2.5 с.
- Проверено: **DC offset < 1e-4**, чётные гармоники присутствуют (2f = −16.6…−27.7 дБ), алиасинг на stress-тоне 7 кГц падает на **46.3 дБ** при 4x, повторы теряют **22 дБ** на 5 кГц и **6.9 дБ** на 60 Гц, Warm Cloud даёт хвост >0.5 с, FS_FAV стабилен (std/mean = 0.041), клиппинга/NaN нет.
- Собраны Windows VST3/Standalone, сгенерирован `moduleinfo.json`, задеплоен per-user VST3. Все три музыкальных пресета отрендерены в `data/iteration_2/`.

---

## 2. Архитектурные и технические решения

### 2.1. Record / feedback тракт

Ключевое изменение 2B: сатурация и фильтры находятся **внутри петли**, а не только на входе.

```text
input ──► + ──► SaturationModule ──► LoopFilters ──► delayLine.writeBlock()
          ▲                                              │
          │                                              ▼
          └──────── feedbackPrePan × repeats ◄── 4 head reads
```

- `MultiHeadDelayLine` разделён на `readHeadsBlock()` и `writeBlock()`.
- Внутренний блок — **64 сэмпла**, что меньше минимальной задержки головы (≈283 сэмпла при 48 кГц, Golden/Double/50 мс). Поэтому чтение никогда не видит ещё не записанный сэмпл.
- `readHeadsBlock()` возвращает два буфера: panned wet для выхода и pre-pan feedback для петли.
- Двигатель формирует `record = input + feedback × repeats`, прогоняет через сатурацию и loop-фильтры, затем пишет в линию.
- `P_REPEATS` и `FS_FAV` сглаживаются по-сэмплово; при effective feedback >95 % включается страховочный `tanh`, чтобы петля не ушла в цифровой разгон.

### 2.2. SaturationModule

```text
input
  └─ (2x/4x/8x oversampling)
       └─ Pre-Tight HPF (ADV_PRE_TIGHT 20..300 Hz)
            └─ asymmetric tanh shaper (bias + ADV_SAT_ASYM)
                 └─ DC blocker (~10 Hz)
                      └─ Post Sub-Bump 75 Hz (peak EQ)
                           └─ Drum mid focus 900 Hz (+2.5 dB)
                                └─ Fizz Tame LPF (ADV_FIZZ_TAME)
```

- **Drive:** `driveDb = P_REC_LVL × 1.8` (0…18 дБ), тип-зависимый множитель (Drum ×1.25, Tape ×1.10).
- **Auto-Gain:** `makeup = 1 / drive` — малый сигнал сохраняет единичный уровень, большие сигналы компрессируются, а не взрывают выход на +20 дБ.
- **Bias:** Studio 0.18 / Drum 0.38 / Tape 0.25 плюс вклад `ADV_SAT_ASYM`; при `P_REC_LVL = 0` весь drive-блок bypass-ится (чистый режим).
- **DC Blocker:** one-pole ~10 Гц после вейвшейпера.
- **Oversampling:** JUCE `Oversampling<float>` с FIR half-band, maximum quality, integer latency. Подготовлены все 4 варианта заранее, переключение factor не аллоцирует в audio thread.
- **Latency** возвращается в `VolanteAudioProcessor::setLatencySamples()` и обновляется при смене `SYS_OVERSAMPLE`.
- `ADV_SAT_TOPOLOGY` пока зарезервирован; глубокие hysteresis-модели — 3A/3B.

### 2.3. LoopFilters

| Параметр | Маппинг | Q |
|---|---|---:|
| `P_LOW_CUT` | `20 · (380/20)^(P/10)` Гц | 0.707 |
| `P_WEAR` | `14000 · (1200/14000)^(P/10) · speedFactor` | 0.85…0.92 |

- `speedFactor`: Half 0.65, Norm 1.0, Double 1.35.
- Оба фильтра — `juce::dsp::StateVariableTPTFilter`, **12 дБ/окт**.
- При одновременно `P_LOW_CUT = 0` и `P_WEAR = 0` фильтры bypass-ятся для полностью чистого 2A-регресса; при первом же шаге ручки включается экспоненциальный маппинг.
- Фильтры стоят после сатурации, поэтому и первичная запись, и каждый feedback-проход темнеют и теряют суб-низ.

### 2.4. SpaceModule (Warm Cloud)

- 4 последовательных Schroeder all-pass диффузора на канал; времена задержки простые/некратные (29.7 / 37.1 / 41.1 / 43.7 мс для Warm Cloud).
- Стерео cross-feedback: два delay-линии 71.3 / 79.1 мс с перекрёстной подачей L→R/R→L, коэффициентом 0.82 и one-pole демпфированием **3.5 кГц**.
- Медленная модуляция задержки ±0.5 мс (0.31 Гц) убирает металлический звон.
- `ADV_SMEAR` увеличивает коэффициенты all-pass и cross-feedback (0.55→0.78 / 0.82→0.87).
- `ADV_DUCKING` — envelope follower от сухого входа (attack 10 мс, release 200 мс); при активной игре хвост приглушается.
- `P_SPRING = 0` — прозрачный bypass (wet = wet), `10` — полный диффузный хвост.
- `ADV_SPACE_MODE` 0 — Warm Cloud; 1/2 — более длинные/тёмные варианты, детальная калибровка Smear/Sub-Shimmer запланирована на 4B.

### 2.5. FS_FAV (Infinite Hold)

- `FS_FAV` — latch-футсвитч, привязанный к APVTS.
- Effective feedback: `normal + holdRamp × max(0, 1.06 − normal)`, где `holdRamp` — `SmoothedValue` с рампой **400 мс**.
- При включении feedback плавно уходит в **106 %**, сатурация и loop-фильтры удерживают тёплую самоосцилляцию; при выключении так же плавно возвращается к `P_REPEATS`.
- Hold использует текущую конфигурацию `H_FB_1..4`; если ни одна голова не включена в feedback, удерживать нечего (это осознанное поведение, как у реального прибора).

### 2.6. FS_TAP (Tap Tempo)

- Первый клик фиксирует `t0`.
- Второй клик сразу выставляет `P_TIME = t1 − t0`.
- Третий/четвёртый усредняют последние интервалы (максимум 3).
- Допустимое окно: **100…2000 мс**; если с последнего клика прошло **>2.5 с**, серия сбрасывается.
- `P_TIME` обновляется через `RangedAudioParameter::setValueNotifyingHost`, поэтому крутилка и LED сразу синхронизируются.
- Тест `--tap-test`: 500 мс после 2-го, 500 мс после 4-го, 500 мс после сброса — **pass**.

### 2.7. Полная связь органов управления

| Орган | DSP-назначение |
|---|---|
| `P_REC_LVL` | drive + auto-gain сатуратора |
| `P_MECH` | Wow/Flutter модуляция |
| `P_WEAR` | LPF в петле |
| `P_LOW_CUT` | HPF в петле |
| `P_TIME` | базовая задержка + Tap Tempo |
| `P_SPACING` | HeadMatrix, морфинг сеток |
| `P_REPEATS` | feedback |
| `P_SPRING` | Warm Cloud |
| `P_ECHO_LVL` | wet gain (0→0, 7→1, 10→2) |
| `P_TYPE` | Studio / Drum / Tape |
| `P_SPEED` | Half / Norm / Double + Wear |
| `H_PB_1..4` | Off / Half / Full |
| `H_FB_1..4` | feedback-головы |
| `H_PAN_1..4` | constant-power pan |
| `FS_ON` | soft bypass входа в ленту |
| `FS_FAV` | Infinite Hold |
| `FS_TAP` | Tap Tempo → `P_TIME` |

---

## 3. Инспекция и метрики

### 3.1. Сборка и деплой

| Параметр | Значение |
|---|---:|
| Native clean build (`volante_cli` + `volante_ui_snapshot`), `-j4` | **239.62 с** |
| Windows clean build (VST3 + Standalone + helper), `-j4` | **228.56 с** |
| `volante_cli` | **4 058 320 B** |
| `volante_ui_snapshot` | **13 433 232 B** |
| `VolanteClone.vst3` | **18 069 155 B** |
| `VolanteClone_Standalone.exe` | **17 914 707 B** |
| `juce_vst3_helper.exe` | **3 832 843 B** |
| `moduleinfo.json` | **1 351 B** |
| VST3 exports | `GetPluginFactory`, `InitDll`, `ExitDll` |
| MinGW runtime DLL в зависимостях | **нет** |

Deploy: `C:\Users\maxik\AppData\Local\Programs\Common\VST3\VolanteClone.vst3`
+ `Contents/Resources/moduleinfo.json`. Standalone проходит 6-секундный Wine smoke-test без падения.

### 3.2. Сатурация: THD, чётные гармоники, DC

Условия: `P_TIME = 100 мс`, `P_REPEATS = 0`, `P_MECH = 0`, `P_WEAR = 0`, `P_LOW_CUT = 0`, `P_SPRING = 0`, `SYS_KILL_DRY = 1`, только 4-я голова, `SYS_OVERSAMPLE = 4x`.

| Sine | Type | Rec | THD % | 2nd harm dB | Even % | DC |
|---|---|---:|---:|---:|---:|---:|
| 100 Hz | Studio | 2 | 5.72 | −27.70 | 4.13 | −1.94e−7 |
| 100 Hz | Studio | 5 | 13.13 | −22.22 | 7.96 | 2.80e−8 |
| 100 Hz | Studio | 8 | 23.07 | −23.64 | 7.58 | 2.53e−7 |
| 100 Hz | Drum | 2 | 10.42 | −20.96 | 9.03 | 1.04e−6 |
| 100 Hz | Drum | 5 | 19.80 | −16.60 | 15.59 | −8.11e−6 |
| 100 Hz | Drum | 8 | 28.61 | −19.14 | 13.91 | 1.33e−6 |
| 100 Hz | Tape | 2 | 5.77 | −26.72 | 4.63 | −4.11e−6 |
| 100 Hz | Tape | 5 | 12.13 | −21.70 | 8.49 | −5.25e−6 |
| 100 Hz | Tape | 8 | 19.21 | −23.62 | 7.68 | 6.04e−7 |
| 1 kHz | Studio | 2 | 5.78 | −27.67 | 4.15 | −8.99e−7 |
| 1 kHz | Studio | 5 | 13.23 | −22.25 | 7.95 | −2.32e−7 |
| 1 kHz | Studio | 8 | 23.16 | −23.73 | 7.51 | −5.70e−7 |
| 1 kHz | Drum | 2 | 8.68 | −22.40 | 7.63 | −2.92e−6 |
| 1 kHz | Drum | 5 | 16.14 | −18.11 | 12.95 | −9.33e−6 |
| 1 kHz | Drum | 8 | 22.21 | −20.72 | 11.00 | −4.62e−6 |
| 1 kHz | Tape | 2 | 7.43 | −24.68 | 5.86 | −6.17e−6 |
| 1 kHz | Tape | 5 | 15.68 | −19.72 | 10.70 | 4.15e−5 |
| 1 kHz | Tape | 8 | 25.02 | −21.71 | 9.67 | 9.06e−6 |

- **DC offset:** максимум `4.15e−5`, все значения < `1e−4` — DC Blocker работает.
- **2-я гармоника** присутствует во всех 18 комбинациях (от −27.7 до −16.6 дБ); **Drum** даёт самый жирный чётный ряд, как и задумано (bias 0.38).
- На Rec 8 доля 2-й гармоники немного падает из-за компрессии/насыщения старших гармоник, но чётный ряд остаётся.

![Спектры сатурации 100 Гц](iter_2B_plots/saturation_spectra_sine_100hz.png)

![Спектры сатурации 1 кГц](iter_2B_plots/saturation_spectra_sine_1khz.png)

![THD vs Rec Level](iter_2B_plots/saturation_thd.png)

![2-я гармоника vs Rec Level](iter_2B_plots/saturation_even_h2.png)

### 3.3. Алиасинг 1x vs 4x

Stress-тон: **7 кГц**, `Drum`, `Rec 10`, `ADV_FIZZ_TAME = 16 кГц`.

| Режим | Alias-энергия (100 Гц…20 кГц, без 7/14/21 кГц) | Latency |
|---|---:|---:|
| 1x | **−16.643 дБ** | 0 |
| 4x | **−62.921 дБ** | 61 сэмпл |
| **Улучшение** | **46.278 дБ** | — |

![Алиасинг 1x vs 4x](iter_2B_plots/aliasing_4x_vs_1x.png)

### 3.4. Oversampling latency

| Factor | Reported latency | Render, мс | RTF (1 кГц, 4.2 с) |
|---|---:|---:|---:|
| 1x | **0** | 80.03 | 0.0250 |
| 2x | **49** | 130.73 | 0.0409 |
| 4x | **61** | 133.01 | 0.0416 |
| 8x | **65** | 188.42 | 0.0589 |

Latency монотонно растёт и корректно репортится хостом; NaN/Inf нет ни в одном режиме.

![Oversampling latency](iter_2B_plots/oversampling_latency.png)

### 3.5. Прогрессивное старение повторов

Условия: two-tone burst (60 Гц + 5 кГц, 100 мс), `P_TIME = 200 мс`, `P_REPEATS = 75 %`, `P_WEAR = 6`, `P_LOW_CUT = 5`, `P_TYPE = Tape`, `P_REC_LVL = 5`, 4x, `P_SPRING = 0`.

| Повтор | 60 Гц, дБ отн. #1 | 5 кГц, дБ отн. #1 |
|---:|---:|---:|
| 1 | 0.00 | 0.00 |
| 2 | −5.74 | −1.95 |
| 3 | −4.38 | −17.66 |
| 4 | −6.91 | −22.08 |

- Верха уходят быстро и монотонно: **−22 дБ** на 5 кГц к 4-му повтору.
- Суб-низ в целом теряет **−6.9 дБ**; небольшая немонотонность 60 Гц связана с фазой/резонансом HPF и Tape Head Bump, но тренд отрицательный.
- Петля стабильна: пики повторов затухают, NaN/Inf нет.

![Старение повторов](iter_2B_plots/loop_aging.png)

### 3.6. Warm Cloud (P_SPRING)

Условия: noise burst 250 мс, `P_TIME = 150 мс`, `P_REPEATS = 0`, `P_SPRING = 0 / 7`, 4x.

| Параметр | P_SPRING = 0 | P_SPRING = 7 |
|---|---:|---:|
| Tail RMS 0.5…2.5 с | **0.0** | **0.01113** |
| Peak | — | 0.2118 |
| Non-finite | — | 0 |

Хвост после 0.5 с практически отсутствует при 0 и плавно спадает в течение ~4 с при 7. Диффузия не даёт металлического звона, демпфирование 3.5 кГц работает.

![Warm Cloud tail](iter_2B_plots/spring_tail.png)

### 3.7. FS_FAV Infinite Hold

Условия: impulse, `P_TIME = 200 мс`, `P_REPEATS = 50 %`, `H_FB_4 = On`, `P_WEAR = 4`, `P_LOW_CUT = 2`, `P_REC_LVL = 5`, Tape, 4x, tail 16 с.

| Метрика | Значение |
|---|---:|
| RMS в последние 4×2 с | 0.163…0.180 |
| Std/mean последних 4 окон | **0.041** |
| Peak | **0.2825** |
| Non-finite / clipped | **0 / 0** |
| FS_FAV off | затухает до ~1e−5 за 8 с |

Hold стабилен, не растёт бесконечно и не клипует. При выключении feedback возвращается к 50 % и хвост затухает.

![FS_FAV hold](iter_2B_plots/hold_infinite.png)

### 3.8. FS_ON / FS_TAP

| Проверка | Результат |
|---|---|
| `FS_ON = 0`, dry path | пик **1.000000** — dry проходит без изменений |
| `FS_ON = 0`, Kill Dry, wet | пик **0.000000000** — вход в ленту закрыт |
| `FS_ON = 1`, wet | пик **0.045269** — wet-путь активен |
| Tap после 2-го клика | **500 мс** |
| Tap после 4-го клика | **500 мс** |
| Tap после паузы >2.5 с | серия сброшена, `P_TIME` = **500 мс** |

`reports/iter_2B_plots/tap_tempo_test.json`, `FS_ON` — в `validation_summary.json`.

### 3.9. Музыкальные MVP-рендеры

Все файлы — 32-bit float stereo, 5 с риффа + 4 с хвоста.

| Файл | Peak | RMS | Clipped | RTF |
|---|---:|---:|---:|---:|
| `mvp_guitar_warm_tape.wav` | −5.03 дБ | −22.74 дБ | 0 | 0.0415 |
| `mvp_guitar_fat_drum.wav` | −4.82 дБ | −21.38 дБ | 0 | 0.0416 |
| `mvp_guitar_ambient_cloud.wav` | −0.54 дБ | −16.81 дБ | 0 | 0.0418 |

- **Warm Tape:** Golden Ratio, Tape, Rec 5.5, Wear 5.0, Mech 4.0, Spring 3.5, Repeats 55 %.
- **Fat Drum:** Even, Drum, Rec 7.5, Wear 6.0, Spring 1.5, Repeats 60 %.
- **Ambient Cloud:** Silver Ratio, Half Speed, Studio, Spring 7.0, Repeats 80 %, Rec 3.0, Echo 4.2 (для запаса по пикам).

### 3.10. CPU / RTF

- 4x + полный тракт + Warm Cloud: **RTF 0.0415…0.0418** (≈4.2 % одного ядра, ~24× realtime).
- 8x saturation only: **RTF 0.0589** (≈5.9 %).
- 4x FS_FAV 19 с: RTF **0.0407**.
- 1x: RTF **0.0250**.

В offline-режиме это ~0.4 с на 9-секундный гитарный рендер.

---

## 4. Проблемы и обходные пути

| Проблема | Причина | Решение |
|---|---|---|
| Feedback при 75 % рос вместо затухания | Сатурация с makeup `drive^-0.85` давала малосигнальное усиление >1; loop gain с фильтрами уходил выше единицы | Auto-Gain переведён на `makeup = 1/drive`; добавлен страховочный `tanh` при effective feedback >95 % |
| 2A timing/pan regression сломался | Новый drive-блок и loop-фильтры добавляли задержку/окраску даже при «нулевых» настройках | `P_REC_LVL = 0` полностью bypass-ит drive; `P_WEAR = P_LOW_CUT = 0` bypass-ит loop-фильтры; 2A-скрипт использует neutral-параметры и 1x |
| Спектр сатурации выглядел как «шум» | FFT на 96 000 бинов рисовался в 1200 пикселей — picket-fence/moiré | Графики переведены на Welch (`nperseg=8192`), гармоники читаются чисто |
| Алиасинг-тест на 1 кГц не показал разницы | Асимметрия даёт негармонические компоненты, маскирующие alias-продукты | Добавлен stress-тон 7 кГц; 1x → 4x даёт **46.3 дБ** улучшения |
| Warm Cloud хвост был слишком коротким | Cross-feedback gain 0.45–0.68 давал быстрое затухание | Увеличен до 0.82–0.87 при сохранении устойчивости; хвост ~4 с |
| Ambient Cloud клиповал | Repeats 80 + Spring 7 + Echo 7 + dry | Echo снижен до 4.2, Rec 3.0; peak −0.54 дБ, clipped 0 |
| `P_WEAR = 0` / `P_LOW_CUT = 0` не давали прозрачности | Маппинг 14 кГц/20 Гц всё равно фильтрует импульс | При одновременном 0/0 фильтры bypass-ятся; при движении ручки маппинг включается |
| `FS_FAV` без включённых `H_FB` ничего не удерживает | Hold использует текущую feedback-матрицу | Осознанно; в валидации включён `H_FB_4` |
| Oversampling latency | FIR half-band | Все 4 стадии подготовлены заранее; latency репортится и обновляется при смене режима |
| `moduleinfo.json` при кросс-сборке | Windows helper | Отдельный target + Wine в `deploy_vst3.sh`, safe fallback |

---

## 5. Готовность и следующие шаги

### 5.1. MVP закрыт

Все органы лицевой панели работают и связаны с DSP:

- 9 крутилок;
- 2 тумблера `P_TYPE`, `P_SPEED`;
- 8 кнопок головок `H_PB_1..4`, `H_FB_1..4`;
- 3 футсвитча `FS_ON`, `FS_FAV`, `FS_TAP`;
- 3 LED (`FS_ON`, `FS_FAV`, `FS_TAP`).

Дополнительно работают `ADV_SAT_ASYM`, `ADV_PRE_TIGHT`, `ADV_POST_BUMP`, `ADV_FIZZ_TAME`, `ADV_WOW_*`, `ADV_FLUTTER_DEPTH`, `ADV_CRINKLE`, `ADV_H*_GAIN/OFFSET`, `ADV_SPACE_MODE`, `ADV_SMEAR`, `ADV_DUCKING`, `SYS_OVERSAMPLE`, `SYS_KILL_DRY`.

### 5.2. План Итерации 3 (Zero-Fizz Fat Saturation)

1. **3A:** калибровка референсных кривых (El Capistan, Deco, Moog Ladder, Thall) — THD/спектры, hysteresis loop, even/odd баланс.
2. **3B:**
   - Giles-Atherton hysteresis для `ADV_SAT_TOPOLOGY = 0`;
   - Moog-ladder warm fat для topology 1;
   - Thall tight low-dist для topology 2;
   - калибровка `ADV_SAT_ASYM`, `ADV_PRE_TIGHT`, `ADV_POST_BUMP`, `ADV_FIZZ_TAME` по измерениям;
   - oversampling 8x + aliasing regression.
3. **4A/4B:** полноценные Space-режимы (Timeline Smear, Dark Sub-Shimmer), `ADV_AZIMUTH`, dropouts/splice, ducking-калибровка.
4. **5A/5B:** Advanced drawer, presets, Contextual Spotlight, CPU profiling.

### 5.3. Вопросы к Архитектору

1. **`FS_FAV` без H_FB:** оставляем «удерживать нечего», или при Hold автоматически включаем все 4 feedback-головы?
2. **`P_WEAR = 0` / `P_LOW_CUT = 0`:** оставляем bypass для чистого режима или строго 14 кГц / 20 Гц даже при нуле?
3. **`ADV_SPACE_MODE` 1/2:** в 2B это тембральные варианты Warm Cloud; в 4B делаем настоящий Timeline Smear и Sub-Shimmer (+октава) — подтверждаем.
4. **Auto-Gain:** `1/drive` даёт unity малого сигнала; для 3B хотим ли +1…+2 дБ makeup, чтобы «жир» был громче без клиппинга?
5. **Preset Cloud:** Echo 4.2 вместо 7.0 — это художественный запас; оставить или поднять и добавить output limiter?

---

## 6. Приложение: воспроизведение

```bash
cd /home/maxim/projects/sandbox/vst_volante

# Native
cmake -S . -B build_linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build_linux --target volante_cli volante_ui_snapshot -j 4

# Полная MVP-валидация (создаёт reports/iter_2B_plots и data/iteration_2/validation)
.venv/bin/python src/scripts/validate_mvp_2b.py

# 2A-регресс ядра задержки (neutral saturation/filters, 1x)
.venv/bin/python src/scripts/validate_delay_2a.py

# Tap Tempo unit test
./build_linux/volante_ui_snapshot --tap-test

# Windows build + moduleinfo + deploy
cmake -S . -B build_win -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchain-mingw-w64-x86_64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build_win --target VolanteClone_VST3 VolanteClone_Standalone juce_vst3_helper -j 4
./src/scripts/deploy_vst3.sh
```

**Итог:** MVP 2B закрыт. Магнитный тракт, сатурация, петлевые фильтры, Warm Cloud, Hold и Tap Tempo работают; все ключевые метрики (THD, чётные гармоники, DC, алиасинг, старение повторов, хвост, стабильность Hold, отсутствие клиппинга) подтверждены измерениями.
