# Unslop-anything · два концепта GirlSavior

Лёгкая правка по режиму [treat](https://github.com/erkamyaman/unslop-anything/blob/main/skills/unslop-anything/reference/treatment.md). Объём ограничен двумя PNG. Сверены принятый макет выбора усиления и правила оформления комнат Бездны.

## Грозовой причал Лиоры

[До](../../Arts/Visions/Abyss/Rooms/AbyssRoom-Liora-StormMooring-v1.png) · [После](../../Arts/Visions/Abyss/Rooms/AbyssRoom-Liora-StormMooring-v1-Unslop.png)

Ящики, бочка и широкая спираль отвлекали от того, для чего построен причал. У стены теперь швартовочная тумба и бухта каната. Кольца, цепи и настил объединяют знакомые материалы и следы износа. Одна холодная нить соединяет лужу и грозовое кольцо. Факел, вход, ступени к выходу и рельеф парящих островов по-прежнему читаются в тех же местах.

При независимом просмотре сочетание рельефа и швартовочных деталей помогло узнать назначение комнаты. Регулярная кладка и аккуратно уложенный канат ослабляют ощущение заброшенности. Тёмная ниша в глубине похожа на проход, а неподвижная водяная нить может читаться как магический луч.

## Выбор усиления

[До](../../Arts/Archive/Visions/Interface/Expedition/ExpeditionUpgradeChoice-Interface-v1.png) · [После](../../Arts/Archive/Visions/Interface/Expedition/ExpeditionUpgradeChoice-Interface-v1-Unslop.png)

Задача игрока — сравнить три карточки, увидеть изменение сборки и подтвердить выбор. Линии вокруг заголовка, между строками и внутри карточек конкурировали с этим порядком. Убраны декоративные разделители, следы движения у револьвера, ореол руны и свечение кнопки. Названия и эффекты выровнены слева и начинаются на одинаковой высоте. Редкости по-прежнему различаются подписью и фигурой. У «Крепости» есть контур и галочка. Костёр и герой видны по краю, а «Применить» осталось справа внизу.

Сравнение PNG показало, что подписи, числа и положение элементов управления сохранены. Независимый просмотр подтвердил читаемость выбора, предпросмотра здоровья и кнопки. Заголовок «Текущая сборка» охватывает и значение после применения. Разницу по-прежнему объясняет стрелка. «Выбранное оружие» не называет конкретную модель. Обе подписи взяты из исходного концепта.

## Проверка

Оба итоговых файла открываются как PNG 1672 × 941. Контрольные суммы исходников совпали с замерами до правки. Сравнение проведено в одном состоянии выбора и с теми же данными. Полная оценка из 24, детектор исходного кода, фокус, масштабирование, управление и производительность не применялись к двум статичным изображениям. Unreal не запускался. Метод использован напрямую по материалам репозитория без установки.

## Промпты встроенного ImageGen

### Грозовой причал Лиоры

```text
Use case: precise-object-edit. Edit the attached GirlSavior environment concept, a conservative art-directing pass for Liora's Storm Mooring. Match the reference wide 16:9 framing and steep three-quarter isometric camera, exact room silhouette, enclosed masonry vault, bottom-left entrance and chibi hero with warm handheld torch, broad walkable stone floor, far upper-right doorway, and right-hand wooden quay. Preserve its hand-painted stylized dark-fantasy game-diagonal perspective, outer black abyss and warm vs cold palette. The main visual story is an abandoned airship mooring swallowed by the dungeon. Replace the generic pile of boxes/barrel along the rear left wall with one low beaten mooring cleat and a single neatly lashed coil, located off the open path. Tie the wall rings, quay posts and hanging bronze storm ring together visually with visibly related battered iron/bronze fittings, rope wear and docking scuffs where they matter. Keep the carved floating islands on the left wall but with broad incised shapes and restrained local detail, and preserve the original big forms. Make the anomaly a single clean cold-blue filament of water visibly drawing upward from the same dark puddle into the chain-hung ring, with a few bright ascending droplets and only a slight spiral; use one crisp cold highlight where the water meets the ring, muted wet stones below. Preserve the hanging ring's location and scale and the torch as the main warm light. Let the door arch and unbroken stone route read at half size. Large calm stone planes, broad brushwork and localized wear. No labels, lettering, HUD, extra lights, characters, passageways, props in the play lane, or extra magical effects. This is a targeted edit, not a new layout or a change to the illustration's identity.
```

### Выбор усиления

```text
Use case: ui-mockup, edit attached GirlSavior screen. Light visual cleanup of the same selected-state in-game PC mockup, wide 16:9. Preserve the original hierarchy/spatial structure: dim isometric dungeon and small campfire/chibi hero visible on the left edge, near-fullscreen dark charcoal-brown panel, centered compact heading and source line, three equal-width tall cards on the left, right column with three tabs and comparison, footer with selected card text left and same apply button bottom right. Keep the same warm ivory typography and copper, steel, brass rarity shapes (circle, diamond, four-point emblem), and the same original game art motifs (shield with heart, western revolver, inscribed standing runestone). Apply the edits only to styling and visual hierarchy. Make artwork individually hand-painted and matte at modest scale, without detached streaks surrounding the weapon or a circular aura around the rune. Remove horizontal ornament around the main title and remove fine divider lines between every block of text and every statistic. Use consistent padding, line-height and left-aligned text within cards so all titles and effects can be scanned across a row. Use quiet flat soot-brown card surfaces, restrained rarity accents near the labels, and a crisp non-glowing warm ivory outline plus check and caption on the selected first card. Use a single legible divider in the build panel below the large preview numbers, then consistently aligned label/value rows. Flat amber main action button, no bevel, texture or bloom. Keep light type on dark, no white theme. The campfire, illustrations, and dark expedition scene carry the visual identity. Use these exact Cyrillic strings. Header: «Выбор усиления» and «Пауза · Малый костёр». Card 1: «Бронза», «Крепость», «+3% от базового здоровья», «Заполняет добавленный запас», checkmark and «Выбрано». Card 2: «Серебро», «Ритм оружия», «+12% к частоте атак», «Выбранное оружие». Card 3: «Золото», «Рунный импульс», «12 магического урона», «Активная · Q», «До 5 м · 12 с перезарядки». Right: «Текущая сборка», tabs «Герой», «Оружие», «Способности», active first tab, «Здоровье», «72 / 100 → 75 / 103» with stronger preview result, «Барьер» «4 / 8», «Скорость» «5 м/с», «Физ. сопротивление» «0%», «Маг. сопротивление» «0%», «Радиус света» «5 м». Footer: «Выбрано: Крепость», «Применить». Use professional real typesetting with clean Cyrillic, no additional labels or numbers. Do not shift controls or add new interaction.
```
