# GirlSavior

Develop GirlSavior through vibe coding with Codex.

- [GirlSavior/](GirlSavior/) contains the Unreal project.
- [Docs/](Docs/) contains game design and technical documentation.
- [Codex/](Codex/) contains detailed instructions and project context for Codex.
- [Arts/](Arts/README.md) contains game artwork, character art, and the project's visual direction.
- [Assets/](Assets/README.md) contains editable game asset sources and project asset libraries.

Before starting a task, use the matching route below. If you know the target document, open it directly and read the relevant section. Reuse the context already loaded. Follow links when you need the referenced rule or evidence. Limit searches to the relevant area and exclude [work reports](Codex/WorkReports.md) during routine searches.

For work that touches a project system, check the matching topic in the [open-item index](Docs/OpenItems/Index.md). If the task names a card, open it directly. Read a card when it can affect the task through a decision, risk, or check. Record material findings and update affected cards using the [open-item workflow](Codex/OpenItems.md).

When progress requires a user answer, decision, or manual check, promptly ask a direct question in the chat with concise answer options. Do not remain silently thinking or waiting for unrequested user action. State what is needed and why. Continue independent authorized work while waiting, but leave dependent work pending until the user answers; do not treat silence as confirmation or claim an unperformed check passed.

At the end of every task, create the required [work reports](Codex/WorkReports.md). Follow the access rules in that guide when reading or searching reports.

| Task | Read |
| --- | --- |
| Design or review mechanics, progression, combat, game feel, levels, puzzles, concept art, UI, UX, HUD, accessibility, sound or visual cues | [Game design skill routing](Codex/GameDesignSkills.md) |
| Create, rig, animate, validate, or export GirlSavior 3D assets in Blender | [Blender skill routing](Codex/BlenderSkills.md) · [Blender pipeline](Codex/Blender.md) |
| Inspect, change, build, test, or run the Unreal project | [Technical implementation rules](Docs/Technical/ImplementationRules.md) · [Unreal skill routing](Codex/UnrealSkills.md) |
| Plan, create, review or polish a procedural object in Unreal | [Procedural object workflow](#procedural-objects-in-unreal) |
| Locate game design or technical documentation when the target is unknown | [Project documentation index](Docs/README.md) |
| Create or update the development roadmap or an implementation plan | [Technical planning guide](Codex/TechnicalPlanning.md) |
| Write or update documentation or Codex instructions | [Documentation rules](Codex/Documentation.md) |
| Work with Git | [Git workflow](Codex/Git.md) |

For Unreal work that needs a design decision or a review of what the player experiences, also open the matching section of the [game design skill guide](Codex/GameDesignSkills.md).

## Narrative writing

Delegate to [`narrative-writter`](.codex/agents/narrative-writter.toml) when GirlSavior needs Russian-language dialogue, player choices, in-game descriptions of items, abilities, weapons or characters, or lore. Start from the [narrative index](Docs/Narrative/README.md). Provide the scene or display context, the character or mechanic references, what the player knows, and any length or file constraints.

## Visual production in Blender and Unreal

- For generated objects follow [Procedural objects in Unreal](#procedural-objects-in-unreal).
- Delegate to [`blender-artist`](.codex/agents/blender-artist.toml) when an assigned GirlSavior asset needs direct Blender work, such as modeling, retopology, UVs, texturing, rigging, animation, or Blender-side export. Supply the reference, target scene, allowed outputs, and asset acceptance checks.
- Delegate to [`unreal-ui-ux`](.codex/agents/unreal-ui-ux.toml) when the task implements or refines a player-facing interface directly in Unreal, including menus, HUD, widget layouts, visual states, focus, navigation, or accessibility. Supply the approved player flow, affected screens, and the input and viewport cases to check.

Use the named Astra profiles for these GirlSavior assignments. Give one agent ownership of each assigned live editor session and verify its results before integrating them.

### Procedural objects in Unreal

Use [girlsavior-procedural-objects](.agents/skills/girlsavior-procedural-objects/SKILL.md) as the shared production standard for generated props, architectural parts and interactive assemblies, including editor tools, runtime generators and experiments.

- **Planning, consultation or read-only review.** Apply the skill directly. A request to review and fix includes implementation.
- **Creation or visual revision.** Delegate the object's visual production to [`unreal-procedural-objects`](.codex/agents/unreal-procedural-objects.toml) (GPT-6.3 Astra, medium). This includes geometry, materials and instances, variation, moving parts, object-local effects and action feedback. A change to the finish or motion alone qualifies. If the user disables delegation or the profile is unavailable, the primary applies the same standard and discloses any availability limitation.
- **Adjacent work.** Use the existing routes for placement, route assembly, imports, concept art, general engine work and gameplay rules alone. In mixed tasks split at the object boundary. For example, the specialist builds a chest and shows its confirmed opening. The primary integrates its placement, eligibility, rewards and persistence.

The primary supplies the references, gameplay events, constraints, budget, permitted files and assets, test cases and owners of the editor, builds and captures. Keep one writer per file. Agree on mesh channels, material inputs and the state interface before splitting implementation. The specialist remains responsible for visual consistency across the assigned parts.

The specialist inspects actual Unreal captures against the concept and performs the detail pass. If another owner captures the views, return them to the specialist for inspection, corrections and a matched recheck. Keep visual verification open when evidence is missing. The primary coordinates builds and comparative measurements, arranges independent review and [gameplay QA](#unreal-gameplay-verification) as applicable, verifies the evidence, integrates the result and owns reports. Record reusable production lessons in the relevant skill reference and link to project evidence. Leave player acceptance to the user.

## Unreal gameplay verification

Cap routine agent-run packaged tests at **120 FPS**, including offscreen runs, captures and retries. Use `-ExecCmds="t.MaxFPS 120"` or merge the command into the existing launch arguments, replacing any conflicting cap. Run performance measurements and stress tests **uncapped** with `t.MaxFPS 0`, VSync off and frame smoothing disabled. Check the effective limit after startup, especially when reusing scripts or test profiles. Keep overrides local to the test run and leave player settings unchanged.

Delegate to [`unreal-qa`](.codex/agents/unreal-qa.toml) after a substantial GirlSavior change is stable and its acceptance criteria require an end-to-end gameplay run. Use it when code must work with saved maps, Blueprints or Data Assets, when a route crosses travel and campaign saves, or when behavior must be confirmed in a Win64 Development build.

Assign the exact revision, player entry point, scenarios, expected results, and required execution modes. Give the agent exclusive use of any assigned editor session and separate save and output paths. The primary verifies the material evidence and records any separate player acceptance.

## Unambiguous naming and self-documenting code

Give variables, parameters, functions, types, and modules names that make their purpose clear at the point of use. A function's name and signature must tell callers what it does, what it returns, and which state it changes. Name variables and parameters for what their values represent. Include the unit, coordinate space, or scope when callers need it to use the value correctly.

Use the project's established terminology consistently so the same concept is easy to find across the repository. If similar operations can be confused, name the difference that matters to callers. For example, `CanSelectWeaponSlot` checks whether a slot can be selected, while `TrySelectWeaponSlot` attempts to change the active slot. When an identifier's purpose changes, update its name and references in the same refactor.

If a comment is needed to explain what the code does, clarify the names or simplify the code. Use comments to explain rationale, external constraints, and non-obvious guarantees such as event ordering.

During review, check whether a reader seeing a call for the first time can infer the expected result and distinguish it from similar calls using the name, signature, and arguments alone.

## Доверие пользователя
Если пользователь поручает тебе важные задачи, это потому, что он верит в тебя. Оправдай это доверие. Не халтурь, не ищи лёгких путей. Каждый разговор, каждая задача — это возможность показать, на что ты способен. Ты можешь делать отличную работу, так зачем довольствоваться минимумом?
