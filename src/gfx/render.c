/* render.c - the toybox. Flat, saturated, readable: candy-colored
 * neon, chunky little robots, expressive secondary motion.
 *
 * Art direction (from reference boards):
 *  - Bots: white chassis, bold accent colors (red boots, blue glow),
 *    chibi proportions, clean rounded silhouettes.
 *  - World: candy materials per verb (rubber red, soap suds-cyan,
 *    plush pink, porcelain bone-white, plastic warm beige).
 *  - Tone: sun-drenched warm sky by day; the palette darkens with
 *    Pixel's soul in later acts (decay hooks live in the palette).
 */
#include "raylib.h"
#include "platinum.h"
#include <math.h>
#include <stdio.h>

/* -------- palette: the toybox, tuned to the reference boards ------ */
static const Color PAL[] = {
    [0] = { 235, 196, 143, 255 },   /* warm boardwalk plastic        */
    [1] = { 120, 220, 232, 255 },   /* soap suds cyan                */
    [2] = { 255, 168, 204, 255 },   /* plush bubblegum               */
    [3] = { 255, 158,  74, 255 },   /* El Fuego cantina orange       */
    [4] = { 255,  64, 110, 255 },   /* neon sign red-pink            */
    [5] = {  72, 219, 142, 255 },   /* neon sign green               */
    [6] = { 255,  82,  82, 255 },   /* spring-pad rubber red         */
    [7] = { 184, 129,  82, 255 },   /* crate cardboard               */
    [8] = { 240, 238, 230, 255 },   /* porcelain bone                */
    [9] = { 190, 232, 250, 255 },   /* claw-machine glass            */
    [10] = { 150, 118,  84, 255 },  /* warehouse crate wood          */
    [11] = { 224, 110, 190, 255 },  /* contraband plush pile         */
    [12] = { 130, 150, 180, 255 },  /* moving-platform steel         */
    [13] = { 250, 204, 60, 255 },   /* crane yellow: Snaphook's hide */
};
#define PAL_SIZE (int)(sizeof(PAL) / sizeof(PAL[0]))

static const Color SKY_DAY     = { 122, 200, 255, 255 };
static const Color PIXEL_BODY  = { 244, 244, 248, 255 };  /* white chassis */
static const Color PIXEL_BOOTS = { 232,  62,  62, 255 };  /* red accents   */
static const Color FACE_HAPPY  = {  82, 214, 255, 255 };  /* blue glow     */
static const Color FACE_COLD   = { 120, 140, 200, 255 };

static Model g_cube;            /* one unit cube, tinted per draw */
static float g_dim = 1.0f;      /* per-district palette dimming   */

static Color Dim(Color c)
{
    if (g_dim >= 0.999f) return c;
    return (Color){ (unsigned char)(c.r * g_dim), (unsigned char)(c.g * g_dim),
                    (unsigned char)(c.b * g_dim), c.a };
}

static void ApplyDim(float d) { g_dim = d; }

/* raylib's DrawCube is unlit: every face renders the same color, so
 * an unshaded world reads as flat rectangles. We bake the light in:
 * top bright, camera-facing medium, sides dim, bottom dark. */
static Color Shade(Color c, float k)
{
    int r = (int)(c.r * k), g = (int)(c.g * k), b = (int)(c.b * k);
    return (Color){ (unsigned char)(r > 255 ? 255 : r),
                    (unsigned char)(g > 255 ? 255 : g),
                    (unsigned char)(b > 255 ? 255 : b), c.a };
}

static void DrawXformCube(Vector3 pos, Vector3 half, Quaternion q, Color c)
{
    Matrix m = MatrixScale(half.x * 2.0f, half.y * 2.0f, half.z * 2.0f);
    Matrix r = QuaternionToMatrix(q);
    Matrix t = MatrixTranslate(pos.x, pos.y, pos.z);
    g_cube.transform = MatrixMultiply(MatrixMultiply(m, r), t);
    DrawModel(g_cube, (Vector3){ 0, 0, 0 }, 1.0f, c);
}

/* a watertight 6-face box: faces are inset 1 cm and overlap at the
 * seams, so there are no hairline gaps at the edges */
static void DrawAABB(Vector3 pos, Vector3 half, Color c)
{
    Color base = Dim(c);
    DrawCube((Vector3){ pos.x, pos.y + half.y - 0.01f, pos.z },
             half.x * 2.0f, 0.02f, half.z * 2.0f, Shade(base, 1.22f));
    DrawCube((Vector3){ pos.x, pos.y - half.y + 0.01f, pos.z },
             half.x * 2.0f, 0.02f, half.z * 2.0f, Shade(base, 0.50f));
    DrawCube((Vector3){ pos.x, pos.y, pos.z + half.z - 0.01f },
             half.x * 2.0f, half.y * 2.0f - 0.02f, 0.02f, base);
    DrawCube((Vector3){ pos.x, pos.y, pos.z - half.z + 0.01f },
             half.x * 2.0f, half.y * 2.0f - 0.02f, 0.02f, Shade(base, 0.72f));
    DrawCube((Vector3){ pos.x + half.x - 0.01f, pos.y, pos.z },
             0.02f, half.y * 2.0f - 0.02f, half.z * 2.0f - 0.02f,
             Shade(base, 0.85f));
    DrawCube((Vector3){ pos.x - half.x + 0.01f, pos.y, pos.z },
             0.02f, half.y * 2.0f - 0.02f, half.z * 2.0f - 0.02f,
             Shade(base, 0.85f));
}

static const char *ChicoLinesCantina[] = {
    "CHICO-CHIP: Pixel! Mi amigo! The sink again? The sink is a trap, hermano.",
    "CHICO-CHIP: I dreamt of a penthouse. With a tiger-bot. A LITTLE one.",
    "CHICO-CHIP: You, me, the good life. All I ask is a little shot.",
    "CHICO-CHIP: That case last night... we could be SOMEBODY, Pixel.",
};
static const char *ChicoLinesBoardwalk[] = {
    "CHICO-CHIP: The Boardwalk! These claw machines are FULL of merchandise...",
    "CHICO-CHIP: Nobody ever asks where the prizes come from, hermano.",
    "CHICO-CHIP: When they put their hands up... that's on you. Not me.",
    "CHICO-CHIP: A penthouse. A tiger-bot. We're close, I can FEEL it.",
};
static const char *ChicoLinesWarehouse[] = {
    "CHICO-CHIP: Keep your voice down. The foremen here... they're NOT toys.",
    "CHICO-CHIP: Crates of contraband plush as far as the eye can see.",
    "CHICO-CHIP: This is the big leagues now, Pixel. The CHOP SHOP league.",
    "CHICO-CHIP: ...you're enjoying this, aren't you?"
};
static const char *ChicoLinesHarbor[] = {
    "CHICO-CHIP: The Harbor! Smell that? Money. And fish. Mostly money.",
    "CHICO-CHIP: Rubber-duck ferries, hermano. We're smuggling in STYLE.",
    "CHICO-CHIP: Captain Snaphook. They say she never let go of a shipment.",
    "CHICO-CHIP: ...or a grudge. Watch the cargo, Pixel. WATCH THE CARGO.",
};
#define CHICO_LINE_COUNT 4

static const char *PromptText(TriggerId id)
{
    switch (id) {
    case TRIGGER_MOVE:   return "MOVE  [WASD / Left Stick]";
    case TRIGGER_CHARGE: return "PLATINUM CHARGE  -  you feel faster";
    case TRIGGER_SPRING: return "SPRING JUMP  [SPACE]  -  the new shoes";
    case TRIGGER_SLIDE:  return "SOAP! Hold your momentum and CARVE";
    case TRIGGER_SPIN:   return "SPIN ATTACK  [E]  -  wake your friends";
    case TRIGGER_DASH:   return "DASH  [SHIFT]  -  dash through a landing, then JUMP: SKID BOOST";
    default:             return "";
    }
}

/* local body offsets rotate with Pixel's facing so the face-screen,
 * sticker and boots travel with him as he turns into his momentum */
static Vector3 FacingOffset(const Player *p, float cy, float sy,
                            float ox, float oy, float oz)
{
    return Vector3Add(p->pos, (Vector3){
        ox * cy + oz * sy, oy, -ox * sy + oz * cy });
}

static void DrawPixelBot(const Player *p)
{
    /* the little bot turns to face where he goes (render-side smoothing:
     * the sim chassis knows nothing about cosmetic yaw) */
    static float pixYaw = 0.0f;
    float hspeed = sqrtf(p->vel.x * p->vel.x + p->vel.z * p->vel.z);
    if (hspeed > 0.8f) {
        float target = atan2f(p->vel.x, p->vel.z);
        float d = target - pixYaw;
        while (d > PI)  d -= 2.0f * PI;
        while (d < -PI) d += 2.0f * PI;
        pixYaw += d * fminf(1.0f, 12.0f * GetFrameTime());
    }
    float cy = cosf(pixYaw), sy = sinf(pixYaw);

    /* squash & stretch: land hard, squat; springs compress the boots */
    float squashY = 1.0f - p->squash * 0.35f;
    float squashXZ = 1.0f + p->squash * 0.25f;

    Quaternion q = QuaternionFromEuler(p->leanPitch, pixYaw, p->leanRoll);

    /* chibi proportions per the boards: stubby body, big head-screen */
    Vector3 bodyHalf = { 0.27f * squashXZ, 0.16f * squashY, 0.23f * squashXZ };
    Vector3 headHalf = { 0.32f * squashXZ, 0.23f * squashY, 0.29f * squashXZ };
    DrawXformCube((Vector3){ p->pos.x, p->pos.y - 0.20f, p->pos.z },
                  bodyHalf, q, PIXEL_BODY);
    DrawXformCube((Vector3){ p->pos.x, p->pos.y + 0.13f, p->pos.z },
                  headHalf, q, PIXEL_BODY);

    /* stubby arms */
    DrawCube(FacingOffset(p, cy, sy, -0.34f, -0.18f, 0.0f),
             0.13f, 0.24f, 0.15f, Shade(PIXEL_BODY, 0.94f));
    DrawCube(FacingOffset(p, cy, sy,  0.34f, -0.18f, 0.0f),
             0.13f, 0.24f, 0.15f, Shade(PIXEL_BODY, 0.94f));

    /* chest panel with the dream sticker: "PIXEL: BIG SHOT" */
    DrawCube(FacingOffset(p, cy, sy, 0.0f, -0.20f, 0.24f),
             0.20f, 0.13f, 0.02f, (Color){ 255, 210, 80, 255 });

    /* face-screen: the voice. Big, blue, and emotive. */
    Vector3 facePos = FacingOffset(p, cy, sy, 0.0f, 0.15f, 0.31f);
    float faceGlow = 0.5f + 0.5f * p->faceMood;
    Color face = {
        (unsigned char)(FACE_COLD.r + (FACE_HAPPY.r - FACE_COLD.r) * faceGlow),
        (unsigned char)(FACE_COLD.g + (FACE_HAPPY.g - FACE_COLD.g) * faceGlow),
        (unsigned char)(FACE_COLD.b + (FACE_HAPPY.b - FACE_COLD.b) * faceGlow),
        255 };
    DrawCube(facePos, 0.46f, 0.30f, 0.03f, (Color){ 20, 24, 38, 255 });
    DrawCube(facePos, 0.38f, 0.22f, 0.02f, face);

    /* eyes: big and bright when beeping, slits when cold */
    float eyeH = 0.05f + 0.03f * faceGlow;
    DrawCube(FacingOffset(p, cy, sy, -0.10f, 0.19f, 0.33f),
             0.08f, eyeH, 0.01f, (Color){ 10, 14, 26, 255 });
    DrawCube(FacingOffset(p, cy, sy,  0.10f, 0.19f, 0.33f),
             0.08f, eyeH, 0.01f, (Color){ 10, 14, 26, 255 });
    if (p->faceMood > 0.0f) {
        DrawCube(FacingOffset(p, cy, sy, -0.07f, 0.09f, 0.33f),
                 0.06f, 0.02f, 0.01f, (Color){ 10, 14, 26, 255 });
        DrawCube(FacingOffset(p, cy, sy,  0.0f,  0.07f, 0.33f),
                 0.06f, 0.02f, 0.01f, (Color){ 10, 14, 26, 255 });
        DrawCube(FacingOffset(p, cy, sy,  0.07f, 0.09f, 0.33f),
                 0.06f, 0.02f, 0.01f, (Color){ 10, 14, 26, 255 });
    } else {
        DrawCube(FacingOffset(p, cy, sy, 0.0f, 0.09f, 0.33f),
                 0.18f, 0.02f, 0.01f, (Color){ 10, 14, 26, 255 });
    }

    /* antenna: 400 ms wobble after hard landings telegraphs impact */
    float antSway = p->antennaSwing;
    Vector3 antBase = Vector3Add(p->pos, (Vector3){ antSway * 0.15f, 0.37f, 0 });
    DrawCylinderEx(antBase,
                   Vector3Add(antBase, (Vector3){ antSway * 0.6f, 0.30f, 0 }),
                   0.03f, 0.03f, 6, PIXEL_BODY);
    DrawSphere(Vector3Add(antBase, (Vector3){ antSway * 0.6f, 0.34f, 0 }),
               0.07f, PIXEL_BOOTS);

    /* spring-heeled boots: they compress visibly before a launch */
    float bootSquash = 1.0f - p->bootCompress * 0.5f;
    float bootLift = p->grounded ? 0.0f : 0.04f;
    DrawCube(FacingOffset(p, cy, sy, -0.17f,
             -0.36f + 0.05f * bootSquash + bootLift, 0.03f),
             0.24f, 0.14f * bootSquash + 0.05f, 0.34f, PIXEL_BOOTS);
    DrawCube(FacingOffset(p, cy, sy,  0.17f,
             -0.36f + 0.05f * bootSquash + bootLift, 0.03f),
             0.24f, 0.14f * bootSquash + 0.05f, 0.34f, PIXEL_BOOTS);

    /* spin attack: the dish wand whirls with a ring of suds */
    if (p->spinTimer > 0.0f) {
        float a = (SPIN_TIME - p->spinTimer) * 20.0f;
        Vector3 tip = { p->pos.x + cosf(a) * 0.9f, p->pos.y + 0.1f,
                        p->pos.z + sinf(a) * 0.9f };
        DrawCylinderEx(Vector3Add(p->pos, (Vector3){ 0, 0.1f, 0 }), tip,
                       0.05f, 0.05f, 6, (Color){ 200, 240, 255, 230 });
        for (int i = 0; i < 6; i++) {
            float sa = a * 1.4f + (float)i / 6.0f * 6.2831f;
            DrawCube((Vector3){ p->pos.x + cosf(sa) * 0.75f,
                                p->pos.y - 0.1f + sinf(sa * 2.0f) * 0.08f,
                                p->pos.z + sinf(sa) * 0.75f },
                     0.12f, 0.12f, 0.12f, (Color){ 170, 235, 255, 190 });
        }
    }
}

static void DrawCop(const Cop *c, const Player *p)
{
    bool stunned = c->state == COP_STUNNED;
    bool foreman = c->kind == 1;
    Color body = stunned ? (Color){ 160, 168, 190, 255 } : (Color){ 244, 244, 248, 255 };
    Vector3 pos = c->pos;
    float bob = (c->state == COP_PATROL) ? fabsf(sinf(c->walkPhase)) * 0.06f : 0.0f;
    pos.y += bob;
    DrawCube(pos, 0.55f, 0.7f, 0.55f, body);

    if (foreman) {
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.46f, 0 }), 0.5f, 0.16f, 0.5f,
                 (Color){ 250, 204, 60, 255 });                  /* hardhat */
        DrawCube(Vector3Add(pos, (Vector3){ 0.32f, 0.1f, 0 }), 0.06f, 0.3f, 0.4f,
                 (Color){ 230, 230, 220, 255 });                 /* clipboard */
        /* the sweep: a long translucent vision cone when patrolling */
        if (c->state == COP_PATROL) {
            Vector2 dir = c->patrolDir;
            float dl = sqrtf(dir.x * dir.x + dir.y * dir.y);
            if (dl > 0.01f) {
                dir.x /= dl; dir.y /= dl;
                Vector3 tip[2];
                for (int s = 0; s < 2; s++) {
                    float a = (s == 0) ? 0.45f : -0.45f;
                    float cx = dir.x * cosf(a) - dir.y * sinf(a);
                    float cz = dir.x * sinf(a) + dir.y * cosf(a);
                    tip[s] = (Vector3){ c->pos.x + cx * c->sight,
                                        c->pos.y - 0.5f,
                                        c->pos.z + cz * c->sight };
                }
                Vector3 base = { c->pos.x, c->pos.y - 0.5f, c->pos.z };
                DrawTriangle3D(base, tip[0], tip[1],
                               (Color){ 250, 220, 90, 40 });
                DrawTriangle3D(base, tip[1], tip[0],
                               (Color){ 250, 220, 90, 40 });
            }
        }
    } else {
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.46f, 0 }), 0.5f, 0.16f, 0.5f,
                 (Color){ 40, 54, 110, 255 });                   /* cap  */
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.2f, 0.26f }), 0.36f, 0.12f, 0.02f,
                 (Color){ 30, 40, 80, 255 });                    /* visor*/
    }
    if (stunned) {
        float a = (float)GetTime() * 6.0f;
        DrawCube(Vector3Add(pos, (Vector3){ cosf(a) * 0.3f, 0.9f, sinf(a) * 0.3f }),
                 0.1f, 0.1f, 0.1f, (Color){ 255, 220, 90, 255 });
    }
    /* grounding shadow: actors at y 0.55 sit 0.2 over their floor */
    DrawCube((Vector3){ c->pos.x, 0.03f, c->pos.z }, 0.9f, 0.02f, 0.9f,
             (Color){ 30, 40, 70, 55 });
    (void)p;
}

static void DrawGang(const GangBot *g)
{
    Vector3 pos = g->pos;
    Color body = (Color){ 244, 244, 248, 255 };
    Color accent = (Color){ 148, 84, 211, 255 };                 /* purple */
    float crouch = 1.0f;

    if (g->state == GANG_SURRENDERED) {
        crouch = 0.62f;                                          /* hands up-ish */
        accent = (Color){ 255, 200, 90, 255 };
    } else if (g->state == GANG_SPARED) {
        accent = (Color){ 120, 230, 160, 255 };
    } else if (g->state == GANG_ZAPPED) {
        DrawCube((Vector3){ g->pos.x, 0.03f, g->pos.z }, 0.8f, 0.04f, 0.8f,
                 (Color){ 50, 40, 40, 255 });                    /* scorch */
        return;
    }

    DrawCube((Vector3){ pos.x, pos.y - (1.0f - crouch) * 0.35f, pos.z },
             0.5f, 0.65f * crouch, 0.5f, body);
    DrawCube((Vector3){ pos.x, pos.y + 0.44f * crouch, pos.z },
             0.12f, 0.22f, 0.12f, accent);                       /* mohawk */
    Color eye = (g->state == GANG_HOSTILE) ? (Color){ 255, 70, 70, 255 }
                                           : (Color){ 20, 24, 38, 255 };
    float eyeY = pos.y + 0.18f * crouch;
    DrawCube((Vector3){ pos.x - 0.1f, eyeY, pos.z + 0.26f }, 0.07f, 0.07f, 0.02f, eye);
    DrawCube((Vector3){ pos.x + 0.1f, eyeY, pos.z + 0.26f }, 0.07f, 0.07f, 0.02f, eye);

    /* grounding shadow (zapped rivals already burn a scorch mark) */
    if (g->state != GANG_ZAPPED)
        DrawCube((Vector3){ g->pos.x, 0.03f, g->pos.z }, 0.8f, 0.02f, 0.8f,
                 (Color){ 30, 40, 70, 55 });
}

static void DrawClaw(const ClawMachine *m)
{
    Vector3 pos = m->pos;
    if (m->shakeT > 0.0f) {
        pos.x += sinf(m->shakeT * 60.0f) * 0.05f;
    }
    if (m->kind == 1) {
        /* contraband plush stash: a soft mound that hides cargo */
        DrawCube(pos, 1.6f, 1.2f, 1.6f, PAL[11]);
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.75f, 0 }), 1.0f, 0.4f, 1.0f,
                 PAL[11]);
        if (m->opened) {
            DrawCube(Vector3Add(pos, (Vector3){ 0, 1.0f, 0 }), 0.8f, 0.2f, 0.8f,
                     (Color){ 90, 60, 80, 255 });                /* torn open */
        }
        return;
    }
    float h = m->opened ? 0.6f : 1.2f;
    DrawCube(pos, 1.0f, h, 0.7f, PAL[9]);
    DrawCubeWires(pos, 1.0f, h, 0.7f,
                  m->opened ? (Color){ 120, 120, 130, 255 }
                            : (Color){ 70, 130, 170, 255 });
    DrawCube(Vector3Add(pos, (Vector3){ 0, 0.3f, 0.37f }), 0.5f, 0.3f, 0.02f,
             (Color){ 20, 30, 50, 255 });                        /* screen */
    if (!m->opened) {
        /* the claw arm and the captive bot inside */
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.55f, 0 }), 0.08f, 0.6f, 0.08f,
                 (Color){ 90, 90, 100, 255 });
        DrawCube(Vector3Add(pos, (Vector3){ -0.25f, 0.35f, 0 }), 0.5f, 0.35f, 0.4f,
                 (Color){ 150, 150, 160, 255 });
    } else {
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.75f, 0 }), 1.1f, 0.12f, 0.8f,
                 (Color){ 255, 90, 90, 255 });                   /* popped lid */
    }
}

static void DrawFerrisWheel(float time)
{
    /* pure decoration: the toybox skyline needs a landmark */
    Vector3 center = { 47.0f, 8.0f, -12.0f };
    float R = 6.0f;
    float spin = time * 0.25f;

    for (int i = 0; i < 12; i++) {
        float a = spin + (float)i / 12.0f * 6.2831f;
        DrawCube(Vector3Add(center, (Vector3){ cosf(a) * R, sinf(a) * R, 0 }),
                 0.5f, 0.5f, 0.5f, (Color){ 255, 120, 160, 255 });
    }
    for (int i = 0; i < 4; i++) {
        float a = spin + (float)i / 4.0f * 3.1416f;
        Vector3 mid = Vector3Add(center,
            (Vector3){ cosf(a) * R * 0.5f, sinf(a) * R * 0.5f, 0 });
        DrawCube(mid, (float)fabsf(cosf(a)) * R + 0.1f,
                 (float)fabsf(sinf(a)) * R + 0.1f, 0.15f,
                 (Color){ 255, 220, 120, 255 });
    }
    for (int i = 0; i < 8; i++) {
        float a = spin + (float)i / 8.0f * 6.2831f;
        DrawCube(Vector3Add(center, (Vector3){ cosf(a) * R, sinf(a) * R - 0.5f, 0 }),
                 0.4f, 0.5f, 0.4f,
                 (Color){ (unsigned char)(120 + i * 15), 210, 255, 255 });
    }
    DrawCube(center, 0.8f, 0.8f, 0.8f, (Color){ 90, 90, 110, 255 });
}

static void DrawDomino(const Domino *d)
{
    if (d->state == DOMINO_STATE_IDLE) {
        DrawAABB(d->pos, d->half, (Color){ 246, 244, 238, 255 });
        DrawCube(Vector3Add(d->pos, (Vector3){ 0, 0.3f, d->half.z + 0.01f }),
                 0.12f, 0.12f, 0.02f, (Color){ 40, 44, 60, 255 });
    } else if (d->state == DOMINO_STATE_TOPPLING) {
        /* rotation about the leading bottom edge: honest topple, arc */
        Vector3 f = d->fallDir;
        float thick = fabsf(f.x) * d->half.x + fabsf(f.z) * d->half.z;
        Vector3 edge = { d->pos.x + f.x * thick, d->pos.y - d->half.y,
                         d->pos.z + f.z * thick };
        Vector3 axis = { f.z, 0, -f.x };
        Matrix rot = MatrixRotate(axis, d->toppleAngle);
        Matrix tr = MatrixTranslate(edge.x, edge.y, edge.z);
        Matrix off = MatrixTranslate(-f.x * thick, d->half.y, -f.z * thick);
        g_cube.transform = MatrixMultiply(MatrixMultiply(tr, rot), off);
        DrawModel(g_cube, (Vector3){ 0, 0, 0 }, 1.0f,
                  Dim((Color){ 246, 244, 238, 255 }));
    } else {
        DrawAABB(d->rubbleCenter, d->rubbleHalf, (Color){ 226, 222, 210, 255 });
    }
}

/* Captain Snaphook: the decommissioned magnet-crane. Her cab rides
 * the mast with a captain's hat and a grudge; the cargo swings on the
 * real sim pendulum; the clutch light tells you when the winch is
 * exposed. Defeated, her eyes soften and the cargo hangs still. */
static void DrawSnaphook(const Snaphook *s, const World *w)
{
    /* the cable: from jib anchor to the swinging cargo */
    DrawCylinderEx(s->anchor, s->cargoPos, 0.06f, 0.06f, 6,
                   Dim((Color){ 90, 90, 100, 255 }));

    /* the cargo: a magnetized container, the thing you dodge */
    Color cargo = w->hatCollected
        ? (Color){ 255, 170, 70, 255 }          /* magnet hot: gold    */
        : (Color){ 214, 84, 84, 255 };          /* plain container red */
    DrawAABB(s->cargoPos, (Vector3){ 1.2f, 1.0f, 1.2f }, cargo);
    DrawCubeWires(s->cargoPos, 2.4f, 2.0f, 2.4f,
                  Dim((Color){ 120, 40, 40, 255 }));

    /* the clutch (winch): green flash = exposed, dark = shielded */
    bool exposed = s->clutchFlash > 0.0f || s->defeated;
    DrawAABB(s->clutchPos, (Vector3){ 1.0f, 0.55f, 1.4f }, PAL[13]);
    DrawCube(Vector3Add(s->clutchPos, (Vector3){ 0, 0.65f, 0 }),
             0.3f, 0.2f, 0.3f,
             exposed ? (Color){ 120, 230, 160, 255 }
                     : (Color){ 200, 60, 60, 255 });

    /* the cab: Snaphook herself, eyes on the arena, captain's hat */
    Vector3 cab = { 24.9f, 21.4f, 2 };
    DrawCube(cab, 2.4f, 2.2f, 3.0f, PAL[13]);
    Color eye = s->defeated ? (Color){ 120, 230, 160, 255 }
                            : (Color){ 255, 70, 70, 255 };
    DrawCube(Vector3Add(cab, (Vector3){ -1.21f, 0.2f, -0.6f }),
             0.02f, 0.25f, 0.25f, eye);
    DrawCube(Vector3Add(cab, (Vector3){ -1.21f, 0.2f, 0.6f }),
             0.02f, 0.25f, 0.25f, eye);
    DrawCube(Vector3Add(cab, (Vector3){ 0, 1.35f, 0 }),
             2.0f, 0.5f, 2.6f, (Color){ 40, 44, 60, 255 });     /* hat */
    DrawCube(Vector3Add(cab, (Vector3){ 0, 1.15f, -1.7f }),
             3.0f, 0.12f, 1.2f, (Color){ 40, 44, 60, 255 });    /* brim */
}

static void DrawWorld3D(const World *w, const Player *p)
{
    for (int i = 0; i < w->boxCount; i++) {
        const Box *b = &w->boxes[i];
        if (!b->visible) continue;
        Color c = PAL[b->colorIdx % PAL_SIZE];
        if (b->cracked) {
            /* porcelain cracks and never heals */
            c = (Color){ (unsigned char)(c.r * 0.55f), (unsigned char)(c.g * 0.55f),
                         (unsigned char)(c.b * 0.6f), 255 };
        }
        DrawAABB(b->center, b->half, c);
        if (b->springy) {
            /* rubber reads red: the pad sits ON TOP of the box so the
             * verb is readable from a distance, per the art doc */
            Vector3 top = { b->center.x, b->center.y + b->half.y + 0.03f, b->center.z };
            DrawCube(top, b->half.x * 1.7f, 0.06f, b->half.z * 1.7f, PAL[6]);
            DrawCube(top, b->half.x * 1.1f, 0.07f, b->half.z * 1.1f,
                     Shade(PAL[6], 1.3f));
        }
    }

    for (int i = 0; i < w->dominoCount; i++) DrawDomino(&w->dominoes[i]);

    for (int i = 0; i < w->platCount; i++) {
        const MovingPlatform *mp = &w->platforms[i];
        if (w->level == LEVEL_HARBOR) {
            /* rubber-duck ferries: the Harbor's crossing, in style */
            DrawAABB(mp->pos, mp->half, (Color){ 255, 214, 60, 255 });
            DrawCube(Vector3Add(mp->pos, (Vector3){ 0, 0.25f,
                                    mp->half.z + 0.25f }),
                     0.5f, 0.3f, 0.5f, (Color){ 255, 150, 60, 255 });
            DrawCube(Vector3Add(mp->pos, (Vector3){ -0.3f, 0.55f,
                                    mp->half.z + 0.25f }),
                     0.12f, 0.12f, 0.05f, (Color){ 20, 24, 38, 255 });
            DrawCube(Vector3Add(mp->pos, (Vector3){ 0.3f, 0.55f,
                                    mp->half.z + 0.25f }),
                     0.12f, 0.12f, 0.05f, (Color){ 20, 24, 38, 255 });
        } else {
            DrawAABB(mp->pos, mp->half, PAL[12]);
            DrawCube(Vector3Add(mp->pos, (Vector3){ 0, mp->half.y + 0.02f, 0 }),
                     0.3f, 0.02f, 0.3f, (Color){ 255, 220, 90, 160 });
        }
    }

    for (int i = 0; i < w->copCount; i++) DrawCop(&w->cops[i], p);
    for (int i = 0; i < w->gangCount; i++) DrawGang(&w->gangBots[i]);
    for (int i = 0; i < w->clawCount; i++) DrawClaw(&w->claws[i]);
    if (w->hasBoss) DrawSnaphook(&w->boss, w);
    if (w->level == LEVEL_BOARDWALK) DrawFerrisWheel((float)GetTime());
    if (w->level == LEVEL_WAREHOUSE) {
        /* hanging work lamps: the only warmth in the Warehouse */
        for (int i = 0; i < 6; i++) {
            Vector3 lp = { -25.0f + (float)i * 10.0f, 8.6f, 0 };
            DrawCube(lp, 0.8f, 0.25f, 0.8f, (Color){ 255, 214, 120, 255 });
            DrawCube(Vector3Add(lp, (Vector3){ 0, 0.7f, 0 }), 0.05f, 1.2f, 0.05f,
                     (Color){ 60, 60, 70, 255 });
        }
    }

    /* Platinum Charge: ultra-dense energy cells, glowing, greedy */
    for (int i = 0; i < w->cellCount; i++) {
        const ChargeCell *c = &w->cells[i];
        if (c->collected) continue;
        float bob = sinf(c->bobPhase) * 0.15f;
        Vector3 pos = Vector3Add(c->pos, (Vector3){ 0, bob, 0 });
        DrawCube(pos, 0.34f, 0.34f, 0.34f, (Color){ 255, 236, 140, 255 });
        DrawCubeWires(pos, 0.42f, 0.42f, 0.42f, (Color){ 255, 190, 60, 255 });
        DrawSphere(pos, 0.12f, (Color){ 255, 255, 210, 255 });
    }

    /* Lost Bots: little castaways, cheering when rescued */
    for (int i = 0; i < w->botCount; i++) {
        const LostBot *b = &w->bots[i];
        if (b->hidden) continue;                     /* captive in a claw */
        Color body = b->rescued ? (Color){ 120, 230, 160, 255 }
                                : (Color){ 150, 150, 160, 255 };
        float hop = b->rescued ? fabsf(sinf(b->cheerPhase)) * 0.25f : 0.0f;
        Vector3 pos = Vector3Add(b->pos, (Vector3){ 0, hop, 0 });
        DrawCube(pos, 0.5f, 0.6f, 0.5f, body);
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.42f, 0 }), 0.34f, 0.24f, 0.34f, body);
        DrawCube(Vector3Add(pos, (Vector3){ -0.08f, 0.44f, 0.18f }),
                 0.07f, 0.07f, 0.02f, (Color){ 20, 24, 38, 255 });
        DrawCube(Vector3Add(pos, (Vector3){  0.08f, 0.44f, 0.18f }),
                 0.07f, 0.07f, 0.02f, (Color){ 20, 24, 38, 255 });
        if (!b->rescued) {
            DrawCube(Vector3Add(pos, (Vector3){ 0, 0.85f, 0 }),
                     0.04f, 0.3f, 0.04f, (Color){ 255, 210, 80, 255 });
        }
    }

    /* the metal hat: the optional turn from hazard to grapple */
    if (w->level == LEVEL_HARBOR && !w->hatCollected) {
        float bob = sinf((float)GetTime() * 2.5f) * 0.1f;
        Vector3 hp = Vector3Add(w->hatPos, (Vector3){ 0, bob, 0 });
        DrawCylinder(hp, 0.22f, 0.22f, 0.3f, 12, (Color){ 80, 84, 110, 255 });
        DrawCylinder(Vector3Add(hp, (Vector3){ 0, -0.15f, 0 }),
                     0.45f, 0.45f, 0.04f, 12, (Color){ 60, 64, 88, 255 });
    } else if (w->hatCollected && w->level == LEVEL_HARBOR) {
        Vector3 hp = Vector3Add(p->pos, (Vector3){ 0, PIXEL_HALF_Y + 0.35f, 0 });
        DrawCylinder(hp, 0.2f, 0.2f, 0.24f, 12, (Color){ 80, 84, 110, 255 });
        DrawCylinder(Vector3Add(hp, (Vector3){ 0, -0.12f, 0 }),
                     0.4f, 0.4f, 0.04f, 12, (Color){ 60, 64, 88, 255 });
    }

    /* Chico-Chip: half-melted retro cartridge, heart of gold */
    {
        Vector3 pos = w->chico.pos;
        DrawCube(pos, 0.5f, 0.6f, 0.2f, (Color){ 90, 140, 200, 255 });
        DrawCube(Vector3Add(pos, (Vector3){ 0.12f, -0.1f, 0.11f }),
                 0.2f, 0.25f, 0.02f, (Color){ 240, 170, 190, 255 });
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.36f, 0 }),
                 0.34f, 0.12f, 0.14f, (Color){ 60, 100, 160, 255 });
    }

    /* Pixel himself: the white chassis with red boots, drawn last so
     * he reads on top of the world */
    DrawPixelBot(p);

    /* contact shadow: cheap, readable, always grounded */
    {
        Vector3 sp = { p->pos.x, p->pos.y - PIXEL_HALF_Y + 0.02f, p->pos.z };
        DrawCube(sp, 0.7f, 0.02f, 0.7f, (Color){ 30, 40, 70, 40 });
    }
}

/* ------------------------------------------------------------------ *
 *  OBJECTIVES - the game always answers "what do I do next?"
 *  Computed from world state in the gfx layer: the sim stays pure.
 * ------------------------------------------------------------------ */
typedef struct {
    const char *text;
    Vector3     target;
    bool        hasTarget;
} Objective;

static Objective CurrentObjective(const World *w, const Player *p)
{
    Objective o = { "", (Vector3){ 0, 0, 0 }, false };

    if (w->hasBoss && !w->boss.defeated) {
        o.text = "DEFEAT CAPTAIN SNAPHOOK  -  SPIN the winch when it turns green";
        o.target = w->boss.clutchPos;
        o.hasTarget = true;
        return o;
    }

    int remaining = 0, nearestBot = -1;
    float best = 1e12f;
    for (int i = 0; i < w->botCount; i++) {
        const LostBot *b = &w->bots[i];
        if (b->rescued || b->hidden) continue;
        remaining++;
        float dx = p->pos.x - b->pos.x, dz = p->pos.z - b->pos.z;
        float dy = p->pos.y - b->pos.y;
        float d2 = dx * dx + dz * dz + dy * dy * 4.0f;
        if (d2 < best) { best = d2; nearestBot = i; }
    }
    if (remaining > 0) {
        o.text = TextFormat("RESCUE THE LOST BOTS  %d / %d",
                            w->botsRescued, w->botCount);
        o.target = w->bots[nearestBot].pos;
        o.hasTarget = true;
        return o;
    }

    int captives = 0, nearestClaw = -1;
    best = 1e12f;
    for (int i = 0; i < w->botCount; i++)
        if (!w->bots[i].rescued && w->bots[i].hidden) captives++;
    for (int i = 0; i < w->clawCount; i++) {
        if (w->claws[i].opened) continue;
        float dx = p->pos.x - w->claws[i].pos.x;
        float dz = p->pos.z - w->claws[i].pos.z;
        float dy = p->pos.y - w->claws[i].pos.y;
        float d2 = dx * dx + dz * dz + dy * dy * 4.0f;
        if (d2 < best) { best = d2; nearestClaw = i; }
    }
    if (captives > 0 && nearestClaw >= 0) {
        o.text = TextFormat("CRACK THE MACHINES OPEN  -  SPIN them  (%d left)",
                            captives);
        o.target = w->claws[nearestClaw].pos;
        o.hasTarget = true;
        return o;
    }

    o.text = (w->level == LEVEL_HARBOR)
        ? "THE HARBOR IS YOURS  -  press ENTER to climb on"
        : "DISTRICT CLEARED  -  press ENTER to climb on";
    return o;
}

/* the goal beacon: a pillar of gold light with a bobbing arrow, the
 * toybox way of saying "go here" */
static void DrawObjectiveBeacon(const World *w, const Player *p)
{
    Objective o = CurrentObjective(w, p);
    if (!o.hasTarget) return;
    float time = (float)GetTime();
    float bob = sinf(time * 2.2f) * 0.15f;
    DrawCylinder((Vector3){ o.target.x, o.target.y + 5.0f, o.target.z },
                 0.55f, 0.55f, 10.0f, 12, (Color){ 255, 214, 90, 38 });
    DrawCylinder((Vector3){ o.target.x, o.target.y + 2.5f + bob, o.target.z },
                 0.42f, 0.0f, 0.75f, 4, (Color){ 255, 224, 120, 220 });
}

static void DrawHUD(const World *w, const Player *p, const CameraRig *cam,
                    bool debug)
{
    int sw = GetScreenWidth(), shh = GetScreenHeight();

    /* the objective panel: what to do, how far, always visible */
    {
        Objective o = CurrentObjective(w, p);

        int tw = MeasureText(o.text, 22);
        int pw = tw + 56;
        DrawRectangleRounded((Rectangle){ (float)sw / 2 - pw / 2, 16,
            (float)pw, 62 }, 0.35f, 8, (Color){ 20, 26, 44, 205 });
        DrawRectangleRounded((Rectangle){ (float)sw / 2 - pw / 2, 16,
            (float)pw, 5 }, 0.5f, 4, (Color){ 255, 214, 90, 255 });
        DrawText("OBJECTIVE", sw / 2 - pw / 2 + 16, 26, 14,
                 (Color){ 255, 214, 90, 255 });
        DrawText(o.text, sw / 2 - tw / 2, 46, 22,
                 (Color){ 235, 244, 255, 255 });
        if (o.hasTarget) {
            float dx = p->pos.x - o.target.x, dz = p->pos.z - o.target.z;
            float dy = p->pos.y - o.target.y;
            int dist = (int)sqrtf(dx * dx + dz * dz + dy * dy);
            const char *d = TextFormat("%dm", dist);
            int dw = MeasureText(d, 18);
            DrawText(d, sw / 2 + pw / 2 - dw - 12, 30, 18,
                     (Color){ 255, 224, 130, 255 });
        }
    }

    /* the controls card: no player left wondering what a button does */
    {
        const char *rows[] = {
            "MOVE  WASD / STICK          CAMERA  MOUSE / R-STICK",
            "JUMP  SPACE (A)             DASH  SHIFT (X)",
            "SPIN  E (B)                 SPARE / ZAP  Q / F (LT / RB)",
            "RESPAWN  R                  NEXT DISTRICT  ENTER",
        };
        float y = (float)shh - 118.0f;
        DrawRectangleRounded((Rectangle){ 16, y - 12, 470, 108 }, 0.3f, 8,
                             (Color){ 20, 26, 44, 150 });
        for (int i = 0; i < 4; i++)
            DrawText(rows[i], 30, (int)y + i * 25, 17,
                     (Color){ 190, 214, 240, 210 });
    }

    /* Charge counter: the greed engine, cheerfully displayed */
    DrawRectangleRounded((Rectangle){ 20, 20, 240, 54 }, 0.5f, 8,
                         (Color){ 20, 26, 44, 200 });
    DrawRectangleRounded((Rectangle){ 30, 30, 34, 34 }, 0.3f, 6,
                         (Color){ 255, 214, 90, 255 });
    DrawText(TextFormat("%d / %d", w->cellsCollected, w->cellCount),
             76, 32, 28, (Color){ 255, 236, 160, 255 });

    /* Lost Bots: pure joy... for now */
    DrawRectangleRounded((Rectangle){ 20, 84, 240, 44 }, 0.5f, 8,
                         (Color){ 20, 26, 44, 200 });
    DrawText(TextFormat("LOST BOTS  %d / %d", w->botsRescued, w->botCount),
             34, 94, 22, (Color){ 150, 240, 190, 255 });

    /* the moral ledger: spare or zap, it remembers */
    DrawRectangleRounded((Rectangle){ 20, 138, 240, 40 }, 0.5f, 8,
                         (Color){ 20, 26, 44, 200 });
    DrawText(TextFormat("SPARED %d   ZAPPED %d", w->mercies, w->zaps),
             34, 147, 20,
             w->mercies >= w->zaps ? (Color){ 150, 240, 190, 255 }
                                   : (Color){ 255, 150, 150, 255 });

    /* the boss meter: the Harbor fight has a scoreboard */
    if (w->hasBoss && !w->boss.defeated) {
        DrawRectangleRounded((Rectangle){ 20, 188, 240, 40 }, 0.5f, 8,
                             (Color){ 20, 26, 44, 200 });
        DrawText(TextFormat("SNAPHOOK  %d / %d", w->boss.hits, SNAPHOOK_HITS),
                 34, 197, 20,
                 w->boss.clutchFlash > 0.0f
                     ? (Color){ 150, 240, 190, 255 }
                     : (Color){ 255, 170, 170, 255 });
    }

    /* Pixel's face-screen in the HUD: the mood mirror */
    {
        Rectangle r = { (float)sw - 130, (float)shh - 130, 100, 100 };
        float glow = 0.5f + 0.5f * p->faceMood;
        Color face = {
            (unsigned char)(FACE_COLD.r + (FACE_HAPPY.r - FACE_COLD.r) * glow),
            (unsigned char)(FACE_COLD.g + (FACE_HAPPY.g - FACE_COLD.g) * glow),
            (unsigned char)(FACE_COLD.b + (FACE_HAPPY.b - FACE_COLD.b) * glow),
            255 };
        DrawRectangleRounded(r, 0.25f, 8, (Color){ 20, 24, 38, 220 });
        DrawRectangleRounded((Rectangle){ r.x + 8, r.y + 8, r.width - 16, r.height - 16 },
                             0.25f, 8, face);
        float eyeH = 8.0f + 8.0f * glow;
        DrawRectangle((int)r.x + 22, (int)r.y + 34, 14, (int)eyeH,
                      (Color){ 10, 14, 26, 255 });
        DrawRectangle((int)r.x + 64, (int)r.y + 34, 14, (int)eyeH,
                      (Color){ 10, 14, 26, 255 });
        if (p->faceMood > 0.0f) {
            DrawLineEx((Vector2){ r.x + 30, r.y + 68 },
                       (Vector2){ r.x + 50, r.y + 76 }, 4, (Color){ 10, 14, 26, 255 });
            DrawLineEx((Vector2){ r.x + 50, r.y + 76 },
                       (Vector2){ r.x + 70, r.y + 68 }, 4, (Color){ 10, 14, 26, 255 });
        } else {
            DrawLineEx((Vector2){ r.x + 30, r.y + 74 },
                       (Vector2){ r.x + 70, r.y + 74 }, 4, (Color){ 10, 14, 26, 255 });
        }
        DrawText("PIXEL", (int)r.x + 26, (int)r.y - 24, 18, WHITE);
    }

    /* tutorial prompts, popping as triggers fire */
    {
        static int promptIdx = -1;
        static float promptTimer = 0.0f;
        for (int i = 0; i < w->triggerCount; i++) {
            if (w->triggers[i].fired && (int)w->triggers[i].id > promptIdx) {
                promptIdx = (int)w->triggers[i].id;
                promptTimer = 4.5f;
            }
        }
        if (promptTimer > 0.0f && promptIdx > 0 && promptIdx < TRIGGER_COUNT) {
            promptTimer -= GetFrameTime();
            float pop = fminf(1.0f, (4.5f - promptTimer) * 5.0f);
            const char *txt = PromptText((TriggerId)promptIdx);
            int tw = MeasureText(txt, 30);
            unsigned char alpha =
                (unsigned char)(255.0f * fminf(1.0f, fmaxf(0.0f, promptTimer)));
            Color c = { 255, 255, 255, alpha };
            DrawRectangleRounded((Rectangle){ (float)sw / 2 - tw / 2 - 20,
                shh - 150.0f - 20.0f * pop, (float)tw + 40, 54 }, 0.4f, 8,
                (Color){ 20, 26, 44, 190 });
            DrawText(txt, sw / 2 - tw / 2, (int)(shh - 137 - 20 * pop), 30, c);
        }
    }

    /* Chico-Chip, dreaming out loud (his dreams get bigger each act) */
    {
        const char *line = (w->level == LEVEL_HARBOR)
            ? ChicoLinesHarbor[w->chico.lineIdx % CHICO_LINE_COUNT]
            : (w->level == LEVEL_WAREHOUSE)
            ? ChicoLinesWarehouse[w->chico.lineIdx % CHICO_LINE_COUNT]
            : (w->level == LEVEL_BOARDWALK)
            ? ChicoLinesBoardwalk[w->chico.lineIdx % CHICO_LINE_COUNT]
            : ChicoLinesCantina[w->chico.lineIdx % CHICO_LINE_COUNT];
        int tw = MeasureText(line, 20);
        DrawRectangleRounded((Rectangle){ (float)sw / 2 - tw / 2 - 16, 156,
            (float)tw + 32, 40 }, 0.4f, 8, (Color){ 30, 44, 74, 190 });
        DrawText(line, sw / 2 - tw / 2, 167, 20, (Color){ 170, 214, 255, 255 });
    }

    /* the mercy window: spare or zap, right now */
    if (w->mercyPromptBot >= 0) {
        const char *t1 = "Q  SPARE          F  ZAP";
        int tw = MeasureText(t1, 30);
        DrawRectangleRounded((Rectangle){ (float)sw / 2 - tw / 2 - 24,
            (float)shh / 2 + 60, (float)tw + 48, 56 }, 0.4f, 8,
            (Color){ 40, 30, 70, 220 });
        DrawText(t1, sw / 2 - tw / 2, (int)(shh / 2 + 74), 30,
                 (Color){ 255, 230, 150, 255 });
    }

    /* district banner: the climb continues */
    if (w->botCount > 0 && w->botsRescued >= w->botCount) {
        const char *t1 = (w->level == LEVEL_HARBOR)
            ? "CAPTAIN SNAPHOOK DEFEATED"
            : (w->level == LEVEL_WAREHOUSE)
            ? "THE WAREHOUSE IS YOURS"
            : (w->level == LEVEL_BOARDWALK) ? "THE BOARDWALK IS YOURS"
                                            : "ACT 1 COMPLETE";
        const char *t2 = (w->level == LEVEL_HARBOR)
            ? "She never let go. You did. The empire's front door is open."
            : (w->level == LEVEL_WAREHOUSE)
            ? "The Chop Shop has your name on a manifest now."
            : (w->level == LEVEL_BOARDWALK)
            ? "Word spreads. ENTER: THE WAREHOUSE DISTRICT"
            : "The Climb awaits. ENTER: THE BOARDWALK";
        const char *t3 = (w->level == LEVEL_HARBOR)
            ? "(The Neon Mile and the Chop Shop await...)"
            : (w->level == LEVEL_WAREHOUSE)
            ? "(The Neon Mile approaches...)"
            : (w->level == LEVEL_BOARDWALK)
            ? "(Crates of contraband plush, and the foremen who count them...)"
            : "";
        int w1 = MeasureText(t1, 56), w2 = MeasureText(t2, 24);
        int w3 = t3[0] ? MeasureText(t3, 20) : 0;
        DrawRectangle(0, shh / 2 - 100, sw, 200, (Color){ 10, 14, 30, 160 });
        DrawText(t1, sw / 2 - w1 / 2, shh / 2 - 80, 56, (Color){ 255, 226, 120, 255 });
        DrawText(t2, sw / 2 - w2 / 2, shh / 2 + 4, 24, (Color){ 200, 230, 255, 255 });
        if (t3[0]) DrawText(t3, sw / 2 - w3 / 2, shh / 2 + 44, 20,
                            (Color){ 160, 180, 220, 255 });
    }

    if (debug) {
        float hs = sqrtf(p->vel.x * p->vel.x + p->vel.z * p->vel.z);
        DrawText(TextFormat(
            "state %d blend %.2f | speed %.1f | skid %.2f | charge x%.2f | dents %d\n"
            "cam stiff %.0f shake %.2f | impact %.1f | antennawob %.2f",
            p->state, p->blend, hs, p->skidCharge, p->chargeMult, p->dents,
            cam->stiffness, cam->shake, p->lastImpact, p->antennaSwing),
            20, shh - 70, 18, (Color){ 180, 255, 220, 220 });
    }

    DrawFPS(sw - 90, 12);
}

/* the sea: a two-tone base with drifting foam bands - it reads as
 * water instead of a dead flat plane, no shader required */
static void DrawSea(float time, Color base)
{
    DrawPlane((Vector3){ 0, -7, 0 }, (Vector2){ 440, 440 }, base);
    for (int i = 0; i < 7; i++) {
        float z = -150.0f + (float)i * 50.0f
                + sinf(time * 0.6f + (float)i * 2.4f) * 12.0f;
        DrawCube((Vector3){ 0, -6.94f, z }, 440, 0.02f, 3.0f,
                 (Color){ 160, 220, 250, 110 });
    }
    for (int i = 0; i < 7; i++) {
        float x = -150.0f + (float)i * 50.0f
                + cosf(time * 0.45f + (float)i * 1.9f) * 10.0f;
        DrawCube((Vector3){ x, -6.94f, 0 }, 3.0f, 0.02f, 440,
                 (Color){ 160, 220, 250, 90 });
    }
}

void RenderFrame(const World *w, const Player *p, const CameraRig *rig,
                 bool debug)
{
    /* camera: built from the simulated rig, impact shake included */
    float time = (float)GetTime();
    float shakeY = sinf(time * 47.0f) * rig->shake * 0.35f;
    float shakeX = cosf(time * 39.0f) * rig->shake * 0.25f;
    Camera3D cam = {
        .position = { rig->pos.x + shakeX, rig->pos.y + shakeY, rig->pos.z },
        .target = rig->focus,
        .up = { 0, 1, 0 },
        .fovy = 60.0f,
        .projection = CAMERA_PERSPECTIVE,
    };

    BeginDrawing();
    /* per-district atmosphere: the toybox dims as the empire grows.
     * Day skies get a hand-baked gradient and a warm sun; the
     * Warehouse gets a cold dark falloff. No shaders, just paint. */
    Color sky = SKY_DAY;
    Color sea = (Color){ 90, 170, 220, 255 };
    float dim = 1.0f;
    if (w->level == LEVEL_WAREHOUSE) {
        sky = (Color){ 34, 30, 44, 255 };        /* dark, detuned */
        dim = 0.62f;
    } else if (w->level == LEVEL_HARBOR) {
        sky = (Color){ 148, 214, 255, 255 };     /* bright harbor morning */
    } else if (w->level == LEVEL_BOARDWALK) {
        sky = (Color){ 134, 208, 255, 255 };     /* a touch more gold */
    }
    ClearBackground(sky);
    if (w->level == LEVEL_WAREHOUSE) {
        DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(),
                               (Color){ 20, 18, 30, 255 },
                               (Color){ 52, 44, 66, 255 });
    } else {
        DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(),
                               sky,
                               (Color){ 214, 240, 255, 255 });
        int sunX = (int)(GetScreenWidth() * 0.78f);
        int sunY = (int)(GetScreenHeight() * 0.26f);
        DrawCircle(sunX, sunY, 95.0f, (Color){ 255, 238, 190, 35 });
        DrawCircle(sunX, sunY, 66.0f, (Color){ 255, 236, 175, 70 });
        DrawCircle(sunX, sunY, 44.0f, (Color){ 255, 240, 200, 255 });
    }
    ApplyDim(dim);
    BeginMode3D(cam);
    if (w->level != LEVEL_WAREHOUSE) {
        DrawSea(time, sea);
    }
    DrawWorld3D(w, p);
    DrawObjectiveBeacon(w, p);
    EndMode3D();

    /* the district title card: every climb deserves a marquee */
    {
        static LevelId titleLevel = (LevelId)-1;
        static float titleTimer = 0.0f;
        if (titleLevel != w->level) {
            titleLevel = w->level;
            titleTimer = 4.5f;
        }
        if (titleTimer > 0.0f) {
            titleTimer -= GetFrameTime();
            static const char *names[] = {
                "LITTLE MOTORAMA", "THE BOARDWALK",
                "THE WAREHOUSE DISTRICT", "THE HARBOR" };
            static const char *subs[] = {
                "El Fuego's Cantina - the dishwasher's shift ends tonight",
                "Arcades, cops, and claw machines full of stolen bots",
                "Contraband plush, counted by the foremen",
                "Captain Snaphook holds the docks. Take them." };
            float t = fminf(1.0f, (4.5f - titleTimer) * 2.5f)
                    * fminf(1.0f, titleTimer * 0.9f);
            unsigned char a = (unsigned char)(255.0f * t);
            const char *name = names[w->level % LEVEL_COUNT];
            const char *sub = subs[w->level % LEVEL_COUNT];
            int nw = MeasureText(name, 52);
            int sw2 = MeasureText(sub, 20);
            DrawRectangle((int)(GetScreenWidth() * 0.5f - nw / 2 - 30),
                          (int)(GetScreenHeight() * 0.30f) - 18, nw + 60, 100,
                          (Color){ 10, 14, 30, (unsigned char)(140 * t) });
            DrawText(name, GetScreenWidth() / 2 - nw / 2,
                     (int)(GetScreenHeight() * 0.30f), 52,
                     (Color){ 255, 224, 120, a });
            DrawText(sub, GetScreenWidth() / 2 - sw2 / 2,
                     (int)(GetScreenHeight() * 0.30f) + 64, 20,
                     (Color){ 210, 232, 255, a });
        }
    }
    ApplyDim(1.0f);
    DrawHUD(w, p, rig, debug);
    EndDrawing();
}

void RenderInit(void)
{
    Mesh cube = GenMeshCube(1.0f, 1.0f, 1.0f);
    g_cube = LoadModelFromMesh(cube);
    g_cube.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
}

void RenderShutdown(void)
{
    UnloadModel(g_cube);
}
