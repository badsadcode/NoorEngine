# NoorEngine Devlog #109 — The autopilot was cheating

**Date:** 2026-12-12
**Build / commit:** Gameplay foundations, part 10a: NoorPlatformer, a small game

## This week we actually did

**Part 10 started: the samples grow into small games**, using everything milestone 9 built. First up, NoorPlatformer
(Tom's skeleton and his hand-drawn tiles):

- **A second level**, a cave with three pits, spikes, a shelf and a dim brick back wall. The first level's door takes
  you there with a fade. The hero is *kept* between levels, so your coins and your time come along.
- **Checkpoints.** Spikes and pits no longer just bounce you: they send you back to the last torch you passed.
- **A pause menu.** Esc (or a gamepad's Start) stops the game, clock and all. Resume, or start the run over.
- **A best time**, saved between runs: "New best: 17.4 s", and the menu shows the one to beat.

![The pause menu over the cave: Paused, Best run: 17.4 s, Resume (highlighted) and Restart run; the hero back at the start after falling into a pit](img/devlog109_pause_menu.png)

![The cave: a dim brick back wall, the hero on a plank shelf, a torch checkpoint on the ground below](img/devlog109_cave.png)

## Sage vs. Reality

**The autopilot was cheating, and nobody knew.** The sample plays itself until you touch a key, and a test checks
that it reaches the door. It always did. Then spikes started sending you back to a checkpoint, and the autopilot ran
into the same spikes forty times in forty seconds.

It turned out it had *always* landed on those spikes. The old spikes bounced you up and back, right onto the step
before them, and it simply tried again, and the second try worked. With checkpoints there was no second try. Its
list of take-off points had never been right.

So it doesn't use a list any more. It **looks ahead** with a raycast, like a player would:

- the ground ends or drops away: jump, at the very edge;
- spikes just ahead: jump;
- a step up: a small hop, just high enough, walking in the air so it doesn't sail over a short step.

It also looks *past* coins and torches, which are triggers, not ground. My first version thought a coin was a floor,
and that a tall checkpoint was a bottomless pit. Now it finishes both levels with no ouches at all.

**And my cave was unfair.** Its third pit sat exactly where a leap off the shelf comes down, and the second
checkpoint was where you fly over it, so falling sent you all the way back to the first. The pit moved 3 m, and
checkpoints are now tall gates: passing over one in a jump still counts.

**One test change:** the golden picture taken 5 seconds into Level 1 changed, because the new autopilot gets further
(4 coins instead of 3, mid-jump). Same level, same art, just better driving.

**Not yet:** a Quit button (a script can't quit the game yet; that's on the list for the milestone review).

## Alden discovers ...

**... checkpoints.** He's stopped worrying about the spikes. He has started worrying about the torches.
