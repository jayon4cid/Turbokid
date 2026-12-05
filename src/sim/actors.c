/* actors.c - the underworld reacts to you.
 * Boardwalk cops patrol and chase; rival gang-bots guard the smuggling
 * machines and, when spun, surrender - and every surrender is a real
 * choice: spare them (the Chico path) or zap them (the empire path).
 * The arcade claw machines are smuggling operations; crack them open
 * to free the Lost Bots inside.
 */
#include "platinum.h"
#include <math.h>
#include <string.h>

#define COP_SIGHT       9.0f    /* starts chasing when it sees you        */
#define COP_SPEED       7.0f    /* slower than a maxed run: escapable     */
#define COP_CATCH       1.0f    /* contact distance                       */
#define COP_STUN_TIME   3.0f
#define COP_COOLDOWN    1.2f    /* backs off after a catch                */

#define GANG_SIGHT      6.0f
#define GANG_SPEED      5.5f
#define GANG_MERCY_TIME 6.0f    /* window to spare or zap                 */

#define CLAW_HITS       2       /* spin-attacks to crack the glass        */
#define MERCY_RANGE     2.2f

static float Dist2D(Vector3 a, Vector3 b)
{
    float dx = a.x - b.x, dz = a.z - b.z;
    return sqrtf(dx * dx + dz * dz);
}

static float ClampF(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static void UpdateCops(Player *p, World *w, float dt)
{
    for (int i = 0; i < w->copCount; i++) {
        Cop *c = &w->cops[i];
        c->walkPhase += dt * 8.0f;

        if (c->state == COP_STUNNED) {
            c->stunTimer -= dt;
            if (c->stunTimer <= 0.0f) c->state = COP_CHASE;
            continue;
        }
        if (c->cooldown > 0.0f) {
            c->cooldown -= dt;
            /* back off from the catch point */
            float dx = c->pos.x - p->pos.x, dz = c->pos.z - p->pos.z;
            float d = Dist2D(c->pos, p->pos);
            if (d > 0.1f) {
                c->pos.x += (dx / d) * 2.5f * dt;
                c->pos.z += (dz / d) * 2.5f * dt;
            }
            continue;
        }

        float d = Dist2D(c->pos, p->pos);
        float sight = c->sight > 0.0f ? c->sight : COP_SIGHT;

        /* the spin-attack defuses a cop for a moment: escape window */
        if (p->spinTimer > 0.0f && d < 1.4f
            && fabsf(p->pos.y - c->pos.y) < 1.6f) {
            c->state = COP_STUNNED;
            c->stunTimer = COP_STUN_TIME;
            w->shakeImpulse += 0.2f;
            continue;
        }

        bool sees = d < sight && fabsf(p->pos.y - c->pos.y) < 2.5f;

        if (c->state == COP_PATROL) {
            if (sees) { c->state = COP_CHASE; }  /* caught in the sweep */
            c->pos.x += c->patrolDir.x * 2.0f * dt;
            c->pos.z += c->patrolDir.y * 2.0f * dt;
            float dx = c->pos.x - c->home.x, dz = c->pos.z - c->home.z;
            if (fabsf(dx) > c->patrolRadius || fabsf(dz) > c->patrolRadius * 0.5f) {
                c->patrolDir.x = -c->patrolDir.x;
                c->patrolDir.y = -c->patrolDir.y;
            }
        } else if (c->state == COP_CHASE) {
            float sight = c->sight > 0.0f ? c->sight : COP_SIGHT;
            if (!sees && d > sight * 1.4f) { c->state = COP_PATROL; continue; }
            if (d > 0.05f) {
                float nx = (p->pos.x - c->pos.x) / d;
                float nz = (p->pos.z - c->pos.z) / d;
                c->pos.x += nx * COP_SPEED * dt;
                c->pos.z += nz * COP_SPEED * dt;
            }
        }

        /* nobody chases you off the level: clamped to the floor plan */
        c->pos.x = ClampF(c->pos.x, -w->actorBounds.x, w->actorBounds.x);
        c->pos.z = ClampF(c->pos.z, -w->actorBounds.y, w->actorBounds.y);

        /* the catch: knockback, expressive and non-punitive */
        if (d < COP_CATCH && c->state == COP_CHASE) {
            float dx = p->pos.x - c->pos.x, dz = p->pos.z - c->pos.z;
            float dl = Dist2D(p->pos, c->pos);
            if (dl > 0.01f) {
                p->vel.x = (dx / dl) * 8.0f;
                p->vel.z = (dz / dl) * 8.0f;
                p->vel.y = 4.0f;
            }
            p->landRecover = 0.2f;
            p->antennaWobble = 0.4f;
            p->faceMood -= 0.3f;
            w->shakeImpulse += 0.7f;
            c->cooldown = COP_COOLDOWN;
        }
    }
}

static void UpdateGangs(Player *p, World *w, const Input *in, float dt)
{
    w->mercyPromptBot = -1;
    for (int i = 0; i < w->gangCount; i++) {
        GangBot *g = &w->gangBots[i];
        float d = Dist2D(g->pos, p->pos);

        switch (g->state) {
        case GANG_IDLE:
            g->walkPhase += dt * 4.0f;
            g->pos.x = g->home.x + sinf(g->walkPhase * 0.5f) * 0.8f;
            if (d < GANG_SIGHT && fabsf(p->pos.y - g->pos.y) < 2.0f)
                g->state = GANG_HOSTILE;
            break;

        case GANG_HOSTILE:
            g->walkPhase += dt * 7.0f;
            if (d > 0.05f) {
                g->pos.x += ((p->pos.x - g->pos.x) / d) * GANG_SPEED * dt;
                g->pos.z += ((p->pos.z - g->pos.z) / d) * GANG_SPEED * dt;
            }
            g->pos.x = ClampF(g->pos.x, -w->actorBounds.x, w->actorBounds.x);
            g->pos.z = ClampF(g->pos.z, -w->actorBounds.y, w->actorBounds.y);
            /* the spin-attack defuses them: a surrendered rival */
            if (p->spinTimer > 0.0f && d < 1.4f
                && fabsf(p->pos.y - g->pos.y) < 1.5f) {
                g->state = GANG_SURRENDERED;
                g->mercyTimer = GANG_MERCY_TIME;
                w->shakeImpulse += 0.2f;
            }
            break;

        case GANG_SURRENDERED:
            g->mercyTimer -= dt;
            if (d < MERCY_RANGE) w->mercyPromptBot = i;
            if (in->sparePressed && d < MERCY_RANGE) {
                g->state = GANG_SPARED;
                w->mercies++;
                p->faceMood = fminf(1.0f, p->faceMood + 0.4f);
                if (p->dents > 0) p->dents--;   /* mercy straightens Pixel */
            } else if (in->zapPressed && d < MERCY_RANGE) {
                g->state = GANG_ZAPPED;
                w->zaps++;
                p->faceMood = fmaxf(-1.0f, p->faceMood - 0.4f);
                /* a zapped rival drops its cargo: greed is rewarded too */
                if (w->cellCount < 16) {
                    ChargeCell *c = &w->cells[w->cellCount++];
                    c->pos = (Vector3){ g->pos.x, g->pos.y + 0.4f, g->pos.z };
                    c->collected = false;
                    c->bobPhase = 0.0f;
                }
            } else if (g->mercyTimer <= 0.0f) {
                g->state = GANG_HOSTILE;        /* they reconsider */
            }
            break;

        case GANG_SPARED:
            g->fleePhase += dt * 2.0f;
            g->pos.x += 1.5f * dt;              /* walks off, head high */
            break;

        case GANG_ZAPPED:
        default:
            break;
        }
    }
}

static void UpdateClaws(Player *p, World *w, float dt)
{
    for (int i = 0; i < w->clawCount; i++) {
        ClawMachine *m = &w->claws[i];
        if (m->shakeT > 0.0f) m->shakeT -= dt;
        if (m->opened) continue;

        float dx = p->pos.x - m->pos.x, dz = p->pos.z - m->pos.z;
        float d = sqrtf(dx * dx + dz * dz);
        /* stashes sit inside plush towers: a longer reach than glass */
        float reach = (m->kind == 1) ? 2.4f : 1.8f;
        /* one hit per spin: the shake gates re-registration */
        if (p->spinTimer > 0.0f && m->shakeT <= 0.0f && d < reach
            && fabsf(p->pos.y - m->pos.y) < 1.8f) {
            m->hits++;
            m->shakeT = 0.5f;
            w->shakeImpulse += 0.25f;
            int needed = (m->kind == 1) ? 1 : CLAW_HITS;
            if (m->hits >= needed) {
                m->opened = true;
                /* the captive Lost Bot pops free */
                for (int j = 0; j < w->botCount; j++) {
                    LostBot *b = &w->bots[j];
                    if (b->hidden
                        && fabsf(b->pos.x - m->pos.x) < 0.5f
                        && fabsf(b->pos.z - m->pos.z) < 0.5f) {
                        b->hidden = false;
                        b->pos.y = m->pos.y + 1.4f;
                    }
                }
                /* plush stashes hide contraband Charge */
                if (m->kind == 1) {
                    for (int k = 0; k < 2 && w->cellCount < 16; k++) {
                        ChargeCell *c = &w->cells[w->cellCount++];
                        c->pos = (Vector3){ m->pos.x + (k - 0.5f) * 0.8f,
                                            m->pos.y + 1.2f, m->pos.z };
                        c->collected = false;
                        c->bobPhase = (float)k * 0.4f;
                    }
                }
            }
        }
    }
}

void ActorsUpdate(Player *p, World *w, const Input *in, float dt)
{
    UpdateCops(p, w, dt);
    UpdateGangs(p, w, in, dt);
    UpdateClaws(p, w, dt);
    BossUpdate(p, w, dt);

    /* progress checkpoints: the fall forgives, generously. Vertical
     * climbs count too, or boss-arena deaths would undo the climb */
    if (p->grounded
        && (p->pos.x > w->checkpoint.x + 15.0f
            || p->pos.z > w->checkpoint.z + 15.0f
            || p->pos.y > w->checkpoint.y + 6.0f)) {
        w->checkpoint = (Vector3){ p->pos.x, p->pos.y + 0.5f, p->pos.z };
    }
}
