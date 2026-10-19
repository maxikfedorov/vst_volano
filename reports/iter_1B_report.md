# VolanteClone — Отчет по итерации 1B

**Дата:** 2026-10-19
**Статус:** Итерация 1B завершена.
**Цель:** боевой каркас плагина VST3/Standalone + headless CLI + интерактивный UI педали с Debug Layout Mode, полный APVTS, сквозная валидация и деплой в Windows.

---

## 1. Executive Summary

- Реализован CMake-каркас с раздельными целями: `volante_dsp` (static DSP), `VolanteAssets` (BinaryData), `volante_ui` (processor + UI), `VolanteClone` (VST3 + Standalone), `volante_cli` и `volante_ui_snapshot`.
- Реализованы интерфейсы `ISaturationModule`, `IMultiHeadDelayLine`, `ISpaceModule` и их pass-through реализации. `VolanteEngine` уже содержит мягкий bypass, сглаживание `juce::SmoothedValue` и полный граф `input → drive compensation → saturation → delay → space → mix`.
- В APVTS зарегистрирован **51 параметр** — все ID из `README.md`, включая `CORE_PEDAL`, `ADV_DRAWER` и `SYS_SETTINGS`. Проверено точное совпадение списка ID.
- Собран UI педали 1160×780: кадрированный фон, тёмный антрацитовый фон вместо белых полей, 9 крутилок с векторной рисковой, 2 тумблера, 8 кнопок головок, 3 футсвича, 3 LED, топ-бар с Oversampling и `F12`.
- Реализован **Debug Layout Mode**: сетка 50 px, контуры и ID всех контролов, перетаскивание мышью, изменение радиуса колесом, сохранение `layout.json` в `Documents/VolanteClone/layout.json` + копирование JSON в буфер обмена. Round-trip 25 контролов проверен — координаты совпадают.
- Добавлен offscreen-рендерер UI: `volante_ui_snapshot` создаёт `ui_snapshot_default.png` и `ui_snapshot_debug_mode.png` без запуска Ableton.
- `volante_cli` отрендерил все 5 тестовых сигналов за 0.243–1.199 мс (RTF 0.0001–0.0002). **Null Test: max |input − output| = 0.0, RMS = 0.0 — цифровой ноль** для всех сигналов; bypass также 0.0. NaN/Inf/DC/клиппинга нет.
- Собраны Windows-таргеты: `VolanteClone.vst3` (15 719 876 B) и `VolanteClone_Standalone.exe` (17 129 303 B). VST3 экспортирует `GetPluginFactory/InitDll/ExitDll`, зависит только от системных Windows DLL.
- Плагин задеплоен в per-user путь `C:\Users\maxik\AppData\Local\Programs\Common\VST3\VolanteClone.vst3`; в `deploy_vst3.sh` добавлен флаг `--system` с UAC-копированием в `Program Files`.

---

## 2. Архитектурные и технические решения

### 2.1. CMake-дерево

```text
volante_dsp (STATIC)        — DSP-интерфейсы, stub-модули, VolanteEngine
VolanteAssets               — BinaryData: pedal_bg.png, pedal_bg_dark.png,
                              knob_clean.png, layout.json
volante_ui (STATIC)         — VolanteAudioProcessor, ParameterLayout,
                              PedalCanvas, Knob/Toggle/Head/Footswitch/LED,
                              LayoutManager, LookAndFeel, Editor
VolanteClone (VST3 + Standalone)
volante_cli                 — native Linux offline renderer
volante_ui_snapshot         — native offscreen PNG renderer
```

Ключевые решения:

- `volante_dsp` не зависит от APVTS и GUI — один и тот же DSP-код используется плагином и CLI, поэтому Null Test проверяет реальный боевой тракт, а не отдельную копию.
- `VolanteAssets` собирается через `juce_add_binary_data`, поэтому PNG и `layout.json` встроены в VST3/Standalone и не зависят от внешних файлов.
- `VST3_AUTO_MANIFEST=FALSE` только для кросс-компиляции (Windows helper `.exe` не запускается в WSL).
- `JUCE_VST3_CAN_REPLACE_VST2=0` — иначе JUCE 7 пытается включить отсутствующий VST2 SDK header `vstfxstore.h`.
- `-static` для всех Windows-таргетов: в зависимостях VST3/EXE остались только системные DLL, без `libwinpthread-1.dll`, `libstdc++-6.dll`, `libgcc_s_seh-1.dll`.

### 2.2. DSP-интерфейсы и pass-through

```cpp
class ISaturationModule {
    virtual void prepare(const ProcessContext&) = 0;
    virtual void reset() = 0;
    virtual void setOversamplingFactor(int) = 0;
    virtual void process(juce::dsp::AudioBlock<float>&, const SatParams&) = 0;
    virtual int getLatencySamples() const noexcept = 0;
};

class IMultiHeadDelayLine {
    virtual void prepare(const ProcessContext&, double maxDelayMs) = 0;
    virtual void reset() = 0;
    virtual void write(const juce::dsp::AudioBlock<const float>&) = 0;
    virtual void setTimeMs(double) = 0;
    virtual void setSpacing(float, bool snap) = 0;
    virtual void readHeads(juce::AudioBuffer<float>&, const std::array<HeadTap,4>&) = 0;
};

class ISpaceModule {
    virtual void prepare(const ProcessContext&) = 0;
    virtual void reset() = 0;
    virtual void setMode(int) = 0;
    virtual void process(juce::dsp::AudioBlock<float>&, float amount, float smear) = 0;
};
```

`VolanteEngine` в 1B:

1. Копирует dry → wet.
2. Применяет сглаженный drive gain и точную компенсацию `1/g` (упражняет тот же путь, который позже займёт сатуратор; при дефолте gain = 1.0).
3. Вызывает `saturation->process()` (stub).
4. Пишет блок в delay line (stub) и читает головы (stub возвращает тот же блок).
5. Вызывает `space->process()` (stub).
6. Микширует dry/wet с `SmoothedValue` bypass (20 мс). При дефолте wet математически равен dry.

`P_REC_LVL` уже связан со сглаживаемым drive gain; `FS_ON` управляет bypass-миксом с 20 мс рампой. В 1B байпас — soft bypass: вход в дилей закрывается, хвосты в будущем доиграют за счёт wet-пути.

### 2.3. APVTS: 51 параметр

| Группа | Кол-во | Примеры |
|---|---:|---|
| `CORE_PEDAL` | 26 | `P_REC_LVL`, `P_MECH`, `P_TIME`, `P_SPACING`, `P_SPEED`, `P_TYPE`, `H_PB_1..4`, `H_FB_1..4`, `H_PAN_1..4`, `FS_ON/FAV/TAP` |
| `ADV_DRIVE_FAT` | 5 | `ADV_SAT_TOPOLOGY`, `ADV_SAT_ASYM`, `ADV_PRE_TIGHT`, `ADV_POST_BUMP`, `ADV_FIZZ_TAME` |
| `ADV_TAPE_WOW` | 5 | `ADV_WOW_DEPTH/RATE`, `ADV_FLUTTER_DEPTH`, `ADV_CRINKLE`, `ADV_AZIMUTH` |
| `ADV_HEAD_MATRIX` | 8 | `ADV_H1..H4_GAIN`, `ADV_H1..H4_OFFSET` |
| `ADV_SPACE_DYNAMICS` | 3 | `ADV_SPACE_MODE`, `ADV_SMEAR`, `ADV_DUCKING` |
| `SYS_SETTINGS` | 4 | `SYS_OVERSAMPLE`, `SYS_KILL_DRY`, `SYS_TEMPO_SYNC`, `SYS_UI_DEBUG` |

`P_SPACING` — непрерывный `AudioParameterFloat(0..3)`, а `KnobComponent` делает snap к целым при допуске ±0.05. `H_PB_*` — `AudioParameterChoice` с `Off/Half/Full`; `H_FB_*`, `FS_ON`, `FS_FAV`, `FS_TAP` — `AudioParameterBool`.

### 2.4. UI

- Окно `1160×780`, верхняя панель 40 px. Фон педали кадрирован по `pedal_body_bbox` с отступом 24 px; белая студийная подложка заменена на `#141619` в `assets/pedal_bg_dark.png` (геометрия `layout.json` не изменилась).
- Крутилки: спрайт `knob_clean.png` остаётся **статичным** (запечённый свет и тень не вращаются), поверх рисуется векторная риска от `0.38R` до `0.82R` в диапазоне `−135°…+135°` (0° = 12 часов). Значение при перетаскивании показывается popup-окном JUCE Slider.
- Кнопки головок: playback — 3 состояния (`Off` / `Full` / `Half`), `Shift` или правый клик = `Half`; feedback — 2 состояния.
- `FS_ON`/`FS_FAV` — latch-футсвичи; `FS_TAP` — momentary с вспышкой LED. `FS_TAP_LED` мигает в темпе `P_TIME` через `juce::Timer` (30 Hz).
- Светодиоды и кнопки имеют многослойное свечение (ореол + ядро + блик), кнопки головок — янтарно-зелёный `#b8f06a`.

### 2.5. Debug Layout Mode

- `F12` или кнопка `F12: Edit Layout` включает режим.
- Рисуется сетка 50 px в дизайн-координатах, окружности bounding circles, ID, `x/y`, `R`.
- Drag мышью двигает выбранный контрол; колесо мыши меняет радиус; обновление мгновенно отражается на дочерних компонентах.
- `Save Layout` или `Ctrl+S`:
  - пишет JSON в `Documents/VolanteClone/layout.json`;
  - копирует JSON в системный буфер обмена;
  - показывает полный путь в статусной строке.
- Round-trip: сохранённый `reports/iter_1B_plots/layout_roundtrip.json` содержит те же 25 контролов и те же координаты, что `assets/layout.json`.

### 2.6. Offscreen snapshot

`volante_ui_snapshot` создаёт `VolanteAudioProcessor`, editor, выставляет размер 1160×780 и вызывает `createComponentSnapshot(...)`. Утилита не требует Ableton и работает в WSL2. Это позволяет проверять UI на каждом коммите.

---

## 3. Инспекция и метрики

### 3.1. Сборка

| Параметр | Значение |
|---|---|
| Native clean build (`volante_cli` + `volante_ui_snapshot`), `-j4` | **207.15 s** |
| Windows clean build (`VolanteClone_VST3` + `VolanteClone_Standalone`), `-j4` | **193.57 s** |
| `volante_cli` | 4 005 024 B |
| `volante_ui_snapshot` | 13 396 696 B |
| `VolanteClone.vst3` | 15 719 876 B |
| `VolanteClone_Standalone.exe` | 17 129 303 B |
| VST3 exports | `GetPluginFactory`, `InitDll`, `ExitDll` |
| VST3 imports | только Windows system DLL (KERNEL32, USER32, GDI32, ole32, OLEAUT32, SHELL32, SHLWAPI, WINMM, WS2_32, WININET, VERSION, ADVAPI32, COMDLG32, DXGI, IMM32, msvcrt) |
| MinGW runtime DLL в зависимостях | **нет** |

### 3.2. UI snapshots

| Файл | Размер | Разрешение |
|---|---:|---|
| `reports/iter_1B_plots/ui_snapshot_default.png` | 1 068 456 B | 1160×780 |
| `reports/iter_1B_plots/ui_snapshot_debug_mode.png` | 1 147 537 B | 1160×780 |
| `reports/iter_1B_plots/layout_roundtrip.json` | — | 25 контролов, round-trip OK |

![Default UI](iter_1B_plots/ui_snapshot_default.png)

![Debug Layout Mode](iter_1B_plots/ui_snapshot_debug_mode.png)

### 3.3. Headless render / CLI

Все выходы — 32-bit float WAV в `data/iteration_1/`.

| Сигнал | Время рендера, мс | RTF | Peak, dBFS | RMS, dBFS |
|---|---:|---:|---:|---:|
| `impulse.wav` | 0.243 | 0.0001 | 0.000 | −49.823 |
| `sine_100hz.wav` | 0.372 | 0.0001 | −6.000 | −9.010 |
| `sine_1khz.wav` | 0.682 | 0.0002 | −6.000 | −9.010 |
| `sweep_20_20k.wav` | 0.661 | 0.0001 | −6.021 | −9.040 |
| `dry_guitar_riff.wav` | 1.199 | 0.0002 | −6.000 | −23.848 |

Сводки CLI: `reports/iter_1B_plots/*_cli.json`.

### 3.4. Null Test

Критерий: `max |input − output| < −120 dBFS`.

| Сигнал | max abs diff | RMS diff | Результат |
|---|---:|---:|---|
| impulse | 0.0 | 0.0 | digital zero |
| sine 100 Hz | 0.0 | 0.0 | digital zero |
| sine 1 kHz | 0.0 | 0.0 | digital zero |
| sweep 20 Hz–20 kHz | 0.0 | 0.0 | digital zero |
| dry guitar riff | 0.0 | 0.0 | digital zero |
| impulse, `--bypass` | 0.0 | 0.0 | digital zero |

JSON: `reports/iter_1B_plots/null_test.json`, `null_test_bypass.json`.
График: `reports/iter_1B_plots/null_test_summary.png`.

### 3.5. Анализ выходных сигналов

`analyze_audio.py` на всех pass-файлах:

- NaN/Inf: **0**.
- Клиппинг: **0**.
- DC offset: без изменений (например, гитара `+3.4e−6 / +3.1e−6`).
- Пики/RMS совпадают с входами.
- Графики: `reports/iter_1B_plots/audio/*_waveform.png`, `*_spectrum.png`, `*_spectrogram.png`, `*_summary.json`.

### 3.6. Деплой

| Артефакт | Путь | Статус |
|---|---|---|
| VST3 (per-user) | `/mnt/c/Users/maxik/AppData/Local/Programs/Common/VST3/VolanteClone.vst3` | задеплоен, 15 719 876 B |
| VST3 DLL | `/mnt/c/Users/maxik/AppData/Local/Programs/Common/VST3/VolanteClone.vst3/Contents/x86_64-win/VolanteClone.vst3` | PE32+ DLL, 15 719 876 B |
| Standalone EXE | `build_win/VolanteClone_artefacts/Release/Standalone/VolanteClone.exe` | 10-секундный smoke-test под Wine без падения |
| System-wide | `C:\Program Files\Common Files\VST3\VolanteClone.vst3` | через `deploy_vst3.sh --system` (UAC) |

`deploy_vst3.sh`:
- по умолчанию копирует в per-user путь без UAC;
- `--system` стейджит бандл в `C:\Users\Public\VolanteClone_deploy` и вызывает `powershell.exe Start-Process cmd ... -Verb RunAs`.

---

## 4. Проблемы и обходные пути

| Проблема | Причина | Решение |
|---|---|---|
| `vstfxstore.h: No such file` | JUCE 7 пытается включить VST2 SDK | `JUCE_VST3_CAN_REPLACE_VST2=0` |
| `moduleinfo.json` не генерируется | `VST3_AUTO_MANIFEST=FALSE` при кросс-сборке | Манифест опционален для VST3 3.7+; при необходимости генерируется helper-ом под Wine |
| `FontOptions` не найден | В JUCE 7.0.12 ещё нет `FontOptions` | `juce::Font(float)` |
| `drawLine(Point,Point,width)` не компилируется | Нет такого overload | `drawLine(x0,y0,x1,y1,width)` |
| UI snapshot пустой | `resized()` не вызывался после создания canvas; `drawImage` наследовал opacity | `resized()` в конце конструктора + `g.setOpacity(1.0f)` перед drawImage |
| Слишком тёмная педаль в snapshot | глобальный vignette поверх фото | Убран; осталась только тонкая окантовка |
| Белые полосы вокруг педали | исходный студийный фон | `assets/pedal_bg_dark.png` с силуэтом педали и `#141619` |
| Program Files недоступен | Windows ACL / UAC | per-user VST3 path + `--system` через UAC |
| `Save Layout` виден в обычном режиме | `addAndMakeVisible` перебивал `setVisible(false)` | порядок вызовов исправлен |
| Тень/блик крутилки вращались бы вместе с ручкой | запечённый свет в спрайте | спрайт статичен, вращается только векторная риска |
| `P_SPACING` сложно попасть в сетки | continuous 0..3 | snap ±0.05 в `KnobComponent` |
| `FS_TAP` пока только UI | в 1B нет DSP tap-tempo | LED мигает по `P_TIME`; параметр зарегистрирован, DSP-логика в 2B |

---

## 5. Готовность к следующему шагу

### 5.1. Что готово

- Сквозной тракт плагина и CLI проверен, Null Test — цифровой ноль.
- Все 51 параметра доступны хосту; UI связан с APVTS.
- Debug Layout Mode и сохранение/экспорт `layout.json` работают.
- Windows VST3/Standalone собраны, задеплоены; Standalone проходит 10-секундный smoke-test под Wine без падения.
- Offscreen snapshot позволяет визуально проверять UI без Windows/Ableton.

### 5.2. Инструкция для быстрой проверки в Ableton Live / Standalone

**Ableton Live (Windows):**
1. `Options → Preferences → Plug-ins → VST3 Plug-in Custom Folder`.
2. Указать `C:\Users\maxik\AppData\Local\Programs\Common\VST3`.
3. Нажать `Rescan`; в браузере появится `VolanteClone` (Fedorov).
4. Перетащить на дорожку. Открыть окно плагина, проверить:
   - F12 — сетка/контуры;
   - перетащить крутилку, сохранить `Ctrl+S`, проверить `Documents\VolanteClone\layout.json`;
   - нажать `ON` — LED и кольцо футсвича;
   - `FS_TAP_LED` мигает с периодом `P_TIME`.

**Standalone:**
```bash
# из WSL2
WINEDEBUG=-all wine build_win/VolanteClone_artefacts/Release/Standalone/VolanteClone.exe
```
Или запустить `VolanteClone.exe` напрямую из Windows.

### 5.3. План Итерации 2A

1. Ring buffer на 2 с (96 000 сэмплов при 48 кГц) с маской степени двойки.
2. Интерполяция Лагранжа 3-го порядка / cubic Hermite; двойное чтение для плавного изменения `P_TIME`.
3. Таблицы `Spacing` для Even/Triplet/Golden/Silver + морфинг; проверить snap в UI.
4. `P_SPEED` (Half/Norm/Double) и пересчёт времени голов.
5. `P_MECH`: Wow + Flutter LFO с фазовыми offset-ами по головам; `ADV_WOW_DEPTH/RATE`, `ADV_FLUTTER_DEPTH`.
6. Импульсный тест: измерить задержки 4 голов в сэмплах/мс, сравнить с теоретическими ratio.
7. Отчёт `reports/iter_2A_report.md`.

### 5.4. Вопросы к Архитектору

1. **Moduleinfo:** оставляем VST3 без `moduleinfo.json` (Ableton обычно грузит), или в 2A добавить post-build генерацию helper-ом под Wine?
2. **Dry/Wet:** в README нет отдельного `P_DRY_WET`; используем `P_ECHO_LVL` как wet-gain поверх неизменного dry? Или добавить скрытый `P_MIX`?
3. **Spacing morph:** в 2A делаем линейный морфинг между сетками или сначала только 4 дискретных состояния с кроссфейдом?
4. **FS_ON tails:** soft bypass должен закрывать вход в delay line, но оставлять wet-хвост; подтверждаем, что dry при этом проходит без изменений?
5. **FS_TAP:** tap tempo синхронизирует только LED/визуал в 2B или сразу пересчитывает `P_TIME` по среднему интервалу кликов?

---

## 6. Приложение: воспроизведение

```bash
cd /home/maxim/projects/sandbox/vst_volante

# 1. Native build
cmake -S . -B build_linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build_linux --target volante_cli volante_ui_snapshot -j 4

# 2. UI snapshots
./build_linux/volante_ui_snapshot reports/iter_1B_plots \
    --save-layout reports/iter_1B_plots/layout_roundtrip.json

# 3. Render all reference signals (32-bit float for bit-exact null)
for f in impulse sine_100hz sine_1khz sweep_20_20k dry_guitar_riff; do
  ./build_linux/volante_cli \
    --input "data/test_inputs/$f.wav" \
    --output "data/iteration_1/${f}_pass.wav" \
    --bits 32 --quiet | tee "reports/iter_1B_plots/${f}_cli.json"
done

# 4. Null test + analysis
.venv/bin/python src/scripts/null_test.py --pairs \
  data/test_inputs/impulse.wav data/iteration_1/impulse_pass.wav \
  data/test_inputs/sine_100hz.wav data/iteration_1/sine_100hz_pass.wav \
  data/test_inputs/sine_1khz.wav data/iteration_1/sine_1khz_pass.wav \
  data/test_inputs/sweep_20_20k.wav data/iteration_1/sweep_20_20k_pass.wav \
  data/test_inputs/dry_guitar_riff.wav data/iteration_1/dry_guitar_riff_pass.wav
.venv/bin/python src/scripts/analyze_audio.py data/iteration_1/*_pass.wav \
  --outdir reports/iter_1B_plots/audio

# 5. Windows build + deploy
cmake -S . -B build_win -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchain-mingw-w64-x86_64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build_win --target VolanteClone_VST3 VolanteClone_Standalone -j 4
./src/scripts/deploy_vst3.sh          # per-user, no UAC
# ./src/scripts/deploy_vst3.sh --system  # Program Files, UAC prompt
```

**Итог:** каркас 1B готов и проверен сквозным Null Test-ом. Можно переходить к 2A — расчёту кольцевого буфера, интерполяции и сеток голов.
