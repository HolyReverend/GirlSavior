# Стены Бездны — «Глубокая кладка»

[«Глубокая кладка»](01-DeepMasonry-v1.png) принята как базовая идея для обычных залов Бездны. Её узнаваемые формы — крупные тёмные блоки, тяжёлые столбы, полуциркульные арки и массивные своды. За внешними границами зала остаётся чернота. [Мир игры](../../../../Docs/GameDesign/ConceptDesign.md#мир) · [Комнаты Бездны](../../../../Docs/GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md) · [Основная тема и обстановка залов](../../../../Docs/GameDesign/Mechanics/Expeditions/Interiors/Abyss.md)

Четыре принятых примера показывают, как в отдельных участках Бездна воспроизводит знакомую архитектуру, не понимая назначения её деталей. Камень цел. Нелогичность видна по тому, как соединяются блоки, ниши, скамьи и фрагменты резного пояса. Скамья и арки напоминают место ожидания и перехода, хотя в нём пусто и части обстановки невозможно использовать. В каждом варианте остаётся один читаемый проход. Его отличают порог, глубина и продолжение пола.

| Вариант | Что происходит с базовой кладкой |
| --- | --- |
| [Арки внутри арки](11-NestedBlindArches-v1.png) | В одной глухой нише повторяются уменьшенные арки на разных высотах. Под самой маленькой появилась скамейка, до которой с пола не добраться. От резного пояса остался увеличенный зигзаг на задней стенке ниши. |
| [Кладка поворачивает вверх](12-BentStoneCourses-v1.png) | Горизонтальные ряды загибаются на четверть оборота и становятся вертикальными. По пути один ряд перекрывает нижнюю часть ниши. Квадрат и обрывок полосы сидят поверх швов. |
| [Скамья уходит в стену](13-BenchUpTheWall-v1.png) | Каменное сиденье плавно поворачивает вверх, а опоры продолжаются на вертикальном участке. Фрагмент пояса пересекает нишу по диагонали. Отдельные квадраты и треугольники разбросаны вокруг. |
| [Перевёрнутый пролёт](14-InvertedWallBay-v1.png) | Глухая арка повёрнута дугой вниз. Над ней закрепилась перевёрнутая скамья. Между ними проходит короткий фрагмент орнамента, а одиночный ромб оказался у пола. |

Для будущих модулей сохранять ясный силуэт настоящего входа. На проверке с базовым Факелом смотреть, замечает ли игрок странность и продолжает ли понимать доступный маршрут. Изолированные шевроны в боковом рельефе легко принять за указатели. В варианте с изгибом их заменили фрагментами без направления. [Проверка художественного стиля](../../../../Docs/OpenItems/GS-009-ArtDirection.md) · [Свет у стен и проёмов](../../../../Docs/GameDesign/Mechanics/Lighting/Lighting.md#стены-препятствия-и-высота)

## Референсы и генерация

Встроенный ImageGen использовал [утверждённую базовую кладку](01-DeepMasonry-v1.png) для всех новых вариаций. [Архив сравнения стен и кладки](../../../Archive/Visions/Abyss/Walls/PromptsAndReferences.md)

<details>
<summary>Промпты ImageGen</summary>

Каждое изображение использовало общий промпт и соответствующее дополнение.

```text
Create one tightly art-directed original GirlSavior chibi Abyss wall variation by editing this approved baseline 'Deep Masonry' image. Keep the specific core visual kit of the image: heavy charcoal-plum ashlar stones of broadly the same size, square stone piers and short impost blocks, massive semicircular stone arches of radial wedges, low plinth, huge dark underground vault ribs falling away into pure black, old flat gray flagstone floor in the amber pool from the same small handheld faceted Torch. Same high three-quarter view and framing, same quiet full body chibi hero at lower left for scale, and same real unobstructed dark central open passage at floor height, with floor continuing behind the threshold. Give the player one clear real route. Same light and neutral architecture, no hero-world-specific metal or color, no changed character. Change the main wall surface and blind niches in a SPECIFIC impossible way described below. Clearly this place was never built by a person: it looks as though an inhuman space has materialized an incomplete imitation of familiar dressed stones, passage halls and places for waiting. It is not a natural cavern, and not a ruin damaged by an earthquake or conflict: stone surfaces are solid and intact away from subtle age. Show one instantly legible major architectural inconsistency rather than filling the room with random debris. Faintly liminal, quiet, empty, as if somewhere people should wait even though there is no reason to wait there. Keep some original shapes intact for contrast. The same small geometric ornament samples from the baseline (shallow triangles, chevrons, notched squares) have been attached in absurd places specified below, without a coherent symbolic system, purpose or proper fit; low-relief dark stone, never glowing. They look like the place copied motifs without knowing what they were for. Architecture and anomalous geometry as the focus. Chibi low-to-mid-poly environment forms, broad bevels and lightly painted textures with bit of concept fill so stone readable beyond torch. One single landscape illustration, no labels, callouts, diagrams, UI, black bars, no sparks, purple rift, magic effects, red veins, moss, roots, faces, corpses, props from named cultures, visible skies, combat, or monsters.
```

**11-NestedBlindArches-v1**

```text
NESTED BLIND ARCHES. At right of the normal central real passage, make ONE strong side-wall composition: three unequal-size semicircular blind arches of the same original stone design repeat into a progressively narrower and strongly offset recess. Visible high common sill and unmistakable solid masonry at the rear of the smallest arch. Each repeat gets smaller and jumps sideways and slightly upward; they physically terminate in one shallow impossible pocket of solid stone. An empty stone waiting bench is needlessly aligned to the tiniest high blind arch, beside and below it. An oversized sample of the original chevron frieze passes across the low inner face of one arch and ends mid-chevron on a flat back stone. One tiny lone square glued to the top of a voussoir. Keep big wall blocks, no glowing doorway.
```

**12-BentStoneCourses-v1**

```text
BENT ASHLAR COURSES. At right side of the main unchanged passage show the original normal horizontal rows of distinct rectangular dark ashlar physically arc upward across the wall, their individual rectangular stones gradually rotate, so three continuous rows undergo a clean 90-degree turn and go VERTICAL at the corner like a ribbon never possible for a masonry bond. This is a clearly legible broad quarter-circle fold in otherwise SOLID flat built-looking wall, not a spiralling portal, hole, rubble, nature, or whole-room distortion. At the curve there is a small regular raised thin blind arch with a dark stone back exactly where a normal arch would be useless; a quiet empty bench left of the real door. Three little disconnected loose chevron relief stones are attached sideways across the curved rows and disregard the block edges. The large sweep of continuous courses is primary.
```

**13-BenchUpTheWall-v1**

```text
WAITING BENCH RUNS UP THE WALL. Next to the preserved normal true open arch, show the wall under one clearly shallow blind niche containing an unmistakably familiar short empty stone waiting bench with broad seat and two stumpy supports. Then at its right end the exact same stone bench continues smoothly through one impossible right-angle turn, from horizontal seat at sensible height into a vertical seat-height-width strip climbing UP the same wall. The two stone legs also continue as corresponding stone brackets on the wall section, clearly an impossible continuation of the bench and not a staircase. Make the joined elbow and the extended vertical branch legible from our view. In this bay retain original square masonry. Directly across the raised seat edge and into the surrounding wall, put a broken original angular frieze across horizontal and vertical surfaces in differing directions, as if stuck on at random. The real arch remains calm and unmistakable. The strange bent bench must read as recognizable seating for an empty waiting area now in an impossible arrangement.
```

**14-InvertedWallBay-v1**

```text
INVERTED WALL BAY. At right of the untouched normal open floor passage, above eye level, a single clearly upside-down copy of the stone alcove and its stubby waiting bench has emerged as a strongly legible physically inverted architectural patch, built into the same flat solid masonry. Show a true upside-down U shape there with the arch's curved bowl at the BOTTOM, straight ends pointing UP, and behind it an unmistakable solid stone back, separated from floor by intact normal courses. A recognizable inverted mini stone bench above it has thick seat slab beneath its two legs, both leg feet pointing up and physically attached to the wall at their ends. Gravity anomaly by construction, no detached floating object. One band of triangles crosses the inverted feature upside-down, with one abruptly rotated square inset at floor-level in a random stone. One small normal empty niche left for comparison. Dark stone, no shining new markers, unobstructed actual passage.
```

### Точечные правки

**12-BentStoneCourses-v1**

```text
Edit exactly this original fantasy stone interior concept. Change only the three isolated raised arrowhead-like chevron medallions on the RIGHT bent ashlar masonry. They look like directional arrows, so remove all three completely. Replace them with two small NON-directional misapplied stone ornaments: one tilted square frame straddling a seam at midheight and one tiny horizontal twin-bar fragment misplaced at the base of the curved rows. Preserve the 90-degree curved courses, blind alcove, small hero, central actual arch, angle, shadows and every other unchanged visual. No arrows. Single scene.
```

</details>
