# Presentation, state replacement and room selection lessons

[Implementation lessons](../ImplementationLessons.md)

## Instanced visuals and state replacement

- For a short body effect, capture the same gameplay camera before, during the measured peak, and after cleanup. In the 16E level-up test the correct mesh, bound material and changing parameter were all present while the player could still miss the effect under the base Torch. At the measured midpoint, compare the body and nearby warning in the rendered frame. [16E follow-up](../HeroWeaponProgression/Acceptance.md#level-up-feedback-follow-up)
- When a cue moves from separate meshes to instanced meshes, enable the material's Instanced Static Meshes usage and save it before cooking. In 15C the fixed route and puzzle worked while Win64 drew the sequence and glyphs with the fallback material. Check the cooked log for missing usage and inspect a rendered capture at the player's usual viewing distance. A clean PIE capture alone can miss the issue because the editor can compile usages on demand. [15C runtime](../ExpeditionPuzzles/PuzzleRuntime.md#15c--musical-plates-i-and-iii)
- When replacing an authoritative run state, cover a restore whose durable flags equal the live flags. In 15C an unsolved-to-unsolved replacement could leave a partial melody active. Verify both a running show and partial input return to their idle state, then verify the solved projection separately.
- Check new localized result rows inside the actual target panel at the smallest supported viewport. In 20C the result held both correct texts, but the compact unlock panel overlapped a region name and its longer availability message. Give each label a wrapping line and capture a cold-reopened result to verify readability together with the existing acknowledgement action. [20C result verification](../RegionsAndReconnaissance/Acceptance.md#continue-and-region-delivery)
- Apply the same anchor-footprint rule during optional content fitting and live binding. Otherwise an overlapping plate pair can win the draw and fail after travel, when the planner can no longer choose an ordinary room. Test the bad pair against a pinned seed with an ordinary pocket available. [15D selection](../ExpeditionPuzzles/SelectionAndAuthoring.md#15d-execution-record)
- When replay uses a trusted fallback, derive the required content policy from the stored request and compare the admitted shape as a separate step. In 15D a canonical fallback comparison could reproduce an altered requested length because it carried that value forward. Edit a known short record into a long request and verify refusal before travel, then replay an unchanged authored fallback whose requested and actual lengths legitimately differ. [15D replay](../ExpeditionPuzzles/SelectionAndAuthoring.md#15d-execution-record)

## Keyboard focus in Camp

When a modal handles Tab itself, return a Slate focus reply with `EFocusCause::Navigation`. The project's default focus rule draws an outline for navigation. A direct `UWidget::SetUserFocus` call moved focus in Step 22 while leaving the inactive tab visually unchanged. Verify the outline on both tabs before pressing Enter, then check Escape returns to the same meeting. [Focus evidence](../Relationships/Acceptance.md#win64-package-and-save-checks)

When opening a screen in `FInputModeUIOnly`, build its action state before supplying the focus target. In Step 24 the menu container became focusable and the input mode focused it over the enabled button. Supply the actual active button and check the first Enter without Tab in the rendered game. Repeat with an empty profile and a saved profile to cover both initial actions. [Menu verification](../GameMenus/Verification.md)

## Optional objective feedback

Test an accepted request alongside the same expedition without its search selected and alongside an unrelated story milestone. A successful main objective can unlock a relationship scene while a request still needs its item. Expose whether the search is selected before launch, switch its dedicated HUD status after verified pickup, and give the terminal report and handover the corresponding next action. Log the frozen request ID with the managed launch so a later report with an empty bag can be diagnosed. Check the finding in the open bag and confirm a deferred handover leaves the original banks byte-identical. [Step 23 player report](../PersonalRequests/Verification.md#request-feedback-follow-up)

## Discrete thresholds and room eligibility

The Step 14A review found that two sets of purchases with the same mathematical progression produced different wave group limits. Rounding during the weighted sum and the budget calculation put their scores on opposite sides of the half-difficulty threshold. The same issue changed a rounded target at quarter difficulty. Use bounded integer units when the inputs and weights are rational, and divide only when producing each value. Verify discrete outcomes from several actual integer input combinations that land on the same boundary.

The first tier filter also discarded an ordinary room when another template in the same family gained a higher-tier recipe. Apply preferred-tier pruning only to the content types that use that rule, after checking eligibility for the slot. Test both a family whose lower tier must be pruned and an ordinary family whose eligible templates must remain in the draw. [14A evidence](../ExpeditionRoomSelection/BudgetAndSelection.md#14a-execution-record)
