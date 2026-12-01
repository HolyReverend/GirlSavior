# Git workflow

Read this guide only when the task requires Git operations. The Git repository is rooted at `GirlSaviorProject/`. The Unreal project is in `GirlSavior/` within the repository.

## Commit messages

Use English for the type and optional scope. Write the summary and body in Russian.

```text
type(scope): описание
type: описание
```

| Type | When to use it |
| --- | --- |
| `feat` | A new gameplay feature |
| `fix` | A bug fix |
| `refactor` | Code restructuring that preserves behavior |
| `docs` | Documentation |
| `build` | Builds, dependencies, or toolchain configuration |
| `ci` | Automated checks and builds |
| `test` | Adding or changing tests |
| `chore` | Repository maintenance or the initial project baseline |

Use the scope to name the affected system, such as `player`, `camera`, `interaction`, `light`, `ui`, or `project`. Omit it if it does not help explain the change.

- Keep each commit focused on one complete change. Commit related C++ code and assets together.
- Aim for a subject line of 72 characters or fewer. Leave off the trailing period.
- Start the summary with an action verb such as «добавить», «исправить», or «настроить».
- Separate the body from the subject with a blank line. Use it to explain the reasons, relevant constraints, and significant checks performed.
- Leave dates, author names, and the commit hash out of the message. Git records them as metadata.

### Examples

```text
feat(interaction): добавить поворот отражателя по нажатию E
fix(ui): скрывать подсказку после потери цели
refactor(interaction): вынести проверку доступности цели
build: добавить скрипт сборки редактора
docs: уточнить правила работы фонаря
```

## Work reports for commits

Before committing, check the three active folders in the [work report routes](WorkReports.md). Include ignored files in this targeted search. Find reports whose described changes overlap the staged diff and use the relevant details when drafting the message.

After a successful commit, compare the actual committed changes against each matching report, including reports omitted from the message. If the commit and any earlier commits together cover all the changes described, record the covering hashes in the report and move it to `Reports/Commited/`, adding `_commited` before `.md`. For partial coverage, record the hash and the changes still pending, and keep the report active until those changes are committed. If coverage is uncertain, keep the report active until it can be verified from history. A failed commit leaves reports in place.

After the final commit in a batch, check the active folders for any other reports covered by the batch. Use the same coverage check for each. Write the publication report directly in the archive as specified in the work report routes.
