# Чек-лист реализации механик

Состояние на 12 декабря 2026 года. Чек-лист учитывает принятые шаги 1–36. Указанные проверки относятся к конкретным картам и настройкам. Подробности игрового дизайна и проверок хранятся по ссылкам.

## Готово

Основное поведение реализовано и проверено в игре.

- [Перемещение персонажа](Mechanics/Player/CharacterMovement.md)
- [Прицеливание мышью](Mechanics/Player/CharacterAIM.md)
- [Следование камеры, кадрирование комнат и затухание переднего плана](Mechanics/Camera/Framing.md)
- [Бег, отдача, открытие сундуков, урон, низкое здоровье и сочетание эффектов](Mechanics/Camera/README.md) · [Проверка](../OpenItems/GS-045-CameraEffects.md)
- [Выбор, вынос и открытие оружия](Mechanics/Weapons/Weapons.md)
- [Главное меню, пауза и настройки](Mechanics/Interface/GameMenus.md)

На шаге 24 приняты новая игра и продолжение из главного меню, пауза и общие настройки. В Win64 проверены продолжение в Лагере, загрузка чекпоинта вылазки и возврат к сохранённой реплике новеллы. [Приёмка шага 24](../Technical/GameMenus/Verification.md#player-verdict)

## Требует доработки

В игре есть часть механики или её версия для тестов.

На двух оружейных вылазках проверены выбор задания у Стола, досрочный и финальный выходы, потеря находки при гибели и сохранение открытого оружия после перезапуска. Общие правила маршрутов, добычи, итогов и сохранений ещё требуют доработки.

- [Стрельба персонажа](Mechanics/Weapons/CharacterShootSystem.md)
- [Обратная связь при стрельбе](Mechanics/Weapons/ShotFeedback.md)
- [Безопасные комнаты и малые костры](Mechanics/Expeditions/SafeRooms.md)
- [Предупреждения об атаках и реакция героя](Mechanics/Encounters/EnemyAttackFeedback.md)
- [Рывок персонажа](Mechanics/Player/CharacterCharge.md)
- [Стартовый пистолет](Mechanics/Weapons/Pistol.md)
- [Дробовик](Mechanics/Weapons/Shotgun.md)
- [Автоматическая винтовка](Mechanics/Weapons/AssaultRifle.md)
- [Боевые комнаты](Mechanics/Encounters/CombatEncounters.md)
- [Типы обычных противников](Mechanics/Encounters/EnemyTypes.md)
- [Волны противников](Mechanics/Encounters/EnemyWaves.md)
- [Гибель врагов и героя](Mechanics/Encounters/DeathFeedback.md)
- [Планировки и подходы в комнатах экспедиций](Mechanics/Expeditions/ExpeditionLevelDesign.md)
- [Рост сложности в экспедиции](Mechanics/Expeditions/ExpeditionDifficulty.md)
- [Факел и его улучшение](Mechanics/Expeditions/Torch.md)
- [Интерфейс вылазки](Mechanics/Interface/ExpeditionHUD.md)
- [Лагерь и защита Костра](Mechanics/Camp/CampHub.md)
- [Прогулка и взаимодействие в лагере](Mechanics/Camp/CampInteraction.md)
- [Стол экспедиций и подготовка вылазки](Mechanics/Camp/ExpeditionBoard.md)
- [Типы экспедиций, выбор маршрута и открытие регионов](Mechanics/Expeditions/Expeditions.md)
- [Возвращение из экспедиции с добычей и потери при гибели](Mechanics/Expeditions/ExpeditionReturn.md)
- [Поддержка героинь и её улучшение](Mechanics/Heroines/HeroineSupport.md)
- [Сочетания героинь поддержки](Mechanics/Heroines/Heroines.md)
- [Лиора](Mechanics/Heroines/Liora/Liora.md) · [Статический след](Mechanics/Heroines/Liora/StaticTrace.md) · [Цепная молния](Mechanics/Heroines/Liora/ChainLightning.md)
- [Ида](Mechanics/Heroines/Ida/Ida.md) · [Разгон механизма](Mechanics/Heroines/Ida/MechanismOverdrive.md) · [Рунная турель](Mechanics/Heroines/Ida/RuneTurret.md)
- [Сайра](Mechanics/Heroines/Saira/Saira.md) · [Барьер путника](Mechanics/Heroines/Saira/TravelersBarrier.md) · [Печать хранительницы](Mechanics/Heroines/Saira/GuardianSeal.md)
- [Итоги вылазки](Mechanics/Interface/ExpeditionResults.md)
- [Сохранение и продолжение в лагере, вылазке и визуальной новелле](Mechanics/Progression/SaveProgress.md)

После перезапуска восстанавливаются данные кампании и непросмотренные итоги. В шаге 17 принято продолжение активной вылазки через Стол, а в шаге 24 — продолжение из главного меню, в том числе на сохранённой реплике новеллы. Часть состояний вылазки пока проверена автотестами и ждёт отдельного прогона после перезапуска, включая зарядку портала, цель поиска оружия и полученную, но не выбранную карту усиления. [Приёмка 17E](../Technical/ExpeditionCheckpoints/Acceptance.md#17e-integrated-acceptance) · [Проверки шага 24](../Technical/GameMenus/Verification.md) · [GS-022](../OpenItems/GS-022-SaveProgressPlaytest.md)

### Спасение и поддержка

- [Спасение героинь](Mechanics/Expeditions/HeroineRescue.md)
- [Личные просьбы](Mechanics/Heroines/SupportRequests.md)

На маршруте спасения Лиоры проверены заряд портала, досрочный выход, эвакуация и гибель после неё. Успешное спасение открывает Лиору в Лагере и в списке поддержки. На подходе к порталу и на выходе давление волн снижено, а во время заряда действует отдельный профиль. Проверка темпа и настройка давления продолжаются. Остальные маршруты спасения ещё предстоят. [Проверка спасения](../OpenItems/GS-014-RescueTrialPlaytest.md) · [Проверка давления волн](../OpenItems/GS-013-EnemyWavePressure.md)

Стол позволяет выбрать от нуля до двух спасённых героинь. На шаге 9 принята проверка всех шести базовых умений в смешанном бою. Оценка сочетаний в обычных вылазках продолжается. [Приёмка шага 9](../Technical/MixedCombatSupport/Acceptance.md#player-acceptance--2026-12-01) · [Проверка поддержки](../OpenItems/GS-018-HeroineSupportPlaytest.md)

На шаге 23 приняты поиск, вынос и передача медного кольца Лиоры. Передача открывает покупку рангов обеих способностей. Игрок подтвердил доработанные подсказки, а автотесты проверили покупки, их сохранение, боевые эффекты и вклад в сложность следующей вылазки. Просьбы и покупка рангов Иды и Сайры ещё предстоят. [Приёмка шага 23](../Technical/PersonalRequests/Verification.md#player-verdict)

### Факел и малые костры

- [Свет Факела и костров](Mechanics/Lighting/Lighting.md) · [Свет малого костра и Костра Лагеря](Mechanics/Lighting/CampfireLighting.md)

На маршруте Лиоры проверены оба тестовых радиуса Факела, однократный розжиг малого костра, защита и возобновление угрозы при угасании. На шаге 25 игрок выбрал Lumen Lite для обычной игры. Проверка света с готовыми ассетами и замеры на целевом ПК ещё предстоят. Постоянные улучшения Факела остаются в плане, а восстановление очага и открытого выбора карты требует отдельного прогона после перезапуска. [Приёмка света](../Technical/LightingBaseline.md#player-verdict) · [Приёмка Факела и костров](../Technical/TorchAndCampfires/Acceptance.md) · [Сцены проверки света](Mechanics/Lighting/LightingAcceptance.md) · [GS-043](../OpenItems/GS-043-GraphicsPerformanceBudget.md)

### Временные усиления

На шаге 10 приняты выбор усиления за первый розжиг очага, пауза до применения карты, активные карты в HUD и окно по U. Новая вылазка начинается без карт предыдущей. На «Складе снабжения» проверили прибавку «Сильного разряда» к удару Лиоры. Общий баланс и оставшиеся карточки проверяются по GS-032. [Приёмка шага 10](../Technical/ExpeditionUpgrades/Acceptance.md#manual-player-acceptance) · [GS-032](../OpenItems/GS-032-ExpeditionUpgradesPlaytest.md)

- [Правила временных усилений](Mechanics/Progression/ExpeditionUpgrades.md) · [Каталог карт](Mechanics/Progression/ExpeditionUpgradeCards.md)
- [Выбор усиления](Mechanics/Interface/ExpeditionUpgradeChoice.md) · [Активные усиления](Mechanics/Interface/ExpeditionActiveUpgrades.md) · [Эффекты усилений](Mechanics/Encounters/UpgradeCombatFeedback.md)

### Маршруты и сцепка комнат

Шаги 12–15 проверили общие стыки, две ветки спасения Лиоры, повторное открытие записанной раскладки и указатели отхода на развилке и при слиянии. На шаге 26 приняты пять профилей типов экспедиций и восстановление записанных настроек при продолжении. В PIE и отладочных сборках работает отдельная тестовая вылазка со своей временной кампанией. [Приёмка шагов 12–15 и 26–27](../Technical/Roadmap/PlayableBaseline.md)

На шагах 28–33 приняты запуски со Стола из каталогов готовых схем. Первый урок спасения Лиоры остаётся авторским. После него доступны варианты маршрута. Каталоги используются для Сбора ресурсов в двух регионах, поисков дробовика и винтовки, Охоты на Камнелома и Разведки Пограничья. «Продолжить» восстанавливает записанный маршрут. [Приёмка шагов 28–33](../Technical/Roadmap/PlayableBaseline.md#step-28)

На шагах 34–35 приняты переходы 12 × 12 м, залы 18 × 18 м и тихие узлы на пилотных маршрутах. На шаге 36 игрок принял смешанные размеры на остальных карточках. Шесть каталогов подключены к восьми режимам Стола. Технические прогоны проверили 96 раскладок, стыки, запуск, выходы и продолжение. [Приёмка пилотов](../Technical/Roadmap/PlayableBaseline.md#step-34) · [Приёмка шага 36](../Technical/ExpeditionRoomFormation/Execution.md#player-acceptance) · [GS-006](../OpenItems/GS-006-ExpeditionPacing.md) · [GS-036](../OpenItems/GS-036-ExpeditionRoomSelection.md)

- [Структура маршрута](Mechanics/Expeditions/ExpeditionRouteVision.md) · [Стандарт сцепки](Mechanics/Expeditions/ExpeditionRoomConnections.md) · [Подбор комнат](Mechanics/Expeditions/ExpeditionRoomSelection.md)
- [Сборка маршрута и наполнение комнат](Mechanics/Expeditions/ExpeditionProceduralGeneration.md) · [Настройки наполнения](Mechanics/Expeditions/ExpeditionRoomTuning.md)
- [Размеры и роли комнат, переходов и залов](Mechanics/Expeditions/ExpeditionRoomDimensions.md)
- [Навигация в вылазке](Mechanics/Expeditions/ExpeditionNavigation.md) · [Разметка маршрута](Mechanics/Expeditions/ExpeditionNavigationLayout.md) · [Отклики окружения](Mechanics/Expeditions/ExpeditionNavigationFeedback.md)

### Головоломки

- [Общие правила головоломок](Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md)
- [Капризная дверь I](Mechanics/Expeditions/Puzzles/CapriciousDoor.md) · 14 декабря 2026 года игрок принял просьбы с вазой и статуей, направленные следы и золотую волну. [Приёмка шага 50](../Technical/CapriciousDoor/Execution.md#player-acceptance-and-cleanup)
- [Сбежавший ключ I](Mechanics/Expeditions/Puzzles/RunawayKey.md) · 14 декабря 2026 года игрок принял погоню, замок и награду на Охоте. [Приёмка шага 49](../Technical/RunawayKey/Execution.md#player-acceptance-and-cleanup)
- [Музыкальные плиты](Mechanics/Expeditions/Puzzles/MusicalPlates.md)

На шаге 15 приняты «Капризная дверь» и «Музыкальные плиты» на сгенерированном маршруте под боевым давлением. На шаге 35 проверили «Музыкальные плиты I и III» в среднем зале спасения Лиоры и «Капризную дверь I» на Охоте, включая возврат к сохранённым состояниям. Первое самостоятельное решение, темп и баланс наград остаются открытыми. [Приёмка 15E](../Technical/ExpeditionPuzzles/Acceptance.md#15e-execution-record) · [Проверки шага 35](../Technical/MediumExpeditionRooms/Execution.md) · [GS-037](../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

### Добыча

- [Ресурсы для прокачки](Mechanics/Progression/UpgradeResources.md) · [Добыча материалов](Mechanics/Progression/UpgradeLoot.md)
- [Сумка вылазки и лента добычи](Mechanics/Interface/ExpeditionInventory.md)

На обоих оружейных маршрутах работают добыча с врагов, сундуки, сумка, лента добычи и повторные заходы за ресурсами. Перенос добычи на склад, потери при гибели и отчёт в Лагере проверены на оружейных вылазках и тестовом боевом маршруте. Проверка сумки со свежими незаписанными изменениями после перезапуска остаётся открытой. [Добыча в экспедиции](../Technical/ExpeditionLoot/ImplementationPlan.md) · [Проверки возврата и итогов](../Technical/ExpeditionSettlement/ImplementationPlan.md#execution-record--2026-11-29)

На шаге 18 принят отдельный повторяемый «Сбор ресурсов» на авторской карте. Проверены ранняя сдача добычи, завершение двумя тайниками, необязательный финальный сундук, холодное продолжение и повтор через Стол. Темп и доход на обычном боевом проходе предстоит проверить. [Приёмка 18D](../Technical/ResourceGathering/Acceptance.md#manual-player-acceptance)

### Постройки лагеря

- [Постройки и расширение Лагеря](Mechanics/Camp/ShelterDevelopment.md)

На шаге 19 приняты покупки Стола II и Навеса I после спасения Лиоры. Игрок проверил обе очередности покупок и сохранение результата после перезапуска. Темп накопления ресурсов и понятность первой покупки предстоит проверить в обычной игре. [Приёмка шага 19](../Technical/CampConstruction/Acceptance.md#player-acceptance) · [GS-007](../OpenItems/GS-007-ShelterEconomy.md)

На шаге 20 принята «Разведка» после покупки Стола II. Два ориентира дают карту, а её вынос открывает «Сбор ресурсов» в Пограничье. Игрок назвал маршрут быстрым и понятным. [Приёмка шага 20](../Technical/RegionsAndReconnaissance/Acceptance.md#20d--win64-development-and-player-acceptance)

### Визуальная новелла и отношения

- [Режим визуальной новеллы](Mechanics/VisualNovel/VisualNovel.md) · [Чтение и управление](Mechanics/VisualNovel/VisualNovelReading.md)
- [Диалоги и выборы](Mechanics/VisualNovel/VisualNovelDialogue.md) · [Сюжетные сцены и прогресс](Mechanics/VisualNovel/VisualNovelProgression.md)
- [Сохранение и выход из сцены](Mechanics/VisualNovel/VisualNovelSaveAndExit.md) · [Спрайты персонажей](Mechanics/VisualNovel/VisualNovelSprites.md)
- [Отношения с героинями](Mechanics/Heroines/HeroineRelationships.md) · [Интерфейс отношений](Mechanics/Camp/RelationshipInterface.md)

На шаге 21 принят первый разговор с Лиорой у Костра с двумя ответами. На шаге 22 принят её следующий разговор. Проверены журнал «Истории», доверие, отложенная сцена и сохранение дружеского и романтического исходов. Остальные героини и полная постановка сцен остаются в плане. [Приёмка новеллы](../Technical/VisualNovel/Acceptance.md#player-verdict) · [Приёмка отношений](../Technical/Relationships/Acceptance.md#player-verdict) · [GS-021](../OpenItems/GS-021-VisualNovelPlaytest.md)

### Звук

- [Геймплейные сигналы](Mechanics/Audio/GameplayAudio.md) · [Пространственное аудио](Mechanics/Audio/SpatialAudio.md)
- [Звуковой микс](Mechanics/Audio/AudioMix.md)

У оружия и атак есть боевые сигналы. Некоторые источники, включая выстрел турели и угасание малого костра, слышны из игрового пространства. В настройках сохраняются уровни громкости. Целевой микс и читаемость конкурирующих сигналов ещё предстоит проверить. [Проверка звука](../OpenItems/GS-042-AudioDesignPlaytest.md)

### Постоянная прокачка

В шаге 16 приняты начисление опыта и уровней, покупка «Здоровья I» и первого ранга урона пистолета в Лагере, применение рангов в следующей вылазке и вклад покупок в бюджет новой сборки. Игрок подтвердил доработанные подсказку и эффект повышения уровня. Остальные ранги, темп роста, экономика и баланс ×2 остаются открытыми. [Приёмка 16E](../Technical/HeroWeaponProgression/Acceptance.md#manual-acceptance) · [Правила прокачки](Mechanics/Progression/HeroProgression.md) · [Опыт на HUD](Mechanics/Interface/ExpeditionExperience.md) · [GS-016](../OpenItems/GS-016-HeroProgressionPlaytest.md)

### Атаки противников

- [Ближний удар Преследователя](Mechanics/Enemies/Pursuer/MeleeSwipe.md)
- [Прицельный выстрел Стрелка](Mechanics/Enemies/Shooter/StraightShot.md)
- [Таран Таранщика](Mechanics/Enemies/Charger/Charge.md)

### Элиты и Охота

На шаге 11 приняли первую повторяемую Охоту на Камнелома, включая его атаки, открытие финального выхода и вынос награды. Ткач разломов остаётся в разделе «Не реализовано». [Приёмка шага 11](../Technical/EliteHunt/Acceptance.md#player-acceptance--2026-12-02) · [GS-033](../OpenItems/GS-033-EliteEnemiesPlaytest.md)

- [Правила элитных встреч](Mechanics/Encounters/EliteEnemies.md) · [Облик и сигналы элит](Mechanics/Encounters/EliteEnemyPresentation.md)
- [Поведение Камнелома](Mechanics/Enemies/Stonebreaker/Behavior.md) · [Удар плитой](Mechanics/Enemies/Stonebreaker/SlabStrike.md) · [Каменная волна](Mechanics/Enemies/Stonebreaker/StoneWave.md)

## Не реализовано

В игровом проекте пока нет реализации.

### Способности и поведение противников

- [Ритуал призыва](Mechanics/Enemies/Summoner/SummonRitual.md)
- [Ближний удар Щитоносца](Mechanics/Enemies/Shieldbearer/MeleeSwipe.md)
- [Защита щитом](Mechanics/Enemies/Shieldbearer/FrontGuard.md)
- [Ближний удар Подкопника](Mechanics/Enemies/Burrower/MeleeSwipe.md)
- [Выход из-под земли](Mechanics/Enemies/Burrower/Emergence.md)
- [Поведение Ткача разломов](Mechanics/Enemies/RiftWeaver/Behavior.md)
- [Шов Бездны](Mechanics/Enemies/RiftWeaver/AbyssSeam.md)
- [Шаг через разлом](Mechanics/Enemies/RiftWeaver/RiftStep.md)

### Вылазки

- [Художественное оформление комнат Бездны](Mechanics/Expeditions/AbyssRoomDesign.md) · [Процедурный интерьер](Mechanics/Expeditions/Interiors/README.md)
- [Генерация маршрута из модулей при отправлении](Mechanics/Expeditions/ExpeditionProceduralGeneration.md)

13 декабря 2026 года игрок принял [этапы 38–42](../Technical/RuntimeExpeditionGeneration/Execution.md#player-acceptance-and-cleanup). При отправлении от Стола общий генератор собирает маршрут по параметрам карточки, включая развилки, тупики и отдельные малые комнаты для обоих выходов. При продолжении восстанавливается сохранённая карта.

### Ловушки

- [Ловушки в экспедициях](Mechanics/Expeditions/Traps/ExpeditionTraps.md)
- [Предательский пол](Mechanics/Expeditions/Traps/BetrayingFloor.md)
- [Скользкий пол](Mechanics/Expeditions/Traps/SlipperyFloor.md)
- [Катящийся валун](Mechanics/Expeditions/Traps/RollingBoulder.md)
- [Липкая слизь](Mechanics/Expeditions/Traps/StickySlime.md)
- [Проклятие утки](Mechanics/Expeditions/Traps/DuckCurse.md)

### Жертвенники

- [Грозовые оковы Лиоры](Mechanics/Expeditions/SacrificeAltars/LioraStormShackles.md)
- [Рунная машина Иды](Mechanics/Expeditions/SacrificeAltars/IdaRuneMachine.md)
- [Печать вечного убежища Сайры](Mechanics/Expeditions/SacrificeAltars/SairaSanctuarySeal.md)

### Остальной каталог головоломок

- [Магические зеркала](Mechanics/Expeditions/Puzzles/MagicMirrors.md)
- [Магический тир](Mechanics/Expeditions/Puzzles/MagicShootingGallery.md)
- [Три сундука](Mechanics/Expeditions/Puzzles/ThreeChests.md)

### Звуковое окружение и музыка

- [Атмосферные слои экспедиции](Mechanics/Audio/ExpeditionAudio.md)
- [Звуковое окружение Лагеря и личных сцен](Mechanics/Audio/CampAudio.md)
- [Музыкальное сопровождение](Mechanics/Audio/MusicDirection.md)
