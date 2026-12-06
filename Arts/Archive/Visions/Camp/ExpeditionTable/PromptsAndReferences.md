# Стол экспедиций — первоначальное сравнение

По итогам сравнения выбран вариант 3. Четыре остальных эскиза сохранены здесь. [Утверждённый референс и улучшения](../../../../Visions/Camp/ExpeditionTable/PromptsAndReferences.md)

Стол стоит в Лагере с начала игры. Герой подходит к нему, чтобы выбрать вылазку, оружие и поддержку. Здесь же открывается список построек. После спасения Лиора разбирает записи о переходах и собирает карту по ориентирам. Стол II готовит доступ к разведке, в которой ещё нужно вынести карту. [Подготовка вылазки](../../../../../Docs/GameDesign/Mechanics/Camp/ExpeditionBoard.md) · [Роль Лиоры](../../../../../Docs/GameDesign/Mechanics/Camp/CampHub.md#роли-героинь) · [Первый выбор построек](../../../../../Docs/GameDesign/Mechanics/Camp/ShelterDevelopment.md#первый-выбор)

| Вариант | Что видно с игрового ракурса |
| --- | --- |
| [1. Стол на козлах](01-CampTrestles-v1.png) | Толстые доски и открытый просвет между наклонными опорами. На широкой карте — несколько изученных комнат. Самый близкий к стартовому Лагерю. |
| [2. Каменная арка](02-ArchSlab-v1.png) | Низкая плита на двух массивных опорах, соединённых аркой. Камень связывает стол с руинами, а карта и журнал показывают, что здесь работают с маршрутами. |
| [3. Стол из походного ящика](../../../../Visions/Camp/ExpeditionTable/03-FieldChest-v1.png) | Закрытый деревянный корпус с железными накладками. Бордовая ткань обрамляет карту. Защёлка может напоминать об интерактивном сундуке добычи. |
| [4. Наклонный стол картографа](04-SurveyDesk-v1.png) | Карта на наклонной плоскости, медные прижимы и полка для одного свитка. Пустой край карты оставляет место для будущих маршрутов. |
| [5. Восьмигранный стол маршрутов](05-RouteCouncil-v1.png) | Столешница с восемью гранями на центральной опоре. Вокруг неё могут встать герой и Лиора, а крупные деревянные метки обозначают ориентиры. |

Варианты 1–3 предложены для стартового Стола, 4–5 — для Стола II. Это варианты внешнего вида. Карта, свитки и метки показывают, чем здесь занимаются в мире. На всех листах край столешницы примерно на уровне пояса героя, а с ближней стороны есть место для подхода.

Для low–mid-poly моделирования основные объёмы — столешница, опоры и несколько крупных предметов. Линии карты, риски на дереве, швы ткани и мелкие сколы можно передать текстурой. После выбора направления следует сравнить блокинг с Мастерской у Костра и проверить, видны ли карта и место подхода с точки возвращения героя. [Игровая камера](../../../../../Docs/GameDesign/Mechanics/Player/GameCamera.md) · [Бюджет ассетов](../../../../../Docs/GameDesign/ArtAndPerformance/AssetBudget.md)

## Референсы и генерация

Встроенный ImageGen использовал три изображения проекта. [Стартовый Лагерь](../../../../Visions/Camp/AbyssCamp-Starting-Chibi-v1.png) · [Обжитой Лагерь](../../../../Visions/Camp/AbyssCamp-Chibi-v1.png) · [Чиби-герой](../../../../Characters/MainHero-Chibi-v1.png)

<details>
<summary>Промпты ImageGen</summary>

Каждое изображение использовало общий промпт и соответствующее дополнение.

```text
Derive a single prop concept illustration for the original GirlSavior game from the attached approved project art. Reference 1 (starting camp) and reference 2 (inhabited camp) provide setting, shapes, palette, materials and original Expedition Table (left of the central fire). Reference 3 provides the chibi protagonist design for scale. This is a new focused art plate based on those sources. Create one centered three-quarter upper isometric view (camera ~35 degrees looking down, axes rotated ~45 degrees) of one Expedition Table, full silhouette visible, on a small patch of dark stone paving fading into a cool, muted charcoal-plum background. Landscape format, table dominates 60–70% of width. At one open edge on the same stone floor, show the same short dark-haired male chibi hero, dark hooded jacket and small brown leather satchel, full body with visible boots, standing beside it and resting or hovering one hand naturally over the edge or looking toward the map. Show clear chibi scale: tabletop at hero's waist, his head and feet visible, avoid hero overlapping main table silhouette and map. His other hand is relaxed, no weapon or torch. Table must be unmistakable as an accessible command spot for planning expeditions, where Liora gathers reports and sketches routes after rescue. Keep the route map as one large light shape, with sparse bold hand-drawn branching routes or room shapes and blank unexplored area. Props limited to a few large meaningful pieces. No texts, labels, UI, panels, arrows, borders, inset views, extra people, fire in frame, candles, glowing crystals, and no magical projection. Warm amber lateral reflected campfire light, cool charcoal-plum shadow like the reference, soft painted texture over solid low-to-mid-poly volumes. Dark fantasy, anime chibi diorama, chunky bevels, sturdy thick forms, readable contact points and a restrained wood/stone/parchment palette. Fine scratches, wood grain and map marks are painted detail. It must look like an achievable stylized game prop, not an ornate realistic painting. Keep the edge that the hero approaches clear.
```

**01-CampTrestles**

```text
STARTER CAMP ALTERNATIVE: an unpretentious low rectangular desk, three broad rough-sawn warm dark wooden planks, two strongly identifiable splayed A-frame wooden trestles linked by a single stretcher. A large ivory rectangular parchment unrolled toward the hero, one separate rolled edge at back, two dark chunky stones anchoring its far corners. The thin route line is clear. No drawer, no boxes and no rear board. It should echo the shy practical simplicity of the approved starting camp.
```

**02-ArchSlab**

```text
STARTER CAMP ALTERNATIVE: a broad horizontal, flat slate stone tabletop salvaged from the camp ruins. One obvious full arched opening through the chunky stone base facing the camera, with two broad squat slab feet, so it reads like a low work table with legroom and a thin map-covered top. Echo the camp's masonry, with broad blue-charcoal planes, minimal chipped corners and amber edge light. One large rectangular pale map and one compact leatherbound field notebook pushed to a far corner. No lit symbols, no crystals, no altar patterns, no display stand, no candles. The practical marked-up parchment and easy approach must make the reading desk clear.
```

**03-FieldChest**

```text
STARTER CAMP ALTERNATIVE: a repurposed chunky timber field chest with a recognizable compact solid rectangular body, dark iron corner straps, two short squared runners, and a simple latch on its far-facing side or front. Lid is closed, uninterrupted flat working surface at waist height. A single desaturated wine-burgundy cloth mat tucks under a broad pale expedition map weighted by two ordinary wooden blocks. One small roll tucked safely at the far edge. Avoid loot chest signals: no treasure, no glint, no fancy lock, no opening, no rounded lid. Look primarily like a working route-planning desk now made from a chest.
```

**04-SurveyDesk**

```text
POSSIBLE TABLE II AFTER LIORA'S RESCUE: compact rectangular cartographer's slanted drafting desk on two thick boxed wooden side frames. Its defining outline is a single low softly sloped plane, front edge at chibi waist and rear edge rising by a small, clearly visible amount. Keep head and sightline above it. A large, bright parchment secured to the sloping deck with two wide, dark aged-bronze corner clips, with a large simple branching route reaching toward an unfinished blank region. One shallow lower cubby contains a single roll. No vertical board, no lamp, no telescope, no extra clutter. The distinctive inclined silhouette must read from the side.
```

**05-RouteCouncil**

```text
POSSIBLE TABLE II AFTER LIORA'S RESCUE: low octagonal round-feeling camp map table, one visibly thick eight-sided walnut deck atop a compact central timber pedestal with three large broad stabilizing buttresses reaching the floor. Strong and simple symmetry. On its deck a large single parchment shape shows a junction of dark paths and just three broad muted wooden route markers on the map. A closed small field ledger at the back is optional. There is generous open access around the tabletop, as if the hero and Liora can compare notes together. No banquet table clutter, no candles, no round magical sigil, no gold. Emphasize the octagonal top, sturdy central stand and wide pale map.
```

</details>
