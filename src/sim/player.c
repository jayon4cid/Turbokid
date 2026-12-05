/* player.c - Pixel's chassis: a simulated rigid body, not a capsule
 * with animations bolted on. Five physics modes, forgiveness layer,
 * momentum tech, and the Charge-Dent system all live here.
 */
#include "platinum.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

/* friction 0.4 (stop) .. surface value (slide), as decel m/s^2 scale */
#define STOP_FRICTION       0.40f
#define FRICTION_SCALE      40.0f
#define STEP_UP_HEIGHT      0.35f   /* small ledges step up, not block  */
#define KILL_PLANE_Y        -8.0f
#define ANTENNA_WOBBLE_TIME 0.40f   /* 400 ms of antenna readout        */

typedef struct {
    bool  hit;
    SurfaceMat mat;
    bool  springy;
    bool  rubberWall;
} HitInfo;

static Vector3 Horiz(Vector3 v) { return (Vector3){ v.x, 0, v.z }; }

static float HorizLen(Vector3 v) { return sqrtf(v.x * v.x + v.z * v.z); }

static bool OverlapBox(Vector3 p, Vector3 h, Box b)
{
    return fabsf(p.x - b.center.x) < h.x + b.half.x
        && fabsf(p.y - b.center.y) < h.y + b.half.y
        && fabsf(p.z - b.center.z) < h.z + b.half.z;
}

static float Comp(Vector3 v, int axis)
{
    return (axis == 0) ? v.x : (axis == 1) ? v.y : v.z;
}

/* Sweep one axis and resolve against static boxes + settled dominoes. */
static void ResolveAxis(Player *p, const World *w, int axis, HitInfo *hit)
{
    float *pos = (axis == 0) ? &p->pos.x : (axis == 1) ? &p->pos.y : &p->pos.z;
    float *vel = (axis == 0) ? &p->vel.x : (axis == 1) ? &p->vel.y : &p->vel.z;

    for (int i = 0; i < w->boxCount; i++) {
        const Box *b = &w->boxes[i];
        if (!b->visible) continue;
        if (!OverlapBox(p->pos, p->half, *b)) continue;

        /* horizontal resolution only for genuine wall contact: if the
         * feet are at the box top this is ground, not a wall - resolving
         * it sideways would shove Pixel off spring pads and ledges. */
        if (axis != 1) {
            float feet = p->pos.y - p->half.y;
            float boxTop = b->center.y + b->half.y;
            if (feet > boxTop - 0.12f) continue;
        }

        float halfSum = (axis == 1) ? (p->half.y + b->half.y)
                                    : (p->half.x + b->half.x + p->half.z + b->half.z) * 0.5f;
        float overlap = halfSum - fabsf(Comp(p->pos, axis) - Comp(b->center, axis));
        float dir = ((*pos) < Comp(b->center, axis)) ? -1.0f : 1.0f;

        /* corner correction: near-miss upward jumps nudge around ledge
         * corners instead of clipping the head - the biggest "why did I
         * die?" eliminator. */
        if (axis != 1 && !p->grounded && p->vel.y > 0.0f) {
            float feet = p->pos.y - p->half.y;
            float blockerTop = b->center.y + b->half.y;
            if (feet > blockerTop - CORNER_CORRECTION && feet < blockerTop) {
                float side = (Comp(p->pos, axis) < Comp(b->center, axis)) ? -1.0f : 1.0f;
                if (axis == 0) p->pos.x += side * CORNER_CORRECTION;
                else           p->pos.z += side * CORNER_CORRECTION;
                continue;
            }
        }

        /* step-up: small ledges while grounded lift Pixel instead of
         * stopping him - toy smoothness. */
        if (axis != 1 && p->grounded) {
            float ledgeTop = b->center.y + b->half.y;
            float feet = p->pos.y - p->half.y;
            if (ledgeTop - feet > 0.0f && ledgeTop - feet <= STEP_UP_HEIGHT) {
                p->pos.y = ledgeTop + p->half.y;
                continue;
            }
        }

        /* springy walls: rebound in the reflected direction */
        if (axis != 1 && !p->grounded && b->mat == MAT_RUBBER && !b->springy
            && fabsf(*vel) > 4.0f) {
            *pos += dir * overlap;
            *vel = -(*vel) * WALL_REBOUND;
            hit->hit = true; hit->mat = b->mat; hit->rubberWall = true;
            continue;
        }

        *pos += dir * overlap;
        if (axis == 1 && dir > 0.0f) {
            /* landed on top of this box */
            hit->hit = true; hit->mat = b->mat; hit->springy = b->springy;
        } else if (axis != 1 && fabsf(*vel) > 4.0f) {
            hit->hit = true; hit->mat = b->mat; hit->rubberWall = (b->mat == MAT_RUBBER);
        }
        *vel = 0.0f;
    }

    /* settled dominoes are permanent rubble: usable platforming */
    for (int i = 0; i < w->dominoCount; i++) {
        const Domino *d = &w->dominoes[i];
        if (d->state != DOMINO_STATE_RUBBLE) continue;
        Box rb = { d->rubbleCenter, d->rubbleHalf, MAT_PLASTIC, 0, false, false, true };
        if (!OverlapBox(p->pos, p->half, rb)) continue;

        float overlap = (axis == 0) ? (p->half.x + rb.half.x - fabsf(p->pos.x - rb.center.x))
                      : (axis == 1) ? (p->half.y + rb.half.y - fabsf(p->pos.y - rb.center.y))
                                    : (p->half.z + rb.half.z - fabsf(p->pos.z - rb.center.z));
        float rbCenterAxis = (axis == 0) ? rb.center.x : (axis == 1) ? rb.center.y : rb.center.z;
        float dir = ((*pos) < rbCenterAxis) ? -1.0f : 1.0f;
        *pos += dir * overlap;
        if (axis == 1 && dir > 0.0f) { hit->hit = true; hit->mat = MAT_PLASTIC; }
        if (axis != 1) *vel = 0.0f;
    }

    /* moving platforms: solid, and they remember to carry you */
    for (int i = 0; i < w->platCount; i++) {
        const Box *b = &w->platBoxes[i];
        if (!OverlapBox(p->pos, p->half, *b)) continue;

        if (axis != 1) {
            float feet = p->pos.y - p->half.y;
            float boxTop = b->center.y + b->half.y;
            if (feet > boxTop - 0.12f) continue;
        }
        float halfSum = (axis == 1) ? (p->half.y + b->half.y)
                                    : (p->half.x + b->half.x + p->half.z + b->half.z) * 0.5f;
        float overlap = halfSum - fabsf(Comp(p->pos, axis) - Comp(b->center, axis));
        float dir = ((*pos) < Comp(b->center, axis)) ? -1.0f : 1.0f;
        *pos += dir * overlap;
        if (axis == 1 && dir > 0.0f) {
            hit->hit = true; hit->mat = MAT_PLASTIC;
        }
        if (axis != 1) *vel = 0.0f;
    }
}

static void ChangeState(Player *p, PlayerState s)
{
    if (p->state == s) return;
    p->prev = p->state;
    p->state = s;
    p->blend = 0.0f;                    /* 125 ms blend: momentum survives */
}

static void Launch(Player *p, float impact, bool spinning)
{
    float boost = spinning ? SPRING_BOOST_SPIN : SPRING_BOOST;
    p->vel.y = fmaxf(SPRING_MIN_LAUNCH, impact * boost * p->chargeMult);
    p->bootCompress = 1.0f;             /* boots compress visibly first   */
    p->squash = 0.6f;
    p->grounded = false;
    ChangeState(p, ST_CHARGED);
}

static void UpdateDominoes(World *w, const Player *p, float dt)
{
    for (int i = 0; i < w->dominoCount; i++) {
        Domino *d = &w->dominoes[i];
        if (d->state == DOMINO_STATE_IDLE) {
            /* wake on player contact: the city remembers your passage */
            float dx = p->pos.x - d->pos.x, dz = p->pos.z - d->pos.z;
            float feet = p->pos.y - p->half.y;
            bool verticalOverlap = feet < d->pos.y + d->half.y
                                && (p->pos.y + p->half.y) > d->pos.y - d->half.y;
            if (fabsf(dx) < d->half.x + 0.6f && fabsf(dz) < d->half.z + 0.6f
                && verticalOverlap) {
                Vector3 hv = Horiz(p->vel);
                float hl = HorizLen(hv);
                if (hl > 0.5f) {
                    d->state = DOMINO_STATE_TOPPLING;
                    d->fallDir = (Vector3){ hv.x / hl, 0, hv.z / hl };
                    w->shakeImpulse += 0.25f;
                }
            }
        } else if (d->state == DOMINO_STATE_TOPPLING) {
            /* pivot rotation about the base edge, gravity-driven */
            d->toppleVel += 14.0f * sinf(d->toppleAngle + 0.35f) * dt;
            d->toppleAngle += d->toppleVel * dt;
            if (d->toppleAngle > 0.35f) {
                /* chain reaction: wake neighbors in the fall direction */
                for (int j = 0; j < w->dominoCount; j++) {
                    Domino *n = &w->dominoes[j];
                    if (n->state != DOMINO_STATE_IDLE) continue;
                    float rx = n->pos.x - d->pos.x, rz = n->pos.z - d->pos.z;
                    float along = rx * d->fallDir.x + rz * d->fallDir.z;
                    if (along > 0.0f && along < (d->half.y * 2.0f + 1.4f)
                        && fabsf(rx * d->fallDir.z - rz * d->fallDir.x) < 1.0f) {
                        n->state = DOMINO_STATE_TOPPLING;
                        n->fallDir = d->fallDir;
                    }
                }
            }
            if (d->toppleAngle >= 1.5707f) {
                d->toppleAngle = 1.5707f;
                d->state = DOMINO_STATE_RUBBLE;
                /* standing half = (width, height, thickness); flat, the
                 * height lies along the fall direction and the thickness
                 * becomes the new height */
                float h = d->half.y * 2.0f;
                float thick = fabsf(d->fallDir.x) * d->half.z
                            + fabsf(d->fallDir.z) * d->half.x;
                d->rubbleHalf = (Vector3){
                    fabsf(d->fallDir.x) * d->half.y + fabsf(d->fallDir.z) * d->half.x,
                    thick,
                    fabsf(d->fallDir.z) * d->half.y + fabsf(d->fallDir.x) * d->half.z };
                d->rubbleCenter = (Vector3){
                    d->pos.x + d->fallDir.x * (thick + d->half.y),
                    (d->pos.y - d->half.y) + thick,
                    d->pos.z + d->fallDir.z * (thick + d->half.y) };
                w->shakeImpulse += 0.15f;
            }
        }
    }
}

void PlayerInit(Player *p, const World *w)
{
    memset(p, 0, sizeof(*p));
    p->pos = w->spawn;
    p->half = (Vector3){ PIXEL_HALF_X, PIXEL_HALF_Y, PIXEL_HALF_Z };
    p->chargeMult = 1.0f;
    p->state = ST_AIRBORNE;
    p->faceMood = 0.8f;                 /* Pixel begins earnest and cheerful */
}

void SimStep(Player *p, World *w, const Input *in, float dt)
{
    /* ---------------- moving platforms & the sim clock -------------- */
    w->time += dt;
    for (int i = 0; i < w->platCount; i++) {
        MovingPlatform *mp = &w->platforms[i];
        mp->prevPos = mp->pos;
        float t = 0.5f + 0.5f
            * sinf(w->time * 6.2831f / mp->period + mp->phase);
        mp->pos.x = mp->a.x + (mp->b.x - mp->a.x) * t;
        mp->pos.y = mp->a.y + (mp->b.y - mp->a.y) * t;
        mp->pos.z = mp->a.z + (mp->b.z - mp->a.z) * t;
        w->platBoxes[i].center = mp->pos;
        w->platBoxes[i].half = mp->half;
        w->platBoxes[i].mat = MAT_PLASTIC;
        w->platBoxes[i].visible = true;
    }
    /* a grounded Pixel rides his platform: delta carried every step */
    if (p->grounded) {
        for (int i = 0; i < w->platCount; i++) {
            const MovingPlatform *mp = &w->platforms[i];
            float feet = p->pos.y - p->half.y;
            float top = mp->pos.y + mp->half.y;
            if (fabsf(p->pos.x - mp->pos.x) < mp->half.x + p->half.x
                && fabsf(p->pos.z - mp->pos.z) < mp->half.z + p->half.z
                && feet > top - 0.2f && feet < top + 0.2f) {
                p->pos.x += mp->pos.x - mp->prevPos.x;
                p->pos.y += mp->pos.y - mp->prevPos.y;
                p->pos.z += mp->pos.z - mp->prevPos.z;
            }
        }
    }

    /* ---------------- the world reacts: dominoes wake & topple ------ */
    UpdateDominoes(w, p, dt);

    /* ---------------- timers & secondary-body decay ---------------- */
    p->grounded ? (p->coyote = 0.0f) : (p->coyote += dt);
    if (p->jumpBuffer > 0.0f) p->jumpBuffer -= dt;
    if (p->dashTimer > 0.0f) p->dashTimer -= dt;
    if (p->spinTimer > 0.0f) p->spinTimer -= dt;
    if (p->landRecover > 0.0f) p->landRecover -= dt;
    p->blend = fminf(1.0f, p->blend + dt / STATE_BLEND_TIME);
    if (p->antennaWobble > 0.0f) {
        p->antennaWobble -= dt;
        p->antennaSwing = sinf(p->antennaWobble * 40.0f) * p->antennaWobble * 1.6f;
    } else {
        p->antennaSwing *= 0.9f;
    }
    p->bootCompress = fmaxf(0.0f, p->bootCompress - dt * 6.0f);
    p->squash = fmaxf(0.0f, p->squash - dt * 5.0f);
    p->wobblePhase += dt * 7.0f;

    /* ---------------- input buffer ---------------- */
    if (in->jumpPressed) p->jumpBuffer = JUMP_BUFFER;

    /* ---------------- spin attack ---------------- */
    if (in->spinPressed && p->spinTimer <= 0.0f) p->spinTimer = SPIN_TIME;

    /* ---------------- dash (momentum tech entry) ---------------- */
    float hspeed = HorizLen(p->vel);
    if (in->dashPressed && p->dashTimer <= -0.05f && p->landRecover <= 0.0f) {
        Vector3 hv = Horiz(p->vel);
        Vector3 dir = (hspeed > 0.5f)
            ? (Vector3){ hv.x / hspeed, 0, hv.z / hspeed }
            : (Vector3){ in->move.x, 0, in->move.y };
        float dl = sqrtf(dir.x * dir.x + dir.z * dir.z);
        if (dl > 0.1f) {
            dir.x /= dl; dir.z /= dl;
            p->vel.x = dir.x * DASH_SPEED * (0.6f + 0.4f * p->chargeMult);
            p->vel.z = dir.z * DASH_SPEED * (0.6f + 0.4f * p->chargeMult);
            p->dashTimer = DASH_TIME;
        }
    }

    /* ---------------- gravity (asymmetric) ---------------- */
    bool spinning = p->spinTimer > 0.0f;
    float g = (p->vel.y > 0.0f) ? GRAVITY_FALL * GRAVITY_JUMP_RATIO : GRAVITY_FALL;
    if (spinning && !p->grounded) g *= (1.0f - SPIN_HANG_BONUS);
    p->vel.y -= g * dt;

    /* ---------------- steering & friction ---------------- */
    Vector3 wish = { in->move.x, 0, in->move.y };
    float wishMag = sqrtf(wish.x * wish.x + wish.z * wish.z);
    if (wishMag > 1.0f) { wish.x /= wishMag; wish.z /= wishMag; wishMag = 1.0f; }

    float control = GROUND_ACCEL;
    if (!p->grounded) {
        control *= AIR_ACCEL_RATIO * (1.0f - DENT_AIR_PENALTY * (float)p->dents);
    }
    if (p->state == ST_SLIDING) control *= SLIDE_STEER_AUTHORITY;

    float maxSpeed = MAX_RUN_SPEED * p->chargeMult;
    if (wishMag > 0.05f) {
        float along = p->vel.x * wish.x + p->vel.z * wish.z;
        if (along < maxSpeed) {
            float add = fminf(control * wishMag * dt, maxSpeed - along);
            p->vel.x += wish.x * add;
            p->vel.z += wish.z * add;
        }
    }

    bool dashing = p->dashTimer > 0.0f;
    if (p->grounded && !dashing) {
        float fric = MATERIAL_FRICTION[p->groundMat];
        /* friction ramps from 0.4 (stop) to the surface value (slide) */
        if (wishMag < 0.1f) fric = fmaxf(fric, STOP_FRICTION);
        float decel = fric * FRICTION_SCALE * dt;
        float hl = HorizLen(p->vel);
        if (hl > 0.0f) {
            float nl = fmaxf(0.0f, hl - decel);
            p->vel.x *= nl / hl;
            p->vel.z *= nl / hl;
        }
    }

    /* ---------------- jump (buffered + coyote) ---------------- */
    if (p->jumpBuffer > 0.0f && (p->grounded || p->coyote < COYOTE_TIME)) {
        float boost = 1.0f + p->skidCharge * (SKID_JUMP_BOOST - 1.0f);
        p->vel.y = JUMP_IMPULSE * p->chargeMult * boost;
        p->jumpBuffer = 0.0f;
        p->coyote = COYOTE_TIME * 2.0f;  /* consume the grace window */
        p->grounded = false;
        p->skidCharge = 0.0f;            /* skid charge is released here */
        p->bootCompress = 1.0f;
        ChangeState(p, ST_AIRBORNE);
    }

    /* ---------------- integrate & collide ---------------- */
    HitInfo hitX = {0}, hitZ = {0}, hitY = {0};
    p->pos.x += p->vel.x * dt;  ResolveAxis(p, w, 0, &hitX);
    p->pos.z += p->vel.z * dt;  ResolveAxis(p, w, 2, &hitZ);
    float vyBefore = p->vel.y;
    p->pos.y += p->vel.y * dt;  ResolveAxis(p, w, 1, &hitY);

    bool wasGrounded = p->grounded;
    if (hitY.hit && vyBefore <= 0.0f) {
        p->grounded = true;
        p->groundMat = hitY.mat;
    } else if (hitY.hit && vyBefore > 0.0f) {
        p->grounded = false;
    } else {
        p->grounded = false;
    }

    /* ---------------- landing: the expressive readout ---------------- */
    if (p->grounded && !wasGrounded) {
        float impact = -vyBefore;
        p->lastImpact = impact;

        if (hitY.springy && impact > 2.0f) {
            Launch(p, impact, spinning);          /* 1.2x, 1.5x mid-spin */
        } else {
            float severity = fminf(1.0f, impact / HARD_LAND_SPEED);
            p->landRecover = MAX_LAND_RECOVERY * severity;
            p->squash = severity;
            p->antennaWobble = ANTENNA_WOBBLE_TIME * fminf(1.0f, impact / 8.0f);
            w->shakeImpulse += severity * 0.5f;   /* camera feels it too */
            if (impact > HARD_LAND_SPEED && hitY.mat == MAT_PORCELAIN) {
                for (int i = 0; i < w->boxCount; i++) {
                    Box *b = &w->boxes[i];
                    if (b->mat == MAT_PORCELAIN
                        && fabsf(p->pos.x - b->center.x) < b->half.x + p->half.x
                        && fabsf(p->pos.z - b->center.z) < b->half.z + p->half.z
                        && fabsf((p->pos.y - p->half.y) - (b->center.y + b->half.y)) < 0.1f) {
                        b->cracked = true;        /* cracks and never heals */
                    }
                }
            }
            /* momentum banking: dash held through a landing converts
             * horizontal velocity into skid charge */
            if (in->dashHeld && hspeed > SKID_MIN_SPEED) {
                p->skidCharge = fminf(1.0f,
                    (hspeed - SKID_MIN_SPEED) / (DASH_SPEED - SKID_MIN_SPEED));
            }
            ChangeState(p, ST_GROUNDED);
        }
    }

    /* wall contact state (non-springy kills speed, springy rebounds) */
    if (hitX.hit || hitZ.hit) {
        if (!p->grounded) ChangeState(p, ST_WALLCONTACT);
    }

    /* ---------------- slide mode: carve, don't steer ---------------- */
    if (p->grounded
        && MATERIAL_FRICTION[p->groundMat] <= SLIDE_FRICTION_MAX
        && HorizLen(p->vel) > SLIDE_ENTRY_SPEED) {
        ChangeState(p, ST_SLIDING);
    } else if (p->state == ST_SLIDING
        && (MATERIAL_FRICTION[p->groundMat] > SLIDE_FRICTION_MAX
            || HorizLen(p->vel) < SLIDE_ENTRY_SPEED * 0.6f)) {
        ChangeState(p, p->grounded ? ST_GROUNDED : ST_AIRBORNE);
    }
    if (p->state == ST_WALLCONTACT && p->grounded) ChangeState(p, ST_GROUNDED);
    if (p->state == ST_GROUNDED && !p->grounded) ChangeState(p, ST_AIRBORNE);
    if (p->state == ST_CHARGED && p->grounded) ChangeState(p, ST_GROUNDED);

    /* ---------------- lean & tilt: torque toward acceleration ------- */
    {
        float targetPitch = -wishMag * 0.28f * (p->grounded ? 1.0f : 0.4f);
        if (p->landRecover > 0.0f) targetPitch += 0.5f * (p->landRecover / MAX_LAND_RECOVERY);
        if (dashing) targetPitch += 0.22f;
        float targetRoll = (-in->move.x * 0.0f);
        if (p->grounded && wishMag > 0.05f) {
            /* roll from lateral velocity change: tilt into turns */
            Vector3 hv = Horiz(p->vel);
            float hl = HorizLen(hv);
            if (hl > 1.0f) {
                float rightX = wish.z, rightZ = -wish.x;
                targetRoll = -(hv.x * rightX + hv.z * rightZ) / hl * 0.35f;
            }
        }
        targetPitch += sinf(p->wobblePhase) * DENT_WOBBLE * 0.06f * (float)p->dents;
        targetRoll  += cosf(p->wobblePhase * 1.3f) * DENT_WOBBLE * 0.05f * (float)p->dents;

        p->leanPitch += (targetPitch - p->leanPitch) * fminf(1.0f, 14.0f * dt);
        p->leanRoll  += (targetRoll  - p->leanRoll)  * fminf(1.0f, 14.0f * dt);
    }

    /* ---------------- collectibles: greed vs generosity ------------- */
    for (int i = 0; i < w->cellCount; i++) {
        ChargeCell *c = &w->cells[i];
        if (c->collected) continue;
        c->bobPhase += dt * 3.0f;
        float dx = p->pos.x - c->pos.x, dy = p->pos.y - c->pos.y, dz = p->pos.z - c->pos.z;
        if (dx * dx + dy * dy + dz * dz < 1.1f * 1.1f) {
            c->collected = true;
            w->cellsCollected++;
            p->faceMood = fminf(1.0f, p->faceMood + 0.15f);
            if (!p->overcharged) {
                /* the Charge bank is lifetime: the empire survives the
                 * district transition */
                w->chargeBank++;
                p->chargeMult = fminf(CHARGE_MULT_MAX,
                    1.0f + (float)w->chargeBank * CHARGE_MULT_STEP);
            }
        }
    }

    for (int i = 0; i < w->botCount; i++) {
        LostBot *b = &w->bots[i];
        if (b->rescued) { b->cheerPhase += dt * 6.0f; continue; }
        if (b->hidden) continue;      /* captive: crack the claw first */
        float dx = p->pos.x - b->pos.x, dz = p->pos.z - b->pos.z;
        float dy = p->pos.y - b->pos.y;
        if (dx * dx + dz * dz < 1.6f * 1.6f && fabsf(dy) < 1.6f) {
            b->rescued = true;
            w->botsRescued++;
            p->faceMood = 1.0f;
            w->shakeImpulse += 0.2f;
            /* each rescue: a dent straightens (mercy restores Pixel) */
            if (p->dents > 0) p->dents--;
        }
    }

    /* ---------------- the underworld reacts: cops, gangs, claws ----- */
    /* the metal hat: optional, but it flips the Harbor fight */
    if (!w->hatCollected
        && fabsf(p->pos.x - w->hatPos.x) < 1.2f
        && fabsf(p->pos.z - w->hatPos.z) < 1.2f
        && fabsf(p->pos.y - w->hatPos.y) < 1.6f) {
        w->hatCollected = true;
        p->faceMood = fminf(1.0f, p->faceMood + 0.2f);
        w->shakeImpulse += 0.15f;
    }

    ActorsUpdate(p, w, in, dt);

    /* the district banner: bots claim a district; a boss claims it
     * the hard way */
    if (w->hasBoss) {
        if (w->boss.defeated) w->actBanner = true;
    } else if (w->botCount > 0 && w->botsRescued >= w->botCount) {
        w->actBanner = true;
    }

    /* Chico-Chip dreams out loud */
    w->chico.lineTimer -= dt;
    if (w->chico.lineTimer <= 0.0f) {
        w->chico.lineTimer = 6.0f;
        w->chico.lineIdx++;
    }

    /* tutorial triggers */
    for (int i = 0; i < w->triggerCount; i++) {
        Trigger *t = &w->triggers[i];
        if (t->fired) continue;
        if (fabsf(p->pos.x - t->center.x) < t->half.x
            && fabsf(p->pos.y - t->center.y) < t->half.y
            && fabsf(p->pos.z - t->center.z) < t->half.z) {
            t->fired = true;
        }
    }

    /* ---------------- fall & respawn ---------------- */
    if (p->pos.y < KILL_PLANE_Y) {
        p->pos = w->checkpoint;
        p->vel = (Vector3){ 0, 0, 0 };
        p->skidCharge = 0.0f;
        ChangeState(p, ST_AIRBORNE);
        w->shakeImpulse += 0.6f;
    }

    /* face-screen mirrors the soul: dents cool the beeps */
    float moodTarget = 0.7f - 0.35f * (float)p->dents;
    if (p->dents >= 4) moodTarget = -0.2f;
    p->faceMood += (moodTarget - p->faceMood) * fminf(1.0f, 0.4f * dt);
}
