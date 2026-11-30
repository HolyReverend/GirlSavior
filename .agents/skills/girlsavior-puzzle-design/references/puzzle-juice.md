# Puzzle juice

Design the smallest readable response first. Start at the object the player acted on. When a distant result matters, lead the eye from the input to that object with a visible connection, a short sequential reaction or a stable marker. Leave the new state readable after the transient effect ends.

| Event | What the player should understand | Candidate response |
| --- | --- | --- |
| Input accepted | The intended object moved or registered | A snap into the new pose and a short local click |
| Blocked input | Why the action cannot work right now | A stable blocked pose or icon and a short contextual reason |
| Useful progress | Which part worked and what is still open | A persistent segment, illuminated shape or visibly changed prop |
| Miss or reset | Where the attempt went wrong and how to try again | Mark the affected object or step, then show the recovered state |
| Solved | The rule was satisfied and the path or prize is ready | A short response that travels through the mechanism and ends at the gate or chest |
| Reward collected | The chest is empty and the loot was granted | Keep the lid open and use the normal pickup feedback |

## Tune by event and repetition

- Give frequent inputs immediate, short responses. Use accent motion or a sound after the visible state change when it helps the player follow cause and effect. Choose timing in the gameplay camera while moving and retrying. Keep the mechanic responsive during decorative motion and distinguish puzzle cues from attack warnings.
- Use stronger contrast, motion or sound for a meaningful milestone. Reserve the longest or loudest reaction for a single payoff. With sound muted or motion reduced, keep the same information through a stable pose, symbol or readable connection. Leave the door, threat and next interactable visible throughout the effect.
- Let the environment carry the joke. Tie the gag to the actual cause, such as a prop responding to the stray beam. Give every accepted action and miss a functional cue even when the expressive layer is throttled. Assign a short gag or heroine line to a first miss, an unusual outcome or success when it fits the room. Use a cooldown or simpler repeat where needed. Make the joke understandable through the event and keep dialogue out of the player's deduction and active combat warnings.
- Trigger expressive responses on state transitions. Persistent state should look correct on room return or checkpoint restore. Play the solve and reward flourishes when those events happen in play. If a later load restores an earlier unsolved checkpoint, a new solve can legitimately play again.

## Worked example from the current design

In [Musical Plates](../../../../Docs/GameDesign/Mechanics/Expeditions/Puzzles/MusicalPlates.md), the input and the failure need to answer different questions. A correctly stepped plate answers “did my step count?” with the next filled mark and a localized note. A wrong step answers “where did the attempt stop?” by marking the failed position before the sequence clears. The carved face can give a brief offended sigh at the miss. A shorter reaction on frequent retries is a tuning option to test. After the last correct step, the short chord leads into the chest appearing by the resonator. The persistent marks, symbols and chest state keep those outcomes legible with the sound off.

Test the first wrong step, several quick retries, and a solve after an interruption. Ask the player what registered, when they can restart and whether the chest is ready. If they can answer with an effect muted or reduced, compare the restrained and fuller versions for clarity and comic timing.
