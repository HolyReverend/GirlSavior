# Technical planning for GirlSavior

Use this guide when writing or revising implementation documentation for a mechanic or roadmap step. Write in clear English for an implementer with limited project context. Give enough detail to carry out the work in Unreal and verify the result.

## Establish the starting point

- Start from the requested [roadmap step](../Docs/Technical/DevelopmentRoadmap.md) when one is specified. Link the exact [game design](../Docs/GameDesign/GameDesign.md) documents that govern the mechanic. Check relevant [open items](../Docs/OpenItems/Index.md). Flag unresolved decisions or tuning targets before an implementer depends on them.
- Read the relevant [current architecture](../Docs/Technical/Architecture.md), [implementation rules](../Docs/Technical/ImplementationRules.md), and existing code and asset references. Use the project's Unreal version and conventions. Identify the existing entry points, systems, data and assets to reuse. Clearly mark proposed types, paths and behavior.
- When creating or updating the development roadmap or any plan that integrates Blender assets, review the [Blender asset register](../Assets/Blender/AssetRegister.md). Apply the [roadmap integration rule](../Docs/Technical/DevelopmentRoadmap.md#blender-asset-integration) before scheduling asset-specific integration work.
- Keep each numbered roadmap step in one section. After player acceptance, move the step to the [playable baseline](../Docs/Technical/Roadmap/PlayableBaseline.md) with its evidence link. Update the roadmap's next step and any links that pointed to the old section. Leave remaining checks with their open items.

## Carry the step's intent into implementation

- In the roadmap row or its linked scope, state why the step exists in one sentence and link to the exact GDD section or recorded decision that established it. Carry that purpose into the detailed plan and give each material requirement an observable acceptance check.
- When a step brings existing behavior into line with an updated GDD, record the design date or revision checked, the current behavior, the target change and the rules that still apply. Use the same representative scenario before and after the change where practical. Update the affected acceptance checks when the design changes. Record the owning step and check for any requirement deferred from the current scope.
- Recheck the governing GDD when implementation begins or resumes. Reconcile relevant changes with the detailed plan before acting on them. Surface conflicting requirements and unverified checks in the owning open item.

## Build the plan package

For a new mechanic or a full roadmap step, put `ImplementationPlan.md` and three to five companion Markdown files in one feature folder under `Docs/Technical/`. Give each companion one coherent topic. Use the existing package structure for a targeted revision.

- **`ImplementationPlan.md`** owns the goal, scope, links to design and roadmap, a short architecture summary, dependencies, delivery order and integrated acceptance criteria. For each pass, state what it delivers, link directly to the companion file or section with the instructions, and give the check required before dependent work starts.
- **Companion files** own detailed contracts and steps for their topics. Typical topics include architecture and lifecycle, gameplay and data, integration with existing systems, and Unreal authoring and presentation. Put each contract in one place and link to it from other documents.

When verification uses a packaged test build, include [test build cleanup after roadmap acceptance](../Docs/Technical/ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) in the closeout.

## Specify how the systems fit and how to build them

- Identify which C++ class, component, subsystem, or asset owns each rule and piece of state. Describe who reads or changes it, the data flow, and the points where systems connect. Name the real entry points and the order of calls or events where it matters. Cover initialization, cleanup, and failure or retry paths relevant to the feature.
- For each area, identify files, classes and asset paths to create or change. Describe the C++ and Blueprint responsibilities and the steps in Unreal Editor, including relevant defaults, references, map placement and saved asset wiring. Follow [gameplay naming](ProjectLayout.md#gameplay-class-and-blueprint-names) for proposed classes and Blueprints.
- Specify the existing behaviors and contracts the change must preserve. Account for existing assets and saved data when affected. Include checks through the normal gameplay entry point and focused checks of changed integrations. Give the starting conditions, action and expected result, and identify any manual acceptance needed. Keep planned checks distinct from recorded results.

## List required skills in every plan document

Add a `Required skills` section to `ImplementationPlan.md` and every companion. Name the skills by their exact IDs and say what work requires each one. The main plan covers skills used across the step and for acceptance. Each companion lists the skills required for its own implementation, authoring and checks. Use the [Unreal](UnrealSkills.md) and [game design](GameDesignSkills.md) skill guides to choose them. The implementer may use additional relevant skills as the work calls for them.
