# VolanteClone — Отчет по итерации 2D

**Дата:** 2026-10-20
**Статус:** Итерация 2D (UI Geometry & Visual Polish) завершена.
**Основа:** живой тест 2C в Ableton Live.

---

## 1. Executive Summary

- Убрана «двойная рамка»: серая прямоугольная плашка удалена, `pedal_bg_v2.png` композитится на **единый белый фон** с мягкой тенью по alpha-силуэту корпуса.
- Геометрия окна зафиксирована: design surface **1160 × 842**, вокруг bbox педали ровно **28 px** воздуха, default **986 × 716** (85 %).
- Весь интерфейс вынесен в **`mainContent`** и масштабируется **одним `AffineTransform`**; Top-Bar, педаль, шрифты и координаты `layout.json` больше не расходятся и не дают пустых полос.
- `knob_clean.png` пересобран по центру **серебристого диска**, а не по внешнему alpha bbox. Автотест 0/90/180/270°: raw drift **0.9385 px**, pair drift **0.0014 px**.
- Радиус крутилок уменьшен: **51** для восьми ручек, **47** для `SPACING`; `TIME` и пунктирное кольцо не перекрываются.
- Убраны зелёные квадраты свечения: glow теперь unclipped radial только в пределах круга и гарантированно затухает в `alpha = 0`; тумблеры получили нейтральный хромированный рычажок; футсвитчи светятся только LED.
- `SYNC` убран из Top-Bar. Рядом с `TIME` появилась нота **♪**: яркая — Tempo Sync (default), 25 % opacity — свободные ms. Popup показывает `1/4`/`1/8D` без `ms`; `ms` только в free-режиме.
- Top-Bar причёсан: векторные `↶`/`↷`, `[A] [>] [B]`, вертикальные `⋮`; `ADVANCED` выезжает компактно под Top-Bar и не закрывает `REC LEVEL`/`MECHANICS`.
- Сгенерированы snapshots `75 %`, `85 %`, `125 %`; проверено отсутствие `...` и равномерность белого воздуха.

---

## 2. Исправления

### 2.1. Фон и кадрирование

**Было:** `PedalCanvas` рисовал `fillRoundedRectangle(dest.expanded(7), 22)` с чёрной alpha 0.10 — это и была серая плашка вокруг педали. Дополнительно canvas и изображение имели разные пропорции, из-за чего появлялись поля.

**Стало:**

- `pedal_bg_v2.png` (RGBA) рисуется на белом `PedalCanvas`.
- Прямоугольная тень удалена.
- Добавлена настоящая **alpha-silhouette shadow**: чёрный силуэт из alpha-канала v2, Gaussian blur 7 px, смещение `+3/+6 px`, opacity 0.72.
- `getSourceCrop(28.0f)` — ровно 28 px воздуха вокруг `pedal_body_bbox`.
- `layout.json`: `pedal_body_bbox = [42, 240, 1210, 1011]`.
- Design surface: **1160 × 842** (`58` px Top-Bar + `784` px pedal canvas).
- Default window: **986 × 716**; corner limits 60…150 %.

### 2.2. Единый AffineTransform

- Все визуальные дети (`Top-Bar` controls, `PedalCanvas`, `MIX`, `AdvancedPanel`) перенесены в `juce::Component mainContent` с фиксированным размером **1160 × 842**.
- `resized()` вычисляет `scale = min(width/1160, height/842)` и ставит:
  `mainContent.setTransform(AffineTransform(scale, 0, offsetX, 0, scale, offsetY))`.
- При fixed aspect offsetX/offsetY = 0.
- `paint()` рисует Top-Bar через тот же transform.
- Snapshot 75 % = **870 × 632**, 125 % = **1450 × 1053**; текст кнопок не сжимается в `...`.

### 2.3. Центрирование крутилок

`src/scripts/inspect_assets.py`:

1. Строит маску серебристого диска по яркости/низкой насыщенности (`alpha > 200`, `mean > 90`, saturation < 45).
2. Берёт крупнейшую компоненту, заполняет holes.
3. Первый circle fit по границе диска.
4. Второй subpixel-проход по радиальным переходам яркости (720 лучей, шаг 0.25 px).
5. Пересобирает `knob_clean.png` аффинным resample так, чтобы центр диска попал в **(512, 512)**.

Результат:

| Метрика | Значение |
|---|---:|
| Центр диска в исходнике | **623.8145, 576.4432** |
| Центр в `knob_clean.png` | **512.0, 512.0** |
| Crop side | **796 px** |
| Subpixel scale | **0.77734375** |
| Raw max drift (0/90/180/270) | **0.9385 px** |
| Pair drift (0/180, 90/270) | **0.0014 px** |

`reports/iter_2D_plots/knob_centering_test.json` — **pass**.

### 2.4. Размер крутилок

| Контрол | Радиус |
|---|---:|
| 8 обычных ручек | **51** |
| `P_SPACING` | **47** |

`TIME` label и пунктирное кольцо `SPACING` остаются читаемыми.

### 2.5. Свечение кнопок / тумблеров / футсвитчей

- `HeadButtonComponent`: `setPaintingIsUnclipped(true)`, radial gradient `isRadial=true`, точки `0.55`, `0.82`, финал — `transparentBlack` на радиусе; никакого `fillRect`/square clipping.
- `ToggleComponent`: зелёное свечение полностью удалено. Рисуется нейтральный хромированный рычажок с белой точкой, наклон в 3 позиции.
- `FootswitchComponent`: зелёная заливка/гало с металлической кнопки удалены. Активность показывает только `LedComponent` над футсвитчем. Нажатие — механический сдвиг, затемнение и внутренняя тень.
- Контуры controls остаются только в `F12 Layout Debug`.

### 2.6. `TIME` + нота `♪`

- `SYS_TEMPO_SYNC` default — **true**.
- `MusicNoteComponent` — векторная восьмая нота, ребёнок `PedalCanvas`, справа от надписи `TIME`.
- Яркая белая нота = Tempo Sync; 25 % opacity = free ms.
- Клик по ноте переключает режим.
- `Shift+Drag` по `TIME` переводит в ms: текущая нотная длительность конвертируется в ms, затем Time перепривязывается к `P_TIME`.
- `SYNC` кнопка и текст длительности из Top-Bar удалены.
- `KnobComponent::getTextFromValue` теперь:
  - sync: `1/4`, `1/8D` — **без** `ms`;
  - free: `500.0 ms`.

Автотест `reports/iter_2D_plots/time_label_test.json`:

```json
{ "sync_display": "1/4", "free_display": "500.0 ms", "pass": true }
```

### 2.7. Top-Bar

- `GlyphButton`: векторные `↶`/`↷` для Undo/Redo.
- A/B: `[ A ] [ > ] [ B ]`; центральная стрелка копирует текущий слот в другой и меняет направление на `<` при активном B.
- Settings: три ровные вертикальные точки `⋮`.
- `ADVANCED`: панель `320, 64, 520 × 104` — под Top-Bar, над зоной верхнего ряда ручек, не закрывает `REC LEVEL`/`MECHANICS`.

---

## 3. Snapshot-проверка

| Файл | Размер | Проверка |
|---|---:|---|
| `reports/iter_2D_plots/ui_2d_default.png` | 986 × 716 | чистый фон, новые иконки, нота, уменьшенные крутилки |
| `reports/iter_2D_plots/ui_2d_resized_75pct.png` | 870 × 632 | нет обрезания/`...`, воздух равномерный |
| `reports/iter_2D_plots/ui_2d_resized_125pct.png` | 1450 × 1053 | нет обрезания/`...`, пропорции сохранены |
| `reports/iter_2D_plots/ui_2d_help_tooltip.png` | 986 × 716 | Help Mode + Settings menu |

![UI 2D default](iter_2D_plots/ui_2d_default.png)

![UI 2D 75 %](iter_2D_plots/ui_2d_resized_75pct.png)

![UI 2D 125 %](iter_2D_plots/ui_2d_resized_125pct.png)

![UI 2D Help + Settings](iter_2D_plots/ui_2d_help_tooltip.png)

`reports/iter_2D_plots/ui_geometry_summary.json`:

- все три размера совпадают;
- полоса между Top-Bar и педалью: **min channel 255, mean 255.0** — серой плашки нет;
- knob raw drift **0.9385 px**, pair **0.0014 px**;
- time label test — **pass**;
- `all_pass = true`.

---

## 4. Сборка, деплой и регрессы

| Артефакт | Размер |
|---|---:|
| `volante_cli` | **4 058 448 B** |
| `volante_ui_snapshot` | **14 160 568 B** |
| `VolanteClone.vst3` | **18 780 628 B** |
| `VolanteClone_Standalone.exe` | **18 627 204 B** |
| `moduleinfo.json` | **1 351 B** |

- Windows VST3/Standalone собраны MinGW-w64 POSIX, `-static`.
- `moduleinfo.json` сгенерирован через Wine helper.
- Deploy: `C:\Users\maxik\AppData\Local\Programs\Common\VST3\VolanteClone.vst3`.
- Standalone проходит 6-секундный Wine smoke-test; VST3 экспортирует `GetPluginFactory`, `InitDll`, `ExitDll`.
- Регрессы: `validate_delay_2a.py` **ALL PASS**, `validate_mvp_2b.py` **ALL PASS**, `validate_iter_2c.py` **ALL PASS**.
- `inspect_assets.py` пересобрал `knob_clean.png` и записал `knob_audit`; `layout.json` сохранил калиброванные 1B/2C координаты.

---

## 5. Проблемы и решения

| Проблема | Решение |
|---|---|
| Серая плашка вокруг педали | Удалён `fillRoundedRectangle`; alpha-silhouette shadow + единый белый canvas |
| Пустые поля при ресайзе | `mainContent` с одним AffineTransform и fixed aspect; design 1160×842 |
| Кнопки превращаются в `...` | Все шрифты/кнопки масштабируются вместе с design surface, а не сжимаются по отдельности |
| Крутилки «бьют» при вращении | Центр серебристого диска по circle fit + subpixel resample; pair drift 0.0014 px |
| Зелёные квадраты | Component clipping glow → `setPaintingIsUnclipped(true)` + radial gradient с alpha 0 на краю |
| Тумблеры светились зелёным | Зелёный слой полностью удалён; нейтральный хромированный рычажок |
| Футсвитчи светились телом | Светится только отдельный LED; металл получает press-shadow |
| `1/4T ms` в popup | Убран постоянный suffix; suffix `ms` только в free-режиме |
| SYNC занимал Top-Bar | Кнопка удалена; режим переключается нотой ♪ / Shift+Drag |
| ADVANCED закрывал ручки | Панель компактно под Top-Bar, выше верхнего ряда ручек |
| `pedal_bbox` был неточным | Обновлён на alpha bbox `[42, 240, 1210, 1011]`; 28 px воздух |

---

## 6. Открытые вопросы

1. **Нижняя тень:** alpha-silhouette включает мягкую тень под педалью; визуально нижний воздух чуть больше верхнего. Оставляем естественную тень или делаем строго симметричный кроп по корпусу (тень обрежется)?
2. **Note icon:** размер 28 design px; при 75 % выглядит мелко. Увеличить до 32 или оставить?
3. **Toggle lever:** текущий нейтральный рычажок рисуется поверх фото; если хочется «чисто фото», можно вообще убрать векторный lever и оставить только подсветку активной подписи.
4. **A/B copy tooltip:** сейчас `Copy A to B` / `Copy B to A`; оставляем как есть?
5. **Default sync:** `SYS_TEMPO_SYNC` теперь true; старые проекты, сохранённые с false, корректно восстанавливают ms-режим.

---

## 7. Следующий шаг

Итерация **3A/3B — Zero-Fizz Fat Saturation**: Giles-Atherton hysteresis, Moog Ladder, Thall low-dist, калибровка `ADV_SAT_TOPOLOGY`, 8x aliasing regression и финальный характер сатуратора.
