# PLATINUM — Art Direction

Locked from the reference boards. Every act inherits these rules.

## Characters — the toybox rule

Reference: chunky white chibi bots, clean rounded silhouettes, bold flat
accents (Astro Bot / Mega Man Legends energy).

- **Pixel**: white chassis (`#F4F4F8`), red boots/accents (`#E83E3E`),
  blue face-screen glow (`#52D6FF`). Chibi proportions: big head-screen,
  stubby body, visible spring boots.
- **Face-screen is the voice**: eye size and mouth curve track `faceMood`
  (happy beeps → arcs; cold → slits). The HUD mirrors it in the corner.
- **Lost Bots**: same white-body family, one accent color each, tiny
  antenna beacon when lost, hop-cheer when rescued.
- **Chico-Chip**: half-melted blue cartridge, gold contact teeth, a
  heart-shaped sticker. Never stands straight.

## World — candy materials with verbs

- Boardwalk plastic: warm beige `#EBC48F`
- Soap suds: cyan `#78DCE8`
- Plush: bubblegum `#FFA8CC`
- Cantina (El Fuego): hot orange `#FF9E4A`
- Neon signs: red-pink `#FF406E` / green `#48DB8E`
- Spring rubber: alarm red `#FF5252`
- Porcelain (the Board): bone white `#F0EEE6` — when cracked, drops to
  55% brightness **permanently**.
- Sky by day: `#7AC8FF` with soft cyan fog. Everything reads flat and
  saturated — no realistic texturing, ever.

## Tone — the Scarface pole

Reference: '80s crime-saga warmth — dusk gold light, palm-lined
boulevards, gold-and-red opulence (GTA Vice City / mansion shootout
energy). Reserved for:

- The Mansion (Act 2–4): gold trims, deep red lounges, helipad.
- The Board's interiors: chandeliers, porcelain bone + gold, long shadows.
- Neon Mile: strobing magenta/cyan over black.

## The decay tell (hooks already in code)

- `CAM_DECAY_LOOSEN` — camera springs loosen per act; never announced.
- Palette desaturation and detuned HUD chimes track `Player.dents`.
- Porcelain never heals; domino rubble persists. The world is a ledger.
