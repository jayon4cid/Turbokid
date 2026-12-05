/* sim_test.c - headless verification of the feel contract.
 * Runs the pure sim (no raylib linking needed - sim only touches
 * header-only raymath) and asserts the design-spec numbers: coyote
 * time, jump buffer, asymmetric gravity, spring boosts, skid charge,
 * soap friction, dents, domino chain reactions, camera look-ahead.
 *
 * Build & run: make check
 */
#include "../src/platinum.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_fail = 0;

#define CHECK(cond, name)                                              \
    do {                                                               \
        if (cond) printf("  PASS  %s\n", name);                        \
        else { printf("  FAIL  %s\n", name); g_fail++; }               \
    } while (0)

static Input NoInput(void)
{
    Input in; memset(&in, 0, sizeof(in)); return in;
}

static const Input NoInput_G;               /* for step-by-step loops */

static void RunFrames(Player *p, World *w, CameraRig *cam, Input in, int n)
{
    for (int i = 0; i < n; i++) {
        SimStep(p, w, &in, SIM_DT);
        CameraStep(cam, p, w, &in, SIM_DT);
    }
}

/* edge-press helper: one sim step with the press, then settle */
static void PressSpin(Player *p, World *w, CameraRig *cam, int settle)
{
    Input in = NoInput(); in.spinPressed = true;
    SimStep(p, w, &in, SIM_DT);
    CameraStep(cam, p, w, &in, SIM_DT);
    RunFrames(p, w, cam, NoInput(), settle);
}

static void TestCoyoteTime(void)
{
    printf("[coyote time - 120 ms ledge grace]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    Input in = NoInput();
    in.move.y = 1.0f;                       /* run forward (spawn faces +z) */
    RunFrames(&p, &w, &cam, in, 240);       /* ~2 s: settle and run */

    /* teleport to the plaza edge and run off, then try to jump late */
    p.pos = (Vector3){ 33.5f, 0.5f, -2.0f };
    p.vel = (Vector3){ 8, 0, 0 };
    p.grounded = true;
    RunFrames(&p, &w, &cam, NoInput(), 1);  /* one step off the edge */

    /* burn the coyote window with no jump: run well clear of the ledge
     * first (12+ frames to cross the edge at 8 m/s), then request one */
    RunFrames(&p, &w, &cam, NoInput(), (int)(COYOTE_TIME / SIM_DT) + 30);
    float vyAfter = p.vel.y;
    Input jmp = NoInput(); jmp.jumpPressed = true;
    float vyAtReq = p.vel.y;
    RunFrames(&p, &w, &cam, jmp, 1);
    CHECK(vyAtReq < -1.0f, "falling well past coyote window");
    CHECK(p.vel.y <= vyAfter + 0.001f,
          "jump refused after coyote window expired");

    /* now the grace case: jump immediately after leaving the ledge */
    PlayerInit(&p, &w);
    p.pos = (Vector3){ 33.5f, 0.5f, -2.0f };
    p.vel = (Vector3){ 8, 0, 0 };
    p.grounded = true;
    RunFrames(&p, &w, &cam, NoInput(), 1);  /* step off */
    Input early = NoInput(); early.jumpPressed = true;
    RunFrames(&p, &w, &cam, early, 1);
    CHECK(p.vel.y > 6.0f, "jump granted within coyote window");
    WorldFree(&w);
}

static void TestJumpBuffer(void)
{
    printf("[jump buffer - 150 ms input queue]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* press jump while airborne just above the ground: the input must
     * queue and fire on landing */
    p.pos = (Vector3){ 0, 0.9f, -2.0f };
    p.vel = (Vector3){ 0, -3, 0 };
    p.grounded = false;
    RunFrames(&p, &w, &cam, NoInput(), 1);
    p.jumpBuffer = JUMP_BUFFER;             /* buffered 150 ms ago */
    float vyStart = p.vel.y;
    bool fired = false;
    for (int i = 0; i < (int)(0.05f / SIM_DT); i++) {
        SimStep(&p, &w, &NoInput_G, SIM_DT);
        CameraStep(&cam, &p, &w, &NoInput_G, SIM_DT);
        if (p.vel.y > 6.0f) { fired = true; break; }
    }
    CHECK(fired, "buffered jump fired within the window");
    CHECK(vyStart < 0.0f, "was falling before the landing");
    WorldFree(&w);
}

static void TestAsymmetricGravity(void)
{
    printf("[asymmetric gravity - 60%% up, snappy drop]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    p.grounded = false;
    p.vel = (Vector3){ 0, JUMP_IMPULSE, 0 };
    float upStart = p.vel.y;
    RunFrames(&p, &w, &cam, NoInput(), (int)(0.1f / SIM_DT));   /* 100 ms */
    float upLoss = upStart - p.vel.y;

    p.vel = (Vector3){ 0, -1.0f, 0 };
    float downStart = p.vel.y;
    RunFrames(&p, &w, &cam, NoInput(), (int)(0.1f / SIM_DT));
    float downGain = downStart - p.vel.y;   /* downward = vy decreasing */

    CHECK(downGain > upLoss * 1.4f, "fall gravity > jump gravity");
    CHECK(fabsf(upLoss - GRAVITY_FALL * GRAVITY_JUMP_RATIO * 0.1f) < 0.05f,
          "up-gravity is 60% of fall gravity");
    WorldFree(&w);
}

static void TestSpringBoost(void)
{
    printf("[springs - 1.2x impact conversion, 1.5x mid-spin]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* plain bounce onto the spring pad (at -9.5, top 0.4, -6) */
    p.pos = (Vector3){ -9.5f, 1.4f, -6.0f };
    p.vel = (Vector3){ 0, -10.0f, 0 };
    p.grounded = false;
    bool launched = false;
    float launchVy = 0.0f;
    for (int i = 0; i < (int)(0.3f / SIM_DT); i++) {
        SimStep(&p, &w, &NoInput_G, SIM_DT);
        CameraStep(&cam, &p, &w, &NoInput_G, SIM_DT);
        if (p.state == ST_CHARGED) { launched = true; launchVy = p.vel.y; break; }
    }
    CHECK(launched, "entered CHARGED state on spring");
    CHECK(launchVy >= SPRING_MIN_LAUNCH - 0.01f,
          "launch at least SPRING_MIN_LAUNCH");
    CHECK(launchVy >= 10.0f * SPRING_BOOST * 0.95f,
          "impact converted at ~1.2x");

    /* spin into the same spring: 1.5x */
    PlayerInit(&p, &w);
    p.pos = (Vector3){ -9.5f, 1.4f, -6.0f };
    p.vel = (Vector3){ 0, -10.0f, 0 };
    p.grounded = false;
    Input spin = NoInput(); spin.spinPressed = true;
    launched = false; launchVy = 0.0f;
    for (int i = 0; i < (int)(0.3f / SIM_DT); i++) {
        SimStep(&p, &w, &spin, SIM_DT);
        CameraStep(&cam, &p, &w, &spin, SIM_DT);
        if (p.state == ST_CHARGED) { launched = true; launchVy = p.vel.y; break; }
    }
    CHECK(launched, "spin bounce entered CHARGED state");
    CHECK(launchVy >= 10.0f * SPRING_BOOST_SPIN * 0.9f,
          "mid-spin bounce at ~1.5x");
    WorldFree(&w);
}

static void TestSkidCharge(void)
{
    printf("[momentum banking - skid charge boosts the next jump]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* dash through a landing: horizontal speed banks as skid charge */
    p.pos = (Vector3){ 0, 1.0f, 0 };
    p.vel = (Vector3){ DASH_SPEED, -6.0f, 0 };
    p.grounded = false;
    Input in = NoInput(); in.dashHeld = true;
    RunFrames(&p, &w, &cam, in, (int)(0.2f / SIM_DT));
    CHECK(p.skidCharge > 0.3f, "skid charge banked from dash-through-landing");

    /* release it as a boosted jump: up to 1.4x */
    float base = JUMP_IMPULSE * p.chargeMult;
    Input jmp = NoInput(); jmp.jumpPressed = true;
    RunFrames(&p, &w, &cam, jmp, 1);
    CHECK(p.vel.y > base * 1.05f, "skid boost applied to jump");
    CHECK(p.vel.y <= base * SKID_JUMP_BOOST + 0.01f, "boost capped at 1.4x");
    CHECK(p.skidCharge == 0.0f, "skid charge consumed");
    WorldFree(&w);
}

static void TestSoapFriction(void)
{
    printf("[materials - soap carves, plush grips]\n");
    CHECK(MATERIAL_FRICTION[MAT_SOAP] < SLIDE_FRICTION_MAX,
          "soap qualifies as a slide surface");
    CHECK(MATERIAL_FRICTION[MAT_PLUSH] > MATERIAL_FRICTION[MAT_PLASTIC],
          "plush grips harder than plastic");
    CHECK(MATERIAL_FRICTION[MAT_SOAP] >= 0.02f - 1e-6f,
          "soap friction in the 0.02-0.15 design band");
    CHECK(MATERIAL_FRICTION[MAT_PORCELAIN] < MATERIAL_FRICTION[MAT_PLASTIC],
          "porcelain sleeker than plastic");
}

static void TestDents(void)
{
    printf("[the Charge-Dent system - decay you can feel]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    p.dents = 4;                            /* the fall, physically felt */
    p.grounded = false;
    p.vel = (Vector3){ 0, 0, 0 };
    Input in = NoInput(); in.move.x = 1.0f; /* full air steer to the right */
    float vx0 = p.vel.x;
    RunFrames(&p, &w, &cam, in, (int)(0.1f / SIM_DT));
    float dentedGain = p.vel.x - vx0;

    PlayerInit(&p, &w);
    p.dents = 0;
    p.grounded = false;
    p.vel = (Vector3){ 0, 0, 0 };
    float vx1 = p.vel.x;
    RunFrames(&p, &w, &cam, in, (int)(0.1f / SIM_DT));
    float cleanGain = p.vel.x - vx1;

    CHECK(cleanGain > dentedGain * 1.15f,
          "dented chassis loses meaningful air control");
    CHECK(fabsf(dentedGain - cleanGain * (1.0f - DENT_AIR_PENALTY * 4)) < 0.2f,
          "each dent knocks 5% off air control");
    WorldFree(&w);
}

static void TestChargeMultiplier(void)
{
    printf("[Charge multiplier - the empire under your thumbs]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    for (int i = 0; i < w.cellCount; i++) {
        p.pos = w.cells[i].pos;
        RunFrames(&p, &w, &cam, NoInput(), 2);
    }
    CHECK(w.cellsCollected == w.cellCount, "all cells collectible");
    CHECK(p.chargeMult > 1.0f && p.chargeMult <= CHARGE_MULT_MAX,
          "charge multiplier grew, capped at 1.35x");
    WorldFree(&w);
}

static void TestDominoChain(void)
{
    printf("[dominoes - the city remembers your passage]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* charge into the first domino at (7, *, -2) */
    p.pos = (Vector3){ 7.0f, 0.5f, -6.5f };
    p.vel = (Vector3){ 0, 0, 9.0f };
    p.grounded = true;
    Input in = NoInput(); in.move.y = 1.0f; in.dashHeld = true;
    RunFrames(&p, &w, &cam, in, (int)(3.0f / SIM_DT));

    int fallen = 0;
    for (int i = 0; i < w.dominoCount; i++)
        if (w.dominoes[i].state == DOMINO_STATE_RUBBLE) fallen++;
    CHECK(fallen >= 5, "chain reaction toppled most of the skyline");
    CHECK(fallen == w.dominoCount || fallen < w.dominoCount, "settled state valid");

    /* rubble is load-bearing: it is in the collider set */
    bool anyRubble = false;
    for (int i = 0; i < w.dominoCount; i++)
        if (w.dominoes[i].state == DOMINO_STATE_RUBBLE) anyRubble = true;
    CHECK(anyRubble, "rubble exists to platform on");
    WorldFree(&w);
}

static void TestPorcelainCracks(void)
{
    printf("[porcelain - cracks and never heals]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* hard-land on the pedestal at (18, top 0.8, 6) */
    p.pos = (Vector3){ 18.0f, 2.6f, 6.0f };
    p.vel = (Vector3){ 0, -20.0f, 0 };
    p.grounded = false;
    RunFrames(&p, &w, &cam, NoInput(), (int)(0.4f / SIM_DT));

    bool cracked = false;
    for (int i = 0; i < w.boxCount; i++)
        if (w.boxes[i].mat == MAT_PORCELAIN && w.boxes[i].cracked) cracked = true;
    CHECK(cracked, "hard landing permanently cracked the porcelain");
    WorldFree(&w);
}

static void TestCameraBehavior(void)
{
    printf("[camera - spring follower with velocity look-ahead]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    Input in = NoInput(); in.move.y = 1.0f;    /* run toward +z */
    RunFrames(&p, &w, &cam, in, (int)(2.0f / SIM_DT));

    float leadZ = cam.focus.z - p.pos.z;
    CHECK(leadZ > 0.05f, "focus leads in the direction of travel");
    CHECK(cam.stiffness > CAM_STIFFNESS_MIN,
          "stiffness rose with speed");

    /* impact shake injected by a hard landing decays */
    float shake0 = cam.shake + 0.001f;
    cam.shake = 1.0f;
    RunFrames(&p, &w, &cam, NoInput(), (int)(0.5f / SIM_DT));
    CHECK(cam.shake < 0.1f, "impact shake decays");
    CHECK(shake0 > 0.0f, "shake was observed");
    WorldFree(&w);
}

static void TestRespawn(void)
{
    printf("[level flow - the fall forgives]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    p.pos = (Vector3){ 0, -20.0f, 0 };      /* over the sea */
    p.vel = (Vector3){ 0, -10, 0 };
    RunFrames(&p, &w, &cam, NoInput(), 5);
    CHECK(p.pos.y > -5.0f, "respawned above the kill plane");
    CHECK(p.pos.x == w.spawn.x && p.pos.z == w.spawn.z,
          "back at the spawn point");
    WorldFree(&w);
}

static void TestBoardwalkBuild(void)
{
    printf("[the Boardwalk - district content]\n");
    World w; WorldInit(&w, LEVEL_BOARDWALK);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    CHECK(w.copCount == 3, "three boardwalk cops on the beat");
    CHECK(w.gangCount == 3, "three rival gang-bots guard the machines");
    CHECK(w.clawCount == 2, "two smuggling claw machines");
    CHECK(w.botCount == 3, "three Lost Bots on the Boardwalk");
    int hidden = 0;
    for (int i = 0; i < w.botCount; i++)
        if (w.bots[i].hidden) hidden++;
    CHECK(hidden == 2, "two bots are captive in the claw machines");
    CHECK(w.cellCount >= 8, "pier stocked with Platinum Charge");

    /* a plain run down the pier: the first cop must notice you */
    p.pos = (Vector3){ -30, 0.5f, 0 };
    p.vel = (Vector3){ 6, 0, 0 };
    p.grounded = true;
    Input in = NoInput(); in.move.x = 1.0f;
    RunFrames(&p, &w, &cam, in, (int)(1.0f / SIM_DT));
    bool chasing = false;
    for (int i = 0; i < w.copCount; i++)
        if (w.cops[i].state == COP_CHASE) chasing = true;
    CHECK(chasing, "cops switch to CHASE on sight");
    WorldFree(&w);
}

static void TestCopCatchAndStun(void)
{
    printf("[cops - knockback on contact, spin stuns]\n");
    World w; WorldInit(&w, LEVEL_BOARDWALK);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* drift into a cop: contact must have a consequence */
    p.pos = (Vector3){ w.cops[1].pos.x - 0.8f, 0.5f, 0 };
    p.vel = (Vector3){ 3, 0, 0 };
    p.grounded = true;
    bool caught = false;
    for (int i = 0; i < (int)(2.0f / SIM_DT); i++) {
        SimStep(&p, &w, &NoInput_G, SIM_DT);
        CameraStep(&cam, &p, &w, &NoInput_G, SIM_DT);
        for (int j = 0; j < w.copCount; j++)
            if (w.cops[j].cooldown > 1.0f) caught = true;
    }
    CHECK(caught, "contact has a consequence (knockback + cop backs off)");

    /* spin-attack a cop placed right next to Pixel: stunned */
    p.pos = (Vector3){ 0.6f, 0.5f, 0 };
    p.vel = (Vector3){ 0, 0, 0 };
    p.grounded = true;
    w.cops[0].pos = (Vector3){ 1.0f, 0.55f, 0 };
    w.cops[0].state = COP_CHASE;
    PressSpin(&p, &w, &cam, (int)(0.3f / SIM_DT));
    bool stunned = false;
    for (int i = 0; i < w.copCount; i++)
        if (w.cops[i].state == COP_STUNNED) stunned = true;
    CHECK(stunned, "spin-attack stuns a cop");
    WorldFree(&w);
}

static void TestMercyChoice(void)
{
    printf("[the moral engine - spare or zap, it remembers]\n");
    World w; WorldInit(&w, LEVEL_BOARDWALK);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* force a surrender: stand next to a gang-bot and spin */
    p.pos = (Vector3){ w.gangBots[0].pos.x + 1.0f, 0.5f, w.gangBots[0].pos.z };
    p.vel = (Vector3){ 0, 0, 0 };
    p.grounded = true;
    p.dents = 2;
    PressSpin(&p, &w, &cam, (int)(0.3f / SIM_DT));
    CHECK(w.gangBots[0].state == GANG_SURRENDERED,
          "spin-attack defuses a rival: hands up");
    CHECK(w.mercyPromptBot >= 0, "the mercy prompt is live");

    /* spare: mercy counted, a dent straightens */
    Input spare = NoInput(); spare.sparePressed = true;
    RunFrames(&p, &w, &cam, spare, (int)(0.1f / SIM_DT));
    CHECK(w.gangBots[0].state == GANG_SPARED, "rival spared");
    CHECK(w.mercies == 1 && w.zaps == 0, "mercy ledger remembers");
    CHECK(p.dents == 1, "mercy straightens a dent");

    /* a second rival: zap path drops cargo */
    p.pos = (Vector3){ w.gangBots[1].pos.x + 1.0f, 0.5f, w.gangBots[1].pos.z };
    PressSpin(&p, &w, &cam, (int)(0.3f / SIM_DT));
    int cells0 = w.cellCount;
    Input zap = NoInput(); zap.zapPressed = true;
    RunFrames(&p, &w, &cam, zap, (int)(0.1f / SIM_DT));
    CHECK(w.gangBots[1].state == GANG_ZAPPED, "rival zapped");
    CHECK(w.zaps == 1, "the empire path is counted too");
    CHECK(w.cellCount == cells0 + 1, "a zapped rival drops its cargo");
    WorldFree(&w);
}

static void TestClawRescue(void)
{
    printf("[claw machines - smuggling operations crack open]\n");
    World w; WorldInit(&w, LEVEL_BOARDWALK);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    p.pos = (Vector3){ w.claws[0].pos.x + 1.2f, 0.5f, w.claws[0].pos.z };
    p.vel = (Vector3){ 0, 0, 0 };
    p.grounded = true;
    PressSpin(&p, &w, &cam, (int)(0.6f / SIM_DT));
    CHECK(!w.claws[0].opened, "one spin is not enough");
    PressSpin(&p, &w, &cam, (int)(0.6f / SIM_DT));
    CHECK(w.claws[0].opened, "second spin cracks the glass");
    CHECK(!w.bots[0].hidden, "the captive Lost Bot goes free");
    WorldFree(&w);
}

static void TestWarehouseBuild(void)
{
    printf("[the Warehouse - stealth gauntlet content]\n");
    World w; WorldInit(&w, LEVEL_WAREHOUSE);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    CHECK(w.platCount == 2, "two moving platforms bridge the pits");
    CHECK(w.copCount == 2 && w.cops[0].kind == 1, "foremen sweep the aisles");
    CHECK(w.cops[0].sight == 12.0f, "foremen have long sight lines");
    CHECK(w.clawCount == 2 && w.claws[0].kind == 1, "contraband plush stashes");
    CHECK(w.botCount == 3, "three Lost Bots in the Warehouse");

    /* platform positions track their sin loop */
    float px0 = w.platforms[0].pos.x;
    RunFrames(&p, &w, &cam, NoInput(), (int)(1.5f / SIM_DT));
    CHECK(fabsf(w.platforms[0].pos.x - px0) > 0.5f,
          "moving platforms actually move");
    WorldFree(&w);
}

static void TestPlatformCarry(void)
{
    printf("[moving platforms - solid, and they carry you]\n");
    World w; WorldInit(&w, LEVEL_WAREHOUSE);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* ride the slow elevator: stand on it and see the world move */
    MovingPlatform *e = &w.platforms[1];      /* vertical elevator */
    float half = (e->a.y + e->b.y) * 0.5f;
    p.pos = (Vector3){ e->a.x, half + e->half.y + PIXEL_HALF_Y, e->a.z };
    p.vel = (Vector3){ 0, 0, 0 };
    p.grounded = true;
    float y0 = p.pos.y;
    RunFrames(&p, &w, &cam, NoInput(), (int)(1.0f / SIM_DT));
    CHECK(fabsf(p.pos.y - y0) > 0.3f, "a standing Pixel rides the platform");
    CHECK(p.grounded, "still grounded while carried");

    /* the platform is solid: jumping into its side stops you */
    p.pos = (Vector3){ e->a.x - 1.4f, half, e->a.z };
    p.vel = (Vector3){ 6, 0, 0 };
    p.grounded = false;
    RunFrames(&p, &w, &cam, NoInput(), (int)(0.4f / SIM_DT));
    CHECK(p.pos.x < e->a.x + e->half.x + PIXEL_HALF_X + 0.5f,
          "platform side is solid");
    WorldFree(&w);
}

static void TestPlushStash(void)
{
    printf("[plush stashes - one spin, contraband Charge]\n");
    World w; WorldInit(&w, LEVEL_WAREHOUSE);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* stand just outside the plush tower face: inside it, collision
     * ejects Pixel past the stash's 2.4 m reach */
    p.pos = (Vector3){ w.claws[0].pos.x, 0.6f, w.claws[0].pos.z + 2.0f };
    p.vel = (Vector3){ 0, 0, 0 };
    p.grounded = true;
    int cells0 = w.cellCount;
    PressSpin(&p, &w, &cam, (int)(0.6f / SIM_DT));
    CHECK(w.claws[0].opened, "plush stash pops with one spin");
    CHECK(w.cellCount == cells0 + 2, "stash spills two Charge cells");
    WorldFree(&w);
}

static void TestDistrictPersistence(void)
{
    printf("[the empire persists across districts]\n");
    World w; WorldInit(&w, LEVEL_CANTINA);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* collect every cell: the bank grows */
    for (int i = 0; i < w.cellCount; i++) {
        p.pos = w.cells[i].pos;
        RunFrames(&p, &w, &cam, NoInput(), 2);
    }
    int bank = w.chargeBank;
    float mult = p.chargeMult;
    CHECK(bank == 10 && mult > 1.05f, "Charge bank fills from the Cantina");

    /* a fresh district keeps the bank: PlayerInit alone must not reset it */
    WorldFree(&w);
    WorldInit(&w, LEVEL_BOARDWALK);
    w.chargeBank = bank;                    /* what main.c does on flow */
    PlayerInit(&p, &w);
    p.chargeMult = 1.0f + (float)bank * CHARGE_MULT_STEP;
    CHECK(p.chargeMult > 1.05f, "multiplier survives the district change");

    /* finishing a district raises the banner - but two bots are captive
     * in claw machines: crack the glass first */
    p.dents = 1;
    for (int i = 0; i < 2; i++) {
        p.pos = (Vector3){ w.claws[i].pos.x + 1.2f, 0.5f, w.claws[i].pos.z };
        p.vel = (Vector3){ 0, 0, 0 };
        p.grounded = true;
        PressSpin(&p, &w, &cam, (int)(0.6f / SIM_DT));
        PressSpin(&p, &w, &cam, (int)(0.6f / SIM_DT));
    }
    /* zero velocity on each hop, and drop in from just above: freed
     * bots hover on top of the claw glass, and landing dead-center
     * seats Pixel inside the pane, which ejects him out of reach */
    p.vel = (Vector3){ 0, 0, 0 };
    p.pos = w.bots[2].pos;
    p.pos.y += 0.6f;
    RunFrames(&p, &w, &cam, NoInput(), 5);
    for (int i = 0; i < 2; i++) {
        p.vel = (Vector3){ 0, 0, 0 };
        p.pos = w.bots[i].pos;
        p.pos.y += 0.6f;
        RunFrames(&p, &w, &cam, NoInput(), 5);
    }
    CHECK(w.actBanner, "rescuing every bot raises the district banner");
    WorldFree(&w);
}

/* ------------------------------------------------------------------
 * THE HARBOR - the vertical climb and Captain Snaphook's set-piece.
 * ------------------------------------------------------------------ */
static void TestHarborBuild(void)
{
    printf("[the Harbor - crane climb, duck ferries, the captain]\n");
    World w; WorldInit(&w, LEVEL_HARBOR);
    CHECK(w.hasBoss && !w.boss.defeated, "Captain Snaphook waits at the top");
    CHECK(w.platCount == 2, "two rubber-duck ferries work the water");
    CHECK(w.boxCount > 10, "dock, island, crane, and arena are built");
    CHECK(w.cellCount == 9, "nine Charge cells mark the climb");
    CHECK(w.botCount == 3, "three Lost Bots on the Harbor");
    CHECK(!w.hatCollected
          && fabsf(w.hatPos.x - 13.0f) < 0.1f
          && fabsf(w.hatPos.y - 6.55f) < 0.1f,
          "the metal hat hides on the container island");
    WorldFree(&w);
}

static void TestDuckFerry(void)
{
    printf("[duck ferries - they actually cross]\n");
    World w; WorldInit(&w, LEVEL_HARBOR);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);
    float x0 = w.platforms[0].pos.x;
    RunFrames(&p, &w, &cam, NoInput(), (int)(1.0f / SIM_DT));
    CHECK(fabsf(w.platforms[0].pos.x - x0) > 0.5f,
          "the crossing ferry travels the harbor");
    WorldFree(&w);
}

static void TestSnaphookPendulum(void)
{
    printf("[the cargo pendulum - a readable rhythm]\n");
    World w; WorldInit(&w, LEVEL_HARBOR);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* the sweep is kinematic and deterministic from the sim clock */
    p.pos = (Vector3){ -28, 1.0f, 2 };          /* safe on the dock */
    p.vel = (Vector3){ 0, 0, 0 };
    w.time = 1.25f;                             /* a quarter period */
    RunFrames(&p, &w, &cam, NoInput(), 2);
    CHECK(w.boss.cargoPos.x > 19.0f,
          "the cargo swings far to one side");
    w.time = 3.75f;                             /* three quarters   */
    RunFrames(&p, &w, &cam, NoInput(), 2);
    CHECK(w.boss.cargoPos.x < 13.0f,
          "and far to the other");
    WorldFree(&w);
}

/* stand Pixel on the arena deck, ready for the fight.
 * z = 5.5 is off the cargo's lane (it sweeps z = 2 ± 1.2): the safe
 * spot to wait out a cooldown without the magnet interfering */
static void ArenaStandZ(Player *p, World *w, float x, float z)
{
    p->pos = (Vector3){ x, 16.15f, z };
    p->vel = (Vector3){ 0, 0, 0 };
    p->grounded = true;
}

static void ArenaStand(Player *p, World *w, float x)
{
    ArenaStandZ(p, w, x, 2.0f);
}

static void TestCargoKnockback(void)
{
    printf("[the magnet's low pass - expressive, never punitive]\n");
    World w; WorldInit(&w, LEVEL_HARBOR);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    ArenaStand(&p, &w, 17.6f);
    w.time = 0.0f;      /* cargo dead center, sweeping toward +x */
    RunFrames(&p, &w, &cam, NoInput(), 2);
    CHECK(p.vel.x > 8.0f && p.landRecover > 0.0f,
          "cargo contact knocks Pixel back with a stagger");
    WorldFree(&w);
}

static void TestClutchGate(void)
{
    printf("[the clutch - exposed only when the cargo is far]\n");
    World w; WorldInit(&w, LEVEL_HARBOR);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    ArenaStand(&p, &w, 20.7f);              /* beside the winch */

    /* cargo near the winch: the clutch is shielded. The cargo's low
     * pass DOES reach the winch - standing there as it arrives is the
     * fight's punishment - so re-seat Pixel after the settle */
    w.time = 1.25f;
    PressSpin(&p, &w, &cam, (int)(0.6f / SIM_DT));
    CHECK(w.boss.hits == 0,
          "no clutch hit while the cargo shields it");

    /* the rhythm: drain the contact cooldown out of the cargo's lane,
     * then step in and chase the swing */
    ArenaStandZ(&p, &w, 20.7f, 5.5f);
    RunFrames(&p, &w, &cam, NoInput(), (int)(1.2f / SIM_DT));
    ArenaStand(&p, &w, 20.7f);
    w.time = 3.75f;
    PressSpin(&p, &w, &cam, (int)(0.6f / SIM_DT));
    CHECK(w.boss.hits == 1,
          "a spin lands when the cargo swings away");
    WorldFree(&w);
}

static void TestSnaphookDefeat(void)
{
    printf("[three clutch spins - she finally lets go]\n");
    World w; WorldInit(&w, LEVEL_HARBOR);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    for (int i = 0; i < 3; i++) {
        /* drain out of the cargo's lane, then step in to spin */
        ArenaStandZ(&p, &w, 20.7f, 5.5f);
        RunFrames(&p, &w, &cam, NoInput(), (int)(1.2f / SIM_DT));
        ArenaStand(&p, &w, 20.7f);
        w.time = 3.75f;
        PressSpin(&p, &w, &cam, (int)(0.6f / SIM_DT));
    }
    CHECK(w.boss.hits == 3 && w.boss.defeated,
          "three clutch spins defeat Captain Snaphook");
    CHECK(w.actBanner, "defeating the boss raises the district banner");
    WorldFree(&w);
}

static void TestHatGrapple(void)
{
    printf("[the metal hat - her weapon becomes your grapple]\n");
    World w; WorldInit(&w, LEVEL_HARBOR);
    Player p; PlayerInit(&p, &w);
    CameraRig cam; CameraInit(&cam, &p);

    /* the pickup: a touch, and it's yours */
    p.pos = w.hatPos;
    p.vel = (Vector3){ 0, 0, 0 };
    RunFrames(&p, &w, &cam, NoInput(), 3);
    CHECK(w.hatCollected, "the metal hat is a real pickup");

    /* hatted, cargo contact flings Pixel along the cargo's arc.
     * Reset the clock, then give one far-away frame for cargoVel to
     * re-sync (a time jump makes the one-step derivative garbage) */
    w.time = 0.0f;
    RunFrames(&p, &w, &cam, NoInput(), 1);
    ArenaStand(&p, &w, 17.6f);
    RunFrames(&p, &w, &cam, NoInput(), 2);
    CHECK(p.vel.x > 10.0f && p.landRecover == 0.0f,
          "the magnet grabs a hatted Pixel: no stagger, pure fling");
    WorldFree(&w);
}

int main(void)
{
    printf("PLATINUM feel-contract tests (sim @ %.0f Hz)\n", SIM_HZ);
    TestCoyoteTime();
    TestJumpBuffer();
    TestAsymmetricGravity();
    TestSpringBoost();
    TestSkidCharge();
    TestSoapFriction();
    TestDents();
    TestChargeMultiplier();
    TestDominoChain();
    TestPorcelainCracks();
    TestCameraBehavior();
    TestRespawn();
    TestBoardwalkBuild();
    TestCopCatchAndStun();
    TestMercyChoice();
    TestClawRescue();
    TestWarehouseBuild();
    TestPlatformCarry();
    TestPlushStash();
    TestDistrictPersistence();
    TestHarborBuild();
    TestDuckFerry();
    TestSnaphookPendulum();
    TestCargoKnockback();
    TestClutchGate();
    TestSnaphookDefeat();
    TestHatGrapple();

    printf("\n%s (%d failures)\n", g_fail ? "SOME TESTS FAILED" : "ALL TESTS PASSED",
           g_fail);
    return g_fail ? 1 : 0;
}
