# Iteration 5B — VolanteClone v1.1.1 Golden Master

## 1. Executive Summary

Итерация 5B закрывает критический DSP-баг `REC LEVEL` на пустом входе и
полирует релиз до **v1.1.1 (Golden Master)**:

- Абсолютная тишина при агрессивном свипе `REC LEVEL` на нулевом входе:
  **0.0 linear / −240 dBFS** (ни одного щелчка) во всех трёх топологиях.
- `WaveformPreviewComponent` переписан: 72 px до нижней кромки drawer, blueprint grid,
  без дублирующихся подписей осей, 4 разных инженерных графика на 40 FPS.
- Spotlight теперь круглые ореолы; текстовые подписи `LOW CUT`, `WEAR`,
  `REPEATS`, `SPRING` не перечёркиваются (0 зелёных пикселей в полосе подписи).
- Добавлено модальное окно **About / Credits** по клику на логотип (увеличенная типографика).
- `F12 Debug Layout` удалён полностью; добавлены hover-курсоры и double-click reset крутилок.
- Новый `P_WARP_MODE`: `Smooth LFO / Snap Back / Random Snap` — резкий скачок времени
  задержки с плавным экспоненциальным возвратом. При активной нотке у `TIME`
  скачки идут по сетке `P_WARP_SYNC_DIV` с выравниванием по PPQ хоста,
  а `WARP SPEED` перестраивается в `WARP DIV` с нотными значениями.
- Исправлен mojibake в UI: `—`, `×` и `µs` теперь собираются через
  `juce::String::fromUTF8`, а не через ASCII-литералы с байтами >127.
- Windows VST3/Standalone и Linux CLI/snapshot собраны; per-user VST3
  задеплоен и совпадает по MD5 с артефактом сборки.
- `validate_iter_5b.py`: **33/33 PASS** (включая tempo-sync сетку и Snap Back / Random Snap warp).

## 2. Архитектурные и технические решения

### 2.1 Zero-point compensation (критический фикс)

В `SaturationModule` каждый шейпер теперь возвращает **разность**:

```
y(x) = shaper(x, G, b) − shaper(0, G, b)
```

- **Tape JA:** `shapeTapeRaw(0, G, b)` вычисляется на копии `ChannelState`,
  поэтому учитывается stateful-магнетизм Jiles-Atherton. При `x = 0` оба
  вызова бит-идентичны → строгий `0.0f`.
- **Moog Fat (Drum):** вычитается точное значение двухкаскадного
  `tanh`-вейвшейпера в нуле.
- **Thall Tight (Studio):** вычитается zero-point только у нелинейного
  high-band каскада; `lowOut` и `octave` при нулевом входе уже равны нулю.

Дополнительно введён **Zero-Signal Bias Gate**: быстрая огибающая входа
(attack 1 ms / release 40 ms) плавно обнуляет эффективный `bias` ниже
−75 dBFS (полное открытие к −60 dBFS). В полной тишине ни JA, ни диодный
каскад не находятся под постоянным током смещения.

`primeSlotDc()` больше не праймит DC-blocker статическим смещением — он
стартует с нуля. Это устраняет низкочастотный «удар», который раньше
проходил через 10 Hz DC blocker в петлю.

### 2.2 Engineering plots

`WaveformPreviewComponent` больше не общий «синус для всех»:

1. **DRIVE & FAT** — бегущая справа налево волна, серый пунктир-эталон,
   lime-луч с glow; `ASYMMETRY` сплющивает полуволну, `SUB WEIGHT` надувает
   низкочастотное тело, `LADDER CUTOFF` сглаживает углы.
2. **TAPE & WOW** — FM-пружина от `WOW DEPTH/RATE`, быстрый `FLUTTER`,
   микро-дропауты `CRINKLE & DROPS`, два луча L (зелёный) / R
   (бирюзово-белый) от `STEREO AZIMUTH`.
3. **HEAD MATRIX** — диаграмма 4 головок: пунктирная сетка `Spacing`,
   столбики от `GAIN`, смещение от `OFFSET`, маркер `L/C/R` от `PAN`,
   затухающие эхо-отражения. Яркость импульса следует состоянию головы,
   которое по-прежнему задаётся кнопками на педали; дублирующих
   переключателей `OFF/HALF/FULL + FB` в матрице больше нет.
4. **SPACE & TIME** — серия эхо-импульсов; `SMEAR` расширяет пики в
   колокола, `Dark Sub-Shimmer` рисует суб-октавный слой, `DUCKING` —
   порог прижатия, `WARP DEPTH/SPEED` и режим `WARP MODE` формируют
   Smooth LFO / Snap Back / Random Snap.

Сетка: 8×4 делений, тонкие оси без текстовых подписей (чтобы не дублировать `Y`),
график растянут на всю высоту 72 px. Таймер 40 FPS.

### 2.3 Spotlight, About, UX

- Spotlight: для ручек/тумблеров маска и кольцо — `addEllipse` радиусом
  `(layout.radius + 3) * transform.scale` (R = 63 source px). Прямоугольник
  остался только для единого блока 8 кнопок головок.
- `AboutOverlayComponent` — полноэкранный child с затемнением, карточкой
  690×438, увеличенной типографикой (21/13.5/14/12 px), крестиком,
  закрытием по клику вне и `Esc`.
- `BrandLogoButton` — прозрачная кликабельная зона над `FEDOROV / VOLANTE`
  с hover-подсветкой и `PointingHandCursor`.
- Дублирующие `OFF/HALF/FULL + FB` из HEAD MATRIX удалены: состояние
  головок читается и переключается только на педали.
- Double-click reset: `setDoubleClickReturnValue` в `KnobComponent` и
  `ModernKnobComponent`, значение берётся из дефолта параметра APVTS.

### 2.4 Time Warp: темп-синхронизация

- `P_WARP_MODE = 0` — Smooth LFO; в нотном режиме один цикл LFO равен
  выбранному делению `P_WARP_SYNC_DIV`.
- `P_WARP_MODE = 1/2` — Snap Back / Random Snap:
  - при активной нотке у `TIME` (`SYS_TEMPO_SYNC`) событие срабатывает на
    границе `P_WARP_SYNC_DIV` по PPQ хоста; поддерживаются `1/16 … 1/1`;
  - без PPQ (оффлайн CLI) используется таймер ровно по длине деления при
    текущем BPM, поэтому сетка сохраняется и вне DAW;
  - глубина скачка = **2…32 %** текущего `getEffectiveTimeMs()` по
    `WARP AMOUNT`, с потолком **180 ms**;
  - возврат экспоненциальный, около **34 %** длины деления
    (80…950 ms), чтобы успеть вернуться до следующей сильной доли;
  - `WARP SPEED` при включённой нотке перестраивается в `WARP DIV`
    (`ModernKnobComponent::rebindTo`, `ParameterAttachment` на
    `SYS_TEMPO_SYNC`), без нотки — обратно в Hz.
- Random Snap остаётся на сетке, но случайно меняет направление и
  пропускает ~25 % шагов; в free-режиме дополнительно рандомизирует
  интервал.

## 3. Инспекция и метрики

| Метрика | Значение |
|---|---|
| Silence sweep `P_REC_LVL 0→10` (Repeats 90 %, Mix 100 %, Output +12 dB) | peak **0.0 linear / −240 dBFS**, 0 NaN, 0 clips |
| Silence sweep `10→0` | peak **0.0 linear / −240 dBFS** |
| Tape JA / Moog Fat / Thall Tight на тишине | **−240 dBFS** каждая |
| Engineering plots: std / grid px / green px | 26.0/3689/1751 · 30.1/4714/1730 · 20.4/4320/684 · 25.5/3618/1774 |
| Минимальная попарная разница 4 графиков | **7.92…11.50** mean abs diff |
| Spotlight ring pixels (LOW CUT / WEAR / REPEATS / SPRING) | 923 / 909 / 947 / 894 |
| Зелёные пиксели в полосе подписи под кольцом | **0** для всех четырёх |
| About overlay | click logo open + close PASS, card 690×438, крупная типографика |
| Warp mode Snap Back vs Smooth / Random | RMS diff 0.0975 / 0.0588, без NaN |
| Warp note grid: sync 1/8 vs 1/2 | RMS diff 0.0980 на 1/8 vs 1/2; при sync off ровно 0 (PPQ-сетка) |
| Валидация | **33/33 PASS** |
| Windows VST3 | 21 MB, MD5 `8d6f3de22fa8481c488cb847a8d71e65` |
| Deployed per-user VST3 | MD5 совпадает с артефактом сборки |
| Коллаж | `reports/iter_5b_plots/visual_summary_collage.png` (1300×6336, 4.1 MB) |

Артефакты:

- `reports/iter_5b_plots/ui_5_default.png`
- `reports/iter_5b_plots/ui_5b_about.png`
- `reports/iter_5b_plots/ui_5_advanced_1…4.png`
- `reports/iter_5b_plots/ui_5b_validation.json`
- `reports/iter_5b_plots/visual_summary_collage.png`
- `data/iteration_5/validation/iter5b_silence_sweep_{up,down}.wav`

## 4. Проблемы и обходные пути (Edge Cases)

- **Stateful JA:** нельзя просто вычесть `tanh(b)`. Zero-point считается на
  копии состояния, чтобы при `x = 0` результат был ровно нулевым даже при
  скачках `G` и `bias`.
- **Первый сэмпл после cold start:** JA инициализируется на копии; переходный
  процесс остаётся одноквантовым и не создаёт DC-волны, так как при `x=0`
  вычитается тот же zero-point.
- **QUIET signal bias gate:** гейт открывается плавно в окне −75…−60 dBFS,
  чтобы тихая игра не теряла характер сатурации.
- **Spotlight и подписи:** прямоугольные окна заменены на эллипсы; полоса
  подписи под кольцом проверяется численно (0 зелёных пикселей).
- **Ableton запущен:** system-wide deploy в `Program Files` заблокирован
  скриптом; per-user VST3 обновлён, MD5 проверен.
- **F12:** удалён вместе с `SYS_UI_DEBUG`; старые пресеты с лишним свойством
  загружаются без ошибок (APVTS игнорирует неизвестный параметр).
- **Mojibake в UI:** `juce::String(const char*)` не декодирует UTF-8.
  Симптом — `â€”` / `Ã—` / `Âµ` вместо `—` / `×` / `µs`. Все такие литералы
  переведены на `juce::String::fromUTF8`.
- **PPQ-сетка:** при старте с середины доли первый скачок ждёт следующую
  границу деления, а не срабатывает сразу; при остановленном транспорте
  используется free-run таймер. Random Snap пропускает шаги, но не уходит
  с сетки.

## 5. Готовность к следующему шагу

- `TODO.md` обновлён секцией «Итерация 5B».
- `README.md` дополнен разделом v1.1.1; `SYS_UI_DEBUG` и F12 убраны из описания.
- `changelog.md` ведёт историю v1.0.0 → v1.1.1; git tag `v1.0.0` создан,
  исходники и Windows-бинарники v1.0 лежат в `backups/v1.0.0/` (локально,
  каталог исключён из git).
- Версия `1.1.1` зафиксирована в CMake, About-карточке и deploy-скрипте.
- Остаётся только прослушать v1.1.1 в Ableton Live и, при закрытом Ableton,
  при желании выполнить `deploy_vst3.sh --system`. Вопросов к Архитектору нет.
