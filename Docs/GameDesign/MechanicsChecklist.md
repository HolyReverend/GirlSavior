# Чек-лист реализации механик

Состояние на 29 ноября 2026 года. Статусы сверены с текущим проектом и записями приёмки Demo, боевого прототипа, Лагеря, системы оружия и двух оружейных вылазок, а также с проверками сохранения кампании.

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
- [Шаблоны комнат и сборка маршрута экспедиции](Mechanics/Expeditions/ExpeditionLevelDesign.md)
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
- [Способности и ранги Лиоры](Mechanics/Heroines/Liora.md)
- [Способности и ранги Иды](Mechanics/Heroines/Ida.md)
- [Способности и ранги Сайры](Mechanics/Heroines/Saira.md)
- [Итоги вылазки](Mechanics/Interface/ExpeditionResults.md)
- [Сохранение и продолжение в лагере, вылазке и визуальной новелле](Mechanics/Progression/SaveProgress.md)

Сохранение кампании восстанавливает открытое оружие, порядок слотов и записи об оружейных вылазках после перезапуска. Записываются вынос оружия, пустой выход и гибель. Продолжение с чекпоинта или с реплики новеллы и повторный показ полного экрана итогов ещё предстоят. [Проверки сохранения](../Technical/SaveSystem/ImplementationPlan.md#persistent-sessions-and-deferred-reset--2026-11-29)

### Добыча

- [Ресурсы для прокачки и их получение](Mechanics/Progression/UpgradeResources.md)
- [Сумка вылазки и лента добычи](Mechanics/Interface/ExpeditionInventory.md)

На обоих оружейных маршрутах работают добыча с врагов, сундуки, сумка, лента добычи и повторные заходы за ресурсами. Перенос материалов на склад и восстановление сумки после перезапуска ещё предстоит проверить. [Добыча в экспедиции](../Technical/ExpeditionLoot/ImplementationPlan.md)

## Не реализовано

В игровом проекте пока нет реализации.

### Герой, оружие и бой

- [Элитные враги](Mechanics/Encounters/EliteEnemies.md)
- [Облик и сигналы элитных врагов](Mechanics/Encounters/EliteEnemyPresentation.md)
- [Эффекты усилений в бою](Mechanics/Encounters/UpgradeCombatFeedback.md)

### Вылазки

- [Комнаты Бездны и их сборка](Mechanics/Expeditions/AbyssRoomDesign.md)
- [Спасение героинь](Mechanics/Expeditions/HeroineRescue.md)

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
- [Главное меню, пауза и настройки](Mechanics/Interface/GameMenus.md)
