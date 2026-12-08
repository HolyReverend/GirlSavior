# Костёр Лагеря — уровни I–V

**Основной утверждённый референс — [восьмигранный очаг в полу](Level-I-v1.png).** Костёр начинается с одного ряда каменных блоков вокруг тёмного гранёного артефакта. Пламя поднимается из чаши. Герой стоит у открытого подхода и показывает масштаб очага.

Костёр зажигается при резонансе артефакта с Факелом героя. Затем он горит сам, освещает и защищает площадку Лагеря. [ГД Костра](../../../../Docs/GameDesign/Mechanics/Camp/CampHub.md#костёр) · [Розжиг и постоянный свет](../../../../Docs/GameDesign/Mechanics/Lighting/CampfireLighting.md#костёр-в-лагере)

| Уровень | Каменный очаг | Артефакт |
| --- | --- | --- |
| [I — Очаг в полу](Level-I-v1.png) | Один низкий ряд блоков по восьмиграннику. | Цельный тёмный камень с тонкой янтарной жилой. |
| [II — Первые арки](Level-II-v1.png) | Под краем появляется тонкий цоколь, на внешних гранях — неглубокие арки. | Верхняя грань отделяется от основания тонким светящимся швом. |
| [III — Наклонная кладка](Level-III-v1.png) | Стенка становится выше, арочные ниши читаются по тени. | Тёмные пластины под разными углами обрамляют ядро. Свет виден между ними. |
| [IV — Разомкнутый артефакт](Level-IV-v1.png) | Арки повторяются на нескольких гранях наклонной стенки, восьмигранный край остаётся открытым. | Две раскрытые части охватывают ядро. В просвете висит отдельный гранёный осколок. |
| [V — Ступенчатый очаг](Level-V-v1.png) | Две ступени, наклонная кладка и крупные арочные ниши сближают облик с архивным вариантом 1. | Две угловатые рамы проходят одна сквозь другую. Светлое ядро и осколки висят в просветах. |

Уровни II–V показывают варианты будущих улучшений. Ступени и арки заимствуют форму из [архивного каменного очага](../../../Archive/Visions/Camp/Campfire/01-ArchedStoneHearth-v1.png). Восьмигранное основание, открытая чаша и свободный подход связывают серию с уровнем I. Цены, условия покупки и изменение площади защиты относятся к механике расширения Лагеря. [Будущее расширение](../../../../Docs/GameDesign/Mechanics/Camp/ShelterDevelopment.md#будущее-расширение-лагеря)

Для low–mid-poly модели объём задают крупные блоки, арочные ниши и отдельные части артефакта. Мелкие швы и сколы передаются текстурами. Свет усиливается прежде всего внутри артефакта, а пламя сохраняет тёплый цвет и примерно одну высоту. С игровой камеры предстоит сверить читаемость ядра за пламенем, различимость соседних уровней и свободный проход вокруг очага.

## Референсы и генерация

Встроенный ImageGen использовал утверждённый [уровень I](Level-I-v1.png) как основу каждого улучшения и [каменный очаг с арками](../../../Archive/Visions/Camp/Campfire/01-ArchedStoneHearth-v1.png) как референс кладки. [Стартовый Лагерь](../AbyssCamp-Starting-Chibi-v1.png) · [Чиби-герой](../../../Characters/MainHero-Chibi-v1.png) · [Архив первоначального сравнения](../../../Archive/Visions/Camp/Campfire/README.md)

<details>
<summary>Промпты ImageGen для уровней II–V</summary>

Каждое изображение использовало общий промпт и дополнение для своего уровня.

```text
Create one GirlSavior chibi Camp hearth upgrade concept by precisely editing IMAGE 1, the approved starting OCTAGONAL OPEN FLOOR HEARTH. IMAGE 2 is a secondary building reference for the arched reliefs and gradual thick stepped masonry only. Keep the actual character, stance, his amber faceted Torch, full-body clear silhouette on the left, flagstone floor, landscape 3:2 framing, dark brown-violet shadows, warm amber light and exact camera, position and scale of IMAGE 1. Keep the same eight-sided plan, clear eight-sided front silhouette and identical approximate footprint of the original hearth. Never square it off. Its stone rim is always low and open, no wall or tower, and the player's side remains accessible. Preserve the same central unwooded fire, same upward expressive warm amber flame, similar flame height, rare rising embers, restrained bloom and stable local illumination of the floor. Flame should begin behind the dark artifact geometry so the physical core reads clearly. Only make the artifact's own amber seams very gradually brighter; no colored aura, no visible protection boundary and no big lighting change. Large readable bevels, matte hand-painted stone, stylized low-mid-poly solids. Construction feels added to the same eight-sided obstacle, using the old rim as a visible base collar. Compare changes at small game scale through silhouette and big negative spaces. Strictly one natural seamless illustration, no diagram, text, levels label, HUD, extra scenery or objects.
```

**Level-II-v1**

```text
LEVEL II, the smallest visible upgrade. Keep the original eight big knee-low/shin-low blocks as the only full-height course and keep the original outer size. Reinforce the eight-sided perimeter with a thin chamfered matching stone foot course, only a shallow lip at the floor; on the front two broad stones cut a shallow single curved arch outline into each face, very subtle, no deep niches or elaborate pedestal. It must still be a floor hearth. In the center the SAME palm-to-head-sized dark facet of the artifact gains a distinct offset cap; horizontal hairline slice and a slim dark collar make two large volumes readable, with a tiny extra amber seam joining its original cracks. Keep its silhouette mostly compact and grounded. Flame and floor as the source.
```

**Level-III-v1**

```text
LEVEL III, a more substantial wall built around the same eight-sided foundation. Below the recognizable original upper rim add one lowest squat slightly tapered layer of dark stone, with real shallow arched blind recesses on the three faces nearest the camera, low arches at most half the new layer. A discreet broad eight-sided base lip at the floor. Chibi hero and exact same shot. Stone rim only as high as the hero's knee. The central fractured artifact now shows three clearly separated low dark beveled angular plates around the familiar faceted amber core: one offset collar, one diagonal split plate, one smaller inset shard in the gap. These geometries read physically strange but compact, with dark material and slightly brighter thin glowing amber seams, entirely inside the bowl; all parts touch or almost touch.
```

**Level-IV-v1**

```text
LEVEL IV, a low stepped octagonal masonry hearth with one clearly sloped middle wall, one continuous thin octagonal footing step and the original chunky upper coping rim, still readable as the same eight-sided hearth with edges from the original shot. Three to five bolder repeated recessed blind arches inset into the sloped wall, simple broad chunky shapes, wall at or just above hero knee but below waist. The central artifact now distinctly consists of angular overlapping dark lobes around the original gemstone: two offset polygonal open collars nested at oblique angles. One small shard sits unsupported within a narrow visible gap, held by magic. Compact black-metal and stone masses, engraved warm lines and slightly broader amber light inside the gaps. Give it a surprising asymmetry, clear gap silhouettes; do not make giant machinery. The base is visibly more like IMAGE 2 than the first two upgrades, but keep the eight sides.
```

**Level-V-v1**

```text
LEVEL V, the strongest tasteful blend of the two sources. The same unmistakable eight-sided plan and hearth opening, plus two low stepped footing bands, boldly sloped octagonal stone walls, a row of broad recessed blind arches around the visible faces and chunky original top coping. Still a squat chibi-sized hearth, its upper stone lip below hero waist; no square plan, no massive altar. Within it show a truly uncanny elaborate nested core with legibility: two dark open polygonal frames, one twisted diagonally through the void of the other, orbit-like at different angles, with just three solid sharply beveled facets at one end and two visibly suspended small shards on the opposite side. The familiar faceted amber heart is still clearly visible between them at center. Use beautiful negative space and asymmetry; no gears, circuitry, neon, beams, runes or floating external pieces. Brightest artifact seam of this series only by a subtle step, a narrow molten-amber seam and warmer pale gold central cut. Most surfaces still dark. Warm fire licks behind and around the core but does not hide it. All the strange geometry is concentrated inside the central basin and the scene retains the same inviting flame and calm exposure.
```

</details>
