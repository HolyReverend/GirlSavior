"use strict";

const rankNames = ["0", "I", "II", "III"];
const levelGates = [1, 2, 5, 10];
const damageBonuses = [0, 5, 10, 15];
const rateBonuses = [0, 3, 6, 10];
const heroPassives = ["Максимум здоровья", "Скорость движения", "Физическое сопротивление", "Магическое сопротивление"];
const passiveHelp = ["health", "move", "phys", "magic"];
const contributionHelp = ["levelContribution", "weaponUnlockContribution", "rescueContribution", "weaponRankContribution", "skillRankContribution", "passiveContribution"];
const weapons = [
  { name: "Пистолет", damage: 10, interval: 0.25, range: "Полный урон до 14 м", material: "Ударник дозорного" },
  { name: "Дробовик", damage: 100, interval: 0.70, range: "До 5 дробин за залп · полный урон до 3 м", material: "Затвор громового железа" },
  { name: "Автоматическая винтовка", damage: 5.5, interval: 0.125, range: "Полный урон до 7 м", material: "Рунный регулятор очереди" },
];
const heroines = [
  { name: "Лиора", theme: "liora", skills: [
    { name: "Цепная молния", material: "Грозовая жила", describe: rank => {
      const damage = [12, 13.2, 14.4, 15.6][rank];
      return `${number(damage)} урона первым ударом · по ${number(damage / 2)} за каждый из двух скачков`;
    } },
    { name: "Статический след", material: "Искровой янтарь", describe: rank => `Замедление ${10 + 3 * rank}% на 1,5 с` },
  ] },
  { name: "Ида", theme: "ida", skills: [
    { name: "Рунная турель", material: "Прицельная руна", describe: rank => `${number([6, 6.6, 7.2, 7.8][rank])} урона за выстрел · до 4 выстрелов` },
    { name: "Разгон механизма", material: "Рунный маховик", describe: rank => `+${6 + 2 * rank}% к частоте выстрелов` },
  ] },
  { name: "Сайра", theme: "saira", skills: [
    { name: "Печать хранительницы", material: "Обережный воск", describe: rank => `−25% входящего урона на ${number(2 + rank / 2)} с · перезарядка 14 с` },
    { name: "Барьер путника", material: "Бронзовая пластина заслона", describe: (rank, health) => {
      const share = 8 + 2 * rank;
      return `${number(health * share / 100)} ед. барьера (${share}% здоровья) · восстановление после 6 с без урона`;
    } },
  ] },
];
const missions = [
  { name: "Сбор ресурсов", goal: "Два отмеченных тайника. Первый стоит у досрочного выхода, второй открывает путь к финалу." },
  { name: "Разведка", goal: "Два ориентира на основном пути. Второй даёт карту, регион открывается после её выноса." },
  { name: "Охота", goal: "Отмеченная элита в целевой комнате. Этот же профиль применяется к Охоте за материалами улучшений." },
  { name: "Добыча оружия", goal: "Гарантированная находка нужного оружия. Чтобы открыть его в Лагере, находку нужно вынести." },
  { name: "Спасение", goal: "Тихий подход и Жертвенник героини. Финальный путь открывается после эвакуации, обратный доступен во всех фазах." },
];
const roomTypes = ["Тихая", "Обычные волны", "Элита", "Головоломка", "Ловушки", "Смешанная", "Ресурсы или событие"];
const roomHelp = ["quiet", "combat", "elite", "puzzle", "trap", "mixed", "resource"];
const skillHelp = [["lightning", "trail"], ["turret", "overdrive"], ["seal", "barrier"]];
const comparisonFields = [
  { key: "path", label: "Комнат на одном пути", field: "length" },
  { key: "total", label: "Всего комнат", field: "total" },
  { key: "enemyTier", label: "Ступень врагов", field: "tier", romans: true },
  { key: "enemyHealth", label: "Здоровье врагов", field: "enemyHealth", digits: 2, multiplier: true },
  { key: "enemyDamage", label: "Урон врагов", field: "enemyDamage", digits: 2, multiplier: true },
  { key: "waveTarget", label: "Цель волны", field: "target" },
  { key: "waveRefill", label: "Порог пополнения", field: "refill" },
  { key: "waveInterval", label: "Интервал проверки", field: "interval", digits: 1, unit: " с" },
  { key: "waveGroup", label: "Группа до", field: "group" },
  { key: "campaign", label: "Прогресс кампании", field: "campaign", digits: 1, unit: "%", deltaUnit: " п.п." },
  { key: "budget", label: "Бюджет вылазки", field: "budget", digits: 3, fixed: true },
  { key: "pressure", label: "Давление комнаты", field: "pressure", digits: 3 },
  { key: "pocketChance", label: "Шанс бокового кармана", field: "pocketChance", digits: 1, unit: "%", deltaUnit: " п.п." },
];

const byId = id => document.getElementById(id);
const sum = values => values.reduce((total, value) => total + value, 0);
const clamp = (value, min, max) => Math.min(max, Math.max(min, value));
const formatters = [0, 1, 2, 3].map(digits => new Intl.NumberFormat("ru-RU", {
  maximumFractionDigits: digits,
}));
const budgetFormatter = new Intl.NumberFormat("ru-RU", { minimumFractionDigits: 3, maximumFractionDigits: 3 });
const number = (value, digits = 2) => formatters[digits].format(value);
const percent = (value, digits = 1) => `${number(value, digits)}%`;
const setText = (id, value) => { byId(id).textContent = value; };

function makeBuild(preset) {
  const maximum = preset === "max";
  const example = preset === "example";
  return {
    level: maximum ? 10 : example ? 5 : 1,
    passives: Array(4).fill(maximum ? 3 : example ? 1 : 0),
    weapons: weapons.map((weapon, index) => ({
      owned: maximum || index === 0 || (example && index === 1),
      ranks: maximum ? [3, 3] : example ? [[2, 2], [1, 1], [0, 0]][index] : [0, 0],
    })),
    heroines: heroines.map((heroine, index) => ({
      rescued: maximum || (example && index === 0),
      request: maximum || (example && index === 0),
      ranks: maximum ? [3, 3] : example && index === 0 ? [2, 2] : [0, 0],
    })),
  };
}

const builds = [makeBuild("start"), makeBuild("max")];
const buildPresets = ["start", "max"];
const buildNames = ["A", "B"];
let activeBuildIndex = 0;
let selectedMission = missions.length - 1;
let announcement;

function rankLimit(build) {
  return levelGates.filter(level => level <= build.level).length - 1;
}

function normalizeRanks(build) {
  const limit = rankLimit(build);
  build.passives = build.passives.map(rank => Math.min(rank, limit));
  build.weapons.forEach(weapon => {
    weapon.ranks = weapon.ranks.map(rank => weapon.owned ? Math.min(rank, limit) : 0);
  });
  build.heroines.forEach(heroine => {
    heroine.request = heroine.rescued && heroine.request;
    heroine.ranks = heroine.ranks.map(rank => heroine.request ? Math.min(rank, limit) : 0);
  });
}

function rankRow(id, name, kind, item, line, help, accessibleName = name) {
  return `<div class="rank-row">
    <div class="rank-info"><span data-help="${help}" data-help-label="${accessibleName}"><label for="${id}">${name}</label></span><small id="${id}-effect"></small></div>
    <select id="${id}" data-kind="${kind}" data-item="${item}" data-line="${line}" aria-label="${accessibleName}" aria-describedby="${id}-effect">
      ${rankNames.map((rank, index) => `<option value="${index}">Ранг ${rank}</option>`).join("")}
    </select>
  </div>`;
}

function createControls() {
  byId("hero-ranks").innerHTML = heroPassives.map((name, index) => rankRow(`passive-${index}`, name, "passives", index, 0, passiveHelp[index])).join("");
  byId("weapon-ranks").innerHTML = weapons.map((weapon, index) => `<section class="equipment-card">
    <div class="equipment-heading"><h3>${weapon.name}</h3>
      ${index === 0 ? '<span class="small">Стартовое</span>' : `<span class="help-field" data-help="weaponOwned" data-help-label="${weapon.name} — открыто"><label class="toggle"><input id="weapon-${index}-owned" type="checkbox" data-kind="owned" data-item="${index}" aria-label="${weapon.name} — открыто"> Открыто</label></span>`}
    </div>
    <p class="small">${weapon.range} · деталь «${weapon.material}»</p>
    ${rankRow(`weapon-${index}-0`, "Урон выстрела", "weapons", index, 0, "weaponDamage", `${weapon.name} — урон выстрела`)}
    ${rankRow(`weapon-${index}-1`, "Темп атаки", "weapons", index, 1, "weaponRate", `${weapon.name} — темп атаки`)}
    <p class="equipment-result" data-help="weaponDps" data-help-label="${weapon.name} — урон в секунду и индекс силы"><span id="weapon-${index}-total"></span></p>
  </section>`).join("");
  byId("support-ranks").innerHTML = heroines.map((heroine, index) => `<section class="equipment-card ${heroine.theme}">
    <div class="equipment-heading"><h3>${heroine.name}</h3>
      <span class="help-field" data-help="rescued" data-help-label="${heroine.name} — спасена"><label class="toggle"><input id="heroine-${index}-rescued" type="checkbox" data-kind="rescued" data-item="${index}" aria-label="${heroine.name} — спасена"> Спасена</label></span>
    </div>
    <span data-help="personalRequest" data-help-label="${heroine.name} — личная просьба"><label class="toggle small"><input id="heroine-${index}-request" type="checkbox" data-kind="request" data-item="${index}" aria-label="${heroine.name} — личная просьба выполнена"> Личная просьба выполнена</label></span>
    ${heroine.skills.map((skill, line) => rankRow(`skill-${index}-${line}`, skill.name, "heroines", index, line, skillHelp[index][line])).join("")}
    <p class="small">Уникальные ресурсы · ${heroine.skills.map(skill => `«${skill.material}»`).join(" · ")}</p>
  </section>`).join("");
  byId("mission-list").innerHTML = missions.map((mission, index) => `<label class="mission-choice">
    <input class="sr-only" type="radio" name="mission" value="${index}" ${index === selectedMission ? "checked" : ""}>
    <span class="comparison-grid mission-row">
      <span>${mission.name}</span>
      <span class="calculated"><span class="sr-only">Бюджет </span><span id="mission-${index}-budget"></span></span>
      <span class="calculated"><span class="sr-only">Комнат на пути </span><span id="mission-${index}-length"></span></span>
      <span class="calculated"><span class="sr-only">Всего комнат </span><span id="mission-${index}-total"></span></span>
      <span class="calculated"><span class="sr-only">Ступень врагов </span><span id="mission-${index}-tier"></span></span>
    </span>
  </label>`).join("");
  byId("room-weights").innerHTML = roomTypes.map((name, index) => `<div class="bar-row">
    <span data-help="${roomHelp[index]}">${name}</span><div class="bar-track" id="room-${index}-bar" aria-hidden="true"></div><strong class="calculated" id="room-${index}-weight"></strong>
  </div>`).join("");
  byId("length-chances").innerHTML = [9, 10, 11, 12].map(length => `<div class="bar-row">
    <span>${length} комнат</span><div class="bar-track" id="length-${length}-bar" aria-hidden="true"></div><strong class="calculated" id="length-${length}-chance"></strong>
  </div>`).join("");
  byId("comparison-rows").innerHTML = comparisonFields.map(({ key, label }) => `<tr>
    <th scope="row"><span data-help="${key}">${label}</span></th>
    <td class="calculated" id="compare-${key}-0" data-build-cell="0"></td>
    <td class="calculated" id="compare-${key}-1" data-build-cell="1"></td>
    <td class="calculated comparison-delta" id="compare-${key}-delta"></td>
  </tr>`).join("");
  byId("contribution-list").innerHTML = campaignProgress(builds[0]).contributions.map(([symbol, name], index) => `<div>
    <dt><span data-help="${contributionHelp[index]}"><code>${symbol}</code> ${name}</span></dt>
    <dd id="contribution-${index}-ratio"></dd><dd id="contribution-${index}-weight"></dd>
  </div>`).join("");
}

function updateRank(id, rank, max, effect, locked = false) {
  const select = byId(id);
  Array.from(select.options).forEach((option, index) => { option.disabled = index > max; });
  select.value = rank;
  select.disabled = locked || max === 0;
  setText(`${id}-effect`, effect);
}

function renderBuild() {
  const build = builds[activeBuildIndex];
  const limit = rankLimit(build);
  const health = 100 + damageBonuses[build.passives[0]];
  const speed = 5 * (1 + rateBonuses[build.passives[1]] / 100);
  const resistance = Math.max(...build.passives.slice(2).map(rank => rateBonuses[rank]));
  const durability = health / (100 - resistance);
  const passiveEffects = [
    `${health} ХП · +${damageBonuses[build.passives[0]]}%`,
    `${number(speed)} м/с · +${rateBonuses[build.passives[1]]}%`,
    `${rateBonuses[build.passives[2]]}%`, `${rateBonuses[build.passives[3]]}%`,
  ];
  byId("hero-level").value = build.level;
  byId("hero-level").setAttribute("aria-valuetext", `${build.level} из 10`);
  setText("level-value", build.level);
  builds.forEach((build, index) => setText(`build-level-${index}`, `Уровень ${build.level}`));
  setText("copy-build", `Копировать в ${buildNames[1 - activeBuildIndex]}`);
  setText("rank-cap", limit ? `Доступно до ${rankNames[limit]}` : "Ранг I с уровня 2");
  setText("level-formula-example", build.level === 10 ? "Уровень 10 — максимум. Порог — 540 XP." :
    `Для уровня ${build.level} нужно ${60 * (build.level - 1)} XP. Следующий уровень — с ${60 * build.level} XP.`);
  build.passives.forEach((rank, index) => updateRank(`passive-${index}`, rank, limit, passiveEffects[index]));

  build.weapons.forEach((weapon, index) => {
    if (index > 0) byId(`weapon-${index}-owned`).checked = weapon.owned;
    const [damageRank, rateRank] = weapon.ranks;
    const damage = weapons[index].damage * (1 + damageBonuses[damageRank] / 100);
    const interval = weapons[index].interval / (1 + rateBonuses[rateRank] / 100);
    const dps = damage / interval;
    const power = dps / 40 * durability * speed / 5;
    updateRank(`weapon-${index}-0`, damageRank, limit, `${number(damage)} ед. · +${damageBonuses[damageRank]}%`, !weapon.owned);
    updateRank(`weapon-${index}-1`, rateRank, limit, `${number(interval, 3)} с между выстрелами · +${rateBonuses[rateRank]}% темпа`, !weapon.owned);
    setText(`weapon-${index}-total`, weapon.owned ? `${number(dps)} урона/с · индекс ×${number(power)}` : "Ранги откроются после выноса оружия");
  });

  build.heroines.forEach((heroine, index) => {
    byId(`heroine-${index}-rescued`).checked = heroine.rescued;
    byId(`heroine-${index}-request`).checked = heroine.request;
    byId(`heroine-${index}-request`).disabled = !heroine.rescued;
    heroine.ranks.forEach((rank, line) => {
      const effect = heroines[index].skills[line].describe(rank, health);
      updateRank(`skill-${index}-${line}`, rank, limit, effect, !heroine.request);
    });
  });
}

function campaignProgress(build) {
  const unlocked = build.weapons.filter(weapon => weapon.owned).length;
  const rescued = build.heroines.filter(heroine => heroine.rescued).length;
  const weaponRanks = sum(build.weapons.flatMap(weapon => weapon.ranks));
  const skillRanks = sum(build.heroines.flatMap(heroine => heroine.ranks));
  const passiveRanks = sum(build.passives);
  // Each multiplier is expressed over 360 to keep generation thresholds exact.
  const contributions = [
    ["L", "Уровень героя", build.level - 1, 9, 12],
    ["W", "Открытые виды оружия", unlocked - 1, 2, 18],
    ["H", "Спасённые героини", rescued, 3, 12],
    ["Rw", "Ранги оружия", weaponRanks, 18, 5],
    ["Rs", "Ранги умений", skillRanks, 18, 3],
    ["Rp", "Ранги пассивок", passiveRanks, 12, 3],
  ];
  const units = sum(contributions.map(([, , numerator, , weight]) => numerator * weight));
  return { units, contributions };
}

function readScenario() {
  const branches = byId("branches").checked;
  byId("risk").disabled = !branches;
  return {
    late: byId("stage").value === "late",
    delta: Number(byId("delta").value),
    min: Number(byId("min-route").value),
    capacity: Number(byId("capacity").value),
    branches,
    risk: branches && byId("risk").checked,
    pocket: Number(byId("pocket").checked),
  };
}

function projectMission(index, progressUnits, scenario) {
  const p = progressUnits / 360;
  const m = index / 4;
  // D uses a denominator of 28,800. q uses 28,800 × 17 for its thresholds.
  const budgetUnits = (4 + index) * (7200 + 7 * progressUnits);
  const qScale = 489600;
  const q = clamp(10 * (budgetUnits - 28800) + (scenario.risk ? qScale / 10 : 0), 0, qScale);
  const tier = 1 + Number(3 * q >= qScale) + Number(3 * q >= 2 * qScale);
  const baseLength = Math.floor((9 * 360 + index * 180 + progressUnits + 180) / 360);
  const length = clamp(baseLength + scenario.delta, scenario.min, 12);
  const branchRooms = scenario.branches ? (length <= 10 ? 1 : 2) : 0;
  const target = Math.min(8, scenario.capacity, (scenario.late ? 6 : 5) + Math.floor(2 * q / qScale + 0.5));
  const intervalBase = scenario.late ? 5 : 6;
  const interval = Math.max(3, Math.floor(2 * intervalBase - 3 * q / qScale + 0.5) / 2);
  const chances = [0, 0, 0, 0];
  [-1, 0, 1].forEach((delta, position) => {
    chances[clamp(baseLength + delta, scenario.min, 12) - 9] += [20, 60, 20][position];
  });
  return {
    budget: budgetUnits / 28800, pressure: q / qScale, tier, length, branchRooms, total: length + branchRooms + scenario.pocket,
    enemyHealth: 1 + (tier - 1) / 10, enemyDamage: 1 + (tier - 1) / 20,
    target, refill: Math.max(0, target - 2), interval, group: Math.min(target, q < qScale / 2 ? 3 : 4),
    campaign: 100 * p,
    chances, pocketChance: 20 + 30 * p,
    weights: [30 - 8 * m - 4 * p, 36 + 7 * m + 4 * p, 4 + 3 * m + 2 * p, 6 - 2 * m,
      5 + 2 * m + p, 4 + 3 * m + 2 * p, 15 - 5 * m - 5 * p],
  };
}

function setBar(id, percentage) {
  byId(id).style.setProperty("--fill", percentage / 100);
}

function renderComparison(results) {
  setText("comparison-mission", missions[selectedMission].name);
  setText("comparison-caption", `${missions[selectedMission].name} — сравнение сборок A и B`);
  comparisonFields.forEach(({ key, field, romans, multiplier, digits = 0, unit = "", deltaUnit = unit, fixed }) => {
    const [a, b] = results.map(result => result[field]);
    const format = value => {
      if (romans) return rankNames[value];
      if (fixed) return budgetFormatter.format(value);
      return `${multiplier ? "×" : ""}${number(value, digits)}${unit}`;
    };
    setText(`compare-${key}-0`, format(a));
    setText(`compare-${key}-1`, format(b));
    const delta = b - a;
    const difference = byId(`compare-${key}-delta`);
    const magnitude = number(Math.abs(delta), digits);
    const changed = Math.abs(delta) >= 0.5 * 10 ** -digits;
    difference.classList.toggle("is-different", changed);
    difference.textContent = changed ? `${delta > 0 ? "+" : "−"}${magnitude}${deltaUnit}` : "0";
  });
}

function renderExpeditions() {
  const progressByBuild = builds.map(campaignProgress);
  const progress = progressByBuild[activeBuildIndex];
  const scenario = readScenario();
  const progressPercent = progress.units / 3.6;
  const activeName = buildNames[activeBuildIndex];
  byId("expeditions").dataset.activeBuild = activeBuildIndex;
  setText("overview-build", `сборки ${activeName}`);
  setText("room-detail-build", `Подробности для сборки ${activeName}`);
  setText("progress-value", percent(progressPercent));
  setBar("progress-track", progressPercent);

  const results = missions.map((mission, index) => {
    const result = projectMission(index, progress.units, scenario);
    setText(`mission-${index}-budget`, budgetFormatter.format(result.budget));
    setText(`mission-${index}-length`, result.length);
    setText(`mission-${index}-total`, result.total);
    setText(`mission-${index}-tier`, rankNames[result.tier]);
    return result;
  });
  const result = results[selectedMission];
  const compared = progressByBuild.map(({ units }, index) => index === activeBuildIndex ? result : projectMission(selectedMission, units, scenario));
  renderComparison(compared);
  setText("mission-goal", missions[selectedMission].goal);
  setText("mission-multiplier", number(1 + selectedMission / 4));
  setText("route-length", result.length);
  setText("route-branches", `+${result.branchRooms}`);
  setText("route-pocket", `+${scenario.pocket}`);
  setText("pocket-chance", percent(result.pocketChance));
  result.chances.forEach((chance, index) => {
    setBar(`length-${9 + index}-bar`, chance);
    setText(`length-${9 + index}-chance`, percent(chance));
  });
  result.weights.forEach((weight, index) => {
    setBar(`room-${index}-bar`, weight);
    setText(`room-${index}-weight`, percent(weight));
  });
  progress.contributions.forEach(([, , numerator, divisor, weight], index) => {
    setText(`contribution-${index}-ratio`, `${numerator}/${divisor}`);
    setText(`contribution-${index}-weight`, `${number(numerator * weight / 3.6)} п.п.`);
  });

  clearTimeout(announcement);
  announcement = setTimeout(() => {
    const summary = compared.map((entry, index) => `Сборка ${buildNames[index]}: ${entry.length} на пути, ${entry.total} всего, враги ${rankNames[entry.tier]}.`);
    setText("live-result", `${missions[selectedMission].name}. ${summary.join(" ")}`);
  }, 250);
}

function render() {
  normalizeRanks(builds[activeBuildIndex]);
  renderBuild();
  renderExpeditions();
  document.querySelectorAll("[data-build]").forEach(button => {
    button.setAttribute("aria-pressed", Number(button.dataset.build) === activeBuildIndex);
  });
  document.querySelectorAll("[data-preset]").forEach(button => {
    button.setAttribute("aria-pressed", button.dataset.preset === buildPresets[activeBuildIndex]);
  });
}

function activateTab(tab) {
  document.querySelectorAll("[data-tab]").forEach(button => {
    const selected = button === tab;
    button.setAttribute("aria-selected", selected);
    button.tabIndex = selected ? 0 : -1;
    byId(button.dataset.tab).hidden = !selected;
  });
}

createControls();
initializeParameterHelp();
document.querySelector(".build-switch").addEventListener("click", event => {
  const button = event.target.closest("[data-build]");
  if (!button) return;
  activeBuildIndex = Number(button.dataset.build);
  render();
});
document.querySelector(".presets").addEventListener("click", event => {
  const button = event.target.closest("[data-preset]");
  if (!button) return;
  buildPresets[activeBuildIndex] = button.dataset.preset;
  builds[activeBuildIndex] = makeBuild(button.dataset.preset);
  render();
});
byId("copy-build").addEventListener("click", () => {
  const otherIndex = 1 - activeBuildIndex;
  builds[otherIndex] = structuredClone(builds[activeBuildIndex]);
  buildPresets[otherIndex] = buildPresets[activeBuildIndex];
  setText("build-action", `Сборка ${buildNames[activeBuildIndex]} скопирована в ${buildNames[otherIndex]}.`);
  render();
});
byId("hero-level").addEventListener("input", event => {
  builds[activeBuildIndex].level = Number(event.target.value);
  buildPresets[activeBuildIndex] = null;
  render();
});
byId("build").addEventListener("change", event => {
  const { kind, item, line } = event.target.dataset;
  if (!kind) return;
  const build = builds[activeBuildIndex];
  const rank = Number(event.target.value);
  switch (kind) {
    case "passives": build.passives[item] = rank; break;
    case "weapons": build.weapons[item].ranks[line] = rank; break;
    case "heroines": build.heroines[item].ranks[line] = rank; break;
    case "owned": build.weapons[item].owned = event.target.checked; break;
    case "rescued": build.heroines[item].rescued = event.target.checked; break;
    case "request": build.heroines[item].request = event.target.checked; break;
  }
  buildPresets[activeBuildIndex] = null;
  render();
});
byId("expeditions").addEventListener("change", event => {
  if (event.target.name === "mission") selectedMission = Number(event.target.value);
  if (event.target.id === "branches" && !event.target.checked) byId("risk").checked = false;
  renderExpeditions();
});
document.querySelector(".tabs").addEventListener("click", event => {
  const tab = event.target.closest("[data-tab]");
  if (tab) activateTab(tab);
});
document.querySelector(".tabs").addEventListener("keydown", event => {
  const tabs = Array.from(event.currentTarget.querySelectorAll("[data-tab]"));
  const current = tabs.indexOf(event.target);
  const next = { ArrowLeft: (current + 2) % 3, ArrowRight: (current + 1) % 3, Home: 0, End: 2 }[event.key];
  if (current < 0 || next === undefined) return;
  event.preventDefault();
  activateTab(tabs[next]);
  tabs[next].focus();
});

render();
