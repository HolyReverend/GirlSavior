# Стол экспедиций из походного ящика

**Основной референс — [Стол I](03-FieldChest-v1.png).** Это утверждённый чиби-облик стартового Стола. На плоской крышке походного ящика лежат бордовая ткань и карта. На передней стенке видны защёлка и тёмные железные накладки. Герой на всех листах показывает высоту столешницы и сторону подхода.

Герой выбирает за Столом вылазку, оружие и поддержку, а также открывает список построек. После спасения Лиора собирает карту Бездны по заметкам и ориентирам. Стол II готовит доступ к разведке, в которой ещё нужно вынести карту. III–V показывают возможное развитие облика. Их игровые условия и эффекты предстоит определить. [Подготовка вылазки](../../../../Docs/GameDesign/Mechanics/Camp/ExpeditionBoard.md) · [Роль Лиоры](../../../../Docs/GameDesign/Mechanics/Camp/CampHub.md#роли-героинь) · [Постройки](../../../../Docs/GameDesign/Mechanics/Camp/ShelterDevelopment.md)

| Уровень | Что меняется |
| --- | --- |
| [I — Походный ящик](03-FieldChest-v1.png) | Утверждённый вариант. Первая схема комнат и один свиток. Два груза держат карту на ткани. |
| [II — Первые разведданные](Level-II-v1.png) | Сзади прикреплена низкая планка под два свитка. Карта получает новые комнаты и пунктир к неизвестному участку. У края лежат карандаш, книжка с одной закладкой и забытая кружка. |
| [III — Стол картографа](Level-III-v1.png) | К планке добавлен лоток для свитков. На карте появляются знаки ориентиров и штриховка. Рядом с книжкой и цветными вкладками лежат линейка, лупа, чернильница и оставленная перчатка. |
| [IV — Карта нескольких районов](Level-IV-v1.png) | Полка на петлях освобождает край столешницы. Свитки разложены по двум местам. Карта охватывает несколько групп комнат, а рядом с раскрытой книжкой с пометками стоит свеча. |
| [V — Архив маршрутов](Level-V-v1.png) | Двухъярусный боковой держатель собирает свитки. На карте больше развилок, знаков и контуров, в толстой книжке больше закладок и вложенных листков. Свеча, кружка, лупа и линейка собраны у дальнего края. Середина занята одной большой картой, ближний край доступен герою. |

Для low–mid-poly модели можно переиспользовать корпус, ножки и защёлку на всех уровнях. Геометрией передаются планка, полка, держатель и крупный реквизит. Линии карты, зарубки, швы и мелкие пометки передаются текстурами. При проверке блокинга нужно увидеть карту и место подхода рядом с Мастерской с точки возвращения героя. [Игровая камера](../../../../Docs/GameDesign/Mechanics/Player/GameCamera.md) · [Бюджет ассетов](../../../../Docs/GameDesign/ArtAndPerformance/AssetBudget.md)

## Референсы и генерация

Уровень I создан во встроенном ImageGen по утверждённым видам [стартового](../AbyssCamp-Starting-Chibi-v1.png) и [обжитого Лагеря](../AbyssCamp-Chibi-v1.png) и [чиби-листу героя](../../../Characters/MainHero-Chibi-v1.png). Уровни II–V сделаны там же на основе изображения I. [Архив первоначального сравнения](../../../Archive/Visions/Camp/ExpeditionTable/PromptsAndReferences.md)

<details>
<summary>Промпты ImageGen для уровней II–V</summary>

Каждое изображение использовало общий промпт и соответствующее дополнение.

```text
Edit the attached approved level I GirlSavior chibi expedition table illustration into the next visual state described below, as if a game artist had layered carefully planned add-on meshes over the same base asset. This is a conservative edit of a source concept, not a new composition. Use the same landscape 3:2 crop, camera, scale, perspective, full-body chibi protagonist on the left in the same pose, warm amber campfire bounce, charcoal-purple shadows and worn flagstones. Preserve the exact large recognizable rectangular closed wooden travel chest used as a waist-high table, original front planks, central iron latch still completely visible, dark iron corner bands, short block feet, burgundy cloth under one dominant pale parchment, hero's clear near-left working edge and hands. Preserve a clear outline, colors and light like the input. All construction additions must visibly bolt or attach to the same chest or replace tabletop accessories; preserve the base volume and never turn it into a desk, shrine, overturned chest or elaborate machine. Preserve negative space. To make comparison easy never move or enlarge the asset or character. The map is the first thing the viewer sees, has coherent hand-drawn floorplan rooms joined by trails, and gets denser only as described below, with no printed labels, lettering or fake typography. A single main map stays fully readable, its shape and paths visible; keep the near-left quarter of the working area free, put objects only in a grouped strip on the rear and right edges or in integrated low storage. Distinct simple chunky shapes readable at game distance, low-to-mid-poly geometry with broad bevels and brush-painted material texture, no microdetail relying on geometry. One precise concept plate, no titles, no diagrams, no borders or graphic overlays, no UI, no montage.
```

**Level-II-v1**

```text
LEVEL II, first survey upgrade after Liora's rescue. Add exactly one short low reinforced wooden map rail with two simple bronze clamps across part of the rear edge, secured to the existing chest. The rest of the chest and full width of its red cloth stay like the source. Keep a working tan map with a few new connected boxes and one dotted branch toward a blank region, modestly more complete than the source. Put two distinct small rolls side by side in the low rail cradle on the far right. Near them place a small closed leather notebook with one obvious pale page tab and a graphite pencil or charcoal stick; leave a worn tin cup at the far back as if someone forgot it. Make this intermediate modestly upgraded and spare. No candle or magnifying glass in this tier.
```

**Level-III-v1**

```text
LEVEL III, a used survey station. Keep the rear map rail and bronze clamps from the first improvement, and extend one end of the rail into a single compact horizontal wooden rack, a low narrow unit attached along the rear-right edge of the lid with three rolled parchments distinguishable by their circular ends. Leave the front latch completely clear. Main map has several connected rooms, two branching paths, a dotted uncertain spur, and a few topographic hatching marks and simple survey crosses. A closed leather notebook with three visible colored paper tabs and one pale tucked note is at the far right. Put a chunky bronze-rimmed handheld magnifying glass with an actual round lens and short handle, a stubby inkwell and short straightedge together in a tight group next to the notebook. A single worn folded glove sits behind the surveying tools. All accessories are small relative to the map. No burning candle yet.
```

**Level-IV-v1**

```text
LEVEL IV, a proper cartography workspace adapted to longer sessions. Keep the low brass-clamped map rail. Place a short shallow open fold-out wooden sorting shelf visibly hinged to the OUTER far-right side, at or just below the tabletop, supported by one simple diagonal brace; it must not change the main chest footprint much. Sort four rolls into two very low groups, most in the shelf or rear cradle. A larger connected handwritten room-and-path map with additional spur routes, two graphic groups of rooms, junction marks, edge hatching and one small inset outline, without legible words. Keep half the original burgundy cloth border visible. An open squat leather field notebook with several clearly visible irregular colored edge tabs and small tucked note slips is at the back right next to the magnifier, short ruler and a forgotten plain cup. One short lit candle on a small dark saucer is at the far back, a very small warm accent. Keep middle and near edge uncluttered.
```

**Level-V-v1**

```text
LEVEL V, a well-organized expedition archive still recognizably the same original travel chest. The chest's original centered front latch, dark iron corner straps, block feet, and low burgundy-lined body remain prominent. Extend the earlier far-right sorting shelf into a shallow rectangular 2-compartment roll organizer, attached to the right-back side of the chest under the lid edge, open at the outer side with five rolled map ends neatly visible; no large cabinet or tall parts. Add a low reinforced map rail with two bronze clips at the rear edge. The tabletop holds the largest single pale map, a rich coherent multi-region network with clear primary routes and smaller branch routes, several room clusters, survey crosses, contour hatching, and one reserved blank sliver. Keep its silhouette, value and thick major route lines clear. The thick leather field notebook at back right is visibly denser, with multicolored tabs along its edges and a few tucked handwritten slips. Store or group the chunky handheld magnifying glass, short ruler and graphite neatly alongside the book. One short candle on a saucer just behind the notebook, and one small forgotten tin cup on the side shelf. All tools live in one tidy peripheral group while most of the lid is the clear map. Level V conveys increased capability through efficient storage, a thicker indexed notebook and a richer map instead of coverage with props.
```

</details>
