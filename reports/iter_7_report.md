# Iteration 7 — VOLANO v1.2.1 GitHub Release

## 1. Executive Summary

Итерация 7 закрывает критический баг `REPEATS` при среднем и высоком
`REC LEVEL` и подготавливает публичный релиз:

- Обратная связь больше не проходит повторную сатурацию: запись
  сатурируется один раз, а фидбек вводится **после шейпера** с фиксированным
  **loop gain 0.96**.
- При `REPEATS = 65 %` отношения Повтор #2/#1 и #3/#2 равны **0.624** во всех
  трёх топологиях при `REC = 5` и `REC = 8`.
- `REPEATS = 95 %` даёт **12 слышимых повторов** с медианным отношением
  `0.912`; `REPEATS = 115 %` — стабильную тёплую самоосцилляцию с пиком
  `−0.1 dBFS`, без NaN/Inf и клиппинга за 15 секунд.
- Четыре активные головки в фидбеке нормализуются `1/sqrt(N)`; torture-рендер
  с 4 головами даёт пик `−0.169 dBFS`.
- Точная тишина сохранена: sweep `REC LEVEL 0→10→0` остаётся цифровым нулём.
- Звёздочка `*` сдвинута на **14 px** левее шеврона.
- Версия **1.2.1**; собраны NSIS-инсталлятор, portable ZIP, SHA256, GPLv3
  LICENSE, английский README и `docs/ARCHITECTURE.md`.
- `validate_iter_7.py` — **8/8 PASS**; `validate_iter_6.py` — **18/18 PASS**.

**Публикация:** GitHub Release `v1.2.1` опубликован — https://github.com/maxikfedorov/vst_volano/releases/tag/v1.2.1

---

## 2. Архитектурные и технические решения

### 2.1 Причина бага

Старый тракт:

```text
input + feedback -> SaturationModule (loopNorm, oldMakeup) -> delay -> head taps
```

`loopNorm` был консервативным bound'ом для worst-case slope. На реальном
малосигнальном сигнале шейпер терял гораздо больше, чем этот bound: при
`REC = 5` измеренный коэффициент петли падал до `0.02–0.15`, а при `REC = 10`
в Moog-режиме — до `0.0007`. Каждый повтор дополнительно терял 20–60 dB.

### 2.2 Новый тракт

```text
input -> SaturationModule -> loop filters -> + feedback(0.96 * repeats / sqrt(N))
      -> EnergyGuard -> delay -> head taps
```

- Сатурация применяется к входу и первому проходу.
- Фидбек вводится **после** нелинейного каскада, поэтому loop gain не зависит
  от `P_REC_LVL`, `P_TYPE` и уровня сигнала.
- `LoopGainCalibration::target = 0.96` (`−0.35 dB`).
- `1/sqrt(activeFeedbackHeads)` не даёт четырём головам мгновенно разгонять
  петлю.
- При `repeats > 95 %` включается мягкий `tanh` на инжектируемом фидбеке;
  `EnergyGuard` и мастер-лимитер `−0.1 dBFS` остаются последней страховкой.

### 2.3 Bias шейперов

В Tape/Drum/Studio высокочастотный bias больше не умножается на drive:
смещение стало фиксированным field offset. Это вернуло малосигнальную
чувствительность на высоком `REC LEVEL` и убрало «мёртвую» зону Moog-режима.

### 2.4 UI

Звёздочка dirty-preset теперь рисуется в `x = 479` (design px) вместо `493`,
то есть на 14 px левее, с чистым воздухом до шеврона ComboBox.

### 2.5 Брендинг и визуальные ассеты

Из `assets/pedal_icon.png` собран полный Windows/installer-набор:

- `assets/volano.ico` — 7 размеров (16/24/32/48/64/128/256), прозрачные углы;
- `assets/volano_icon.png` и `docs/images/volano_icon.png` — 512 px;
- `installer/volano_header.bmp` — 150×57, иконка + `VOLANO`/`FEDOROV`;
- `installer/volano_welcome.bmp` — 164×314, кинематографичный кадр + подпись;
- `docs/images/volano_hero.png` — 1600×900;
- `docs/images/volano_detail.png` — 1600×1000;
- `docs/images/volano_social_preview.png` — 1280×640;
- `docs/images/volano_texture.png` — 2048×2048 (декоративная, **не** seamless).

NSIS получил `MUI_ICON`, `MUI_UNICON`, header/welcome bitmaps; Standalone
собирается с `ICON_BIG`/`ICON_SMALL`. Для WSL-сборки добавлен no-op
`cmake/wsl-bin/attrib`, потому что JUCE вызывает Windows `attrib` после
копирования `Plugin.ico` в VST3-бандл.

### 2.6 Релизная инженерия

- `installer/volano_installer.nsi`: Modern UI 2, x64, `RequestExecutionLevel admin`.
  - Component 1: VST3 → `$PROGRAMFILES64\Common Files\VST3\VOLANO.vst3`,
    удаляет старый `VolanteClone.vst3`.
  - Component 2: Standalone → `$PROGRAMFILES64\FEDOROV\VOLANO\`, ярлык
    `FEDOROV\VOLANO` в меню Пуск, `Uninstall.exe` и запись в
    «Установка и удаление программ».
- `src/scripts/package_release.sh`: NSIS + portable ZIP + SHA256.
- `dist/` добавлен в `.gitignore`; бинарники публикуются через GitHub Releases.

---

## 3. Инспекция и метрики

### 3.1 Затухание REPEATS при 65 %

| REC | Topology | Повтор #1 | Повтор #2 | Повтор #3 | #2/#1 | #3/#2 |
|---:|---|---:|---:|---:|---:|---:|
| 5 | Studio | 0.029837 | 0.018629 | 0.011624 | **0.6243** | **0.6240** |
| 5 | Drum | 0.040497 | 0.025284 | 0.015777 | **0.6243** | **0.6240** |
| 5 | Tape | 0.035168 | 0.021957 | 0.013701 | **0.6243** | **0.6240** |
| 8 | Studio | 0.028377 | 0.017726 | 0.011060 | **0.6246** | **0.6240** |
| 8 | Drum | 0.038923 | 0.024313 | 0.015170 | **0.6246** | **0.6240** |
| 8 | Tape | 0.033448 | 0.020893 | 0.013037 | **0.6246** | **0.6240** |

Критерий `0.52 … 0.68` выполнен во всех шести комбинациях.

### 3.2 Длинный хвост и самоосцилляция

| Тест | Результат |
|---|---|
| `REPEATS = 95 %`, Tape, Rec 8 | **12** слышимых повторов (> −60 dB), median ratio **0.912** |
| `REPEATS = 115 %`, Tape, Rec 8, 15 s | peak **−0.1 dBFS**, tail peak 12–15 s **0.9886**, 0 NaN/Inf, 0 clipped |
| 4 активные головки в фидбеке | peak **−0.169 dBFS**, 0 NaN/Inf, 0 clipped |
| Silence sweep `0→10→0`, Repeats 90 %, Mix 100 %, Output +12 dB | peak `null` (цифровой ноль, < −120 dBFS) |

### 3.3 Релизные артефакты

| Артефакт | Размер | SHA256 |
|---|---:|---|
| `VOLANO_v1.2.1_Windows_x64_Setup.exe` | `18 352 379 B` (17.5 MiB) | `dfa27271d7b219381eefc0b48fd8b77cb3f1ac382b5b8a4188ba08fa3dbedd56` |
| `VOLANO_v1.2.1_Windows_x64_Portable.zip` | `20 240 352 B` (19.3 MiB) | `0271f4348867d6da2272132c621bdef3b02b5e3669d43641e27a51c15f4286cb` |
| `VOLANO.vst3` (stripped, icon) | `15 369 689 B` | MD5 `9a2ae1f91fc1c42582833ed33c17caa5` |
| `VOLANO.exe` (stripped, icon) | `15 329 802 B` | MD5 `cf81404a58efec9d43a10fa3ff12f5be` |

- VST3 exports после strip: `GetPluginFactory`, `InitDll`, `ExitDll` — все
  присутствуют, debug-секций 0.
- `moduleinfo.json`: Version `1.2.1`, Vendor `FEDOROV`, Class `VOLANO`.
- Per-user и system deploy выполнены; system MD5
  `9a2ae1f91fc1c42582833ed33c17caa5`, `moduleinfo.json` — `1.2.1`.

### 3.4 Visual audit

`src/scripts/audit_visual_assets.py` — **15/15 PASS**:

| Элемент | Результат |
|---|---|
| Icon 512 / ICO | 7 размеров, прозрачные углы, зазор pedal→V `54 px` |
| NSIS header | зазор art→text `10 px`, правый отступ `15 px` |
| NSIS welcome | photo 0…236, text top `255`, зазор `19 px` |
| Social preview | текст→педаль `81 px`, контраст белого `13.1:1`, accent `9.8:1` |
| Collage | поля `29/28 px`, 7 разделительных полос |
| Charts | поля 15–20 px, без обрезки подписей |
| Texture | **не seamless**: wrap error `0.954`, только декоративный кроп |

### 3.5 Валидация

| Скрипт | Результат |
|---|---|
| `validate_iter_7.py` | **8/8 PASS** |
| `validate_iter_6.py` | **18/18 PASS** |
| `sat_probe` | инструмент замера петли; loop gain 0.96 задан архитектурно |
| `audit_visual_assets.py` | **15/15 PASS** по геометрии, отступам, контрасту и перекрытиям |

---

## 4. Проблемы и обходные пути (Edge Cases)

- **Нелинейная петля.** Прямое усиление фидбека по таблице малосигнального
  gain давало разгон на импульсах: JA-гистерезис имеет максимум
  инкрементальной восприимчивости в районе −20 dBFS. Решение — вынести
  фидбек после шейпера и сделать петлю линейной с фиксированным `0.96`.
- **Первый проход.** Сатурация осталась на входе, поэтому первый проход
  сохраняет характер и makeup; повторы наследуют уже сатурированный сигнал.
- **115 %.** Линейная петля `1.104` формально неустойчива, поэтому выше 95 %
  включается мягкий `tanh`; за 15 s сигнал стабилизируется на `−0.1 dBFS`.
- **4 головы.** Без нормализации сумма четырёх голов даёт до +12 dB; `1/sqrt(N)`
  сохраняет плотность, но не разгоняет петлю.
- **Ableton был открыт во время сборки.** Per-user `1.2.1` установлен сразу;
  после закрытия Ableton выполнен системный deploy в
  `C:\Program Files\Common Files\VST3\VOLANO.vst3`. MD5
  `01a668412755356db6f9495cfad61f2e`, `moduleinfo.json` — `1.2.1`.
- **NSIS в WSL.** `makensis` отсутствовал; установлен `nsis 3.08-2`.
  `SetRegView` допустим только внутри Section/Function — перенесён в
  `.onInit`.

---

## 5. Готовность к публикации

### Git — выполнено

- Репозиторий: `https://github.com/maxikfedorov/vst_volano`
- Ветка: `main`
- Релизный коммит: `fefdd99`
- Тег: `v1.2.1` → `48380d6`
- `main` и тег запушены.

### GitHub Release — опубликован

https://github.com/maxikfedorov/vst_volano/releases/tag/v1.2.1

Прикреплены:

```text
VOLANO_v1.2.1_Windows_x64_Setup.exe
VOLANO_v1.2.1_Windows_x64_Portable.zip
SHA256SUMS.txt
```

`dist/` намеренно исключён из git; бинарники живут только в Release.

### Деплой — выполнен

- Per-user: `C:\Users\maxik\AppData\Local\Programs\Common\VST3\VOLANO.vst3`
- System: `C:\Program Files\Common Files\VST3\VOLANO.vst3`
- MD5: `9a2ae1f91fc1c42582833ed33c17caa5`
- `moduleinfo.json`: Version `1.2.1`
- `Plugin.ico` и `desktop.ini` присутствуют в VST3-бандле

### Осталось

1. Открыть Ableton и нажать `Rescan` / `Scan for Plug-Ins`.
2. Прослушать `REPEATS 65/95/115 %` на реальном материале.
