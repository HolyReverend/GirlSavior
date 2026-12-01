# Чек-лист реализации механик

Состояние на 30 ноября 2026 года. Статусы сверены с ГД-описаниями, текущим проектом и записями приёмки.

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

Сохранение кампании восстанавливает открытое оружие, порядок слотов и записи об оружейных вылазках после перезапуска. Записываются вынос оружия, пустой выход и гибель. Продолжение с чекпоинта или с реплики новеллы ещё предстоит реализовать. Непросмотренные итоги оружейной вылазки открываются после перезапуска. [Проверки сохранения](../Technical/SaveSystem/ImplementationPlan.md#persistent-sessions-and-deferred-reset--2026-11-29)

### Спасение и поддержка

- [Спасение героинь](Mechanics/Expeditions/HeroineRescue.md)

На маршруте спасения Лиоры проверены заряд портала, досрочный выход, эвакуация и гибель после неё. Успешное спасение открывает Лиору в Лагере и в списке поддержки. На подходе к порталу и на выходе давление волн снижено, а во время заряда действует отдельный профиль. Проверка темпа и настройка давления продолжаются. Остальные маршруты спасения ещё предстоят. [Проверка спасения](../OpenItems/GS-014-RescueTrialPlaytest.md) · [Проверка давления волн](../OpenItems/GS-013-EnemyWavePressure.md)

Стол позволяет выбрать от нуля до двух спасённых героинь. Для Лиоры, Иды и Сайры работают все шесть базовых умений. Покупка рангов и оценка сочетаний в обычном бою остаются открытыми. [Проверка поддержки](../OpenItems/GS-018-HeroineSupportPlaytest.md)

### Добыча

- [Ресурсы для прокачки и их получение](Mechanics/Progression/UpgradeResources.md)
- [Сумка вылазки и лента добычи](Mechanics/Interface/ExpeditionInventory.md)

На обоих оружейных маршрутах работают добыча с врагов, сундуки, сумка, лента добычи и повторные заходы за ресурсами. Перенос добычи на склад, потери при гибели и отчёт в Лагере проверены на оружейных вылазках и тестовом боевом маршруте. Над отчётом работает пауза Лагеря. Восстановление сумки в активной вылазке, главное меню и настройки ещё предстоят. [Добыча в экспедиции](../Technical/ExpeditionLoot/ImplementationPlan.md) · [Проверки возврата и итогов](../Technical/ExpeditionSettlement/ImplementationPlan.md#execution-record--2026-11-29)

## Не реализовано

В игровом проекте пока нет реализации.

### Герой, оружие и бой

- [Элитные враги](Mechanics/Encounters/EliteEnemies.md)
- [Облик и сигналы элитных врагов](Mechanics/Encounters/EliteEnemyPresentation.md)
- [Эффекты усилений в бою](Mechanics/Encounters/UpgradeCombatFeedback.md)

### Вылазки

- [Комнаты Бездны и их сборка](Mechanics/Expeditions/AbyssRoomDesign.md)
- [Структура и генерация экспедиций](Mechanics/Expeditions/ExpeditionRouteVision.md)
- [Стандарт сцепки комнат экспедиции](Mechanics/Expeditions/ExpeditionRoomConnections.md)
- [Подбор комнат и настроек экспедиции](Mechanics/Expeditions/ExpeditionRoomSelection.md)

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
- [Режим визуальной новеллы](Mechanics/Camp/VisualNovel.md)
- [Спрайты персонажей в визуальной новелле](Mechanics/Camp/VisualNovelSprites.md)

### Прокачка, интерфейс и сохранения

- [Уровень, пассивки героя и ранги оружия](Mechanics/Progression/HeroProgression.md)
- [Временные усиления в экспедиции](Mechanics/Progression/ExpeditionUpgrades.md)
- [Стартовые карточки временных усилений](Mechanics/Progression/ExpeditionUpgradeCards.md)
- [Показ опыта и повышения уровня в вылазке](Mechanics/Interface/ExpeditionExperience.md)
- [Окно выбора усиления](Mechanics/Interface/ExpeditionUpgradeChoice.md)
- [Показ действующих усилений в вылазке](Mechanics/Interface/ExpeditionActiveUpgrades.md)
