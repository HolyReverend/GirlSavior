# Documentation rules

Keep one durable result per significant outcome. Use a dated section in an existing owner when possible. Summarize small work in chat. Give each document one coherent topic. Start with the owning page or section. Use the [documentation index](../Docs/README.md) to find unfamiliar topics.

When writing or revising a technical plan for a mechanic or roadmap step, use the [technical planning guide](TechnicalPlanning.md).

| Location or content | Language |
| --- | --- |
| Game design and open-item cards | Plain Russian |
| Technical documentation and Codex instructions | Clear English |
| Git messages | Follow the task-specific guide |

## Ownership

| Information | Owner |
| --- | --- |
| Premise and core loop | [Concept](../Docs/GameDesign/ConceptDesign.md) |
| Player-facing rules and balance targets | [Game design mechanics](../Docs/GameDesign/GameDesign.md) |
| Current code, asset wiring, and shared integration | [Architecture](../Docs/Technical/Architecture.md) and its topic pages |
| Delivery scope and order | [Roadmap](../Docs/Technical/DevelopmentRoadmap.md) |
| Stage implementation and technical tuning | [Feature plans and topic files](../Docs/Technical/README.md) |
| Results, test conditions, and acceptance | Dated technical execution records |
| Pending decisions and remaining checks | [Open items](../Docs/OpenItems/Index.md) |
| Workflows and conventions | The relevant guide in `Codex/` |

Keep detailed rules, numbers, conditions, and exceptions with their owner. Link from related topics, indices, and examples. Label design targets and proposals, date observations, and use the [open-item workflow](OpenItems.md) for unresolved decisions and verification gaps.

## Changes and evidence

- Verify newer acceptance records before changing an implementation summary. State the tested scope. Link to the acceptance record from playtest cards and keep the remaining checks on the card.
- Record generated build and test outputs as repository-relative paths in code spans. Use clickable links for retained evidence available to readers of the repository. See [cleanup and retention](../Docs/Technical/ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance).
- When moving a page or section, check incoming links and anchors from documentation, open items, and agent guides. Preserve machine-read table formats and rerun their checkers.
- When validating external API references, match the returned symbol and version. If the site serves a JavaScript shell, inspect the rendered page or its public documentation API.
- Move superseded pages to `Archive/OldDocs/` after preserving any still-current material with its owner. Retain dated decision and acceptance history with the project records. Keep active navigation pointed to current owners.
- Keep general task routes in `AGENTS.md` and subject-specific routes in the [documentation index](../Docs/README.md).
