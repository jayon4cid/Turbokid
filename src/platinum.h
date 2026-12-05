/* platinum.h - PLATINUM: A Rise-and-Fall Robot Epic
 *
 * Shared types and designer-facing tuning for the whole game.
 * The sim layer (player, camera, world) is engine-independent: it only
 * uses raymath.h (header-only) so it can be unit-tested headless.
 * The gfx layer renders sim state with raylib.
 */
#ifndef PLATINUM_H
#define PLATINUM_H

#include <stdbool.h>
#include "raymath.h"

/* ------------------------------------------------------------------ *
 *  FIXED TIMESTEP
 *  Sim runs at 120 Hz for tight, deterministic feel. Rendering runs
 *  at whatever the display allows; the loop in main.c accumulates.
 * ------------------------------------------------------------------ */
#define SIM_HZ          120.0f
#define SIM_DT          (1.0f / SIM_HZ)

/* ------------------------------------------------------------------ *
 *  MATERIALS - every surface carries a verb.
 *  Rubber rebounds, plush absorbs and grips, porcelain cracks,
 *  plastic slides, soap carves. Traversability is readable at a glance.
 * ------------------------------------------------------------------ */
typedef enum {
    MAT_PLASTIC = 0,    /* standard toy floor: honest friction, mid slide   */
    MAT_SOAP,           /* cantina suds: friction 0.02, carve city          */
    MAT_RUBBER,         /* springs and bouncy walls: rebound                */
    MAT_PLUSH,          /* absorbs impact, grips hard, no slide             */
    MAT_PORCELAIN,      /* the Board's material. Cracks and never heals.    */
    MAT_COUNT
} SurfaceMat;

/* Friction as decel coefficient (1/s). Designer-facing feel table. */
static const float MATERIAL_FRICTION[MAT_COUNT] = {
    [MAT_PLASTIC]   = 0.14f,   /* honest slide, commits momentum        */
    [MAT_SOAP]      = 0.02f,   /* the carve surface                     */
    [MAT_RUBBER]    = 0.20f,   /* brief contact, launches anyway        */
    [MAT_PLUSH]     = 0.55f,   /* grips, absorbs, feels safe            */
    [MAT_PORCELAIN] = 0.10f,   /* sleek, slightly treacherous           */
};

/* ------------------------------------------------------------------ *
 *  PLAYER FEEL TARGETS  (the heart of the game)
 *  Every number here is a feel decision. Tune freely.
 * ------------------------------------------------------------------ */
#define MAX_RUN_SPEED           10.0f   /* m/s at 1.0x Charge             */
#define GROUND_ACCEL            60.0f   /* m/s^2                          */
#define AIR_ACCEL_RATIO         0.85f   /* 85% of ground control in air   */
#define GRAVITY_FALL            30.0f   /* m/s^2, snappy drop             */
#define GRAVITY_JUMP_RATIO      0.60f   /* up-gravity = 60% of fall:      */
                                        /* long steerable apex            */
#define JUMP_IMPULSE            9.0f    /* m/s straight up at 1.0x        */

/* Forgiveness layer - the feel-savers. Never reduce these.           */
#define COYOTE_TIME             0.12f   /* 120 ms ledge grace             */
#define JUMP_BUFFER             0.15f   /* 150 ms input queue             */
#define CORNER_CORRECTION       0.15f   /* 15 cm ledge-corner nudge       */
#define MAX_LAND_RECOVERY       0.25f   /* worst squash-and-stagger (s)   */
#define HARD_LAND_SPEED         14.0f   /* impact speed that staggers     */

/* Slide mode: low-friction surfaces carve instead of steer.          */
#define SLIDE_FRICTION_MAX      0.15f   /* surfaces below this slide      */
#define SLIDE_STEER_AUTHORITY   0.30f   /* 30% steering while sliding     */
#define SLIDE_ENTRY_SPEED       6.0f    /* min speed to enter slide       */

/* Wall contact: springy walls return 70% of impact velocity.         */
#define WALL_REBOUND            0.70f

/* Springs: convert impact speed to launch velocity.                  */
#define SPRING_BOOST            1.2f    /* plain bounce                   */
#define SPRING_BOOST_SPIN       1.5f    /* bounce while mid-spin          */
#define SPRING_MIN_LAUNCH       12.0f   /* a spring never feels weak      */

/* Momentum tech.                                                     */
#define DASH_SPEED              18.0f   /* m/s burst                      */
#define DASH_TIME               0.25f   /* seconds of dash authority      */
#define SKID_JUMP_BOOST         1.4f    /* max banked-skid jump boost     */
#define SKID_MIN_SPEED          8.0f    /* landing speed to bank skid     */
#define SPIN_HANG_BONUS         0.08f   /* mid-air spin: +8% hang time    */
#define SPIN_TIME               0.45f

/* The Charge-Dent System: physics as story.                          */
#define CHARGE_MULT_MAX         1.35f   /* maxed empire: 1.0x .. 1.35x    */
#define CHARGE_MULT_STEP        0.01f   /* per banked Platinum Charge     */
#define DENT_AIR_PENALTY        0.05f   /* each dent: -5% air control     */
#define DENT_WOBBLE             0.55f   /* each dent: angular lean noise  */
#define OVERCHARGE_DROP_TO      1.0f    /* after Overcharge, drop to 1.0x */

/* Captain Snaphook: the Harbor boss, a decommissioned magnet-crane.
 * Her cargo swings on a kinematic pendulum over the arena deck: a
 * readable rhythm to dodge, then punish. The clutch (winch) is only
 * exposed while the cargo is far away. The metal hat (optional
 * collectible) makes her magnet grab Pixel - the fight's hazard
 * becomes a grappling tool. */
#define SNAPHOOK_CABLE_LEN      6.0f    /* meters of hanging cable       */
#define SNAPHOOK_SWING_AMPL     1.15f   /* rad, ~66 degrees              */
#define SNAPHOOK_SWING_PERIOD   5.0f    /* seconds per full sweep        */
#define SNAPHOOK_HITS           3       /* clutch spins to defeat her    */
#define SNAPHOOK_KNOCKBACK      14.0f   /* cargo hit: m/s, expressive    */
#define SNAPHOOK_CATCH_RADIUS   2.2f    /* cargo vs Pixel, horizontal    */
#define SNAPHOOK_CATCH_HEIGHT   2.0f    /* cargo vs Pixel, vertical      */
#define SNAPHOOK_CLUTCH_RADIUS  2.4f    /* spin reach at the winch       */
#define SNAPHOOK_CLUTCH_CLEAR   5.0f    /* cargo must be this far away   */
#define SNAPHOOK_HIT_COOLDOWN   1.0f    /* one clutch hit per window     */
#define HAT_GRAB_RADIUS         3.4f    /* the magnet's reach            */
#define HAT_FLING_MULT          1.6f    /* grapple: ride the cargo's arc */

/* Chassis size. Pixel is small, chunky, readable.                    */
#define PIXEL_HALF_X            0.35f
#define PIXEL_HALF_Y            0.40f
#define PIXEL_HALF_Z            0.35f

/* ------------------------------------------------------------------ *
 *  CAMERA FEEL TARGETS - a simulated follower, not a scripted rig.
 * ------------------------------------------------------------------ */
#define CAM_STIFFNESS_MIN       24.0f   /* slow walk: loose, cinematic    */
#define CAM_STIFFNESS_MAX       90.0f   /* max dash: combat-ready         */
#define CAM_DAMPING             9.0f
#define CAM_LOOKAHEAD_MAX       4.0f    /* meters of lead on input intent */
#define CAM_BOOM_DIST           7.0f
#define CAM_HEIGHT              2.6f
#define CAM_SHAKE_DECAY         5.5f    /* impact shake energy decay      */
#define CAM_DECAY_LOOSEN        1.0f    /* Acts 3-4 hook: <1 loosens the  */
                                        /* spring constants. Nothing is   */
                                        /* announced. The world just ages.*/

/* ------------------------------------------------------------------ *
 *  PLAYER STATE MACHINE
 *  Five primary physics modes, connected by 100-150 ms blends so
 *  momentum never dies at a transition.
 * ------------------------------------------------------------------ */
typedef enum {
    ST_GROUNDED = 0,
    ST_AIRBORNE,
    ST_SLIDING,
    ST_WALLCONTACT,
    ST_CHARGED,         /* just launched off a bounce surface */
    ST_COUNT
} PlayerState;

#define STATE_BLEND_TIME    0.125f  /* 125 ms blends between modes */

typedef struct {
    Vector2 move;               /* analog stick, camera-relative, -1..1 */
    bool jumpPressed;           /* edge-triggered this sim step          */
    bool jumpHeld;
    bool dashPressed;
    bool dashHeld;
    bool spinPressed;
    bool sparePressed;          /* mercy: spare a surrendered rival      */
    bool zapPressed;            /* ruthless: destroy a surrendered rival */
} Input;

typedef struct {
    /* chassis rigid body - carries all velocity and response        */
    Vector3 pos;
    Vector3 vel;
    Vector3 half;

    /* state machine */
    PlayerState state;
    PlayerState prev;
    float   blend;              /* 0..1 progress into current state      */

    /* forgiveness layer timers */
    float   coyote;             /* counts up after leaving a ledge       */
    float   jumpBuffer;         /* counts down buffered jump request     */

    /* momentum tech */
    float   dashTimer;          /* remaining dash authority              */
    float   spinTimer;          /* remaining spin attack                 */
    float   skidCharge;         /* 0..1 banked from dash-through-landing */
    float   hangBonus;          /* spin gravity relief while airborne    */

    /* the Charge-Dent system */
    float   chargeMult;         /* 1.0 .. 1.35                           */
    int     dents;              /* story coldness, physically felt       */
    float   wobblePhase;        /* dents drive lean noise                */

    /* secondary bodies (visual readout of impact forces) */
    float   antennaWobble;      /* hard land: 400 ms of wobble           */
    float   antennaSwing;
    float   bootCompress;       /* 0..1, squash before launch            */
    float   squash;             /* landing squash-and-stretch 0..1       */
    float   landRecover;        /* staggering seconds remaining          */
    float   leanPitch, leanRoll;/* tilt into turns, torque-driven        */

    /* readouts */
    bool    grounded;
    SurfaceMat groundMat;
    float   lastImpact;         /* vertical impact speed, for camera      */
    float   faceMood;           /* -1 grim .. +1 happy, drives face-screen*/
    bool    overcharged;        /* dumped all Charge into one move        */
} Player;

/* ------------------------------------------------------------------ *
 *  CAMERA RIG - mass on a spring chasing a point above and behind.
 * ------------------------------------------------------------------ */
typedef struct {
    Vector3 pos;                /* the simulated mass                    */
    Vector3 vel;
    Vector3 focus;              /* smoothed look target (leads Pixel)    */
    float   stiffness;
    float   shake;              /* damped shake energy                   */
    float   loosen;             /* CAM_DECAY_LOOSEN by default           */
    float   orbitYaw;           /* player-steered orbit around Pixel     */
    float   orbitPitch;         /* elevation, clamped -0.45 .. 1.15 rad  */
    float   orbitHold;          /* seconds before auto-align resumes     */
} CameraRig;

/* ------------------------------------------------------------------ *
 *  WORLD - toy physics ecosystem that remembers you.
 * ------------------------------------------------------------------ */
typedef struct {
    Vector3 center, half;
    SurfaceMat mat;
    int     colorIdx;           /* palette index for gfx                 */
    bool    springy;            /* rubber pads: launch on contact        */
    bool    cracked;            /* porcelain cracks and NEVER heals      */
    bool    visible;
} Box;

/* Domino: rigid-body-lite. Sleeps until touched, topples on a base-edge
 * pivot, then settles as permanent rubble you can platform on.         */
#define DOMINO_STATE_IDLE    0
#define DOMINO_STATE_TOPPLING 1
#define DOMINO_STATE_RUBBLE  2

typedef struct {
    Vector3 pos;                /* center while standing                 */
    Vector3 half;               /* (thin, tall, deep)                    */
    int     state;
    float   toppleAngle;        /* 0 = upright, PI/2 = flat              */
    float   toppleVel;
    Vector3 fallDir;            /* unit, horizontal                      */
    Vector3 rubbleCenter;       /* computed once it settles              */
    Vector3 rubbleHalf;
} Domino;

typedef struct {
    Vector3 pos;
    bool    collected;
    float   bobPhase;
} ChargeCell;

typedef struct {
    Vector3 pos;
    bool    rescued;
    bool    hidden;             /* captive in a claw machine until freed  */
    int     kind;               /* shop / ability teacher                */
    float   cheerPhase;
} LostBot;

/* ------------------------------------------------------------------ *
 *  ACTORS - the underworld reacts to you
 * ------------------------------------------------------------------ */
typedef enum {
    COP_PATROL = 0,
    COP_CHASE,
    COP_STUNNED
} CopState;

typedef struct {
    Vector3 pos, home;
    Vector2 patrolDir;          /* unit, horizontal                       */
    float   patrolRadius;
    float   sight;              /* detection distance                     */
    int     kind;               /* 0 = beat cop, 1 = foreman              */
    CopState state;
    float   stunTimer;
    float   cooldown;           /* after a catch, backs off               */
    float   walkPhase;
} Cop;

typedef enum {
    GANG_IDLE = 0,
    GANG_HOSTILE,
    GANG_SURRENDERED,           /* the mercy window: spare or zap         */
    GANG_SPARED,
    GANG_ZAPPED
} GangState;

typedef struct {
    Vector3 pos, home;
    GangState state;
    float   mercyTimer;         /* seconds left to choose                 */
    float   walkPhase;
    float   fleePhase;
} GangBot;

typedef struct {
    Vector3 pos;
    int     hits;               /* spin-attacks needed to crack it open   */
    bool    opened;
    float   shakeT;
    int     kind;               /* 0 = claw machine, 1 = plush stash      */
} ClawMachine;

/* Moving platforms: kinematic boxes on sin loops. They are colliders
 * and they carry a grounded Pixel - the Warehouse runs on them. */
typedef struct {
    Vector3 a, b;               /* endpoints of the loop                  */
    Vector3 half;
    float   period;             /* seconds for a full there-and-back      */
    float   phase;
    Vector3 pos;                /* sim-maintained current center          */
    Vector3 prevPos;
} MovingPlatform;

/* Captain Snaphook: the Harbor boss set-piece. Kinematic pendulum,
 * deterministic from World.time - every run reads the same rhythm.   */
typedef struct {
    Vector3 anchor;             /* where the cable hangs from the jib    */
    Vector3 clutchPos;         /* the winch on the arena deck            */
    Vector3 cargoPos;          /* sim-maintained cargo center            */
    Vector3 prevCargoPos;      /* for cargo velocity (the grapple ride)  */
    Vector3 cargoVel;          /* sim-maintained, horizontal sweep speed */
    int     hits;              /* clutch spins landed                    */
    float   hitCooldown;       /* gates cargo hits AND clutch hits       */
    float   clutchFlash;      /* vulnerability readout timer            */
    bool    defeated;
} Snaphook;

typedef struct {
    Vector3 pos;                /* cartridge with a heart of gold        */
    int     lineIdx;            /* current dream being dreamt out loud   */
    float   lineTimer;
} ChicoChip;

typedef enum {
    TRIGGER_NONE = 0,
    TRIGGER_MOVE,
    TRIGGER_SPRING,
    TRIGGER_SPIN,
    TRIGGER_DASH,
    TRIGGER_SLIDE,
    TRIGGER_CHARGE,
    TRIGGER_COUNT
} TriggerId;

typedef struct {
    Vector3 center, half;
    TriggerId id;
    bool    fired;
} Trigger;

typedef enum {
    LEVEL_CANTINA = 0,
    LEVEL_BOARDWALK,
    LEVEL_WAREHOUSE,
    LEVEL_HARBOR,
    LEVEL_COUNT
} LevelId;

typedef struct {
    Box        *boxes;      int boxCount;
    Domino     *dominoes;   int dominoCount;
    ChargeCell *cells;      int cellCount;
    LostBot    *bots;       int botCount;
    Trigger    *triggers;   int triggerCount;
    Cop        *cops;       int copCount;
    GangBot    *gangBots;   int gangCount;
    ClawMachine *claws;     int clawCount;
    MovingPlatform *platforms; int platCount;
    Box        *platBoxes;      /* parallel colliders, sim-maintained  */
    Snaphook   boss;            /* the Harbor set-piece (hasBoss)      */
    bool       hasBoss;
    Vector3    hatPos;          /* the metal hat: hazard into grapple  */
    bool       hatCollected;

    LevelId level;
    float   time;               /* sim clock for platform loops           */
    Vector2 actorBounds;        /* actors clamp inside this half-extent   */
    int     chargeBank;         /* lifetime Charge: survives districts    */
    Vector3 spawn;
    Vector3 checkpoint;
    ChicoChip chico;

    int     cellsCollected;
    int     botsRescued;
    bool    actBanner;          /* slice goal reached                    */

    /* the moral engine: greed vs generosity is real */
    int     mercies;            /* rival bots spared: the Chico path      */
    int     zaps;               /* rival bots destroyed: the empire path  */
    int     mercyPromptBot;     /* index for the HUD, -1 = none           */

    /* one-shot events read by gfx/camera each step */
    float   shakeImpulse;       /* camera consumes + clears              */
} World;

/* ------------------------------------------------------------------ *
 *  SIM API
 * ------------------------------------------------------------------ */
void WorldInit(World *w, LevelId level);
void WorldFree(World *w);
void PlayerInit(Player *p, const World *w);
void SimStep(Player *p, World *w, const Input *in, float dt);
void ActorsUpdate(Player *p, World *w, const Input *in, float dt);
void BossUpdate(Player *p, World *w, float dt);
void CameraStep(CameraRig *cam, const Player *p, World *w,
                const Input *in, float dt);
void CameraInit(CameraRig *cam, const Player *p);

/* world queries (also used by tests) */
SurfaceMat WorldSurfaceAt(const World *w, float x, float z, float y);

/* gfx layer (render.c) */
void RenderInit(void);
void RenderShutdown(void);
void RenderFrame(const World *w, const Player *p, const CameraRig *rig,
                 bool debug);

#endif /* PLATINUM_H */
