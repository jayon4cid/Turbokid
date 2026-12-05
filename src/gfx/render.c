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
};
#define PAL_SIZE (int)(sizeof(PAL) / sizeof(PAL[0]))

static const Color SKY_DAY     = { 122, 200, 255, 255 };
static const Color FOG_DAY     = { 186, 226, 255, 255 };
static const Color PIXEL_BODY  = { 244, 244, 248, 255 };  /* white chassis */
static const Color PIXEL_BOOTS = { 232,  62,  62, 255 };  /* red accents   */
static const Color FACE_HAPPY  = {  82, 214, 255, 255 };  /* blue glow     */
static const Color FACE_COLD   = { 120, 140, 200, 255 };

static Model g_cube;            /* one unit cube, tinted per draw */

static void DrawXformCube(Vector3 pos, Vector3 half, Quaternion q, Color c)
{
    Matrix m = MatrixScale(half.x * 2.0f, half.y * 2.0f, half.z * 2.0f);
    Matrix r = QuaternionToMatrix(q);
    Matrix t = MatrixTranslate(pos.x, pos.y, pos.z);
    g_cube.transform = MatrixMultiply(MatrixMultiply(m, r), t);
    DrawModel(g_cube, (Vector3){ 0, 0, 0 }, 1.0f, c);
}

static void DrawAABB(Vector3 pos, Vector3 half, Color c)
{
    DrawCube(pos, half.x * 2.0f, half.y * 2.0f, half.z * 2.0f, c);
}

static const char *ChicoLines[] = {
    "CHICO-CHIP: Pixel! Mi amigo! The sink again? The sink is a trap, hermano.",
    "CHICO-CHIP: I dreamt of a penthouse. With a tiger-bot. A LITTLE one.",
    "CHICO-CHIP: You, me, the good life. All I ask is a little shot.",
    "CHICO-CHIP: That case last night... we could be SOMEBODY, Pixel.",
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

static void DrawPixelBot(const Player *p)
{
    /* squash & stretch: land hard, squat; springs compress the boots */
    float squashY = 1.0f - p->squash * 0.35f;
    float squashXZ = 1.0f + p->squash * 0.25f;
    Vector3 half = { PIXEL_HALF_X * squashXZ, PIXEL_HALF_Y * squashY,
                     PIXEL_HALF_Z * squashXZ };

    Quaternion q = QuaternionFromEuler(p->leanPitch, 0.0f, p->leanRoll);

    /* chassis: the rigid body everything hangs from */
    DrawXformCube(p->pos, half, q, PIXEL_BODY);

    /* chest panel with the dream sticker: "PIXEL: BIG SHOT" */
    DrawCube(Vector3Add(p->pos, (Vector3){ 0, 0.05f, PIXEL_HALF_Z + 0.02f }),
             0.30f, 0.22f, 0.02f, (Color){ 255, 210, 80, 255 });

    /* face-screen: mirrors his emotions */
    Vector3 facePos = Vector3Add(p->pos, (Vector3){ 0, 0.12f, PIXEL_HALF_Z + 0.03f });
    float faceGlow = 0.5f + 0.5f * p->faceMood;
    Color face = {
        (unsigned char)(FACE_COLD.r + (FACE_HAPPY.r - FACE_COLD.r) * faceGlow),
        (unsigned char)(FACE_COLD.g + (FACE_HAPPY.g - FACE_COLD.g) * faceGlow),
        (unsigned char)(FACE_COLD.b + (FACE_HAPPY.b - FACE_COLD.b) * faceGlow),
        255 };
    DrawCube(facePos, 0.42f, 0.30f, 0.02f, (Color){ 20, 24, 38, 255 });
    DrawCube(facePos, 0.36f, 0.24f, 0.01f, face);

    /* eyes: big and bright when beeping, slits when cold */
    float eyeH = 0.05f + 0.03f * faceGlow;
    DrawCube(Vector3Add(facePos, (Vector3){ -0.09f, 0.03f, 0.015f }),
             0.08f, eyeH, 0.01f, (Color){ 10, 14, 26, 255 });
    DrawCube(Vector3Add(facePos, (Vector3){  0.09f, 0.03f, 0.015f }),
             0.08f, eyeH, 0.01f, (Color){ 10, 14, 26, 255 });

    /* antenna: 400 ms wobble after hard landings telegraphs impact */
    float antSway = p->antennaSwing;
    Vector3 antBase = Vector3Add(p->pos, (Vector3){ antSway * 0.2f, half.y, 0 });
    DrawCylinderEx(antBase,
                   Vector3Add(antBase, (Vector3){ antSway * 0.6f, 0.34f, 0 }),
                   0.03f, 0.03f, 6, PIXEL_BODY);
    DrawSphere(Vector3Add(antBase, (Vector3){ antSway * 0.6f, 0.38f, 0 }),
               0.07f, PIXEL_BOOTS);

    /* spring-heeled boots: they compress visibly before a launch */
    float bootSquash = 1.0f - p->bootCompress * 0.5f;
    float bootLift = p->grounded ? 0.0f : 0.04f;
    DrawCube(Vector3Add(p->pos,
             (Vector3){ -0.16f, -half.y + 0.08f * bootSquash + bootLift, 0 }),
             0.22f, 0.16f * bootSquash + 0.04f, 0.30f, PIXEL_BOOTS);
    DrawCube(Vector3Add(p->pos,
             (Vector3){  0.16f, -half.y + 0.08f * bootSquash + bootLift, 0 }),
             0.22f, 0.16f * bootSquash + 0.04f, 0.30f, PIXEL_BOOTS);

    /* spin attack: the dish wand whirls, readable as a ring of suds */
    if (p->spinTimer > 0.0f) {
        float a = (SPIN_TIME - p->spinTimer) * 20.0f;
        Vector3 tip = { p->pos.x + cosf(a) * 0.9f, p->pos.y + 0.1f,
                        p->pos.z + sinf(a) * 0.9f };
        DrawCylinderEx(Vector3Add(p->pos, (Vector3){ 0, 0.1f, 0 }), tip,
                       0.05f, 0.05f, 6, (Color){ 200, 240, 255, 230 });
    }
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
        DrawModel(g_cube, (Vector3){ 0, 0, 0 }, 1.0f, (Color){ 246, 244, 238, 255 });
    } else {
        DrawAABB(d->rubbleCenter, d->rubbleHalf, (Color){ 226, 222, 210, 255 });
    }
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
            DrawCube(Vector3Add(b->center, (Vector3){ 0, -b->half.y - 0.06f, 0 }),
                     b->half.x * 1.2f, 0.12f, b->half.z * 1.2f,
                     (Color){ 120, 40, 40, 255 });
        }
    }

    for (int i = 0; i < w->dominoCount; i++) DrawDomino(&w->dominoes[i]);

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

    /* Chico-Chip: half-melted retro cartridge, heart of gold */
    {
        Vector3 pos = w->chico.pos;
        DrawCube(pos, 0.5f, 0.6f, 0.2f, (Color){ 90, 140, 200, 255 });
        DrawCube(Vector3Add(pos, (Vector3){ 0.12f, -0.1f, 0.11f }),
                 0.2f, 0.25f, 0.02f, (Color){ 240, 170, 190, 255 });
        DrawCube(Vector3Add(pos, (Vector3){ 0, 0.36f, 0 }),
                 0.34f, 0.12f, 0.14f, (Color){ 60, 100, 160, 255 });
    }

    /* contact shadow: cheap, readable, always grounded */
    {
        Vector3 sp = { p->pos.x, p->pos.y - PIXEL_HALF_Y + 0.02f, p->pos.z };
        DrawCube(sp, 0.7f, 0.02f, 0.7f, (Color){ 30, 40, 70, 40 });
    }
}

static void DrawHUD(const World *w, const Player *p, const CameraRig *cam,
                    bool debug)
{
    int sw = GetScreenWidth(), shh = GetScreenHeight();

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

    /* Chico-Chip, dreaming out loud */
    {
        const char *line = ChicoLines[w->chico.lineIdx % CHICO_LINE_COUNT];
        int tw = MeasureText(line, 20);
        DrawRectangleRounded((Rectangle){ (float)sw / 2 - tw / 2 - 16, 100,
            (float)tw + 32, 40 }, 0.4f, 8, (Color){ 30, 44, 74, 190 });
        DrawText(line, sw / 2 - tw / 2, 111, 20, (Color){ 170, 214, 255, 255 });
    }

    /* act banner: both bots rescued */
    if (w->botCount > 0 && w->botsRescued >= w->botCount) {
        const char *t1 = "ACT 1 COMPLETE";
        const char *t2 = "The Climb awaits. Chico is right: you could be SOMEBODY.";
        int w1 = MeasureText(t1, 56), w2 = MeasureText(t2, 24);
        DrawRectangle(0, shh / 2 - 90, sw, 170, (Color){ 10, 14, 30, 160 });
        DrawText(t1, sw / 2 - w1 / 2, shh / 2 - 70, 56, (Color){ 255, 226, 120, 255 });
        DrawText(t2, sw / 2 - w2 / 2, shh / 2 + 10, 24, (Color){ 200, 230, 255, 255 });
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
    ClearBackground(SKY_DAY);
    BeginMode3D(cam);
    DrawPlane((Vector3){ 0, -30, 0 }, (Vector2){ 400, 400 },
              (Color){ 90, 170, 220, 255 });   /* the sea around Toytana */
    DrawWorld3D(w, p);
    EndMode3D();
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
