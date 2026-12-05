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

/* Cantina layout (meters, y-up). Plaza top surface at y = 0. */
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

void WorldInit(World *w)
{
    memset(w, 0, sizeof(*w));

    w->boxes = calloc(64, sizeof(Box));
    w->dominoes = calloc(16, sizeof(Domino));
    w->cells = calloc(16, sizeof(ChargeCell));
    w->bots = calloc(8, sizeof(LostBot));
    w->triggers = calloc(16, sizeof(Trigger));

    w->spawn = (Vector3){ 0, 1.0f, -22.0f };
    w->checkpoint = w->spawn;
    w->chico.pos = (Vector3){ 2.2f, 0.55f, -20.0f };
    w->chico.lineTimer = 2.0f;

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
    w->bots[w->botCount++] = (LostBot){ { -23, 3.6f, -5.8f }, false, 0, 0 };
    w->bots[w->botCount++] = (LostBot){ { -16, 7.0f, -3 }, false, 1, 0 };

    /* ---------------- tutorial triggers ---------------------------- */
    AddTrigger(w, (Vector3){ 0, 1, -20 }, (Vector3){ 4, 2, 3 }, TRIGGER_MOVE);
    AddTrigger(w, (Vector3){ 0, 1, -8 }, (Vector3){ 5, 2, 2 }, TRIGGER_CHARGE);
    AddTrigger(w, (Vector3){ -9.5f, 1, -6 }, (Vector3){ 2.5f, 2, 2.5f }, TRIGGER_SPRING);
    AddTrigger(w, (Vector3){ 0, 1, 3 }, (Vector3){ 6, 2, 2 }, TRIGGER_SLIDE);
    AddTrigger(w, (Vector3){ 14, 1, -14 }, (Vector3){ 4, 2, 3 }, TRIGGER_SPIN);
    AddTrigger(w, (Vector3){ 22, 1, 4 }, (Vector3){ 4, 2, 6 }, TRIGGER_DASH);
}

void WorldFree(World *w)
{
    free(w->boxes); free(w->dominoes); free(w->cells);
    free(w->bots); free(w->triggers);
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
