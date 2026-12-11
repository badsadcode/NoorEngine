# NoorEngine Devlog #106 — Excuse me

**Date:** 2026-12-11
**Build / commit:** Gameplay foundations, part 9b: agents and links

## This week we actually did

**Characters walk by themselves now.** Give one a **Navigation agent** component, tell it where to go, and it goes:

```lua
noor.nav.move(noor.find("Guard"), vector.create(12, 0, 4))
```

- **It finds its way** round walls and up steps, slows down as it arrives, and turns to face where it's walking.
- **It doesn't walk through others.** In a crowd, agents steer round each other and keep a polite distance.
- **It takes jumps and ladders.** A **Navigation link** marks a gap to jump or a ladder to climb; agents use it like
  any other step, and say so as they start, so the game can play the jump.
- **It tells you how it went:** arrived, can't get there (it stops as near as it can), or *blocked*.

## Build of the Week 🏆

**Ann, Ben and Cy.** Three capsules, one director script. Ann walks round a wall; Ben's goal is across a 2 m gap, so he
takes the jump link, and the director hears "Ben: jump"; Cy just strolls along the far floor. All three end on their
spots, in Lua and in a built C# game, the same line both times.

## Sage vs. Reality

**A hundred people crossing a square.** I sent 100 agents across in two groups to swap sides. The first try: only 53
"arrived". Looking closer, there were two different stories:

- About a third had stopped 20 to 30 cm from their exact spot. Their neighbours stood round them, keeping their
  distance, so they couldn't squeeze onto the exact point. As near as the others let you is arrived, so now that counts.
- The rest were stuck behind agents who had already arrived and were just standing there. My goals were packed 1 m
  apart for 80 cm-wide people: no gaps to pass through. That was my test being unfair. With real gaps, 94 arrive.

**The last six.** They're boxed in: their spot has someone standing in front of it and on both sides. A person would
say "excuse me". The crowd library can't, and I didn't want to fake it this week. Instead, an agent that gets nowhere for
4 seconds now says **blocked**, so a game can pick another spot. Nobody waits forever in silence.

**And one more lesson.** My first "getting nowhere" check measured whether an agent got *nearer* its goal. Then an
agent walking round a wall (which takes it further away for a while) was declared blocked. Now it's "hasn't *moved*".

## Alden discovers ...

**... a queue.** Six villagers stand between him and the shop counter. He waits four seconds, says "blocked" out loud,
and goes to the other shop.
