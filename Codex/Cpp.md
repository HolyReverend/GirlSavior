# C++ and Blueprints

- Prefer C++ for core gameplay rules and reusable systems.
- Use Blueprints for editor-side composition, asset setup, and presentation where practical.
- Expose the properties and functions that designers need to configure or use a system. Keep each gameplay rule in one place.

## Memory and resource management

Every C++ implementation, refactor, and code review must check memory and resource management in the affected code, including ownership and cleanup in affected callers. Complete this review before closing the task. Match the depth of verification to the risk of the change.

- **Ownership and lifetime.** Identify who owns each affected object or resource and when ownership ends. Follow Unreal's garbage collection rules for `UObject` references. Use a reflected `TObjectPtr` field (`UPROPERTY`) for persistent strong references where appropriate and `TWeakObjectPtr` for non-owning references that can expire. Validate references at the point of use. Use RAII for native resources so their owners release them on normal exit and failure.
- **Cleanup and deferred work.** Pair registrations and acquisitions with the appropriate unbind, timer clear, cancellation, or release. Check the lifecycle boundary that owns the work, such as actor `EndPlay`, widget removal, or subsystem `Deinitialize`. Make cleanup safe if it can run twice. Cancel pending work where supported and guard callbacks against expired owners or stale world and expedition run IDs. Resolve gameplay `UObject` references on the game thread before using them in asynchronous completions.
- **Retention and growth.** Look for leaks, dangling references, access after destruction, and ownership cycles that keep resources alive. Give caches, queues, and other collections that grow during play a clear limit, expiry, or reset tied to their owner.
- **Verification.** For lifecycle changes, exercise the relevant early exit and repeated setup and cleanup with focused Unreal Automation tests or Play In Editor (PIE). For example, return from an expedition to Camp and launch again when changing run-scoped callbacks. Use static analysis or sanitizers when applicable and supported. Use Unreal Insights Memory Insights when investigating suspected leaks or growth across repeated runs.
- **Reporting.** Record the scope reviewed, the checks run and their outcomes, and any relevant checks that could not be run, with the reason and the remaining uncertainty.
