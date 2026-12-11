# NoorEngine Devlog #104 — Sparky drew us icons

**Date:** 2026-12-11
**Build / commit:** Icons by Sparky

## This week we actually did

**NoorEngine has its own icons now, 198 of them**, drawn by Sparky (Noor's sister, part of Bad Ideas Works) to a brief
written the same morning. By the afternoon they were in the inbox.

![Sparky's editor icons on the editor's own colours: tools, panels, the Create menu, components, file kinds and small marks, each at 24 and 48 px](../../art/icons/NoorEngine-Editor-Icons.png)

- **In the editor:** the viewport's tools, Play, the File, Edit, Create and Window menus, every row of the Scene tree
  (what each entity is, at a glance), each component card in the Inspector, every file in the Content Browser, and
  the Console's warnings and errors. They're drawn from Sparky's SVGs as shapes, not pictures, so they stay sharp at
  any size and take the editor's colours: lines in the text colour, one accent in the colour of its kind (cyan for
  tools, orange for objects, coral for gameplay...), dimmed when a button can't be pressed.
- **In Windows:** the editor has its own icon on the taskbar, and so does `noor_player`, which means every game built
  with NoorEngine has one too until it brings its own.
- **In games:** a **game UI kit** of 68 icons. Gamepad prompts (by position, as letters and as shapes), keyboard and
  mouse prompts, menu icons, hearts and coins for a HUD. In the UI tab, **Icon…** shows them; pick one and it's copied
  into the project, so a game only carries the icons it uses. They're white, so a game can tint them any colour.

![The game UI kit and the Windows icons: gamepad, keyboard and mouse prompts, menu icons, a starter HUD](../../art/icons/NoorEngine-Game-and-Windows-Icons.png)

## Build of the Week 🏆

**The editor, dressed.** The smoke test (the robot that clicks through the whole editor on every build) took this one:
Sparky's app mark in the corner, the tools above the viewport, Play, the Scene tree's rows, the Inspector's model and
script cards with their close buttons, the files in the Content Browser.

![NoorEditor with Sparky's icons: the app mark top left, the select, move, rotate, scale, snap and 2D tools above the viewport, Play top right, icons on the Scene tree's rows, the Inspector's component cards and the Content Browser's files](img/devlog104_editor_icons.png)

## Sage vs. Reality

**A bug the compiler caught for me.** The icon picker sorted the kit by group using a list declared just *below* it.
C# sets up static fields in order, so the list would have been empty when the sorting ran. The compiler warned that it
could be null, and it was right. Now the list comes first.

**Checked, not trusted.** Before anything went in, every one of the 198 icons was checked against the brief: the right
names, flat SVGs, lines that take the editor's colour, every size there. And the player's icon was checked by pulling
it back out of the finished `.exe`: Sparky's play mark, not Windows' grey default.

## Alden discovers ...

**... that his backpack is famous.** It's the icon for "kept between levels". He's started polishing the buckle.
