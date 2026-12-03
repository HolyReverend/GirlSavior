# Чек-лист реализации механик

Сводка по записям приёмки до 3 декабря 2026 года включительно. Указанные проверки относятся к конкретным картам и настройкам. Подробности игрового дизайна и проверок хранятся по ссылкам.

## Готово

Основное поведение реализовано и проверено в игре.

- [Перемещение персонажа](Mechanics/Player/CharacterMovement.md)
- [Прицеливание мышью](Mechanics/Player/CharacterAIM.md)
- [Следование камеры, кадрирование комнат и затухание переднего плана](Mechanics/Player/GameCamera.md)
- [Выбор, вынос и открытие оружия](Mechanics/Weapons/Weapons.md)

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
- [Главное меню, пауза и настройки](Mechanics/Interface/GameMenus.md)
- [Сохранение и продолжение в лагере, вылазке и визуальной новелле](Mechanics/Progression/SaveProgress.md)

В проверенных вылазках после перезапуска восстанавливаются состояние кампании и непоказанные итоги уже завершённой вылазки. Возобновление активной вылазки с чекпоинта запланировано на шаг 17, продолжение с реплики относится к сохранениям визуальной новеллы. [Проверки сохранения](../Technical/SaveSystem/ImplementationPlan.md#persistent-sessions-and-deferred-reset--2026-11-29)

### Спасение и поддержка

- [Спасение героинь](Mechanics/Expeditions/HeroineRescue.md)

На маршруте спасения Лиоры проверены заряд портала, досрочный выход, эвакуация и гибель после неё. Успешное спасение открывает Лиору в Лагере и в списке поддержки. На подходе к порталу и на выходе давление волн снижено, а во время заряда действует отдельный профиль. Проверка темпа и настройка давления продолжаются. Остальные маршруты спасения ещё предстоят. [Проверка спасения](../OpenItems/GS-014-RescueTrialPlaytest.md) · [Проверка давления волн](../OpenItems/GS-013-EnemyWavePressure.md)

Отдельное освобождение и боевые профили трёх авторских Жертвенников описаны в целевом дизайне. [Жертвенники Лиоры, Иды и Сайры](Mechanics/Expeditions/HeroineRescue.md#первые-три-жертвенника)

Стол позволяет выбрать от нуля до двух спасённых героинь. Для Лиоры, Иды и Сайры работают все шесть базовых умений. Покупка рангов и оценка сочетаний в обычном бою остаются открытыми. [Проверка поддержки](../OpenItems/GS-018-HeroineSupportPlaytest.md)

### Факел и малые костры

На маршруте Лиоры проверены оба тестовых радиуса Факела, однократный розжиг малого костра, защита и возобновление угрозы при угасании. Покупка постоянных улучшений Факела и восстановление очага из чекпоинта остаются в плане. Целевой художественный свет ждёт собственной приёмки. [Приёмка Факела и костров](../Technical/TorchAndCampfires/Acceptance.md) · [Сцены проверки света](Mechanics/Lighting/LightingAcceptance.md)

### Временные усиления

На шаге 10 приняты выбор усиления за первый розжиг очага, пауза до применения карты, активные карты в HUD и окно по U. Новая вылазка начинается без карт предыдущей. На «Складе снабжения» проверили прибавку «Сильного разряда» к удару Лиоры. Общий баланс и оставшиеся карточки проверяются по GS-032. [Приёмка шага 10](../Technical/ExpeditionUpgrades/Acceptance.md#manual-player-acceptance) · [GS-032](../OpenItems/GS-032-ExpeditionUpgradesPlaytest.md)

- [Правила временных усилений](Mechanics/Progression/ExpeditionUpgrades.md) · [Каталог карт](Mechanics/Progression/ExpeditionUpgradeCards.md)
- [Выбор усиления](Mechanics/Interface/ExpeditionUpgradeChoice.md) · [Активные усиления](Mechanics/Interface/ExpeditionActiveUpgrades.md) · [Эффекты усилений](Mechanics/Encounters/UpgradeCombatFeedback.md)

### Маршруты и сцепка комнат

Шаги 12–14 проверили общие стыки, авторский маршрут спасения с двумя ветками и запуск короткой и длинной сборок Лиоры со Стола. В 14D воспроизвели готовые раскладки по записи запуска. Продолжение активной вылазки остаётся задачей шага 17. Ручная приёмка 14D выявила, что неясны указатели отхода на развилке и при слиянии. Расширение каталога, темп обычного прохождения и новый дизайн навигации требуют проверок. [Сцепка 12D](../Technical/ExpeditionRoomConnections/Acceptance.md#12d-execution-record--2026-12-02) · [Маршрут 13D](../Technical/FixedTwoBranchRescue/Acceptance.md#13d-execution-record--2026-12-02) · [Сборка 14D](../Technical/ExpeditionRoomSelection/Acceptance.md#14d-execution-record) · [GS-006](../OpenItems/GS-006-ExpeditionPacing.md) · [GS-036](../OpenItems/GS-036-ExpeditionRoomSelection.md)

- [Структура маршрута](Mechanics/Expeditions/ExpeditionRouteVision.md) · [Стандарт сцепки](Mechanics/Expeditions/ExpeditionRoomConnections.md) · [Подбор комнат](Mechanics/Expeditions/ExpeditionRoomSelection.md)

### Добыча

- [Ресурсы для прокачки и их получение](Mechanics/Progression/UpgradeResources.md)
- [Сумка вылазки и лента добычи](Mechanics/Interface/ExpeditionInventory.md)

На обоих оружейных маршрутах работают добыча с врагов, сундуки, сумка, лента добычи и повторные заходы за ресурсами. Перенос добычи на склад, потери при гибели и отчёт в Лагере проверены на оружейных вылазках и тестовом боевом маршруте. Над отчётом работает пауза Лагеря. Восстановление сумки в активной вылазке, главное меню и настройки ещё предстоят. [Добыча в экспедиции](../Technical/ExpeditionLoot/ImplementationPlan.md) · [Проверки возврата и итогов](../Technical/ExpeditionSettlement/ImplementationPlan.md#execution-record--2026-11-29)

### Атаки противников

- [Ближний удар Преследователя](Mechanics/Ememies/Pursuer/MeleeSwipe.md)
- [Прицельный выстрел Стрелка](Mechanics/Ememies/Shooter/StraightShot.md)
- [Таран Таранщика](Mechanics/Ememies/Charger/Charge.md)

### Элиты и Охота

На шаге 11 приняли первую повторяемую Охоту на Камнелома, включая его атаки, открытие финального выхода и вынос награды. Ткач разломов остаётся в разделе «Не реализовано». [Приёмка шага 11](../Technical/EliteHunt/Acceptance.md#player-acceptance--2026-12-02) · [GS-033](../OpenItems/GS-033-EliteEnemiesPlaytest.md)

- [Правила элитных встреч](Mechanics/Encounters/EliteEnemies.md) · [Облик и сигналы элит](Mechanics/Encounters/EliteEnemyPresentation.md)
- [Поведение Камнелома](Mechanics/Ememies/Stonebreaker/Behavior.md) · [Удар плитой](Mechanics/Ememies/Stonebreaker/SlabStrike.md) · [Каменная волна](Mechanics/Ememies/Stonebreaker/StoneWave.md)

## Не реализовано

В игровом проекте пока нет реализации.

### Способности и поведение противников

- [Ритуал призыва](Mechanics/Ememies/Summoner/SummonRitual.md)
- [Ближний удар Щитоносца](Mechanics/Ememies/Shieldbearer/MeleeSwipe.md)
- [Защита щитом](Mechanics/Ememies/Shieldbearer/FrontGuard.md)
- [Ближний удар Подкопника](Mechanics/Ememies/Burrower/MeleeSwipe.md)
- [Выход из-под земли](Mechanics/Ememies/Burrower/Emergence.md)
- [Поведение Ткача разломов](Mechanics/Ememies/RiftWeaver/Behavior.md)
- [Шов Бездны](Mechanics/Ememies/RiftWeaver/AbyssSeam.md)
- [Шаг через разлом](Mechanics/Ememies/RiftWeaver/RiftStep.md)

### Вылазки

- [Художественное оформление комнат Бездны](Mechanics/Expeditions/AbyssRoomDesign.md) · [Процедурный интерьер](Mechanics/Expeditions/ExpeditionRoomInteriors.md)
- [Новый дизайн навигации в процедурных экспедициях](Mechanics/Expeditions/ExpeditionNavigation.md)
- [Ловушки в экспедициях](Mechanics/Expeditions/Traps/ExpeditionTraps.md)

### Головоломки

- [Головоломки в экспедициях](Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md)
- [Капризная дверь](Mechanics/Expeditions/Puzzles/CapriciousDoor.md)
- [Магические зеркала](Mechanics/Expeditions/Puzzles/MagicMirrors.md)
- [Магический тир](Mechanics/Expeditions/Puzzles/MagicShootingGallery.md)
- [Музыкальные плиты](Mechanics/Expeditions/Puzzles/MusicalPlates.md)
- [Сбежавший ключ](Mechanics/Expeditions/Puzzles/RunawayKey.md)
- [Три сундука](Mechanics/Expeditions/Puzzles/ThreeChests.md)

### Лагерь и героини

- [Постройки и расширение лагеря](Mechanics/Camp/ShelterDevelopment.md)
- [Личные просьбы героинь](Mechanics/Heroines/SupportRequests.md)
- [Отношения с героинями](Mechanics/Heroines/HeroineRelationships.md)
- [Интерфейс отношений в лагере](Mechanics/Camp/RelationshipInterface.md)

### Визуальная новелла

- [Режим визуальной новеллы](Mechanics/VisualNovel/VisualNovel.md) — чтение, диалоги с выбором, сюжетные итоги, сохранение сцены и постановка спрайтов.

Первый рабочий разговор запланирован на шаг 21, после спасения Лиоры. [Проверка ВН](../OpenItems/GS-021-VisualNovelPlaytest.md)

### Прокачка, интерфейс и сохранения

- [Уровень, пассивки героя и ранги оружия](Mechanics/Progression/HeroProgression.md)
- [Показ опыта и повышения уровня в вылазке](Mechanics/Interface/ExpeditionExperience.md)
