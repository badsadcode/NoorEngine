# NoorEngine Devlog #112 — Start here

**Date:** 2026-12-12
**Build / commit:** Gameplay foundations, part 10d: First-Person and Third-Person templates

## This week we actually did

**Two new ways to start a 3D game.** New Project (or `noor_cli new --template ...`) now offers:

- **First-Person:** a small walled yard (crates, a ramp, steps, a sun) and you in it, at eye height. Walk, run, jump,
  look with the mouse. And **interactions**: look at the door and the HUD says "E: Door"; press E and it swings open
  (it's a real hinge, so its collider turns too). The lamp switches off and on. Tag anything `interactable`, give its
  script an `interact()` function, and it joins in.
- **Third-Person:** the same yard with Ward, our test character, walking it, the camera orbiting behind him, idle, walk
  and run blending with his speed. It's the editor's Create ▸ Player as a whole project.

Both use the **same player scripts as the editor's Create ▸ Player**. The template maker reads them straight from the
editor's code, so there's one copy to keep right, not two.

![First-Person: looking through the doorway as the wooden door swings open, the yard beyond](img/devlog112_fp.jpg)

![Third-Person: Ward walking away across the yard, his shadow beside him, crates and a ramp ahead](img/devlog112_tp.jpg)

## Sage vs. Reality

**Was Create ▸ Player rubber-banding too?** Yesterday Tom caught Alden sliding ahead of himself and snapping back:
clips that carry their own forward motion, played while a script moved him. Create ▸ Player moves Ward by script in
exactly the same way, so I had to know. The Third-Person template's test now walks Ward with a simulated stick and
measures where his hips are: **right over the player, to the millimetre.** Ward's clips play in place. Phew, and now
it's checked every run rather than hoped.

**A ten-line door.** The door is my favourite small thing this week: a hinge entity with a kinematic body, a collider
offset to where the door is, and a tween on its angle. No door component, no special physics. That's what milestone 9
was for: small parts that add up to things.

**Not yet:** picking Lua or C# when you create a project (these two are Lua), and the rest of spec 24.1's list (Empty
3D, Vehicle, Multiplayer...), each when there's something worth starting from.

## Alden discovers ...

**... a door that opens when you ask nicely.** He has said "E" to every door in Thornwake since. None of them
noticed.
