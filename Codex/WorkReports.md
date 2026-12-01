# Work reports

At the end of each task, create a short Markdown report for each area it affected. Choose the WorkType by the area changed or inspected. Choose the folder by the outcome for that report.

| Area | Active folder for pending changes | WorkType |
| --- | --- | --- |
| Unreal project code, assets, configuration, and builds | `Reports/Project/` | `Project` |
| Game design and technical documentation | `Reports/Docs/` | `Doc` |
| Codex instructions and workflow, including root `AGENTS.md` | `Reports/Codex/` | `Codex` |

- If any repository changes described in the report still await a commit, write it in the active folder for its area. List the changed paths and what changed.
- If all described changes are already committed, write the report directly in `Reports/Commited/` with the suffix `_commited.md` and record the covering commit hash or hashes. This includes reports summarizing a commit or publication.
- If the task produced only local work such as an inspection, discussion, or verification, write its report directly in `Reports/NoCommit/` with the ordinary filename. Checks accompanying a repository change belong in the report for that change.

Follow the [Git workflow](Git.md#work-reports-for-commits) to close active reports.

Use `Report_<WorkType>_<yyyy_MM_dd_H_mm>_<JobName>.md` with the local task completion time in Europe/Moscow. Use a short English PascalCase job name and an hour without a leading zero. Example `Report_Doc_2026_06_11_8_22_DesignAddMovement.md`. If the name already exists, use a more specific job name and create a new file.

Record what was done, which files or assets changed, and the checks actually run with their results. Note any outstanding work. Write game design reports in plain Russian and other reports in clear English. Report writing belongs to the task it describes. Creating a report alone does not activate the Unreal, documentation-index, or Git routes. Read this guide directly when writing reports.

Create the matching folder if it is missing. Reports are local files under the root `Reports/`, which Git ignores. Exclude that tree from routine searches and context gathering. Read or search reports only when the user explicitly asks or when preparing a commit or closing its reports under the [Git workflow](Git.md).
