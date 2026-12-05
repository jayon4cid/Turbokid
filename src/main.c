/* main.c - PLATINUM: A Rise-and-Fall Robot Epic.
 * Act 1, Scene 1: the alley behind El Fuego's Cantina.
 *
 * Loop shape: fixed 120 Hz sim (deterministic feel), rendering at
 * display rate. ESC quits, F1 toggles the feel-debug overlay, R
 * respawns at the checkpoint.
 */
#include "raylib.h"
#include "platinum.h"
#include <stdio.h>

static Input GatherInput(const CameraRig *cam)
{
    Input in = { 0 };

    /* camera-relative movement: rotate stick input into world space by
     * the camera's yaw, so "up" always means "away from the lens" */
    Vector2 stick = { 0, 0 };
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    stick.y += 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  stick.y -= 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  stick.x -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) stick.x += 1.0f;

    if (IsGamepadAvailable(0)) {
        float gx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        float gy = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
        if (fabsf(gx) > 0.2f) stick.x = gx;
        if (fabsf(gy) > 0.2f) stick.y = -gy;
    }

    float yaw = atan2f(cam->focus.x - cam->pos.x, cam->focus.z - cam->pos.z);
    float cy = cosf(yaw), sy = sinf(yaw);
    in.move.x = -stick.x * cy + stick.y * sy;
    in.move.y =  stick.x * sy + stick.y * cy;

    in.jumpPressed = IsKeyPressed(KEY_SPACE)
                     || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    in.jumpHeld    = IsKeyDown(KEY_SPACE)
                     || (IsGamepadAvailable(0) && IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
    in.dashPressed = IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT)
                     || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT));
    in.dashHeld    = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)
                     || (IsGamepadAvailable(0) && IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT));
    in.spinPressed = IsKeyPressed(KEY_E)
                     || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
    in.sparePressed = IsKeyPressed(KEY_Q)
                      || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1));
    in.zapPressed = IsKeyPressed(KEY_F)
                    || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1));
    return in;
}

int main(void)
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "PLATINUM  -  Act 1: The Dishwasher");
    SetTargetFPS(144);
    DisableCursor();          /* third person: the mouse steers the lens */

    World world;
    WorldInit(&world, LEVEL_CANTINA);
    Player pixel;
    PlayerInit(&pixel, &world);
    CameraRig cam;
    CameraInit(&cam, &pixel);
    RenderInit();

    bool debug = false;
    float acc = 0.0f;
    LevelId level = LEVEL_CANTINA;
    int bank = 0;               /* lifetime Charge: the empire persists  */
    int dents = 0;              /* so do the dents                       */

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F1)) debug = !debug;
        if (IsKeyPressed(KEY_R)) {
            pixel.pos = world.checkpoint;
            pixel.vel = (Vector3){ 0, 0, 0 };
        }

        /* level flow: finish a district's rescue count, move up the climb.
         * The Charge bank and the dents travel with you: the empire is
         * you. */
        if (world.actBanner
            && (IsKeyPressed(KEY_ENTER)
                || (IsGamepadAvailable(0)
                    && IsGamepadButtonPressed(0,
                        GAMEPAD_BUTTON_MIDDLE_RIGHT)))) {
            LevelId next = (LevelId)(level + 1);
            if (next < LEVEL_COUNT) {
                level = next;
                bank = world.chargeBank;
                dents = pixel.dents;
                WorldFree(&world);
                WorldInit(&world, level);
                world.chargeBank = bank;
                PlayerInit(&pixel, &world);
                pixel.dents = dents;
                pixel.chargeMult = 1.0f
                    + (float)bank * CHARGE_MULT_STEP;
                if (pixel.chargeMult > CHARGE_MULT_MAX)
                    pixel.chargeMult = CHARGE_MULT_MAX;
                CameraInit(&cam, &pixel);
            }
        }

        /* camera orbit: mouse + right stick, applied per frame (look is
         * a display-rate concern; the sim never sees it) */
        {
            Vector2 md = GetMouseDelta();
            cam.orbitYaw   -= md.x * 0.0032f;
            cam.orbitPitch += md.y * 0.0032f;
            if (IsGamepadAvailable(0)) {
                float rx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X);
                float ry = GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y);
                if (fabsf(rx) > 0.2f) cam.orbitYaw   -= rx * 3.0f * GetFrameTime();
                if (fabsf(ry) > 0.2f) cam.orbitPitch += ry * 2.2f * GetFrameTime();
            }
            if (cam.orbitPitch < -0.45f) cam.orbitPitch = -0.45f;
            if (cam.orbitPitch >  1.15f) cam.orbitPitch =  1.15f;
            if (fabsf(md.x) > 0.5f || fabsf(md.y) > 0.5f) cam.orbitHold = 2.0f;
        }

        float frame = GetFrameTime();
        if (frame > 0.25f) frame = 0.25f;   /* tab-out safety */
        acc += frame;

        /* fixed-timestep sim: the same feel at any refresh rate */
        while (acc >= SIM_DT) {
            Input in = GatherInput(&cam);
            SimStep(&pixel, &world, &in, SIM_DT);
            CameraStep(&cam, &pixel, &world, &in, SIM_DT);
            acc -= SIM_DT;
        }

        RenderFrame(&world, &pixel, &cam, debug);
    }

    RenderShutdown();
    WorldFree(&world);
    CloseWindow();
    return 0;
}
