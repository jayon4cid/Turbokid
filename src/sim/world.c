/* world.c - Act 1, Scene 1: the alley behind El Fuego's Cantina.
 * A tutorial slice of Little Motorama that teaches every verb: run,
 * spring jump, spin, dash, and the soapy carve. Every surface carries
 * a material verb, the dominoes remember your passage, and the
 * porcelain cracks and never heals.
 */
#include "platinum.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void AddBox(World *w, Vector3 c, Vector3 h, SurfaceMat m, int color,
                   bool springy)
{
    Box *b = &w->boxes[w->boxCount++];
    b->center = c; b->half = h; b->mat = m; b->colorIdx = color;
    b->springy = springy; b->cracked = false; b->visible = true;
}

static void AddTrigger(World *w, Vector3 c, Vector3 h, TriggerId id)
{
    Trigger *t = &w->triggers[w->triggerCount++];
    t->center = c; t->half = h; t->id = id; t->fired = false;
}

static void AddCop(World *w, Vector3 home, Vector2 dir, float radius)
{
    Cop *c = &w->cops[w->copCount++];
    memset(c, 0, sizeof(*c));
    c->pos = home; c->home = home;
    c->patrolDir = dir; c->patrolRadius = radius;
    c->sight = 9.0f;
    c->state = COP_PATROL;
}

static void AddGang(World *w, Vector3 home)
{
    GangBot *g = &w->gangBots[w->gangCount++];
    memset(g, 0, sizeof(*g));
    g->pos = home; g->home = home;
    g->state = GANG_IDLE;
}

static void AddClaw(World *w, Vector3 pos)
{
    ClawMachine *m = &w->claws[w->clawCount++];
    memset(m, 0, sizeof(*m));
    m->pos = pos;
}

static void AddStash(World *w, Vector3 pos)
{
    ClawMachine *m = &w->claws[w->clawCount++];
    memset(m, 0, sizeof(*m));
    m->pos = pos;
    m->kind = 1;
}

static void AddPlatform(World *w, Vector3 a, Vector3 b, Vector3 half,
                        float period, float phase)
{
    MovingPlatform *p = &w->platforms[w->platCount++];
    memset(p, 0, sizeof(*p));
    p->a = a; p->b = b; p->half = half;
    p->period = period; p->phase = phase;
    p->pos = a;
}

/* ------------------------------------------------------------------
 * ACT 1 - Little Motorama: the alley behind El Fuego's Cantina.
 * Plaza top surface at y = 0.
 * ------------------------------------------------------------------ */
static void BuildCantina(World *w)
{
    w->spawn = (Vector3){ 0, 1.0f, -22.0f };
    w->checkpoint = w->spawn;
    w->chico.pos = (Vector3){ 2.2f, 0.55f, -20.0f };
    w->chico.lineTimer = 2.0f;
    w->actorBounds = (Vector2){ 33.0f, 25.0f };

    /* ---------------- the plaza (plastic, honest friction) --------- */
    AddBox(w, (Vector3){ 0, -0.5f, -2 }, (Vector3){ 34, 0.5f, 26 },
           MAT_PLASTIC, 0, false);

    /* soapy strip: the carve surface, slightly raised like a suds run */
    AddBox(w, (Vector3){ 0, -0.42f, 10 }, (Vector3){ 7, 0.58f, 10 },
           MAT_SOAP, 1, false);

    /* plush hills: absorb, grip, feel safe */
    AddBox(w, (Vector3){ 14, 0.25f, -16 }, (Vector3){ 4, 0.25f, 3 },
           MAT_PLUSH, 2, false);
    AddBox(w, (Vector3){ 20, 0.5f, -10 }, (Vector3){ 3, 0.5f, 3 },
           MAT_PLUSH, 2, false);

    /* ---------------- El Fuego's Cantina --------------------------- */
    AddBox(w, (Vector3){ -16, 3, -6 }, (Vector3){ 6, 3, 5 },
           MAT_PLASTIC, 3, false);   /* the building; roof is a platform */

    /* neon-sign finials on the roofline (pure decoration) */
    AddBox(w, (Vector3){ -12.5f, 6.3f, -10.4f }, (Vector3){ 1.2f, 0.3f, 0.15f },
           MAT_PLASTIC, 4, false);
    AddBox(w, (Vector3){ -19.5f, 6.3f, -10.4f }, (Vector3){ 1.2f, 0.3f, 0.15f },
           MAT_PLASTIC, 5, false);

    /* the spring pad: Pixel's first spring jump (the new shoes) */
    AddBox(w, (Vector3){ -9.5f, 0.2f, -6 }, (Vector3){ 1.3f, 0.2f, 1.3f },
           MAT_RUBBER, 6, true);

    /* crate stairs in the alley behind the cantina */
    AddBox(w, (Vector3){ -23, 0.75f, -1 }, (Vector3){ 1, 0.75f, 1 },
           MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ -23, 1.5f, -3.4f }, (Vector3){ 1, 1.5f, 1 },
           MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ -23, 2.25f, -5.8f }, (Vector3){ 1, 2.25f, 1 },
           MAT_PLASTIC, 7, false);

    /* rubber wall panel: springy rebound demo (70% returned) */
    AddBox(w, (Vector3){ -26.5f, 1.5f, 4 }, (Vector3){ 0.5f, 1.5f, 4 },
           MAT_RUBBER, 6, false);

    /* porcelain pedestal: the Board's material. Crack it forever. */
    AddBox(w, (Vector3){ 18, 0.4f, 6 }, (Vector3){ 1.2f, 0.4f, 1.2f },
           MAT_PORCELAIN, 8, false);

    /* ---------------- the domino skyline --------------------------- */
    for (int i = 0; i < 8; i++) {
        Domino *d = &w->dominoes[w->dominoCount++];
        d->pos = (Vector3){ 7.0f, 1.2f, -2.0f + (float)i * 1.7f };
        d->half = (Vector3){ 0.55f, 1.2f, 0.15f };
        d->state = DOMINO_STATE_IDLE;
        d->toppleAngle = 0.0f;
        d->fallDir = (Vector3){ 0, 0, 1 };
    }

    /* ---------------- Platinum Charge: the greed engine ------------- */
    Vector3 cellPos[] = {
        { 0, 0.9f, -16 }, { 0, 0.9f, -11 },                     /* intro   */
        { -3, 1.4f, 6 }, { 0, 1.4f, 10 }, { 3, 1.4f, 14 },      /* soap    */
        { -9.5f, 4.2f, -6 },                                    /* spring  */
        { -16, 7.0f, -6 },                                      /* roof    */
        { 7, 1.2f, 4 },                                         /* dominoes*/
        { 18, 2.2f, 6 },                                        /* porcelain */
        { 14, 1.6f, -16 },                                      /* plush   */
    };
    for (int i = 0; i < 10; i++) {
        ChargeCell *c = &w->cells[w->cellCount++];
        c->pos = cellPos[i];
        c->collected = false;
        c->bobPhase = (float)i * 0.7f;
    }

    /* ---------------- Lost Bots ------------------------------------ */
    w->bots[w->botCount++] = (LostBot){ { -23, 3.6f, -5.8f }, false, false, 0, 0 };
    w->bots[w->botCount++] = (LostBot){ { -16, 7.0f, -3 }, false, false, 1, 0 };

    /* ---------------- tutorial triggers ---------------------------- */
    AddTrigger(w, (Vector3){ 0, 1, -20 }, (Vector3){ 4, 2, 3 }, TRIGGER_MOVE);
    AddTrigger(w, (Vector3){ 0, 1, -8 }, (Vector3){ 5, 2, 2 }, TRIGGER_CHARGE);
    AddTrigger(w, (Vector3){ -9.5f, 1, -6 }, (Vector3){ 2.5f, 2, 2.5f }, TRIGGER_SPRING);
    AddTrigger(w, (Vector3){ 0, 1, 3 }, (Vector3){ 6, 2, 2 }, TRIGGER_SLIDE);
    AddTrigger(w, (Vector3){ 14, 1, -14 }, (Vector3){ 4, 2, 3 }, TRIGGER_SPIN);
    AddTrigger(w, (Vector3){ 22, 1, 4 }, (Vector3){ 4, 2, 6 }, TRIGGER_DASH);
}

/* ------------------------------------------------------------------
 * ACT 2 - The Boardwalk: arcade claw machines that are actually
 * smuggling operations, boardwalk cops on patrol, and the first rival
 * gang-bots - every one of them a spare-or-zap choice.
 * Pier deck top at y = 0, running along x, over the sea.
 * ------------------------------------------------------------------ */
static void BuildBoardwalk(World *w)
{
    w->spawn = (Vector3){ -38, 1.0f, 0 };
    w->checkpoint = w->spawn;
    w->chico.pos = (Vector3){ -36, 0.55f, 2.5f };
    w->chico.lineTimer = 2.0f;

    /* the pier deck */
    AddBox(w, (Vector3){ 0, -0.25f, 0 }, (Vector3){ 42, 0.25f, 5 },
           MAT_PLASTIC, 0, false);

    /* under-pier posts (decor, but solid if you get down there) */
    for (int i = 0; i < 11; i++) {
        AddBox(w, (Vector3){ -38.0f + (float)i * 7.6f, -2.5f, 3.8f },
               (Vector3){ 0.4f, 2.0f, 0.4f }, MAT_PLASTIC, 7, false);
        AddBox(w, (Vector3){ -38.0f + (float)i * 7.6f, -2.5f, -3.8f },
               (Vector3){ 0.4f, 2.0f, 0.4f }, MAT_PLASTIC, 7, false);
    }

    /* food stalls along the south rail; roofs are bonus platforms */
    float stallX[4] = { -26, -10, 6, 22 };
    for (int i = 0; i < 4; i++) {
        AddBox(w, (Vector3){ stallX[i], 0.9f, 4.2f }, (Vector3){ 2.0f, 0.9f, 1.4f },
               MAT_PLASTIC, 3, false);
        AddBox(w, (Vector3){ stallX[i], 2.0f, 4.2f }, (Vector3){ 2.4f, 0.2f, 1.8f },
               MAT_PLASTIC, 4 + (i % 2), false);
    }

    /* a spring to reach the roofs, one to reach the lookout perch */
    AddBox(w, (Vector3){ -14, 0.2f, 1.5f }, (Vector3){ 1.3f, 0.2f, 1.3f },
           MAT_RUBBER, 6, true);
    AddBox(w, (Vector3){ 34, 0.2f, -1.5f }, (Vector3){ 1.3f, 0.2f, 1.3f },
           MAT_RUBBER, 6, true);

    /* plush drop-pillow at the wheel-end for a safe big fall */
    AddBox(w, (Vector3){ 39, 0.3f, 2.5f }, (Vector3){ 2.5f, 0.3f, 1.8f },
           MAT_PLUSH, 2, false);

    /* the smuggling operation: arcade claw machines on the north rail */
    AddClaw(w, (Vector3){ 6, 1.2f, -4.2f });
    AddClaw(w, (Vector3){ 13, 1.2f, -4.2f });
    for (int i = 0; i < w->clawCount; i++) {
        ClawMachine *m = &w->claws[i];
        Box glass = { m->pos, { 1.0f, 1.2f, 0.7f }, MAT_PLASTIC, 9, false, false, true };
        w->boxes[w->boxCount++] = glass;
    }
    w->actorBounds = (Vector2){ 41.0f, 4.4f };   /* nobody chases off the pier */

    /* boardwalk cops: three beats along the deck */
    AddCop(w, (Vector3){ -22, 0.55f, 0 }, (Vector2){ 1, 0 }, 6.0f);
    AddCop(w, (Vector3){ 0, 0.55f, 0 }, (Vector2){ 1, 0 }, 7.0f);
    AddCop(w, (Vector3){ 26, 0.55f, 0 }, (Vector2){ 1, 0 }, 6.0f);
    for (int i = 0; i < w->copCount; i++) w->cops[i].sight = 9.0f;

    /* rival gang-bots guarding the smuggling machines */
    AddGang(w, (Vector3){ 4.5f, 0.55f, -3.0f });
    AddGang(w, (Vector3){ 10.0f, 0.55f, -3.2f });
    AddGang(w, (Vector3){ 15.5f, 0.55f, -3.0f });

    /* Platinum Charge: the pier run */
    Vector3 cellPos[] = {
        { -32, 0.9f, 0 }, { -27, 0.9f, -1 }, { -21, 0.9f, 1 },
        { -14, 3.1f, 4.2f },                                    /* stall roof  */
        { -10, 0.9f, 0 }, { -3, 0.9f, -1 }, { 2, 0.9f, 1 },
        { 34, 3.2f, -1.5f },                                    /* spring apex */
    };
    for (int i = 0; i < 8; i++) {
        ChargeCell *c = &w->cells[w->cellCount++];
        c->pos = cellPos[i];
        c->collected = false;
        c->bobPhase = (float)i * 0.9f;
    }

    /* Lost Bots: two held in the claw machines, one lookout at the end */
    w->bots[w->botCount++] = (LostBot){ { 6, 1.0f, -4.2f }, false, true, 2, 0 };
    w->bots[w->botCount++] = (LostBot){ { 13, 1.0f, -4.2f }, false, true, 3, 0 };
    w->bots[w->botCount++] = (LostBot){ { 40.5f, 0.6f, 0 }, false, false, 4, 0 };

    /* checkpoint trigger at mid-pier */
    AddTrigger(w, (Vector3){ 0, 1, 0 }, (Vector3){ 2, 2, 6 }, TRIGGER_CHARGE);
}

/* ------------------------------------------------------------------
 * ACT 2, DISTRICT 2 - The Warehouse District: a stealth-platforming
 * gauntlet through towering crates of contraband plush. Foremen sweep
 * the aisles with long sight lines, moving platforms bridge the pits,
 * and the plush stashes hide cargo a spin-attack can shake loose.
 * Hall floor top at y = 0; two pits drop to the kill plane.
 * ------------------------------------------------------------------ */
static void BuildWarehouse(World *w)
{
    w->spawn = (Vector3){ -27, 1.0f, 0 };
    w->checkpoint = w->spawn;
    w->chico.pos = (Vector3){ -25, 0.55f, 3.0f };
    w->chico.lineTimer = 2.0f;
    w->actorBounds = (Vector2){ 30.0f, 14.5f };

    /* the hall: two floors with a pit between them (-2 .. 8 in x) */
    AddBox(w, (Vector3){ -16.5f, -0.5f, 0 }, (Vector3){ 14.5f, 0.5f, 15 },
           MAT_PLASTIC, 0, false);
    AddBox(w, (Vector3){ 19.5f, -0.5f, 0 }, (Vector3){ 11.5f, 0.5f, 15 },
           MAT_PLASTIC, 0, false);

    /* perimeter walls: nobody falls out, but the pits are open */
    AddBox(w, (Vector3){ 0, 4, -15.5f }, (Vector3){ 31, 4, 0.5f }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ 0, 4, 15.5f }, (Vector3){ 31, 4, 0.5f }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ -31, 4, 0 }, (Vector3){ 0.5f, 4, 15.5f }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ 31, 4, 0 }, (Vector3){ 0.5f, 4, 15.5f }, MAT_PLASTIC, 7, false);

    /* crate staircase on floor A: the climb begins */
    AddBox(w, (Vector3){ -24, 0.6f, -4 }, (Vector3){ 1.5f, 0.6f, 1.5f }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ -21, 1.2f, -4 }, (Vector3){ 1.5f, 1.2f, 1.5f }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ -18, 1.8f, -4 }, (Vector3){ 1.5f, 1.8f, 1.5f }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ -15, 2.4f, -4 }, (Vector3){ 1.5f, 2.4f, 1.5f }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ -12, 3.0f, -4 }, (Vector3){ 1.5f, 3.0f, 1.5f }, MAT_PLASTIC, 7, false);

    /* a tower of contraband plush: grippy, and one stash hides inside */
    AddBox(w, (Vector3){ -6, 1.0f, 4 }, (Vector3){ 1.5f, 1.0f, 1.5f }, MAT_PLUSH, 11, false);
    AddBox(w, (Vector3){ -6, 3.0f, 4 }, (Vector3){ 1.5f, 1.0f, 1.5f }, MAT_PLUSH, 11, false);
    AddStash(w, (Vector3){ -6, 1.6f, 4 });

    /* the pit crossing: two moving platforms, one fast, one lazy */
    AddPlatform(w, (Vector3){ -2, 3.2f, -4 }, (Vector3){ 8, 3.2f, -4 },
                (Vector3){ 1.6f, 0.25f, 1.6f }, 6.0f, 0.0f);
    AddPlatform(w, (Vector3){ 8, 4.4f, 3 }, (Vector3){ 8, 1.2f, 3 },
                (Vector3){ 1.6f, 0.25f, 1.6f }, 7.0f, 1.5f);

    /* floor B: the foreman's aisle and the high shelf */
    AddBox(w, (Vector3){ 24, 3, -9 }, (Vector3){ 5, 3, 3 }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ 16, 0.8f, -9 }, (Vector3){ 1.5f, 0.8f, 1.5f }, MAT_PLASTIC, 7, false);
    AddBox(w, (Vector3){ 16, 2.2f, -9 }, (Vector3){ 1.5f, 0.8f, 1.5f }, MAT_PLASTIC, 7, false);
    AddStash(w, (Vector3){ 20, 0.7f, 8 });

    /* foremen: long sight lines down the aisles */
    AddCop(w, (Vector3){ -8, 0.55f, 8 }, (Vector2){ 1, 0 }, 8.0f);
    AddCop(w, (Vector3){ 20, 0.55f, 0 }, (Vector2){ 0, 1 }, 9.0f);
    for (int i = 0; i < w->copCount; i++) {
        w->cops[i].kind = 1;
        w->cops[i].sight = 12.0f;
    }

    /* two gang-bots guarding the high shelf */
    AddGang(w, (Vector3){ 22, 0.55f, -6 });
    AddGang(w, (Vector3){ 26, 0.55f, -6 });

    /* Platinum Charge: the gauntlet run */
    Vector3 cellPos[] = {
        { -24, 2.0f, -4 }, { -18, 3.2f, -4 }, { -12, 3.8f, -4 },
        { 3, 4.0f, -4 },                                        /* over the pit */
        { 3, 4.0f, -4 }, { 8, 5.2f, 3 },                        /* elevator line */
        { 24, 6.8f, -9 },                                       /* high shelf   */
        { 28, 0.9f, 10 },
    };
    for (int i = 0; i < 8; i++) {
        ChargeCell *c = &w->cells[w->cellCount++];
        c->pos = cellPos[i];
        c->collected = false;
        c->bobPhase = (float)i * 0.8f;
    }

    /* Lost Bots: the shelf lookout, the stash-minder, the far corner */
    w->bots[w->botCount++] = (LostBot){ { 24, 6.6f, -9 }, false, false, 5, 0 };
    w->bots[w->botCount++] = (LostBot){ { 16, 3.6f, -9 }, false, false, 6, 0 };
    w->bots[w->botCount++] = (LostBot){ { 28, 0.6f, -12 }, false, false, 7, 0 };
}

/* ------------------------------------------------------------------
 * ACT 2, DISTRICT 3 - The Harbor: a vertical climb up container
 * stacks and a decommissioned crane, over water crossed by rubber-
 * duck ferries, toward the boss: Captain Snaphook, who arms herself
 * with cargo. Dock top at y = 0; the arena deck at y ~ 16; the sea
 * takes everything below y = -8. Rise per step stays under the 2.25 m
 * jump apex - the climb is honest platforming, skid-boost rewarded.
 * ------------------------------------------------------------------ */
static void BuildHarbor(World *w)
{
    w->spawn = (Vector3){ -28, 1.0f, 2 };
    w->checkpoint = w->spawn;
    w->chico.pos = (Vector3){ -26, 0.55f, 5.0f };
    w->chico.lineTimer = 2.0f;
    w->actorBounds = (Vector2){ 29.0f, 10.0f };

    /* the dock: planks over the sea */
    AddBox(w, (Vector3){ -20, -0.5f, 2 }, (Vector3){ 10, 0.5f, 8 },
           MAT_PLASTIC, 0, false);

    /* rubber-duck ferries: the crossing. One travels, one bobs. */
    AddPlatform(w, (Vector3){ -9, 0.5f, 2 }, (Vector3){ 1, 0.5f, 2 },
                (Vector3){ 1.6f, 0.3f, 1.6f }, 9.0f, 0.0f);
    AddPlatform(w, (Vector3){ 7, 0.4f, -3 }, (Vector3){ 7, 0.9f, -3 },
                (Vector3){ 1.4f, 0.3f, 1.4f }, 3.2f, 0.0f);

    /* container island: the staircase (2.0 m rises, honest jumps) */
    AddBox(w, (Vector3){ 5, 1, 2 }, (Vector3){ 2, 1, 1.6 }, MAT_PLASTIC, 4, false);
    AddBox(w, (Vector3){ 9, 2, 2 }, (Vector3){ 2, 1, 1.6 }, MAT_PLASTIC, 5, false);
    AddBox(w, (Vector3){ 13, 3, 2 }, (Vector3){ 2, 1, 1.6 }, MAT_PLASTIC, 12, false);
    AddBox(w, (Vector3){ 17, 4, 2 }, (Vector3){ 1.5, 1, 1.6 }, MAT_PLASTIC, 4, false);

    /* the crane: mast, jib, and service steps up to the arena */
    AddBox(w, (Vector3){ 26, 11.5f, 2 }, (Vector3){ 1.2f, 11.5f, 1.2f },
           MAT_PLASTIC, 13, false);                              /* mast */
    AddBox(w, (Vector3){ 18, 22.6f, 2 }, (Vector3){ 9, 0.4f, 1 },
           MAT_PLASTIC, 13, false);                              /* jib  */
    AddBox(w, (Vector3){ 21, 8.75f, -2 }, (Vector3){ 1.5f, 0.25f, 1.5f },
           MAT_PLASTIC, 12, false);
    AddBox(w, (Vector3){ 24, 10.75f, 4 }, (Vector3){ 1.5f, 0.25f, 1.5f },
           MAT_PLASTIC, 12, false);
    AddBox(w, (Vector3){ 21.5f, 12.75f, -1 }, (Vector3){ 1.5f, 0.25f, 1.5f },
           MAT_PLASTIC, 12, false);
    AddBox(w, (Vector3){ 18.5f, 14.25f, -3 }, (Vector3){ 1.5f, 0.25f, 1.5f },
           MAT_PLASTIC, 12, false);

    /* the boss arena: the deck under the jib, and the clutch (winch) */
    AddBox(w, (Vector3){ 16, 15.5f, 2 }, (Vector3){ 8, 0.25f, 5 },
           MAT_PLASTIC, 12, false);
    AddBox(w, (Vector3){ 22, 16.55f, 2 }, (Vector3){ 1, 0.55f, 1.4f },
           MAT_PLASTIC, 13, false);                            /* winch */

    /* Captain Snaphook: anchor above the arena, cable down to just
     * clear the deck at the low pass; the cargo's sweep is the thing
     * you dodge */
    w->hasBoss = true;
    w->boss = (Snaphook){
        .anchor = (Vector3){ 16, 22.85f, 2 },
        .clutchPos = (Vector3){ 22, 17.1f, 2 },
        .cargoPos = (Vector3){ 16, 22.85f - SNAPHOOK_CABLE_LEN, 2 },
        .prevCargoPos = (Vector3){ 16, 22.85f - SNAPHOOK_CABLE_LEN, 2 },
    };

    /* the metal hat: ride the magnet, turn her weapon into a grapple */
    w->hatPos = (Vector3){ 13, 6.55f, 2 };
    w->hatCollected = false;

    /* a beat cop and two gang-bots hold the dock */
    AddCop(w, (Vector3){ -22, 0.55f, 0 }, (Vector2){ 1, 0 }, 5.0f);
    AddGang(w, (Vector3){ -18, 0.55f, 5 });
    AddGang(w, (Vector3){ -26, 0.55f, -2 });

    /* Platinum Charge: the climb */
    Vector3 cellPos[] = {
        { -24, 0.9f, 2 }, { -17, 0.9f, -1 },                    /* dock    */
        { -4, 1.6f, 2 },                                        /* ferry   */
        { 5, 3.0f, 2 }, { 9, 5.0f, 2 }, { 13, 7.0f, 2 },        /* island  */
        { 17, 9.0f, 2 }, { 21.5f, 11.2f, -2 },                  /* steps   */
        { 12, 16.9f, 5 },                                       /* arena   */
    };
    for (int i = 0; i < 9; i++) {
        ChargeCell *c = &w->cells[w->cellCount++];
        c->pos = cellPos[i];
        c->collected = false;
        c->bobPhase = (float)i * 0.75f;
    }

    /* Lost Bots: the dock straggler, the island lookout, the arena */
    w->bots[w->botCount++] = (LostBot){ { -12, 0.6f, 6 }, false, false, 8, 0 };
    w->bots[w->botCount++] = (LostBot){ { 9, 4.3f, 2 }, false, false, 9, 0 };
    w->bots[w->botCount++] = (LostBot){ { 12, 16.35f, 5 }, false, false, 10, 0 };
}

void WorldInit(World *w, LevelId level)
{
    memset(w, 0, sizeof(*w));

    w->level = level;
    w->boxes = calloc(96, sizeof(Box));
    w->dominoes = calloc(16, sizeof(Domino));
    w->cells = calloc(16, sizeof(ChargeCell));
    w->bots = calloc(8, sizeof(LostBot));
    w->triggers = calloc(16, sizeof(Trigger));
    w->cops = calloc(8, sizeof(Cop));
    w->gangBots = calloc(8, sizeof(GangBot));
    w->claws = calloc(4, sizeof(ClawMachine));
    w->platforms = calloc(4, sizeof(MovingPlatform));
    w->platBoxes = calloc(4, sizeof(Box));
    w->mercyPromptBot = -1;

    switch (level) {
    case LEVEL_BOARDWALK: BuildBoardwalk(w); break;
    case LEVEL_WAREHOUSE: BuildWarehouse(w); break;
    case LEVEL_HARBOR:    BuildHarbor(w); break;
    case LEVEL_CANTINA:
    default:              BuildCantina(w); break;
    }
}

void WorldFree(World *w)
{
    free(w->boxes); free(w->dominoes); free(w->cells);
    free(w->bots); free(w->triggers);
    free(w->cops); free(w->gangBots); free(w->claws);
    free(w->platforms); free(w->platBoxes);
    memset(w, 0, sizeof(*w));
}

SurfaceMat WorldSurfaceAt(const World *w, float x, float z, float y)
{
    for (int i = 0; i < w->boxCount; i++) {
        const Box *b = &w->boxes[i];
        if (!b->visible) continue;
        if (fabsf(x - b->center.x) <= b->half.x && fabsf(z - b->center.z) <= b->half.z
            && y >= b->center.y + b->half.y - 0.2f
            && y <= b->center.y + b->half.y + 0.2f) {
            return b->mat;
        }
    }
    return MAT_PLASTIC;
}
