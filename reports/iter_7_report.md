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

### 2.5 Релизная инженерия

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
| `VOLANO_v1.2.1_Windows_x64_Setup.exe` | `18 067 860 B` (17.2 MiB) | `d3dcbdac66834a74a103862937b2566ffcefa1d50a22ea5629d69730fea2769d` |
| `VOLANO_v1.2.1_Windows_x64_Portable.zip` | `19 985 443 B` (19.1 MiB) | `8f11e9e5a80e6de42c8abbffc95a557dc6ebbfbed30254551d99f95504b6cefb` |
| `VOLANO.vst3` (stripped) | `15 277 017 B` | MD5 `01a668412755356db6f9495cfad61f2e` |
| `VOLANO.exe` (stripped) | `15 237 130 B` | MD5 `b161db46aaba2d8352dc61dd92154156` |

- VST3 exports после strip: `GetPluginFactory`, `InitDll`, `ExitDll` — все
  присутствуют, debug-секций 0.
- `moduleinfo.json`: Version `1.2.1`, Vendor `FEDOROV`, Class `VOLANO`.
- Per-user deploy выполнен и совпадает по MD5 с артефактом.

### 3.4 Валидация

| Скрипт | Результат |
|---|---|
| `validate_iter_7.py` | **8/8 PASS** |
| `validate_iter_6.py` | **18/18 PASS** |
| `sat_probe` | инструмент замера петли; loop gain 0.96 задан архитектурно |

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
- MD5: `01a668412755356db6f9495cfad61f2e`
- `moduleinfo.json`: Version `1.2.1`

### Осталось

1. Открыть Ableton и нажать `Rescan` / `Scan for Plug-Ins`.
2. Прослушать `REPEATS 65/95/115 %` на реальном материале.
