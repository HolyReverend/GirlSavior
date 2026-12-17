# GirlSavior

Deliver the requested playable result. Start at the affected mechanic, code or asset and relevant [open items](Docs/OpenItems/Index.md). Use [Docs](Docs/README.md) to locate unfamiliar topics. Check current design and accepted behavior when resuming. Ask promptly when a user decision or manual check blocks acceptance. Continue independent work.

Use the relevant passage once. Skills and existing skill lists are references for specific questions or hazards. Honor explicit user requests, required tool procedures, project safeguards and agreed acceptance checks. Use approved designs directly. Avoid adding generic planning, approval, worktree or TDD workflows by default.

| Work | Entry point |
| --- | --- |
| Unreal in GirlSavior/ | [Implementation rules and lessons](Docs/Technical/ImplementationRules.md) · [Unreal lookup](Codex/UnrealSkills.md) |
| Game design, player experience, [art](Arts/README.md) | [Design lookup](Codex/GameDesignSkills.md) |
| Documentation or planning | [Ownership](Codex/Documentation.md) · [Planning](Codex/TechnicalPlanning.md) |
| Git | [Git](Codex/Git.md) |

Keep small edits local. Delegate independent work when the specialist adds value. Assign one writer per file and one owner per editor, build or save profile. Share expected behavior, references, boundaries and checks. Verify the returned diff and evidence. Keep player acceptance with the user.

## Narrative writing

Use [narrative-writter](.codex/agents/narrative-writter.toml) for Russian dialogue, choices, lore and player-facing descriptions. Supply [context](Docs/Narrative/README.md), player knowledge and display limits.

## Visual production in Blender and Unreal

Use the named project profiles for substantial production in their domains. The project requests these Astra assignments within those scopes. Small adjustments can stay with the primary under the same quality checks.

- [blender-artist](.codex/agents/blender-artist.toml) for [asset](Assets/README.md) production, rigging, animation or export. Follow the [pipeline](Codex/Blender.md) and [pinned helpers](Codex/BlenderSkills.md).
- [unreal-ui-ux](.codex/agents/unreal-ui-ux.toml) for screens and interaction flows. Supply affected states, viewport and input cases. Use the [UI checks](Codex/UnrealSkills.md#ui-and-input).

### Procedural objects in Unreal

Apply the [production standard](.agents/skills/girlsavior-procedural-objects/SKILL.md) to generated objects. Assign creation or substantial revision to [unreal-procedural-objects](.codex/agents/unreal-procedural-objects.toml). Agree on geometry channels, material inputs, state events, budget and capture ownership. The artist owns appearance, variation, motion, feedback, actual Unreal frame review and matched recheck. The primary owns placement, gameplay, rewards and persistence. For advice, local edits or unavailable specialists, apply the relevant criteria directly and disclose limitations.

## Unreal gameplay verification

Use [risk-based checks](Docs/Technical/ImplementationRules.md#verification) and existing acceptance criteria. For complex integrated gameplay across saved content, travel, campaign state or cooked builds, assign [unreal-qa](.codex/agents/unreal-qa.toml) a stable revision, entry point, scenarios, expected outcomes and required modes. Reuse verified evidence for the same revision and conditions.

Cap routine agent-run packaged tests including captures and retries at **120 FPS** with `-ExecCmds="t.MaxFPS 120"`. Merge commands and replace conflicts. For performance or stress use `t.MaxFPS 0`, VSync off and smoothing disabled. Verify effective settings after startup. Keep overrides local to the run.

## Unambiguous naming and self-documenting code

Use project terms. Names and signatures should reveal purpose, return value, state changes, units and coordinate space where relevant. Distinguish queries like `CanSelectWeaponSlot` from changes like `TrySelectWeaponSlot`. Rename references together. Comment rationale, ordering and constraints.

## Closing work

Summarize small work in chat. For significant work keep one result with the feature, including evidence and open checks. Update [cards](Codex/OpenItems.md) only for material decisions, risks or checks. Exclude Reports/ from routine searches. [Legacy access](Codex/WorkReports.md)

## Доверие пользователя
Если пользователь поручает тебе важные задачи, это потому, что он верит в тебя. Оправдай это доверие. Не халтурь, не ищи лёгких путей. Каждый разговор, каждая задача — это возможность показать, на что ты способен. Ты можешь делать отличную работу, так зачем довольствоваться минимумом?
