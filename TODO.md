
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

### Итерация 1B: Боевой каркас плагина, UI педали и Headless-рендерер

- [ ] Настроить `CMakeLists.txt` для двойной сборки: Linux CLI (`volante_cli`) и Windows VST3/Standalone (`VolanteClone.vst3`) с toolchain `cmake/toolchain-mingw-w64-x86_64.cmake`.
- [ ] Реализовать полное дерево параметров `APVTS` со всеми ID из `README.md` (чтобы автоматизация DAW сразу видела структуру).
- [ ] Отрисовать UI педали (`pedal_bg.png`), вращающиеся крутилки (`knob_clean.png` + векторная риска), векторные светящиеся кнопки головок `1-4` и тумблеры.
- [ ] Встроить в UI режим калибровки (`Debug Layout Mode` по клавише `F12` или кнопке в топ-баре): возможность перетаскивать элементы мышкой прямо по педали с автоматическим сохранением точных координат в `/assets/layout.json`.
- [ ] Собрать Windows `.vst3`, задеплоить в per-user VST3-папку `/mnt/c/Users/maxik/AppData/Local/Programs/Common/VST3/VolanteClone.vst3` (Program Files требует прав администратора) и выпустить отчет `/reports/iter_1B_report.md`.

---

## Итерация 2: MVP DSP — Мультиголовочный Дилей и Базовая Сатурация

- [ ] **2A (EDA/RFC):** Расчет кольцевого буфера с интерполяцией Лагранжа 3-го порядка, сглаживания параметров (`juce::SmoothedValue`) и сетки коэффициентов `Spacing`. Отчет `/reports/iter_2A_report.md`.
- [ ] **2B (Боевой код — ЗАКРЫТИЕ MVP):**
  - [ ] Реализация линии задержки с 4 головками (`H_PB_1..4`, `H_FB_1..4`, `H_PAN_1..4`, `P_TIME`, `P_SPACING`, `P_SPEED`).
  - [ ] Реализация фильтров в петле (`P_WEAR`, `P_LOW_CUT`) и базовой модуляции `P_MECH` (Wow + Flutter).
  - [ ] Реализация базового мягкого сатуратора `P_REC_LVL` и базового диффузора `P_SPRING` (*Warm Cloud*).
  - [ ] Реализация футсвитчей (`FS_ON`, `FS_FAV` Hold/Infinite, `FS_TAP`).
  - [ ] Прогон через `volante_cli`, замер импульсного отклика 4 головок и публикация отчета `/reports/iter_2B_report.md` с аудио-примерами в `/data/iteration_2/`.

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
