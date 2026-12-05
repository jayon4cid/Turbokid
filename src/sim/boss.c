/* boss.c - Captain Snaphook, the Harbor set-piece.
 * A decommissioned magnet-crane who arms herself with cargo. The
 * container swings on a kinematic pendulum over the arena deck: dodge
 * the low pass, then run to the clutch (winch) while the cargo is far
 * and spin it. Three clutch hits and she lets go.
 *
 * The metal hat changes the fight: her magnet grabs a hatted Pixel,
 * flinging him along the cargo's travel arc at 1.6x - the fight's
 * hazard becomes a grappling tool, and speedrun routes open up.
 *
 * The pendulum is deterministic from World.time: every run reads the
 * same rhythm, which is what makes the fight learnable.
 */
#include "platinum.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static float HorizDist(Vector3 a, Vector3 b)
{
    float dx = a.x - b.x, dz = a.z - b.z;
    return sqrtf(dx * dx + dz * dz);
}

void BossUpdate(Player *p, World *w, float dt)
{
    if (!w->hasBoss) return;
    Snaphook *s = &w->boss;

    if (s->hitCooldown > 0.0f) s->hitCooldown -= dt;
    if (s->clutchFlash > 0.0f) s->clutchFlash -= dt;

    /* the pendulum: kinematic, driven by the sim clock. Defeated, she
     * lets the cargo hang dead center - the fight is over, walk it off */
    float angle = 0.0f;
    if (!s->defeated)
        angle = SNAPHOOK_SWING_AMPL
              * sinf(2.0f * (float)M_PI * w->time / SNAPHOOK_SWING_PERIOD);

    s->prevCargoPos = s->cargoPos;
    s->cargoPos = (Vector3){
        s->anchor.x + sinf(angle) * SNAPHOOK_CABLE_LEN,
        s->anchor.y - cosf(angle) * SNAPHOOK_CABLE_LEN,
        s->anchor.z
    };
    s->cargoVel = (Vector3){
        (s->cargoPos.x - s->prevCargoPos.x) / dt, 0, 0
    };

    if (s->defeated) return;

    float cd = HorizDist(p->pos, s->cargoPos);
    float dy = fabsf(p->pos.y - s->cargoPos.y);

    /* the magnet's low pass. Hatted, her magnet reaches farther and
     * the contact is a grapple: ride the cargo's arc. Bare, it's a
     * knockback - expressive, never punitive */
    if (s->hitCooldown > 0.0f) return;

    if (w->hatCollected && cd < HAT_GRAB_RADIUS
        && dy < SNAPHOOK_CATCH_HEIGHT) {
        p->vel.x = s->cargoVel.x * HAT_FLING_MULT;
        p->vel.z = 0.0f;
        p->vel.y = 4.0f;
        p->faceMood = fminf(1.0f, p->faceMood + 0.2f);
        w->shakeImpulse += 0.4f;
        s->hitCooldown = SNAPHOOK_HIT_COOLDOWN;
        return;
    }

    if (cd < SNAPHOOK_CATCH_RADIUS && dy < SNAPHOOK_CATCH_HEIGHT) {
        float dx = p->pos.x - s->cargoPos.x;
        float dz = p->pos.z - s->cargoPos.z;
        float dl = sqrtf(dx * dx + dz * dz);
        if (dl < 0.01f) { dx = s->cargoVel.x >= 0.0f ? 1.0f : -1.0f; dl = 1.0f; }
        p->vel.x = (dx / dl) * SNAPHOOK_KNOCKBACK;
        p->vel.z = (dz / dl) * SNAPHOOK_KNOCKBACK;
        p->vel.y = 5.0f;
        p->landRecover = 0.25f;
        p->antennaWobble = 0.4f;
        p->faceMood -= 0.3f;
        w->shakeImpulse += 1.0f;
        s->hitCooldown = SNAPHOOK_HIT_COOLDOWN;
        return;
    }

    /* the clutch: exposed only while the cargo is far away. Chase the
     * pendulum, then punish - that rhythm IS the fight */
    float clutchDist = HorizDist(s->cargoPos, s->clutchPos);
    bool exposed = clutchDist > SNAPHOOK_CLUTCH_CLEAR;
    if (exposed) s->clutchFlash = 0.2f;

    if (p->spinTimer > 0.0f && exposed && s->hitCooldown <= 0.0f
        && HorizDist(p->pos, s->clutchPos) < SNAPHOOK_CLUTCH_RADIUS
        && fabsf(p->pos.y - s->clutchPos.y) < 2.0f) {
        s->hits++;
        s->hitCooldown = SNAPHOOK_HIT_COOLDOWN;
        w->shakeImpulse += 0.6f;
        if (s->hits >= SNAPHOOK_HITS) {
            s->defeated = true;
            w->shakeImpulse += 1.5f;
        }
    }
}
