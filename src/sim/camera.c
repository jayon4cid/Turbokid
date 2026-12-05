/* camera.c - a simulated follower, not a scripted rig.
 * The camera is a mass on a spring chasing a point above and behind
 * Pixel. Stiffness rises with speed; look-ahead leads his intent; hard
 * impacts punch the lens; the boom compresses when walls intrude.
 */
#include "platinum.h"
#include <math.h>

typedef struct { Vector3 pos, dir, inv; float t; } RayHit;

static bool SegmentAABB(Vector3 a, Vector3 b, Box box, float *tOut)
{
    Vector3 d = { b.x - a.x, b.y - a.y, b.z - a.z };
    float tmin = 0.0f, tmax = 1.0f;

    float mins[3] = { box.center.x - box.half.x, box.center.y - box.half.y, box.center.z - box.half.z };
    float maxs[3] = { box.center.x + box.half.x, box.center.y + box.half.y, box.center.z + box.half.z };
    float o[3] = { a.x, a.y, a.z };
    float dd[3] = { d.x, d.y, d.z };

    for (int i = 0; i < 3; i++) {
        if (fabsf(dd[i]) < 1e-6f) {
            if (o[i] < mins[i] || o[i] > maxs[i]) return false;
        } else {
            float t1 = (mins[i] - o[i]) / dd[i];
            float t2 = (maxs[i] - o[i]) / dd[i];
            if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
            tmin = fmaxf(tmin, t1);
            tmax = fminf(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    *tOut = tmin;
    return true;
}

void CameraInit(CameraRig *cam, const Player *p)
{
    cam->loosen = CAM_DECAY_LOOSEN;
    cam->stiffness = CAM_STIFFNESS_MIN;
    cam->shake = 0.0f;
    cam->focus = p->pos;
    Vector3 back = { 0.0f, 0.0f, -1.0f };
    cam->pos = Vector3Add(p->pos, Vector3Add(back, (Vector3){ 0, CAM_HEIGHT, 0 }));
    cam->vel = (Vector3){ 0, 0, 0 };
    cam->orbitYaw = PI;         /* behind Pixel, looking forward          */
    cam->orbitPitch = 0.0f;
    cam->orbitHold = 0.0f;
}

void CameraStep(CameraRig *cam, const Player *p, World *w,
                const Input *in, float dt)
{
    /* look-ahead: weighted toward intended direction (input) over
     * current velocity, so the camera starts moving before he does */
    float hspeed = sqrtf(p->vel.x * p->vel.x + p->vel.z * p->vel.z);
    Vector3 intent = { in->move.x, 0, in->move.y };
    float ilen = sqrtf(intent.x * intent.x + intent.z * intent.z);
    Vector3 lead = { 0, 0, 0 };
    if (ilen > 0.05f) {
        intent.x /= ilen; intent.z /= ilen;
        lead.x += intent.x * 0.65f;
        lead.z += intent.z * 0.65f;
    }
    if (hspeed > 0.5f) {
        lead.x += (p->vel.x / hspeed) * 0.35f;
        lead.z += (p->vel.z / hspeed) * 0.35f;
    }
    float llen = sqrtf(lead.x * lead.x + lead.z * lead.z);
    if (llen > 1.0f) { lead.x /= llen; lead.z /= llen; llen = 1.0f; }
    float leadDist = CAM_LOOKAHEAD_MAX * fminf(1.0f, hspeed / (MAX_RUN_SPEED * 0.8f));
    Vector3 desiredFocus = Vector3Add(p->pos, (Vector3){ 0, 1.2f, 0 });
    desiredFocus.x += lead.x * leadDist;
    desiredFocus.z += lead.z * leadDist;

    /* the decay tell: spring constants loosen, nothing is announced */
    float speedT = fminf(1.0f, hspeed / (DASH_SPEED * 0.8f));
    float stiffness = (CAM_STIFFNESS_MIN
                       + (CAM_STIFFNESS_MAX - CAM_STIFFNESS_MIN) * speedT) * cam->loosen;

    /* spring-damper: the focus chases the desired point, smoothed */
    float fk = fminf(1.0f, 10.0f * dt);
    cam->focus.x += (desiredFocus.x - cam->focus.x) * fk;
    cam->focus.y += (desiredFocus.y - cam->focus.y) * fk;
    cam->focus.z += (desiredFocus.z - cam->focus.z) * fk;

    /* boom: the player's orbit, auto-aligned behind the run when idle.
     * While the mouse or right stick steers, the hold timer protects
     * the player's framing; after it expires the orbit eases back so
     * the camera is always behind the momentum. */
    if (cam->orbitHold > 0.0f) cam->orbitHold -= dt;
    if (cam->orbitHold <= 0.0f && hspeed > 3.0f) {
        float autoYaw = atan2f(-lead.x, -lead.z);
        float d = autoYaw - cam->orbitYaw;
        while (d > PI)  d -= 2.0f * PI;
        while (d < -PI) d += 2.0f * PI;
        cam->orbitYaw += d * (1.0f - expf(-2.4f * dt));
    }
    float cp = cosf(cam->orbitPitch);
    Vector3 boomDir = { sinf(cam->orbitYaw) * cp,
                        sinf(cam->orbitPitch) * 0.85f + 0.30f,
                        cosf(cam->orbitYaw) * cp };
    float blen = sqrtf(boomDir.x * boomDir.x + boomDir.y * boomDir.y
                       + boomDir.z * boomDir.z);
    if (blen < 0.05f) { boomDir.x = 0.0f; boomDir.y = 0.3f; boomDir.z = -1.0f; blen = 1.0f; }
    boomDir.x /= blen; boomDir.y /= blen; boomDir.z /= blen;
    Vector3 desiredPos = Vector3Add(cam->focus,
        (Vector3){ boomDir.x * CAM_BOOM_DIST, boomDir.y * CAM_BOOM_DIST,
                   boomDir.z * CAM_BOOM_DIST });

    /* collision-aware: compress the boom when walls intrude, with a
     * soft bias toward Pixel's last known open sky */
    for (int i = 0; i < w->boxCount; i++) {
        float t;
        if (!w->boxes[i].visible) continue;
        if (SegmentAABB(cam->focus, desiredPos, w->boxes[i], &t) && t > 0.01f) {
            Vector3 hitPoint = {
                cam->focus.x + (desiredPos.x - cam->focus.x) * t,
                cam->focus.y + (desiredPos.y - cam->focus.y) * t,
                cam->focus.z + (desiredPos.z - cam->focus.z) * t };
            desiredPos = Vector3Add(hitPoint,
                (Vector3){ -(hitPoint.x - cam->focus.x) * 0.08f,
                            0.15f,
                           -(hitPoint.z - cam->focus.z) * 0.08f });
        }
    }

    /* the boom itself is a mass on a spring */
    Vector3 pAcc = {
        (desiredPos.x - cam->pos.x) * stiffness,
        (desiredPos.y - cam->pos.y) * stiffness,
        (desiredPos.z - cam->pos.z) * stiffness };
    cam->vel.x += pAcc.x * dt; cam->vel.x -= cam->vel.x * CAM_DAMPING * dt;
    cam->vel.y += pAcc.y * dt; cam->vel.y -= cam->vel.y * CAM_DAMPING * dt;
    cam->vel.z += pAcc.z * dt; cam->vel.z -= cam->vel.z * CAM_DAMPING * dt;
    cam->pos.x += cam->vel.x * dt;
    cam->pos.y += cam->vel.y * dt;
    cam->pos.z += cam->vel.z * dt;
    cam->stiffness = stiffness;

    /* impact shake with mass: damped energy punched into the lens */
    cam->shake += w->shakeImpulse;
    w->shakeImpulse = 0.0f;
    cam->shake *= expf(-CAM_SHAKE_DECAY * dt);
}
