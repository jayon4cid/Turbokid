# Controller Plan — 8BitDo final mapping (end-of-project task)

**Status: planned as the final pass of the project.** Every action added
from here on must appear in the inventory below so the mapping pass
covers everything.

## Why a dedicated pass

8BitDo pads (SN30 Pro, Pro 2, Ultimate, M30…) boot in several modes —
XInput, DInput, Switch, and 8BitDo's own firmware updates remap
internal buttons. The final pass will:

1. Detect and display the connected pad's mode at boot (raylib
   `IsGamepadAvailable` + name sniff).
2. Verify raylib's standard `GAMEPAD_BUTTON_*` abstraction against a
   real 8BitDo pad in each mode (XInput mode is the primary target;
   DInput/Switch mappings documented as fallbacks).
3. Add a **controller layout screen** (F2 / START) that shows the live
   button map with pressed-button highlighting — our "map out our
   controller layout" requirement.
4. Add an input remap layer: named actions → logical bindings table
   (`InputMap`), so keyboard and pad bind independently and the layout
   screen is generated from the table, not hardcoded text.

## Action inventory (kept current — every action lands here)

| Action           | Keyboard      | Pad (provisional, standard abstractions) | Status |
|------------------|---------------|------------------------------------------|--------|
| Move             | WASD / Arrows | Left stick                                | live   |
| Camera orbit     | Mouse         | Right stick                               | live   |
| Jump             | Space         | A (bottom face)                           | live   |
| Dash             | Shift         | X (left face)                             | live   |
| Spin attack      | E             | B (right face)                            | live   |
| Spare (mercy)    | Q             | LB                                        | live   |
| Zap (ruthless)   | F             | RB                                        | live   |
| Next district    | Enter         | Start                                     | live   |
| Feel debug       | F1            | —                                         | live   |
| Controller layout| —             | —                                         | final pass |
| Remap bindings   | —             | —                                         | final pass |

Rule going forward: **new action ⇒ new row in this table.** The final
8BitDo pass is not done until every row has a verified pad binding.
