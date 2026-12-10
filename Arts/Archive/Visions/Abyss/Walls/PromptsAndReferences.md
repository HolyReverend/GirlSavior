# Стены Бездны — пять вариантов


Архив сравнения. Базовой идеей выбрана «Глубокая кладка». [Актуальный референс и варианты](../../../../Visions/Abyss/Walls/PromptsAndReferences.md)

[Пять дополнительных вариантов базовой кладки](BasicMasonry.md) развивают «Глубокую кладку» для обычных залов Бездны.

Эскизы показывают варианты оформления стен и арок в уже спроектированных комнатах. Тяжёлая кладка, своды и тёплый свет Факела связывают варианты. Материал, орнамент и оставленные вещи показывают прежнее назначение места или связь с одним из миров. [Мир игры](../../../../../Docs/GameDesign/ConceptDesign.md#мир) · [Комнаты Бездны](../../../../../Docs/GameDesign/Mechanics/Expeditions/AbyssRoomDesign.md)

На каждом листе виден глубокий проход с полом за порогом и глухая ниша с поднятым подоконником и сплошной задней стенкой. Чиби-герой показывает масштаб. Свет на листах помогает рассмотреть кладку и рельеф. В игре их предстоит сверить с базовым Факелом.

| Вариант | Стены и арки | Орнамент и следы прошлого |
| --- | --- | --- |
| [1. Глубокая кладка](../../../../Visions/Abyss/Walls/01-DeepMasonry-v1.png) | Крупные тёмные блоки, тяжёлые столбы и высокая полуциркульная арка. | Утопленный пояс из углов и квадратов. Каменная скамья у ниши напоминает о месте ожидания. |
| [2. Грозовой причал](02-StormMooring-v1.png) | Горизонтальные плиты, низкая широкая дуга и каменные тумбы. | Рельеф парящих островов и волн, швартовочные кольца, канат и вода у стены отсылают к миру Лиоры. |
| [3. Зал рунного двигателя](03-RuneEngine-v1.png) | Тёмная кладка с железными накладками. Многогранная арка и глухая ниша за клёпаной панелью. | Латунные дорожки и зубчатый диск напоминают о рунных машинах Иды. По краям простенка видны части большого колеса, а под ними осталась полка с инструментами. |
| [4. Караванная стоянка](04-CaravanAntechamber-v1.png) | Тёплый камень, терракотовые вставки и глухая ниша с приподнятой скамьёй. | Ромбовый пояс и замкнутый знак храмовой печати из мира Сайры. У ниши оставлен кувшин, по краю скамьи сыплется песок. |
| [5. Стык кладок](05-JoinedMasonry-v1.png) | Одна проходная арка собрана из тёмной и светлой кладки с разными опорами. В глухой нише видна дуга незавершённой арки. | Зубчатый пояс меняет высоту на стыке. Разные половины смотрятся так, будто комнаты соединились уже внутри Бездны. |

Для low–mid-poly модели отдельным объёмом остаются стены, проёмы, пилястры и крупные накладки. Плоские орнаменты, потёртости и мелкие сколы можно передать текстурами. При сборке предстоит проверить с игровой камеры, различимы ли проход и ниша с базовым Факелом и сохраняется ли свободный подход. Мотивы на листах опираются на известные миры. История происхождения Бездны остаётся открытой. [Свет у стен и проёмов](../../../../../Docs/GameDesign/Mechanics/Lighting/Lighting.md#стены-препятствия-и-высота) · [Открытые вопросы о Бездне](../../../../../Docs/OpenItems/GS-002-AbyssAndShelterLore.md)

## Референсы и генерация

Встроенный ImageGen использовал [кадр первого входа с базовым Факелом](../../../../Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png) на всех листах. Второй референс задавал архитектурный мотив. [Крупная кладка и своды](../../../../Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-v1.png) · [Грозовой причал](../../../../Visions/Abyss/Rooms/AbyssRoom-Liora-StormMooring-v2.png) · [Зал рунного двигателя](../../../../Visions/Abyss/Rooms/AbyssRoom-Ida-RuneEngine-v2.png) · [Караванная стоянка](../../../../Visions/Abyss/Rooms/AbyssRoom-Saira-CaravanAntechamber-v2.png)

<details>
<summary>Промпты ImageGen</summary>

Каждое изображение использовало общий промпт и дополнение.

```text
Create one original GirlSavior Abyss interior WALL and ARCHITECTURE concept plate. Image 1 is the approved first playable-looking chibi abyss reference for black exterior void, golden handheld faceted crystal Torch, hero silhouette, rough dark stone and controlled local light. Image 2 is a project reference for this study's architecture, not a scene to copy. Create one large close partial-room cutaway diorama: 3:2 landscape, three-quarter isometric gaming angle down about 35 degrees and along the wall at about 45 degrees. Subject occupies most of width, and most details are visible. A thick tall back wall segment turns a corner into a short side return. Show the top thickness only at the cutaway ends; use lingering shadows of vaulted ribs above to convey a deep indoor underground hall. The exterior beyond is seamless black, no landscape or sky. Use the same architecture layout in all variations: one actual wide and tall open arch in the main wall with inner jambs and clear traversable threshold, a sliver of receding stone floor then deep darkness inside; one blind low arched niche to its left or right with a solid recessed back and a raised sill; one large patch of solid uninterrupted wall visibly showing the masonry and its ornament. The open arch reads first. Use a single small fully clothed dark-haired male chibi hero with dark charcoal hoodie, satchel and golden held diamond Torch at lower left for scale, seen three-quarter back looking to the door; he holds no other object. Arch roughly 2.5–3 times his height, wall clearly taller. Leave an open floor approach with distinct wide flagstones and no debris mid-route. The unique non-emissive ornament is readable from the gameplay angle and catches raking warm light on only a few close edges. Use slight indirect fill so one can read the entire concept, slightly brighter than gameplay reference, but keep #000-like exterior and strong gold-brown vs charcoal plum, cold grey contrast. Hand-painted stylized stone with dark fantasy anime diorama realism, broad beveled low-mid-poly solids, selective small detail, not ornate realism. Ornament must feel like the specific everyday use of the room and not an active signal. No letters, labels, UI, collage, frame, captions, glowing runes, spell effects, mobs, doors made of light, extra characters, clouds, foliage or obvious real-world cultural reference. One unified view only.
```

**01-DeepMasonry-v1**

```text
GENERAL ABYSS STONE. Heavy soot-grey large offset ashlar courses, wide squat square pillars and coarse bevels with missing corners. Near center a massive plain round arch of large visibly wedge-cut stones with a simple impost block and a black vaulted passage behind. Raised blind round arch beside it, with a sealed rough stone back. An understated non-emissive recess-carved frieze of alternating broad chevrons and notched squares wraps between pillars at waist-to-shoulder height above a projecting dark plinth. One continuous half rib of an overhead vault fades into black at top. An empty stone bench hugs the blind niche, small fallen block kept at the wall. A single subtle impossibility: the carved strip meets itself one block higher across a masonry joint beside the blind niche. Use broad regular blocks and plain geometry; no theatrical gate, gold or ethnic motif. This is general neutral Abyss wall kit.
```

**02-StormMooring-v1**

```text
STORM MOORING, a memory of the ports of Liora's flying islands. Dark slate coursed wall of wide uneven horizontal slabs, weathered almost salt-grey lower stones, thick projecting square mooring posts. A broad flattened segmental arch with smoothly dressed stone voussoirs and a dark passage. One tall blind side niche with a broad sill. Ornament: shallow carved silhouettes of layered floating islands, grouped under a restrained wave and rope line; muted patinated copper mounting plates, only two chunky mooring rings with one slack weathered rope AWAY FROM the open doorway. A shallow puddle against the side wall and one thin defiant short trail of water rising toward a mooring fitting against gravity, a quiet peripheral anomaly. Emphasize horizontal workmanlike slate distinct from ornament. No actual docks, ships, openings to outdoors, lightning, or glowing metal. The worn stone suggests where crews once waited and tied their lines.
```

**03-RuneEngine-v1**

```text
RUNE ENGINE HALL, a trace of Ida's early industrial world. Massive angular smoky basalt blocks interspersed with very few dark cast-iron corner plates and old riveted brass. True main opening is a thick polygonal arch of five to seven broad beveled segments, partly collar-clad in matte brown iron. Blind recessed maintenance niche with a raised sill and a bolted solid back panel. Ornament: a short inset strip of dark geometric engraved runic circuit paths with one round gear-tooth border, rubbed dull copper against stone, no glow and no lettering. Put two partly exposed halves of the same distinct giant dark toothed wheel on opposite edges of one intact solid section of wall, no shaft visible, as if the machine passes through solid stone. A single short shut-off copper joint and a tool shelf keep the original service purpose legible. Everything sparse and heavy, dark stone dominant, limited metal accents, no standing engine or massive visible pipe network.
```

**04-CaravanAntechamber-v1**

```text
CARAVAN ANTECHAMBER, traces of Saira's shelter and protective crafts. Thick warm dusty stone courses with a washed clay plinth and slightly sloped clay-red pilasters. One full faceted horseshoe-shaped open arch, its depth visible, lower inner stones gently warmed by the Torch and the further doorway black. Next to it a shallow blind recess, simple matching arched outline with solid terracotta plaster and continuous high bench. One broad shallow relief band of interlocked diamonds, stepped angles and one closed shield-like abstract temple seal carved along solid wall face, faded ochre and iron oxide, never radiant. Simple chipped clay jug near niche and a fine spill of sand with a short horizontal edge improbably poised just above the alcove sill. No literal real culture, no outdoor view, no precious stone or palace glamour; this is a lonely mundane rest stop reassembled underground.
```

**05-JoinedMasonry-v1**

```text
SPLICE BETWEEN WORLDS, an architectural inconsistency of the Abyss, not a separate culture. A dark grey rough ashlar left piers wall and warmer weathered pale large-block right wall meet abruptly through the same thick functional arch. Its left jamb is simple round stacked dark grey stone and right jamb consists of stepped pale blocks, the two halves meeting exactly and narrowing into one clear believable traversable interior. A smaller blocked blind arch sits to the side, in which a fragment of a second arch is embedded higher in the stones, incomplete, stone backed and clearly not walkable. Ornament: one broken line of dark notched-square frieze punctuated by two displaced pale diamond relief blocks, two visual traditions without any sign of a definitive origin. Show a short wall return where the carved band seems to continue across a join one course higher, a precisely visible offset on a full-mass solid wall. Keep the floor and real threshold flat, normal, simple and readable. No floating architectural chunks, split screen, rifts, glowing fissures or portal in the opening. The unusual material join is the feature.
```

</details>

## Стена без опоры

[Эскиз](15-IntersectingWallPlanes-v1.png) перенесён в архив при выборе четырёх примеров для отдельных участков. Общий промпт и базовое изображение сохранены в [актуальной подборке](../../../../Visions/Abyss/Walls/PromptsAndReferences.md).

<details>
<summary>Дополнение к промпту и точечная правка</summary>

```text
INTERSECTING WALL PLANES. Main real arch stays fully unobstructed at center; to its right plainly show an impossible standing 90-degree junction made out of TWO pieces of same ashlar wall. One stout full-height shallow wall fin at a right angle to the main wall physically penetrates it: alternate complete rows of the two perpendicular faces visibly pass through one another at the edge, with intact block surfaces, like two alignments forced to share the same exact place. Geometric large volumes, highlight contact side to read angle. A once-ordinary shallow blind waiting alcove with raised sill and stone backing is sliced in half by the second wall; its other half repeats one course higher on the perpendicular face. A misplaced frieze of chevrons and square trim bridges the angle at incompatible heights, one piece sideways and half-embedded in a block. One truncated stone seating ledge stuck to far side but facing straight into the thick wall. No broken brick rubble or holes, the unnatural intact intersection is the central feature.
```

```text
Editing this original dark chibi dungeon illustration, keep the same main large working doorway at center, dark slate stacked stone, entire left half including chibi hero and Torch, and same composition. Replace only the wall structure to the RIGHT of the main doorway. Make this portion visibly spatially impossible instead of a normal wall corner. The back wall there continues unbroken horizontally behind. Across only one horizontal band in its midheight, a stout perpendicular blade of solid dressed-stone wall juts sharply OUT of the back wall. It stays visibly fused at its back end but has NO supports or any wall section below it, and its bottom HANGS clearly far up in mid-air at the hero's shoulder level, with believable broad cast shadow and broad clear floor below. Contradict this gross shape with a neat tall arched STONE-BACKED blind alcove centered across the junction so only one half is intact flat, the other projects out in the solid fin and is cut off, its sill is sharply split. The horizontal ashlar joints on the main wall stay intact and visibly run beneath the hanging thick slab. One quiet carved angular stripe from the main wall breaks AT the join and restarts a block too high on the projecting face. Add just ONE small tilted square detail half set into the ashlar joint, visibly not symmetrical. No floating separate rubble, no magic glow, no open portal, no broken shards. The same familiar dressed rectangular blocks make it look like two solid buildings were pushed through each other. The resulting floating heavy wall segment is clearly impossible but physically fused with all large dark stones. Subtle ambient fill so whole relationship reads. Nothing changes in the real doorway or the other half of the image.
```

</details>
