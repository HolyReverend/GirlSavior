# Мастерская Иды — уровни I–V

**Основной утверждённый референс — [верстак из станины](Level-I-v1.png).** Грубые доски притянуты железными полосами к литому корпусу сломанной машины. Арочный просвет под столешницей, крупная боковая шестерня и тиски на правом углу задают силуэт. Столешница примерно на уровне пояса чиби-героя, а ближний край свободен для подхода.

Мастерская доступна с начала игры. Ида после спасения обустраивает её и разбирает механизмы из Бездны. Стенд уровня II соответствует предусмотренному в ГД сравнению оружия. III–V показывают варианты дальнейшего развития внешнего вида. [Роль Мастерской](../../../../Docs/GameDesign/Mechanics/Camp/CampHub.md#мастерская) · [Набор построек](../../../../Docs/GameDesign/Mechanics/Camp/ShelterDevelopment.md#набор-построек) · [Визуальный код Иды](../../../../Docs/GameDesign/Mechanics/Heroines/Ida/Ida.md)

| Уровень | Что меняется |
| --- | --- |
| [I — Верстак из станины](Level-I-v1.png) | Доски, тиски, боковая шестерня и янтарная вставка в исходном литом корпусе. |
| [II — Стенд сравнения](Level-II-v1.png) | Вдоль заднего края появляется короткая направляющая с двумя подвижными опорами и измерительной рамкой. |
| [III — Стенд с ручным приводом](Level-III-v1.png) | Справа появляются маховик и стрелочный прибор. Открытая тяга связывает верхний узел с боковой шестернёй станины. |
| [IV — Верстак с оптикой](Level-IV-v1.png) | Лупа на шарнирах выдвигается над задней частью столешницы. Крупный циферблат и медная трубка дополняют боковой механизм. |
| [V — Рунная станция](Level-V-v1.png) | По задней балке перемещаются две головки. Лупа остаётся на шарнирах. Справа собраны два прибора, короткие трубки и янтарный кристалл в оправе. |

Для low–mid-poly модели можно переиспользовать литую станину, доски и тиски. Добавленные узлы закреплены справа и сзади, поэтому арочный просвет и рабочая поверхность остаются видны на всех листах. Фактуру, шкалы приборов и мелкие следы износа можно передать текстурами. При блокинге предстоит проверить отличия соседних уровней и подход к Мастерской с игровой камеры. [Бюджет ассетов](../../../../Docs/GameDesign/ArtAndPerformance/AssetBudget.md) · [Камера](../../../../Docs/GameDesign/Mechanics/Player/GameCamera.md)

## Референсы и генерация

Встроенный ImageGen использовал утверждённое изображение уровня I как основу для всех улучшений. На исходных вариантах визуальный язык взят из [обжитого Лагеря](../AbyssCamp-Chibi-v1.png), [чиби-листа Иды](../../../Characters/Heroines/Ida/Ida-Chibi-v1.png) и [чиби-листа героя](../../../Characters/MainHero-Chibi-v1.png). [Архив первоначального сравнения](../../../Archive/Visions/Camp/Workshop/README.md)

<details>
<summary>Промпты ImageGen для уровней II–V</summary>

Каждое изображение использовало общий промпт и дополнение для своего уровня.

```text
Draw one upgrade concept by precisely editing this approved GirlSavior chibi steampunk tinker's bench. Maintain the exact dark-haired chibi protagonist on the left in the same stance with his hand resting at the near-left edge, same full-body scale, same viewpoint and 3:2 landscape crop, same floor stones/background, warm reflected campfire light and dark shadows. Keep the same weathered thick wooden worktop at the chibi waist, short iron bands on it, the same massive dark cast-iron salvaged machine base with its deep horseshoe arch and clear open void beneath the bench, its front feet, small inset amber crystal, and the same large exposed gear physically attached at the right side. Keep the clear near-left working edge and empty floor in front. Changes are credible add-on stylized shapes made by the engineer Ida from found machine parts and her own world's rune-steampunk iron and matte riveted brass. Keep the old base, visible wood and its wear, not polished or replaced with a cabinet. The station becomes progressively more technologically integrated in the way described. Use squat low-mid-poly volumes, large sturdy silhouettes, sparse chunky components, beautiful textured dark matte iron and selective aged brass edges. All added pieces cluster away from the character at the rear or to the right of the worktop. Leave a broad area of wood open for actual work. Keep all in frame. A quiet in-world repair and inspection station, no text, insets, UI, factory, spinning motion, flames or steam clouds. One single beautifully painted game concept.
```

**Level-II-v1**

```text
LEVEL II, the first and most modest improvement. Precisely preserve the old open-jaw vise on the right, and add ONE short rear brass-edged measurement rail with two low identical small dark sliding rests, one straight gauge bridge crossing over their centre line at the back, and one tiny knurled brass adjustment knob on its right end. It reads as a simple paired comparison stand. Rest size is small enough to leave the front half of the wood top fully clear. No pipes, no overhead arm and no lamps at this level. A single chunky wrench rests in the far corner. Keep wood the dominant surface; barely changed silhouette, first sign of Ida's reclaimed instrumentation.
```

**Level-III-v1**

```text
LEVEL III, a gear-driven measuring station. Retain the narrow measurement rail at the rear with two rests and strengthen its far-right end with a short upright dark iron bracket that supports a tiny brass needle dial and a small gear rack. Add exactly one short exposed mechanical link on exterior right side from the big original gear to the new adjustment assembly atop the right-rear corner. Gears are large and sparse, no veil of tiny teeth. Keep an existing squat iron vise adjacent to the assembly. Amber power inset remains small and low. This reads as one coherent hand-cranked mechanical addition. Most of the wood top and the under-bench horseshoe opening are clear, and no overhead arm yet.
```

**Level-IV-v1**

```text
LEVEL IV, articulated precision bench. Retain the rear paired measuring rail and the old vise at right. Near the rail add one distinctive low jointed iron arm on a brass pivot, attached to the right-rear edge, reaching a little toward the rear centre of the bench. It ends in one large brass-rimmed inspection lens, with clear glass and visible pivot. Mounted on the same upright is one larger circular brass needle gauge. One simple thick bent tarnished copper line ties the gauge block and enclosed amber crystal socket to the old base above the right gear, clearly anchored at both ends. Make the arm clearly visible and legible but lower than the hero's head. Keep this arm, one gauge and one line as the defining progression. Preserve the open arch, old wood and broad flat clear approach side.
```

**Level-V-v1**

```text
LEVEL V, integrated rune-steampunk precision workstation, still clearly the original bench. Give it a modest low steel gantry across the far rear edge with two little tool heads sharing one bronze slide, with the original twin calibration rests below. The right end joins one articulated magnifying arm with actual readable circular brass rim and clear lens. On that same right flank group TWO bold brass needle instruments of different sizes, a small amber faceted crystal seated in a thick riveted cage, and at most two short bent copper lines with visible end fittings tied to one small side transmission above the original giant exposed gear. One short precision vise remains on the right, at the end of the rail. Wide central/front wood space (approximately half the surface) still empty, with the old iron straps and U-shaped front arch fully visible. Tidy engineered grouping shows the highest tier without unrelated objects. A warm glow confined to the caged crystal, quiet dark iron vs worn gold brass palette, coarse faceted chibi-style modules with a clear outline. Do not cover the original wood top, never fill the old opening or hide the hero.
```

### Точечные правки

**Level-II-v1**

```text
Make exactly one correction to this approved chibi workshop concept illustration. The loose spanner, near the hero's head on the left behind the bench, currently looks like a floating wrench. Completely remove this one spanner from the dark area behind the bench, and place the same spanner flat on the visible wood surface to the left of the existing brass twin calibration assembly. Its entire outline must lie on wooden planks, with a tiny contact shadow on the wood. If space is tight, omit the spanner entirely. Keep the hero, chibi proportions, entire bench, original right-side vise, twin short rests and rail, metal arch, gear, color, shadows and camera pixel-close. Keep the rest of the table clear. No new props or labeling.
```

**Level-IV-v1**

```text
Make one small continuity correction to this GirlSavior chibi workshop IV concept edit target (image 1). Image 2 is the prior III level and only shows the attachment of the original side transmission. Restore the big dark iron side connecting rod on the OUTSIDE of the right side of the bench from centre of the original large low gear to the raised pivot beside the existing vise, as shown in image 2. Use a single sturdy dark bar with bronze round end pivots so it is clearly anchored and visibly separate from the existing curved copper line. Keep the measuring dial, lens on its articulated arm, amber inset and bent copper line, the cast iron arch, chibi hero, wood, pose and lighting of image 1 exactly the same. No extra gauges, no new tools, no other changes. Show a single full illustration.
```

</details>
