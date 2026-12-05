# PLATINUM
### A Rise-and-Fall Robot Epic — inspired by Astro Bot's charm and Scarface's crime saga

A 3D third-person platformer in C (raylib). Visually a glowing toybox:
candy-colored neon, chunky little robots, bouncy animation. Narratively a
gangster epic: a scrappy nobody climbs to the top of an empire, gets drunk
on power, and watches it all come apart.

**Build & run**

```sh
make          # builds vendored raylib + the game
make run      # play Act 1, Scene 1
make check    # headless feel-contract tests (no display needed)
```

**Controls** — WASD move · MOUSE camera · SPACE jump · SHIFT dash ·
E spin attack · Q spare / F zap · ENTER next district · F1 feel-debug ·
R respawn. Gamepad: left stick move, right stick camera, A/X/B +
bumpers (8BitDo full mapping pass is scheduled as the project's final
task — see docs/CONTROLLER.md).

**Objective** — the HUD always shows the current goal with a live
distance readout, and a gold beacon pillar marks the target in the
world: rescue the Lost Bots (crack the machines holding them), defeat
the district boss when there is one, then climb to the next district.

---

## Current content

**Act 1, Scene 1 — the alley behind El Fuego's Cantina**

- **The chassis**: Pixel is a simulated rigid body, not a capsule with
  animations bolted on. Antenna wobble (400 ms), boot compression,
  squash-and-stagger, and lean-into-turns all telegraph impact forces.
- **Five physics states** (grounded / airborne / sliding / wall-contact /
  charged) joined by 125 ms blends so momentum never dies at a transition.
- **Forgiveness layer**: 120 ms coyote time, 150 ms jump buffer,
  15 cm corner correction, landing recovery scaled by impact.
- **Momentum tech**: dash-through-landing banks *skid charge* (releasable
  as a 1.4x boosted jump); springs convert impact to launch at 1.2x —
  1.5x if you're mid-spin.
- **Material verbs**: rubber rebounds, soap carves (friction 0.02),
  plush grips, porcelain cracks **and never heals**, plastic slides.
- **The Charge-Dent system**: every Platinum Charge banked raises run
  speed / jump / dash (up to 1.35x). Dents from story beats add wobble
  and knock 5% off air control each. Mercy straightens them.
- **The world remembers you**: dominoes topple in chain reactions and
  their rubble stays as permanent platforming.
- **Camera**: a spring-damper follower with velocity look-ahead, impact
  shake scaled by energy, and boom compression against walls.

**Act 2, District 1 — The Boardwalk**

- A long pier over the sea with food-stall rooftops, spring pads, a
  plush drop-pillow, and a spinning ferris wheel on the skyline.
- **Boardwalk cops** patrol three beats, chase on sight, knock you back
  on contact — and get stunned by the spin-attack (escape window).
- **Rival gang-bots** guard the smuggling machines. Spin them and they
  surrender — every surrender is a real choice: **Q spare** (mercy,
  straightens a dent) or **F zap** (they drop their cargo). The HUD
  keeps the ledger: SPARED vs ZAPPED. This is the greed-vs-generosity
  engine that picks your ending.
- **Arcade claw machines are smuggling operations**: two spins crack the
  glass and free the captive Lost Bot inside.
- **Level flow**: finish a district's rescue count → ENTER moves you up
  the climb. Progress checkpoints every 15 m; the fall forgives.

**Act 2, District 2 — The Warehouse District**

- A dark, detuned toybox: hanging lamps, steel-and-crate palette, the
  first taste of the empire's back rooms (per-district atmosphere dimming
  is live in the renderer; Pixel himself never dims).
- **Moving platforms** on sin loops — solid colliders that *carry* a
  grounded Pixel (a pit bridge and a freight elevator between floors).
- **Foremen**: elite watchmen with 12 m vision cones (drawn as translucent
  yellow fans), yellow hardhats, clipboards. Longer sight than cops —
  stealth angles matter.
- **Plush stashes**: contraband towers of grippy plush with hidden cargo.
  One spin shakes the stash loose — it spills two Platinum Charge cells.
  The greed engine, weaponized.
- **Layout**: two floors with a pit, a crate staircase, a high shelf,
  2 foremen + 2 gang-bots, 8 Charge cells, 3 Lost Bots, 2 stashes.

**Act 2, District 3 — The Harbor**

- A vertical climb: container-stacks staircase (2 m rises — honest
  jumps, skid-boost rewarded), crane service steps, and rubber-duck
  ferries working the open water between dock and island.
- **BOSS — Captain Snaphook**: a decommissioned magnet-crane who arms
  herself with cargo. Her container swings on a kinematic pendulum
  over the arena deck — dodge the low pass, then run to the clutch
  (winch) while the cargo is far and spin it. Three clutch hits and
  she lets go. The clutch light tells you when the window is open.
- **The metal hat** (optional, on the container island): her magnet
  grabs a hatted Pixel and flings him along the cargo's arc at 1.6x —
  the fight's hazard becomes a grappling tool.
- **Boss deaths don't undo the climb**: vertical checkpoints — fall in
  the fight and you respawn on the arena, not at the dock.
- 9 Charge cells, 3 Lost Bots, a beat cop and two gang-bots on the dock.

## Art direction (from reference boards)

- **Bots**: white chassis, bold accents (red boots, blue face glow),
  chibi proportions, clean silhouettes — Pixel, Chico-Chip, Lost Bots.
- **World**: candy materials — boardwalk beige, suds cyan, plush pink,
  cantina orange, porcelain bone. Warm sun-drenched sky by day.
- **The decay tell** (hooked, awaiting Acts 3–4): camera spring constants
  loosen via `CAM_DECAY_LOOSEN`; palettes desaturate as Pixel's soul does.

## Roadmap (the design doc, in build order)

1. Act 1 slice — movement, materials, collectibles, Lost Bots ✅
2. Act 2 Boardwalk — cops, gang-bots, spare/zap mercy engine, claw-machine
   rescues, level flow ✅
3. The Warehouse District — stealth-platforming gauntlet, contraband
   plush, moving platforms, foremen ✅
4. The Harbor — vertical climb, **Captain Snaphook** (pendulum-cargo
   boss, metal-hat grapple) ✅
5. The Neon Mile — rhythm level, jump timing on the beat, strobe lights
6. The Chop Shop — take it over; the Mansion as a physics garden
7. Marisol on the golden statue (collapsing-arena boss)
8. Acts 3–4 — decayed district revisits, the Board, the Marionette,
   branching endings (Collector / Chico / Platinum)
9. **Final task: 8BitDo controller pass** — full pad mapping for every
   action, layout screen, remap layer (inventory in docs/CONTROLLER.md)

## Layout

```
src/platinum.h      shared types + every designer-facing feel constant
src/sim/            pure sim: player, camera, world, actors (headless-testable)
src/gfx/render.c    the toybox renderer + HUD
src/main.c          fixed-timestep loop, input, level flow
tests/sim_test.c    the feel contract + content assertions
docs/               art direction + controller plan
vendor/raylib/      vendored raylib 5.5
```
