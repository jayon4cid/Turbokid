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

**Controls** — WASD move · SPACE jump · SHIFT dash · E spin attack ·
F1 feel-debug · R respawn. Gamepad: left stick + A/X/B.

---

## Current slice: Act 1, Scene 1 — the alley behind El Fuego's Cantina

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

## Art direction (from reference boards)

- **Bots**: white chassis, bold accents (red boots, blue face glow),
  chibi proportions, clean silhouettes — Pixel, Chico-Chip, Lost Bots.
- **World**: candy materials — boardwalk beige, suds cyan, plush pink,
  cantina orange, porcelain bone. Warm sun-drenched sky by day.
- **The decay tell** (hooked, awaiting Acts 3–4): camera spring constants
  loosen via `CAM_DECAY_LOOSEN`; palettes desaturate as Pixel's soul does.

## Roadmap (the design doc, in build order)

1. This slice — movement, materials, collectibles, Lost Bots ✅
2. The Chop Shop deal — smuggling loop, first rival gang-bots
3. The Boardwalk / Warehouse / Neon Mile / Harbor districts
4. Captain Snaphook (pendulum-cargo boss), Marisol (statue collapse boss)
5. Mansion-as-physics-garden; greed vs. generosity as the moral engine
6. Acts 3–4: decayed revisits, the Board, the Marionette, branching endings

## Layout

```
src/platinum.h      shared types + every designer-facing feel constant
src/sim/            pure sim: player, camera, world (headless-testable)
src/gfx/render.c    the toybox renderer + HUD
src/main.c          fixed-timestep loop, input, level flow
tests/sim_test.c    the feel contract, asserted in code
vendor/raylib/      vendored raylib 5.5
```
