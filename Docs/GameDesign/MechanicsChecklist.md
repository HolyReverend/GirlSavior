# Чек-лист реализации механик

Сводка по записям приёмки до 8 декабря 2026 года включительно. Указанные проверки относятся к конкретным картам и настройкам. Подробности игрового дизайна и проверок хранятся по ссылкам.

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

После перезапуска восстанавливаются данные кампании и непоказанные итоги завершённой вылазки. В шаге 17 принято продолжение активной вылазки через Стол Лагеря. После холодного запуска проверили возврат к «Старту» с авторским и сгенерированным маршрутом Лиоры и авторским резервом головоломки. Часть сложных состояний проверена Automation и ждёт холодного прогона, включая зарядку портала, цель поиска оружия и полученную, но не выбранную карту. Полное главное меню и продолжение сцены ВН относятся к следующим шагам. [Сохранения кампании](../Technical/SaveSystem/Acceptance.md#persistent-sessions-and-deferred-reset--2026-11-29) · [Приёмка 17E](../Technical/ExpeditionCheckpoints/Acceptance.md#17e-integrated-acceptance) · [GS-022](../OpenItems/GS-022-SaveProgressPlaytest.md)

### Спасение и поддержка

- [Спасение героинь](Mechanics/Expeditions/HeroineRescue.md)

На маршруте спасения Лиоры проверены заряд портала, досрочный выход, эвакуация и гибель после неё. Успешное спасение открывает Лиору в Лагере и в списке поддержки. На подходе к порталу и на выходе давление волн снижено, а во время заряда действует отдельный профиль. Проверка темпа и настройка давления продолжаются. Остальные маршруты спасения ещё предстоят. [Проверка спасения](../OpenItems/GS-014-RescueTrialPlaytest.md) · [Проверка давления волн](../OpenItems/GS-013-EnemyWavePressure.md)

Отдельное освобождение и боевые профили трёх авторских Жертвенников описаны в целевом дизайне. [Жертвенники Лиоры, Иды и Сайры](Mechanics/Expeditions/HeroineRescue.md#первые-три-жертвенника)

Стол позволяет выбрать от нуля до двух спасённых героинь. Для Лиоры, Иды и Сайры работают все шесть базовых умений. Оценка сочетаний в обычном бою продолжается. [Проверка поддержки](../OpenItems/GS-018-HeroineSupportPlaytest.md)

На шаге 23 приняты поиск, вынос и передача медного кольца Лиоры. Передача открывает покупку рангов обеих способностей. Игрок подтвердил доработанные подсказки, а Automation проверила раздельные покупки, их сохранение, расчёт боевых эффектов и вклад в сложность новой вылазки. [Личные просьбы](Mechanics/Heroines/SupportRequests.md) · [Приёмка шага 23](../Technical/PersonalRequests/Verification.md#player-verdict)

### Факел и малые костры

На маршруте Лиоры проверены оба тестовых радиуса Факела, однократный розжиг малого костра, защита и возобновление угрозы при угасании. Постоянные улучшения Факела остаются в плане. Восстановление очага и открытого выбора карты требует отдельного холодного прогона. Целевой художественный свет ждёт собственной приёмки. [Приёмка Факела и костров](../Technical/TorchAndCampfires/Acceptance.md) · [Сцены проверки света](Mechanics/Lighting/LightingAcceptance.md)

### Временные усиления

На шаге 10 приняты выбор усиления за первый розжиг очага, пауза до применения карты, активные карты в HUD и окно по U. Новая вылазка начинается без карт предыдущей. На «Складе снабжения» проверили прибавку «Сильного разряда» к удару Лиоры. Общий баланс и оставшиеся карточки проверяются по GS-032. [Приёмка шага 10](../Technical/ExpeditionUpgrades/Acceptance.md#manual-player-acceptance) · [GS-032](../OpenItems/GS-032-ExpeditionUpgradesPlaytest.md)

- [Правила временных усилений](Mechanics/Progression/ExpeditionUpgrades.md) · [Каталог карт](Mechanics/Progression/ExpeditionUpgradeCards.md)
- [Выбор усиления](Mechanics/Interface/ExpeditionUpgradeChoice.md) · [Активные усиления](Mechanics/Interface/ExpeditionActiveUpgrades.md) · [Эффекты усилений](Mechanics/Encounters/UpgradeCombatFeedback.md)

### Маршруты и сцепка комнат

Шаги 12–14 проверили общие стыки, авторский маршрут спасения с двумя ветками и запуск короткой и длинной сборок Лиоры со Стола. В 14D воспроизвели готовые раскладки по записи запуска. Ручная приёмка 14D выявила, что неясны указатели отхода на развилке и при слиянии. В шаге 15 добавили указатели возвращения на развилке и при слиянии. Расширение каталога, темп обычного прохождения и остальные элементы целевой навигации требуют проверок. [Сцепка 12D](../Technical/ExpeditionRoomConnections/Acceptance.md#12d-execution-record--2026-12-02) · [Маршрут 13D](../Technical/FixedTwoBranchRescue/Acceptance.md#13d-execution-record--2026-12-02) · [Сборка 14D](../Technical/ExpeditionRoomSelection/Acceptance.md#14d-execution-record) · [GS-006](../OpenItems/GS-006-ExpeditionPacing.md) · [GS-036](../OpenItems/GS-036-ExpeditionRoomSelection.md)

- [Структура маршрута](Mechanics/Expeditions/ExpeditionRouteVision.md) · [Стандарт сцепки](Mechanics/Expeditions/ExpeditionRoomConnections.md) · [Подбор комнат](Mechanics/Expeditions/ExpeditionRoomSelection.md)

### Головоломки

В 15D игрок подтвердил прохождение сгенерированных «Капризной двери» и «Музыкальных плит III». В 15E приняты проверки этих загадок под боевым давлением. «Музыкальные плиты I» входят в проверочные сценарии. Первый контакт, живая атака во время частичного ввода, баланс и восстановление из чекпоинта остаются открытыми. [Приёмка 15E](../Technical/ExpeditionPuzzles/Acceptance.md#15e-execution-record) · [GS-037](../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

### Добыча

- [Ресурсы для прокачки и их получение](Mechanics/Progression/UpgradeResources.md)
- [Сумка вылазки и лента добычи](Mechanics/Interface/ExpeditionInventory.md)

На обоих оружейных маршрутах работают добыча с врагов, сундуки, сумка, лента добычи и повторные заходы за ресурсами. Перенос добычи на склад, потери при гибели и отчёт в Лагере проверены на оружейных вылазках и тестовом боевом маршруте. Над отчётом работает пауза Лагеря. Холодная проверка сумки со свежими незаписанными изменениями, главное меню и настройки ещё предстоят. [Добыча в экспедиции](../Technical/ExpeditionLoot/ImplementationPlan.md) · [Проверки возврата и итогов](../Technical/ExpeditionSettlement/ImplementationPlan.md#execution-record--2026-11-29)

На шаге 18 принят отдельный повторяемый «Сбор ресурсов» на авторской карте. Проверены ранняя сдача добычи, завершение двумя тайниками, необязательный финальный сундук, холодное продолжение и повтор через Стол. Темп и доход на обычном боевом проходе предстоит проверить. [Приёмка 18D](../Technical/ResourceGathering/Acceptance.md#manual-player-acceptance)

### Постройки лагеря

На шаге 19 приняты покупки Стола II и Навеса I после спасения Лиоры. Игрок проверил обе очередности покупок и сохранение результата после перезапуска. Темп накопления ресурсов и понятность первой покупки предстоит проверить в обычной игре. [Приёмка шага 19](../Technical/CampConstruction/Acceptance.md#player-acceptance) · [GS-007](../OpenItems/GS-007-ShelterEconomy.md)

На шаге 20 принята «Разведка» после покупки Стола II. Два ориентира дают карту, а её вынос открывает «Сбор ресурсов» в Пограничье. Игрок назвал маршрут быстрым и понятным. [Приёмка шага 20](../Technical/RegionsAndReconnaissance/Acceptance.md#20d--win64-development-and-player-acceptance)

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

- [Художественное оформление комнат Бездны](Mechanics/Expeditions/AbyssRoomDesign.md) · [Процедурный интерьер](Mechanics/Expeditions/ExpeditionRoomInteriors.md)
- [Остальные элементы целевой навигации](Mechanics/Expeditions/ExpeditionNavigation.md) после указателей шага 15.
- [Ловушки в экспедициях](Mechanics/Expeditions/Traps/ExpeditionTraps.md)

### Остальной каталог головоломок

- [Магические зеркала](Mechanics/Expeditions/Puzzles/MagicMirrors.md)
- [Магический тир](Mechanics/Expeditions/Puzzles/MagicShootingGallery.md)
- [Сбежавший ключ](Mechanics/Expeditions/Puzzles/RunawayKey.md)
- [Три сундука](Mechanics/Expeditions/Puzzles/ThreeChests.md)

### Лагерь и героини

- [Дальнейшее расширение лагеря](Mechanics/Camp/ShelterDevelopment.md)
- [Личные просьбы Иды и Сайры](Mechanics/Heroines/SupportRequests.md)

### Визуальная новелла

- [Режим визуальной новеллы](Mechanics/VisualNovel/VisualNovel.md) — чтение, диалоги с выбором, сюжетные итоги, сохранение сцены и постановка спрайтов.

На шаге 22 игрок подтвердил, что новый разговор Лиоры работает. Доступны её личные сцены и журнал «Истории». [Отношения](Mechanics/Heroines/HeroineRelationships.md) · [Интерфейс](Mechanics/Camp/RelationshipInterface.md) · [Приёмка](../Technical/Relationships/Acceptance.md#player-verdict)

На шаге 21 принят первый разговор с Лиорой у Костра. Игрок прошёл оба варианта ответа, в том числе с новой кампании. [Приёмка](../Technical/VisualNovel/Acceptance.md#player-verdict) · [Дальнейшие проверки ВН](../OpenItems/GS-021-VisualNovelPlaytest.md)
