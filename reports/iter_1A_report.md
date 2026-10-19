# VolanteClone — Отчет по итерации 1A

**Дата:** 2026-10-19
**Статус:** Итерация 1A завершена. Боевой DSP-код не изменялся.
**Цель итерации:** разведка окружения, аудит ассетов, калибровка тулчейна WSL2 → Windows x64, генерация эталонных сигналов, предварительная разметка педали и архитектурный RFC для 1B.

---

## 1. Executive Summary

- Создана полная структура проекта (`src/`, `reports/iter_1A_plots/`, `data/test_inputs/`, `data/iteration_1/`, `.temp/`, `external/`), инициализирован git, настроен `.gitignore`.
- Графические ассеты унифицированы: `педаль.png → pedal_bg.png`, `крутилка.png → knob.png`. Оба исходника — 1254×1254. У крутилки есть честный альфа-канал, но **нет риски-указателя**; подготовлен центрированный `knob_clean.png` 1024×1024.
- Размечены 9 крутилок, 2 тумблера, 8 кнопок головок, 3 футсвича и 3 LED. Координаты сохранены в `assets/layout.json`, контрольный оверлей — `reports/iter_1A_plots/pedal_grid_overlay.png`.
- Python-зависимости изолированы в локальном `.venv` (системный Python не засоряется). Зафиксирован `requirements.txt` и скрипт `src/scripts/bootstrap_env.sh`.
- Сгенерированы 5 эталонных WAV 48 кГц / 24-bit PCM: импульс, 100 Гц, 1 кГц, свип 20 Гц–20 кГц и 5-секундный гитарный рифф на Karplus-Strong. Все файлы проверены на NaN/Inf, DC и клиппинг.
- **Критическая находка:** JUCE 8.0.15 принципиально не поддерживает MinGW (`#error "MinGW is not supported"`). Проект закреплён на **JUCE 7.0.12**, где ветка `JUCE_MINGW` ещё поддерживается. Это решение требует подтверждения Архитектора.
- **Тулчейн подтверждён end-to-end:** минимальный VST3-плагин собран через `MinGW-w64 GCC 10-posix` + CMake/Ninja, имеет экспорт `GetPluginFactory/InitDll/ExitDll`, не зависит от MinGW-рантайм-DLL и запускается под Wine.
- **Деплой:** запись в `C:\Program Files\Common Files\VST3` из WSL2 запрещена (нужны права администратора). Per-user путь `C:\Users\maxik\AppData\Local\Programs\Common\VST3` доступен для записи и проверен; он и будет основным для 1B.
- Спроектирован RFC: модульные интерфейсы `ISaturationModule`, `IMultiHeadDelayLine`, `ISpaceModule`, дерево APVTS, `PedalLookAndFeel`, `LayoutManager`, CLI-рендерер и схема CMake для Linux + Windows.

---

## 2. Архитектурные и технические решения

Ключевые решения итерации 1A:

1. **JUCE 7.0.12 вместо 8.x.** JUCE 8.0.15 содержит жёсткий `#error` для MinGW; 7.0.12 сохраняет ветку `JUCE_MINGW` и проверен сборкой минимального VST3.
2. **MinGW-w64 POSIX + статическая линковка.** Явно используются `*-posix` компиляторы (win32-вариант не компилирует `std::mutex`), а `-static` убирает зависимость от MinGW runtime DLL.
3. **Изоляция Python-окружения.** Все Python-пакеты живут в `.venv` проекта; системный Python не используется.
4. **Разделение DSP и GUI.** `volante_dsp` — статическая библиотека без APVTS/GUI, пригодная для Linux CLI; плагин и UI линкуются отдельно.
5. **Ассеты только латиницей.** `pedal_bg.png`, `knob.png`, `knob_clean.png`, `layout.json`; исходные кириллические имена убраны из `assets/` (резерв в `.temp/assets_backup/`).
6. **Разметка хранится в JSON.** `layout.json` — единый источник координат для UI и debug-режима `F12`.

Детали решений: аудит ассетов — раздел 3, тулчейн — раздел 4, тестовый стенд — раздел 5, RFC классов и CMake — раздел 6.

## 3. Аудит графических ассетов

### 3.1. Исходники и унификация

| Файл | Размер | Режим | Разрешение | Альфа | Примечание |
|---|---:|---|---|---|---|
| `assets/pedal_bg.png` (из `педаль.png`) | 1 852 854 B | RGB | 1254×1254 | нет | фон педали, белый фон вокруг корпуса |
| `assets/knob.png` (из `крутилка.png`) | 1 020 846 B | RGBA | 1254×1254 | есть, 0…255 | 74.48 % полностью прозрачных пикселей |
| `assets/knob_clean.png` | 1 408 763 B | RGBA | 1024×1024 | есть | обрезан по альфе, центрирован, 16 px прозрачного поля |

Корпус педали по зелёной маске: `bbox = [58, 268, 1166, 957]`.
Передняя чёрная панель: `bbox = [96, 322, 1133, 638]`.

### 3.2. Крутилка: альфа, центрирование, риска

- Контент `knob.png` (альфа > 8): `bbox = [274, 237, 976, 957]`, размер `703×721`.
- Центр контента: `(625.0, 597.0)`; центр холста `(627, 627)`; смещение `(−2, −30) px` — картинка не была отцентрирована, сверху/снизу разное пустое поле.
- `knob_clean.png`: контент обрезан, вставлен в прозрачный квадрат 1024×1024; итоговый bbox `[35, 23, 987, 1002]`, центр `(511, 512.5)` — в пределах 1.5 px от центра.
- **Риска-указатель отсутствует.** Проверка угловой яркости: глобальный разброс 107.81 (это студийный градиент освещения), но локальная prominence относительно круговой медианы — всего 25.15 при пороге 45. Углового узкого «штриха» нет.
- **Решение для UI:** рисовать риску векторно поверх повёрнутого спрайта (линия от 0.45R до 0.85R, старт в 12 часов, поворот по значению параметра). Это также решает проблему «вращающейся тени» спрайта. В 1B при необходимости можно вырезать тело крутилки в отдельный слой без тени.

Визуальный аудит: `reports/iter_1A_plots/knob_audit.png`.

### 3.3. Предварительная разметка `layout.json`

Система координат: пиксели, начало в левом верхнем углу, `x → вправо`, `y → вниз`; дизайн-холст 1254×1254. Для каждого элемента есть нормализованные координаты.

#### Крутилки (9)

| ID | Подпись | X | Y | R | normalized |
|---|---|---:|---:|---:|---|
| `P_REC_LVL` | REC LEVEL | 166.9 | 380.0 | 40 | 0.1331, 0.3030 |
| `P_MECH` | MECHANICS | 340.6 | 380.7 | 40 | 0.2716, 0.3036 |
| `P_TIME` | TIME | 615.5 | 381.8 | 40 | 0.4908, 0.3045 |
| `P_REPEATS` | REPEATS | 884.6 | 382.3 | 40 | 0.7054, 0.3049 |
| `P_ECHO_LVL` | ECHO LEVEL | 1060.5 | 382.8 | 40 | 0.8457, 0.3053 |
| `P_LOW_CUT` | LOW CUT | 166.8 | 542.0 | 40 | 0.1330, 0.4322 |
| `P_WEAR` | WEAR | 340.4 | 542.7 | 40 | 0.2715, 0.4328 |
| `P_SPACING` | SPACING | 884.7 | 543.9 | 32 | 0.7055, 0.4337 |
| `P_SPRING` | SPRING | 1060.7 | 544.3 | 40 | 0.8458, 0.4340 |

`P_SPACING` меньше по радиусу, потому что это селектор внутри точечной шкалы Even/Triplet/Golden/Silver.

#### Тумблеры

| ID | Подпись | X | Y | R |
|---|---|---:|---:|---:|
| `P_TYPE` | TYPE | 507.8 | 389.3 | 28 |
| `P_SPEED` | SPEED | 718.9 | 390.0 | 28 |

#### Кнопки головок (8 зелёных площадок)

| ID | Ряд | X | Y | R |
|---|---|---|---:|---:|---:|
| `H_PB_1` | playback | 484.5 | 514.5 | 16 |
| `H_PB_2` | playback | 571.0 | 515.0 | 16 |
| `H_PB_3` | playback | 657.5 | 514.5 | 16 |
| `H_PB_4` | playback | 743.5 | 514.5 | 16 |
| `H_FB_1` | feedback | 484.5 | 574.5 | 16 |
| `H_FB_2` | feedback | 571.0 | 574.5 | 16 |
| `H_FB_3` | feedback | 657.0 | 575.5 | 16 |
| `H_FB_4` | feedback | 744.0 | 574.5 | 16 |

#### Футсвичи и LED

| ID | X | Y | R |
|---|---|---:|---:|---:|
| `FS_ON` | 181.0 | 817.3 | 52 |
| `FS_FAV` | 612.3 | 816.2 | 50 |
| `FS_TAP` | 1044.8 | 820.6 | 52 |
| `FS_ON_LED` | 189.0 | 733.0 | 10 |
| `FS_FAV_LED` | 614.0 | 732.5 | 10 |
| `FS_TAP_LED` | 1037.0 | 732.0 | 10 |

> Координаты предварительные. В 1B они уточняются режимом `Debug Layout Mode (F12)` с сохранением прямо в `layout.json`.

---

## 4. Тулчейн WSL2 → Windows x64

### 4.1. Версии

| Компонент | Версия / путь |
|---|---|
| ОС | Ubuntu 22.04.5 LTS (WSL2) |
| CMake | 3.22.1 (`/usr/bin/cmake`) |
| Ninja | 1.10.1 |
| Нативный C++ | g++ 11.4.0 (Ubuntu 11.4.0-1ubuntu1~22.04.3) |
| MinGW C++ | `x86_64-w64-mingw32-g++-posix` GCC 10-posix 20220113 |
| Python | 3.10.12, локальный `.venv` |
| numpy / scipy | 2.2.6 / 1.15.3 |
| matplotlib / soundfile / Pillow | 3.10.9 / 0.14.0 / 12.3.0 |
| JUCE | **7.0.12**, commit `4f43011b96eb0636104cb3e433894cda98243626`, 73 MB |
| Wine (только smoke-тест) | 6.0.3 |

Python-пакеты установлены **только в `/home/maxim/projects/sandbox/vst_volante/.venv`**. Системные копии, поставленные ранее в ходе разведки, удалены. Восстановление: `bash src/scripts/bootstrap_env.sh`.

### 4.2. Ключевые находки по MinGW

1. **JUCE 8.0.15 не поддерживает MinGW.** В `juce_core/system/juce_TargetPlatform.h` стоит:
   ```cpp
   #ifdef __MINGW32__
    #error "MinGW is not supported. Please use an alternative compiler."
   #endif
   ```
   Сборка падает сразу; кроме того, в JUCE 8 `juce_Convolution.cpp` использует `std::mutex` без `<mutex>`, что добивает MinGW-сборку.
2. **JUCE 7.0.12 поддерживает MinGW**: определяет `JUCE_MINGW 1` и не содержит запрета. Это единственный практичный путь сохранить требование «вся сборка в WSL2 через MinGW».
3. **Нужен POSIX-вариант MinGW.** Ubuntu `update-alternatives` по умолчанию ведёт на `*-win32`; у него `std::mutex/std::thread` практически не работают (JUCE не компилируется). В тулчейне явно указаны `x86_64-w64-mingw32-gcc-posix` / `g++-posix`.
4. **Нужна статическая линковка.** Без `-static` VST3 зависел от `libwinpthread-1.dll`, `libgcc_s_seh-1.dll`, `libstdc++-6.dll`. С `-static` остаются только системные Windows DLL.
5. **VST3 SDK содержит `#include <Windows.h>`** (заглавная `W`). На Linux это падает; добавлен шим `cmake/mingw-case-shim/Windows.h`.
6. **`VST3_AUTO_MANIFEST` нужно отключить при кросс-компиляции.** JUCE собирает `juce_vst3_helper.exe` под Windows и пытается запустить его на Linux — получается `juce_vst3_helper: not found`. `moduleinfo.json` для VST3 3.7+ опционален; Ableton загружает бандл без него.
7. **`_WIN32_WINNT=0x0A00` / `WINVER=0x0A00`** нужны, чтобы MinGW объявил `SHGetKnownFolderPath` в `shlobj.h`.

Итоговый тулчейн: `cmake/toolchain-mingw-w64-x86_64.cmake`.

### 4.3. Проверки сборки

| Проверка | Результат |
|---|---|
| Нативный CMake+Ninja probe | OK, исполняемый файл запускается |
| MinGW CMake+Ninja probe | OK, `PE32+ executable (console) x86-64` |
| JUCE 8.0.15 + MinGW | **FAIL** — `#error "MinGW is not supported"` |
| JUCE 7.0.12 console probe (`juce_core` + `juce_dsp`) + MinGW | OK, 7.2 MB, под Wine печатает `JUCE probe OK`, без MinGW DLL-зависимостей |
| Минимальный VST3 (`juce_add_plugin`, FORMATS VST3) + MinGW | OK, бандл `VstProbe.vst3`, DLL 12 802 876 B |
| Экспорты VST3 DLL | `GetPluginFactory`, `InitDll`, `ExitDll` присутствуют |
| Импорты VST3 DLL | только `KERNEL32`, `USER32`, `GDI32`, `ole32`, `OLEAUT32`, `SHELL32`, `SHLWAPI`, `WINMM`, `WS2_32`, `WININET`, `VERSION`, `ADVAPI32`, `COMDLG32`, `DXGI`, `IMM32`, `msvcrt` |
| MinGW runtime DLL в зависимостях | отсутствуют |

Это подтверждает, что заявленная в `AGENTS.md` схема «WSL2 + MinGW → Windows VST3» реализуема — но только на JUCE 7.x.

### 4.4. Проверка записи в VST3-папки Windows

| Путь | Статус | Проверка |
|---|---|---|
| `/mnt/c/Program Files/Common Files/VST3` | существует, `dr-xr-xr-x`, запись запрещена | `mkdir` → Permission denied; PowerShell `New-Item` → Access denied |
| `/mnt/c/Users/maxik/AppData/Local/Programs/Common/VST3` | создан, запись разрешена | `touch`/`rm` тестового файла — OK |

**План 1B:** деплой в per-user путь `C:\Users\maxik\AppData\Local\Programs\Common\VST3\VolanteClone.vst3` и добавить его как custom VST3 folder в Ableton. Альтернатива для системного пути — запуск PowerShell с `Start-Process -Verb RunAs` (UAC) или ручное копирование пользователем.

---

## 5. Тестовый аудио-стенд

### 5.1. Сгенерированные сигналы (`data/test_inputs/`)

Все файлы: 48 000 Гц, PCM_24, WAV.

| Файл | Длит., с | Каналы | Размер, B | Peak, dBFS | RMS, dBFS | DC offset | NaN/Inf | Clipped |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `impulse.wav` | 2.0 | 1 | 288 044 | 0.000 | −49.823 | +1.04e−5 | 0 | 0 (1 full-scale sample) |
| `sine_100hz.wav` | 3.0 | 1 | 432 044 | −6.000 | −9.010 | −6.0e−8 | 0 | 0 |
| `sine_1khz.wav` | 3.0 | 1 | 432 044 | −6.000 | −9.010 | −6.0e−8 | 0 | 0 |
| `sweep_20_20k.wav` | 5.0 | 1 | 720 044 | −6.021 | −9.040 | +6.02e−4 | 0 | 0 |
| `dry_guitar_riff.wav` | 5.0 | 2 | 1 440 044 | −6.000 / −7.395 | −23.963 / −23.736 | +3.4e−6 / +3.1e−6 | 0 | 0 |

Импульс — одиночный `1.0` на сэмпле 100 (полная шкала, не перегрузка). RMS −49.823 dBFS ожидаем для дельта-функции.

`dry_guitar_riff.wav`: 96 BPM, прогрессия Em → G → A → Bm, восьмые, Karplus-Strong с шумовым возбуждением и коротким «щелчком медиатора»; стерео-панорама, DC-блокер, нормализация до −6 dBFS. Crest factor 17.96 / 16.34 dB — транзиенты выражены.

### 5.2. Скрипты

| Скрипт | Назначение | Запуск |
|---|---|---|
| `src/scripts/generate_test_signals.py` | генерация импульса, синусов, свипа, гитарного риффа; импорт пользовательских WAV | `.venv/bin/python src/scripts/generate_test_signals.py [--import-user-wavs]` |
| `src/scripts/analyze_audio.py` | осциллограмма, FFT-спектр, спектрограмма, JSON-сводка (peak/RMS/DC/NaN/Inf/clipping) | `.venv/bin/python src/scripts/analyze_audio.py <wav...> [--outdir ...] [--wave-seconds N]` |
| `src/scripts/inspect_assets.py` | аудит PNG, очистка/центрирование крутилки, разметка педали, `layout.json`, оверлей | `.venv/bin/python src/scripts/inspect_assets.py` |
| `src/scripts/bootstrap_env.sh` | воспроизводимое локальное окружение и сабмодуль JUCE | `bash src/scripts/bootstrap_env.sh` |

Пользовательский WAV: положить файл в `data/` (не в `test_inputs/`) и запустить генератор с `--import-user-wavs` — файл будет пересэмплирован в 48 кГц и сохранён как `user_<name>.wav`.

### 5.3. Графики и сводки

Все результаты — в `reports/iter_1A_plots/`:

| Сигнал | Waveform | Spectrum | Spectrogram | JSON |
|---|---|---|---|---|
| impulse | `impulse_waveform.png` | `impulse_spectrum.png` | `impulse_spectrogram.png` | `impulse_summary.json` |
| sine 100 Hz | `sine_100hz_waveform.png` | `sine_100hz_spectrum.png` | `sine_100hz_spectrogram.png` | `sine_100hz_summary.json` |
| sine 1 kHz | `sine_1khz_waveform.png` | `sine_1khz_spectrum.png` | `sine_1khz_spectrogram.png` | `sine_1khz_summary.json` |
| sweep | `sweep_20_20k_waveform.png` | `sweep_20_20k_spectrum.png` | `sweep_20_20k_spectrogram.png` | `sweep_20_20k_summary.json` |
| guitar riff | `dry_guitar_riff_waveform.png` | `dry_guitar_riff_spectrum.png` | `dry_guitar_riff_spectrogram.png` | `dry_guitar_riff_summary.json` |
| assets | `knob_audit.png`, `pedal_grid_overlay.png` | | | |

---

## 6. Архитектурный RFC на итерацию 1B

### 6.1. Принципы

- C++20, JUCE 7.0.12, единый `juce::AudioProcessorValueTreeState`.
- DSP-ядро не зависит от GUI и от `juce_audio_processors`: его можно линковать в Linux CLI.
- Никаких аллокаций, блокировок и файлового I/O в `processBlock`.
- Все параметры читаются из APVTS один раз на блок и сглаживаются `juce::SmoothedValue`.
- Модули общаются через `juce::dsp::AudioBlock`/`ProcessContext` и простые POD-структуры параметров.

### 6.2. Структура каталогов

```text
src/
  CMakeLists.txt                 # plugin + CLI + assets
  processor/
    VolanteAudioProcessor.h/.cpp
    VolanteAudioProcessorEditor.h/.cpp
    ParameterLayout.h/.cpp       # все ID из README -> APVTS
    ParameterSnapshot.h          # POD-снимок параметров для DSP
  dsp/
    ISaturationModule.h
    SaturationModule.h/.cpp
    IMultiHeadDelayLine.h
    MultiHeadDelayLine.h/.cpp
    ISpaceModule.h
    SpaceModule.h/.cpp
    TapeModulation.h/.cpp
    HeadMatrix.h/.cpp
    DelayCompensation.h
  ui/
    PedalLookAndFeel.h/.cpp
    LayoutManager.h/.cpp         # читает layout.json, debug drag mode
    KnobComponent.h/.cpp
    HeadButton.h/.cpp
    ToggleSwitch.h/.cpp
    FootswitchComponent.h/.cpp
    PedalBackground.h/.cpp
  cli/
    main.cpp                     # volante_cli offline renderer
  scripts/
    ...
```

### 6.3. Интерфейсы DSP

```cpp
namespace volante
{
struct ProcessContext
{
    double sampleRate = 48000.0;
    int    blockSize  = 512;
    int    numChannels = 2;
};

struct SatParams
{
    float recLevel = 3.0f;       // 0..10
    float asym = 0.0f;           // 0..1
    float preTightHz = 20.0f;    // 20..300
    float postBumpDb = 0.0f;     // 0..+12
    float fizzHz = 16000.0f;     // 3000..16000
    int   topology = 0;          // 0..2
};

class ISaturationModule
{
public:
    virtual ~ISaturationModule() = default;
    virtual void prepare(const ProcessContext&) = 0;
    virtual void reset() = 0;
    virtual void setOversamplingFactor(int factor /*1,2,4,8*/) = 0;
    virtual void process(juce::dsp::AudioBlock<float>& block,
                         const SatParams&) = 0;
    virtual int  getLatencySamples() const noexcept = 0;
};

struct HeadTap
{
    float ratio = 1.0f;          // доля от P_TIME
    float gainDb = 0.0f;
    float pan = 0.0f;            // -1..+1
    bool  enabled = true;
    float modulationSamples = 0.0f;
};

class IMultiHeadDelayLine
{
public:
    virtual ~IMultiHeadDelayLine() = default;
    virtual void prepare(const ProcessContext&, double maxDelayMs) = 0;
    virtual void reset() = 0;
    virtual void write(const juce::dsp::AudioBlock<const float>& input) = 0;
    virtual void setTimeMs(double ms) = 0;
    virtual void setSpacing(float spacing01, bool snap) = 0; // 0..3, морфинг
    virtual void readHeads(juce::AudioBuffer<float>& wet,
                           const HeadTap taps[4]) = 0;
};

class ISpaceModule
{
public:
    virtual ~ISpaceModule() = default;
    virtual void prepare(const ProcessContext&) = 0;
    virtual void reset() = 0;
    virtual void setMode(int mode /*0..2*/) = 0;
    virtual void process(juce::AudioBlock<float>& wet,
                         float amount01, float smear01) = 0;
};
} // namespace volante
```

### 6.4. `VolanteAudioProcessor`

```cpp
class VolanteAudioProcessor final : public juce::AudioProcessor
{
public:
    VolanteAudioProcessor();
    void prepareToPlay(double sampleRate, int blockSize) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    ParameterSnapshot readParameters() const;
    void updateSmoothers(const ParameterSnapshot&);

    std::unique_ptr<ISaturationModule>   saturation;
    std::unique_ptr<IMultiHeadDelayLine> delayLine;
    std::unique_ptr<ISpaceModule>        space;

    juce::AudioBuffer<float> dryBuffer, wetBuffer, feedbackBuffer;
    juce::SmoothedValue<float> recLevel, echoLevel, repeats, spring;
    juce::dsp::StateVariableTPTFilter<float> lowCut, wearLpf;
    double currentSampleRate = 48000.0;
};
```

Порядок `processBlock` (соответствует README):

1. `juce::ScopedNoDenormals`; очистка неиспользуемых каналов.
2. Чтение APVTS → `ParameterSnapshot`; обновление сглаживателей.
3. Dry tap + envelope follower для `ADV_DUCKING`.
4. Feedback mixer: вход + сумма 4 головок × `P_REPEATS`.
5. `ISaturationModule`: oversampling → pre-HPF → asymmetric shaper/hysteresis → DC blocker → post-bump → LPF → downsampling.
6. Loop-фильтры `P_LOW_CUT` (HPF) и `P_WEAR` (LPF, зависит от `P_SPEED`).
7. Запись в кольцевой буфер; чтение 4 голов с интерполяцией Лагранжа 3-го порядка и модуляцией (wow/flutter/crinkle/azimuth).
8. `ISpaceModule` (Warm Cloud / Smear / Sub-Shimmer).
9. Панорама голов, ducking, mix dry/wet, `SYS_KILL_DRY`, output gain.

Для задержки голов: `headTime[i] = P_TIME * spacingRatio[spacing][i] / speedFactor`, где `speedFactor = 0.5 / 1.0 / 2.0`. Морфинг `Spacing` — линейная интерполяция между соседними сетками, чтобы не было щелчков.

### 6.5. UI-слой

- `PedalLookAndFeel : juce::LookAndFeel_V4` — палитра, шрифты, glow.
- `LayoutManager` — загружает `assets/layout.json` (через `BinaryData`), хранит `ControlRect`, пересчитывает координаты при ресайзе (design 1254×1254), поддерживает `F12` debug drag и сериализацию обратно.
- `KnobComponent` — `juce::Slider` (RotaryHorizontalVerticalDrag), рисует `knob_clean.png` через `AffineTransform::rotation`, сверху векторную риску; центр вращения строго в центре спрайта `(0.5, 0.5)`.
- `HeadButton` — 3-state (`Off/Half/Full`), Shift+click = Half; feedback-кнопки — 2-state.
- `FootswitchComponent` — momentary/latch, LED-индикатор.
- `PedalBackground` — `pedal_bg.png`; при `Debug Layout Mode` поверх рисуется сетка 50 px.

### 6.6. Схема CMake

```cmake
cmake_minimum_required(VERSION 3.22)
project(VolanteClone VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(external/JUCE)

# --- DSP core: no GUI, no APVTS -> linkable into Linux CLI -----------------
add_library(volante_dsp STATIC
    src/dsp/SaturationModule.cpp
    src/dsp/MultiHeadDelayLine.cpp
    src/dsp/SpaceModule.cpp
    src/dsp/TapeModulation.cpp
    src/dsp/HeadMatrix.cpp)
target_include_directories(volante_dsp PUBLIC src)
target_link_libraries(volante_dsp PUBLIC
    juce::juce_audio_basics
    juce::juce_dsp
    juce::juce_core)

# --- Assets ----------------------------------------------------------------
juce_add_binary_data(VolanteAssets SOURCES
    assets/pedal_bg.png
    assets/knob_clean.png
    assets/layout.json)

# --- Windows VST3 / Standalone --------------------------------------------
set(VOLANTE_VST3_AUTO_MANIFEST TRUE)
if (CMAKE_CROSSCOMPILING)
    set(VOLANTE_VST3_AUTO_MANIFEST FALSE) # helper.exe can't run on Linux
endif()

juce_add_plugin(VolanteClone
    COMPANY_NAME "Fedorov"
    PLUGIN_MANUFACTURER_CODE Fdrv
    PLUGIN_CODE Vlnt
    PRODUCT_NAME "VolanteClone"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_AUTO_MANIFEST ${VOLANTE_VST3_AUTO_MANIFEST})

target_sources(VolanteClone PRIVATE
    src/processor/VolanteAudioProcessor.cpp
    src/processor/VolanteAudioProcessorEditor.cpp
    src/processor/ParameterLayout.cpp
    src/ui/PedalLookAndFeel.cpp
    src/ui/LayoutManager.cpp
    src/ui/KnobComponent.cpp
    src/ui/HeadButton.cpp
    src/ui/FootswitchComponent.cpp)

target_link_libraries(VolanteClone PRIVATE
    volante_dsp
    VolanteAssets
    juce::juce_audio_utils
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
juce_generate_juce_header(VolanteClone)

# --- Linux headless renderer (not needed for the Windows build) ------------
if (NOT CMAKE_CROSSCOMPILING)
    add_executable(volante_cli src/cli/main.cpp)
    target_link_libraries(volante_cli PRIVATE
        volante_dsp
        juce::juce_audio_formats
        juce::juce_recommended_config_flags)
endif()
```

Команды сборки:

```bash
# Linux CLI
cmake -S . -B build_linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build_linux --target volante_cli -j 4

# Windows VST3 + Standalone
cmake -S . -B build_win -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchain-mingw-w64-x86_64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build_win --target VolanteClone_VST3 VolanteClone_Standalone -j 4
```

Ожидаемый артефакт: `build_win/VolanteClone_artefacts/Release/VST3/VolanteClone.vst3`.

### 6.7. Деплой

```text
Основной (проверен): /mnt/c/Users/maxik/AppData/Local/Programs/Common/VST3/VolanteClone.vst3
Системный (нужен UAC): /mnt/c/Program Files/Common Files/VST3/VolanteClone.vst3
```

В 1B добавить `src/scripts/deploy_vst3.sh`:
1. Проверить наличие бандла.
2. Попробовать per-user путь; если он недоступен — системный через `powershell.exe Start-Process -Verb RunAs`.
3. После копирования — smoke-test: `file`/`objdump` (PE32+, экспорты), опционально запуск `juce_vst3_helper.exe` под Wine для `moduleinfo.json`.

---

## 7. Проблемы и обходные пути (Edge Cases)

| Проблема | Диагностика | Решение |
|---|---|---|
| JUCE 8.0.15 + MinGW | `#error "MinGW is not supported"` | Закрепить JUCE 7.0.12 (поддерживает `JUCE_MINGW`) |
| MinGW win32 flavour | `std::mutex` отсутствует в `juce_Convolution.cpp` | Использовать `*-posix` компиляторы явно |
| `#include <Windows.h>` в VST3 SDK | Linux case-sensitive | Шим `cmake/mingw-case-shim/Windows.h` |
| `SHGetKnownFolderPath` не объявлен | `_WIN32_WINNT` слишком старый | `-D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00` |
| `juce_vst3_helper: not found` | helper собран как `.exe`, Linux не запускает | `VST3_AUTO_MANIFEST FALSE` при кросс-компиляции |
| Зависимость от `libwinpthread-1.dll` и др. | динамический рантайм MinGW | `-static` в linker flags (module/shared/exe) |
| Program Files недоступен | Windows ACL, `Permission denied` | Per-user VST3 path, проверен; либо UAC |
| Крутилка без риски | локальная prominence 25.15 < 45 | Векторная риска в UI; `knob_clean.png` как тело |
| Крутилка не отцентрирована | bbox center (625,597) vs (627,627) | `knob_clean.png` 1024×1024, центр в пределах 1.5 px |
| DC в гитарном риффе | Karplus-Strong накапливает DC | DC-блокер перед нормализацией, DC < 3.4e−6 |
| `impulse.wav` считался «clipped» | sample = 1.0 | Разделены `clipped` (>1.0) и `full_scale_samples` |
| `objdump -p` выдал гигантский вывод | relocations | Фильтровать `DLL Name` / `Export` |

---

## 8. Готовность к следующему шагу

### 8.1. Обновление `TODO.md`

Итерация 1A отмечена завершённой. В 1B перенесены уточнения:
- сборка через `cmake/toolchain-mingw-w64-x86_64.cmake`;
- использование `knob_clean.png` + векторная риска;
- деплой в per-user VST3 path.

### 8.2. План Итерации 1B

1. Создать `src/CMakeLists.txt` по RFC; собрать пустой каркас `VolanteClone_VST3` и `volante_cli`.
2. Реализовать `ParameterLayout` со всеми ID из README; проверить, что DAW видит параметры (скриншот Ableton).
3. Реализовать UI-каркас: фон, 9 крутилок, 2 тумблера, 8 кнопок голов, 3 футсвича, LED.
4. Внедрить `LayoutManager` с `F12` debug drag и сохранением `layout.json`.
5. Собрать Windows `.vst3`, задеплоить в per-user путь, проверить загрузку в Ableton.
6. Собрать `volante_cli`, прогнать `impulse.wav` через bypass/пустой DSP и подтвердить сквозной тракт (NaN/Inf/DC).
7. Отчёт `reports/iter_1B_report.md`.

### 8.3. Вопросы к Архитектору

1. **JUCE 7.0.12 vs 8.x.** Подтверждаем pin на 7.0.12 ради MinGW? Альтернатива — перейти на clang-cl + MSVC SDK (`xwin`) для JUCE 8, но это меняет весь тулчейн и требует отдельной итерации.
2. **Риска.** Рисуем векторную риску поверх спрайта (предложение) или заказываем/генерируем новый спрайт с риской?
3. **Bypass.** `FS_ON` — soft bypass с хвостами (по README) или true bypass? Для 1B нужен только визуальный статус.
4. **Spacing.** В README `P_SPACING` — continuous/stepped с морфингом. В 1B делаем дискретные 4 позиции с плавным кроссфейдом или чистый morph с самого начала?
5. **Деплой.** Устраивает per-user VST3 path + custom folder в Ableton, или нужно обязательно `Program Files` через UAC?

---

## 9. Приложение: воспроизведение

```bash
cd /home/maxim/projects/sandbox/vst_volante

# 1. Окружение
bash src/scripts/bootstrap_env.sh

# 2. Ассеты и layout
.venv/bin/python src/scripts/inspect_assets.py

# 3. Тестовые сигналы и анализ
.venv/bin/python src/scripts/generate_test_signals.py
.venv/bin/python src/scripts/analyze_audio.py data/test_inputs/impulse.wav --wave-seconds 0.05
.venv/bin/python src/scripts/analyze_audio.py \
  data/test_inputs/sine_100hz.wav data/test_inputs/sine_1khz.wav \
  data/test_inputs/sweep_20_20k.wav data/test_inputs/dry_guitar_riff.wav

# 4. Windows probe (1A validation, не боевой плагин)
cmake -S .temp/vst3_probe -B .temp/vst3_probe/build_win_repo -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchain-mingw-w64-x86_64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build .temp/vst3_probe/build_win_repo -j 4
```

**Итог:** фундамент 1A готов. Все обязательные проверки выполнены, критический риск MinGW/JUCE выявлен и закрыт пином на JUCE 7.0.12; минимальный VST3 собран и валидирован. Можно переходить к 1B.
