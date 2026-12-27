/*
 * The Working Cat: platform-independent core (pixel-art skin).
 *
 * Everything is drawn procedurally from simple shapes on a tiny canvas.
 * Shapes of one part (head, arm, ...) are drawn into a layer first, then the
 * layer is put onto the canvas with a one-pixel outline around it.
 */
#include "cat_core.h"
#include "cat_stats_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The picture is CAT_WIDTH wide, plus the same on both sides for a long desk
   (set by the layout, see set_picture_width). */
#define MAX_EXTRA ((DESK_W * CAT_DESK_LENGTH_MAX / 100 - DESK_W) / 2)
#define MAX_W (CAT_WIDTH + 2 * MAX_EXTRA)
static int picture_extra;
#define W (CAT_WIDTH + 2 * picture_extra)
#define H CAT_HEIGHT

/* ---------------------------------------------------------------- palette */

#define C_OUT    0x3B2A35u /* outlines */
#define C_WHITE  0xFFF6ECu /* key bubbles */
#define C_PINK   0xF59DB1u
#define C_EYE    0x2B2233u
#define C_SHINE  0xFFFFFFu
#define C_HOT    0xFFD25Cu
#define C_HOT_S  0xE0A92Eu
#define C_SILVER 0xDDE2EEu /* padlock shackle */
/* Desk, keyboard, mouse and pad colours follow the user's choice (see themes). */
#define C_DESK   (desk_theme->top)
#define C_DESK_L (desk_theme->lip)
#define C_DESK_D (desk_theme->front)
#define C_GRAIN  (desk_theme->grain)
#define C_CASE   (keyboard_theme->body)
#define C_KEY    (keyboard_theme->key)
#define C_KEY_S  (keyboard_theme->shade)
#define C_PAD    (pad_theme->pad)
#define C_PAD_L  (pad_theme->light)
#define C_MOUSE  (mouse_theme->body)
#define C_MOUSE_S (mouse_theme->shade)
#define C_WHEEL  (mouse_theme->wheel)

/* ---------------------------------------------------------------- coats */

/* Colours of a coat. stripe, iris and the calico patches are 0 when absent. */
typedef struct {
    uint32_t fur, stripe, muzzle, chest, paw, leg, tail, tail_tip, ear_l, ear_r;
    uint32_t iris, mouth, whisker, patch_a, patch_b;
    uint32_t outline, inner_ear, nose, blush;
    int banded; /* stripes all over: more dashes on the forehead, bands on the legs, rings on the tail */
} Coat;

static const Coat COATS[CAT_COAT_COUNT] = {
    /* ginger */
    {0xF5A65Bu, 0xD98340u, 0xFFF6ECu, 0xFFF6ECu, 0xFFF6ECu, 0xF5A65Bu, 0xF5A65Bu, 0xD98340u, 0xF5A65Bu, 0xF5A65Bu,
     0, C_OUT, C_OUT, 0, 0, C_OUT, C_PINK, C_PINK, C_PINK, 0},
    /* grey tabby */
    {0xA7ACB5u, 0x6C727Cu, 0xF4F4F6u, 0xF4F4F6u, 0xF4F4F6u, 0xA7ACB5u, 0xA7ACB5u, 0x6C727Cu, 0xA7ACB5u, 0xA7ACB5u,
     0, C_OUT, C_OUT, 0, 0, C_OUT, C_PINK, C_PINK, C_PINK, 0},
    /* black */
    {0x47414Fu, 0, 0x5B5463u, 0x5B5463u, 0x47414Fu, 0x47414Fu, 0x47414Fu, 0x47414Fu, 0x47414Fu, 0x47414Fu,
     0xDCCF4Au, 0xD9D2DEu, 0xD9D2DEu, 0, 0, C_OUT, C_PINK, C_PINK, C_PINK, 0},
    /* tuxedo */
    {0x47414Fu, 0, 0xFFF6ECu, 0xFFF6ECu, 0xFFF6ECu, 0x47414Fu, 0x47414Fu, 0x47414Fu, 0x47414Fu, 0x47414Fu,
     0xB9D35Au, C_OUT, 0xD9D2DEu, 0, 0, C_OUT, C_PINK, C_PINK, C_PINK, 0},
    /* white */
    {0xF8F5F0u, 0, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xF8F5F0u, 0xF8F5F0u, 0xE4DDD3u, 0xF8F5F0u, 0xF8F5F0u,
     0x80B5E8u, C_OUT, C_OUT, 0, 0, C_OUT, C_PINK, C_PINK, C_PINK, 0},
    /* siamese: cream with dark points */
    {0xF1E4CFu, 0, 0xC9A887u, 0xF8EFE1u, 0x6E4F3Eu, 0x7D5C47u, 0x6E4F3Eu, 0x57402Fu, 0x6E4F3Eu, 0x6E4F3Eu,
     0x6FA8DCu, C_OUT, C_OUT, 0, 0, C_OUT, C_PINK, C_PINK, C_PINK, 0},
    /* vantablack: as black as the middle of a black hole, absorbs all light */
    {0x000000u, 0, 0x000000u, 0x000000u, 0x000000u, 0x000000u, 0x000000u, 0x000000u, 0x000000u, 0x000000u,
     0xD8FF3Cu, 0x000000u, 0x000000u, 0, 0, 0x000000u, 0x000000u, 0x000000u, 0x000000u, 0},
    /* calico: white with ginger and black patches */
    {0xFFF8F0u, 0, 0xFFFFFFu, 0xFFFFFFu, 0xFFFFFFu, 0xFFF8F0u, 0xF5A65Bu, 0x47414Fu, 0xF5A65Bu, 0x47414Fu,
     0, C_OUT, C_OUT, 0xF5A65Bu, 0x47414Fu, C_OUT, C_PINK, C_PINK, C_PINK, 0},
    /* street: brown tabby with black stripes */
    {0xA88B68u, 0x4A3B30u, 0xEBDCC3u, 0xCDB48Fu, 0xB99D78u, 0xA88B68u, 0xA88B68u, 0x3A2E28u, 0xA88B68u, 0xA88B68u,
     0xB4C45Au, C_OUT, 0xFBF7F0u, 0, 0, C_OUT, 0xD9A58Cu, 0xC8705Au, 0xD98C78u, 1},
};

/* The coat being drawn (set by the renderers). */
static const Coat *coat = &COATS[CAT_COAT_GINGER];

/* ---------------------------------------------------------------- figures */

/* The cat's shape, in cat coordinates (the cat is centred on x = 40; the right
   ear, cheek and so on are the left ones mirrored around it). */
typedef struct {
    float hy, hrx, hry;           /* head ellipse: centre y, radii */
    float ear[6], inner[6];       /* the viewer's left ear and its inside */
    float by, brx, bry;           /* body ellipse */
    float chest[3];               /* white chest: centre y, radii */
    float hips;                   /* haunches of a sitting cat (0: none) */
    float shoulder_dx, shoulder_y;
    float tail[4][2], tail_r;
    float face;                   /* size of the face in the smooth styles (1: classic) */
    int eye_inset;                /* pixel style: eyes closer together by this */
    int small_face;               /* pixel style: a tiny face for a small head */
    int sits;                     /* sits on the desk, behind the keyboard */
    int fluffy;                   /* long fur: tufts on the cheeks and crown, a collar, a plume of a tail */
    float zx, zy;                 /* where the Z's of sleep start */
    float hips_dx, hips_dy;       /* where the haunches are: centre +-dx, body centre + dy */
    float arm_r, paw_r;           /* thickness of the front legs and size of the paws */
    float arm_len;                /* length of the upper arm and of the forearm */
    int drop;                     /* how much lower the cat is when the desk is seen at an angle */
} BodyType;

static const BodyType BODIES[CAT_BODY_COUNT] = {
    /* classic */
    {17.0f, 15.0f, 11.6f, {25.0f, 13.0f, 28.0f, 1.5f, 37.0f, 8.0f}, {27.8f, 10.5f, 28.8f, 4.5f, 33.5f, 8.2f}, 38.0f, 14.0f, 12.0f, {33.5f, 6.5f, 5.5f}, 0.0f, 10.5f, 30.5f, {{50.0f, 35.0f}, {57.0f, 31.0f}, {61.5f, 24.5f}, {61.0f, 18.0f}}, 2.3f, 1.0f, 0, 0, 0, 0, 60.0f, 12.0f, 7.0f, 7.5f, 2.6f, 3.2f, 7.5f, 3},
    /* kitten */
    {19.0f, 15.5f, 13.0f, {24.0f, 15.0f, 25.5f, 1.0f, 35.5f, 8.5f}, {26.3f, 12.7f, 26.8f, 4.3f, 32.6f, 8.8f}, 40.5f, 11.0f, 10.0f, {37.0f, 5.0f, 4.5f}, 0.0f, 8.0f, 34.0f, {{47.0f, 39.0f}, {53.0f, 36.0f}, {56.5f, 30.0f}, {55.5f, 24.0f}}, 1.8f, 1.0f, 0, 0, 0, 0, 58.0f, 10.0f, 7.0f, 7.5f, 2.6f, 3.2f, 7.0f, 2},
    /* slender */
    {16.0f, 12.0f, 10.5f, {28.5f, 11.5f, 29.5f, -3.0f, 37.0f, 6.0f}, {30.0f, 9.2f, 30.4f, 0.6f, 34.8f, 6.3f}, 38.0f, 10.5f, 13.0f, {33.0f, 4.5f, 5.0f}, 0.0f, 8.0f, 30.0f, {{48.0f, 36.0f}, {55.0f, 33.0f}, {59.5f, 24.0f}, {57.5f, 13.0f}}, 1.9f, 0.84f, 1, 0, 0, 0, 56.0f, 6.0f, 7.0f, 7.5f, 2.6f, 3.2f, 8.0f, 3},
    /* fluffy */
    {17.0f, 15.5f, 11.6f, {25.0f, 13.0f, 28.0f, 2.8f, 37.0f, 8.0f}, {28.2f, 10.4f, 29.0f, 5.5f, 33.6f, 8.2f}, 38.0f, 16.0f, 12.5f, {33.5f, 8.0f, 6.0f}, 0.0f, 11.0f, 30.5f, {{50.0f, 36.0f}, {59.0f, 32.0f}, {64.0f, 23.0f}, {60.5f, 12.5f}}, 4.0f, 1.0f, 0, 0, 0, 1, 64.0f, 8.0f, 7.0f, 7.5f, 2.9f, 3.5f, 7.5f, 3},
    /* upright: sits on its bottom like a person, arms forward */
    {10.0f, 9.5f, 8.0f, {32.0f, 7.0f, 33.5f, -0.5f, 38.0f, 3.5f}, {33.2f, 5.9f, 33.9f, 1.9f, 36.6f, 4.1f}, 30.0f, 8.0f, 12.5f, {23.0f, 3.8f, 4.5f}, 5.2f, 5.5f, 20.0f, {{46.0f, 41.0f}, {53.0f, 40.0f}, {57.0f, 34.0f}, {55.5f, 28.0f}}, 2.0f, 0.6f, 0, 1, 1, 0, 51.0f, -2.0f, 5.5f, 7.5f, 2.1f, 2.7f, 12.5f, 2},
};

/* The figure being drawn (set by the renderers). */
static const BodyType *body = &BODIES[CAT_BODY_CLASSIC];
/* Without a desk the body of a cat behind it would hang below the keyboard:
   it is cut at the keyboard's bottom edge (picture rows from this one down). */
static int body_cut;

/* ---------------------------------------------------------------- colour choices */

typedef struct { uint32_t top, lip, front, grain; } DeskTheme;
typedef struct { uint32_t body, key, shade; } KeyboardTheme;
typedef struct { uint32_t body, shade, wheel; } MouseTheme;
typedef struct { uint32_t pad, light; } PadTheme;

static const DeskTheme DESKS[CAT_DESK_COLORS] = {
    {0xC98A5Bu, 0xE0A97Au, 0x9C6240u, 0x8A5537u}, /* wood */
    {0x8A5A3Cu, 0xA6714Fu, 0x5E3820u, 0x4C2B16u}, /* dark wood */
    {0xEDEAE4u, 0xFFFFFFu, 0xC8C3BAu, 0xD9D4CBu}, /* white */
    {0x8E949Cu, 0xA9AEB5u, 0x676D75u, 0x7A8088u}, /* grey */
    {0xF0B5C4u, 0xF8CFDAu, 0xD38BA0u, 0xDE9FB0u}, /* pink */
    {0xA6D9C5u, 0xC3EADBu, 0x79BBA2u, 0x8FCAB3u}, /* mint */
};
static const KeyboardTheme KEYBOARDS[CAT_KEYBOARD_COLORS] = {
    {0x4C5468u, 0xDDE2EEu, 0xA7AFC2u}, /* slate */
    {0xD3D7DFu, 0xFFFFFFu, 0xB5BBC6u}, /* white */
    {0x1F2127u, 0x4A4D57u, 0x33363Eu}, /* black */
    {0xE48DA8u, 0xFFE6EEu, 0xF3B9CAu}, /* pink */
    {0x5BB596u, 0xE8FFF6u, 0xB3E6D3u}, /* mint */
    {0xC9BC9Eu, 0xF4EEDFu, 0xBDB092u}, /* retro beige */
};
static const MouseTheme MICE[CAT_MOUSE_COLORS] = {
    {0x5A627Au, 0x464D62u, 0xDDE2EEu}, /* slate */
    {0xF4F5F8u, 0xCDD1DAu, 0x8A90A0u}, /* white */
    {0x26282Fu, 0x18191Eu, 0x6A6F7Cu}, /* black */
    {0xF29AB6u, 0xD97A98u, 0xFFFFFFu}, /* pink */
    {0x6CC7A9u, 0x4FA88Bu, 0xFFFFFFu}, /* mint */
    {0xE05555u, 0xB83E3Eu, 0xFFFFFFu}, /* red */
};
static const PadTheme PADS[CAT_PAD_COLORS] = {
    {0x5D80B5u, 0x7193C6u}, /* blue */
    {0xC25555u, 0xD67272u}, /* red */
    {0x5E9E6Eu, 0x79B888u}, /* green */
    {0x8467B8u, 0x9C84CCu}, /* purple */
    {0x2C2E36u, 0x40434Du}, /* black */
    {0xE39AB3u, 0xF0B6C9u}, /* pink */
};
/* Eyes: 0 follows the coat, 1 dark, then irises; 6 = odd eyes (blue and amber). */
static const uint32_t EYE_IRIS[CAT_EYE_COLORS] = {0, 0, 0xE8D44Au, 0x8BC34Au, 0x6FB0E6u, 0xF0A23Cu, 0};
/* Whiskers: 0 follows the coat, 5 = no whiskers. */
static const uint32_t WHISKER_COLORS[CAT_WHISKER_COLORS] = {0, C_OUT, 0xF6F6F8u, 0xB9BEC8u, 0xE7C25Au, 0};

/* What is being drawn (set by the renderers from the pose). */
static const DeskTheme *desk_theme = &DESKS[0];
static const KeyboardTheme *keyboard_theme = &KEYBOARDS[0];
static const MouseTheme *mouse_theme = &MICE[0];
static const PadTheme *pad_theme = &PADS[0];
static int eye_choice, whisker_choice, letter_choice;
static float eye_scale = 1.0f;
static uint32_t custom_letter = 0xFF8A3Du;

/* Letters: 0 automatic, then fixed colours, the coat's and the custom one. */
#define LETTER_COAT 7
static const uint32_t LETTER_COLORS[CAT_LETTER_COLORS] = {0, 0x2B2233u, 0xFFFFFFu, 0xFFD25Cu,
                                                          0xF59DB1u, 0x7FC4FFu, 0x8BD56Au, 0, 0};

static const int COLOR_COUNTS[CAT_PART_COUNT] = {CAT_EYE_COLORS, CAT_WHISKER_COLORS, CAT_DESK_COLORS,
                                                 CAT_KEYBOARD_COLORS, CAT_MOUSE_COLORS, CAT_PAD_COLORS, CAT_LETTER_COLORS};

/* Iris of an eye (0: plain dark eye); side 0 is on the viewer's left. */
/* Odd eyes get two different colours from this list, picked at random. */
static const uint32_t ODD_IRIS[8] = {0x6FB0E6u, 0xF0A23Cu, 0x8BC34Au, 0xE8D44Au,
                                     0xD9773Au, 0xA98BE8u, 0x9FE6FFu, 0x3FBF8Fu};
static uint32_t odd_iris[2] = {0x6FB0E6u, 0xF0A23Cu}; /* the pair being drawn */

static uint32_t eye_iris(int side) {
    if (eye_choice == 0) return coat->iris;
    if (eye_choice == CAT_EYE_COLORS - 1) return odd_iris[side ? 1 : 0];
    return EYE_IRIS[eye_choice];
}

static int whiskers_shown(void) { return whisker_choice != CAT_WHISKER_COLORS - 1; }

/* The chosen colour of key-name letters (0: automatic). */
static uint32_t letter_color(void) {
    if (letter_choice == LETTER_COAT) return coat->fur ? coat->fur : 0x101010u;
    if (letter_choice == CAT_LETTER_CUSTOM) return custom_letter;
    return LETTER_COLORS[letter_choice];
}

static uint32_t whisker_color(void) {
    return whisker_choice == 0 ? coat->whisker : WHISKER_COLORS[whisker_choice];
}

/* ---------------------------------------------------------------- scene layout */

/* The cat is drawn around x = 40 ("cat coordinates") and shifted so that it sits
   between its resting paws. Its right shoulder is on the viewer's left. */
#define CAT_CENTER_X 40
#define TOP 32 /* free rows above the scene for the key bubbles */
#define SCENE_W 88 /* the scene's own width; the picture is a little wider ... */
#define SX (2 + picture_extra) /* ... so sticker borders fit on both sides (and 2 rows at the bottom) */
#define DESK_W 86  /* length of the usual desk */

/* Keyboard and mouse pad outlines share these rows; keys start at KEYS_Y0. */
#define DEVICE_Y0 35
#define DEVICE_Y1 49
#define KEYS_Y0 37
#define KEYS_H 11

#define MOUSE_Y 41.5f
#define MOUSE_RANGE_Y 3.0f

/* Paws: index 0 is the cat's right paw (viewer's left), 1 its left paw. */
#define PAW_RIGHT 0
#define PAW_LEFT 1
/* Where the paws rest: on K (right paw) and D (left paw). */
#define HOME_ROW CAT_ROW_HOME
static const float HOME_X[2] = {9.25f, 4.25f};
/* ... or one paw on the mouse and the other on W (left-handed: on O). */
static const float GAME_X[2] = {10.0f, 3.0f};
/* Keys right of this (in key units) belong to the cat's right paw. */
#define PAW_SPLIT_X 7.5f

#define MAX_HELD 32
#define MAX_GLOW 32
#define MAX_KEYS 96
#define KEY_GLOW 0.15f      /* seconds a key stays lit after release */
#define BUTTON_GLOW 0.12f
#define HOVER_TIME 0.3      /* seconds a paw hovers over the key it just released */
#define MOUSE_HOLD 1.5      /* default: seconds a paw keeps the mouse after it stops */
#define GRIP_DISTANCE 3.0f  /* the mouse moves once the paw is this close to it */
#define REACH 1.3f          /* sideways reach of a paw before the cat leans, in arm segments */
#define MAX_REACH 2.4f      /* ... and the furthest it ever goes, in arm segments */
#define MAX_LEAN 18.0f      /* how far the cat leans towards a far paw */
#define SLEEP_AFTER 30.0    /* default: seconds without input before the cat dozes off */
#define PET_AFTERGLOW 0.6   /* seconds the cat keeps smiling after being petted */
#define MAX_BUBBLES 16
#define BUBBLE_LABEL 24     /* UTF-8 bytes of the longest label + 1 */
#define BUBBLE_LIFE 1.5     /* seconds a key bubble stays */
#define FLOAT_LIFE 1.3      /* seconds a flying letter takes to fade away */
#define FLOAT_RISE 26.0f    /* how high it flies, picture pixels */
#define BUBBLE_FADE 0.4     /* ... the last of which it fades out */

enum { EYES_OPEN, EYES_BLINK, EYES_SLEEP, EYES_HAPPY };
enum { PAW_PRESS, PAW_HOVER, PAW_REST };

typedef struct {
    int x0, y0, x1, y1; /* inclusive */
} Rect;

/* One key of a layout as a person sees their own keyboard: x to the right,
   y from the far edge. The cat's keyboard faces the cat, so on screen it is
   turned by 180 degrees (see key_rect). */
typedef struct {
    int row;      /* CAT_ROW_* (simple layout: 0..3) */
    float u0, u1; /* span in key units (full layout) */
    int half;     /* 0 whole key, 1 upper half, 2 lower half (up/down arrows) */
    Rect local;
    const char *label, *pc_label; /* names for key bubbles (full layout) */
} Key;

static Key simple_keys[MAX_KEYS], full_keys[MAX_KEYS];
static int simple_count, full_count;

/* Where things stand on the desk for a handedness and keyboard choice. */
typedef struct {
    int full;
    int cat_ox, cat_oy;       /* shift of the cat from cat coordinates */
    Rect keyboard, pad;       /* outlines */
    int desk_x0, desk_x1;
    int keys_x0, keys_w;      /* key area */
    float shoulder_x[2];      /* per paw */
    float shoulder_y;
    int mouse_paw;            /* which paw takes the mouse */
    int rest;                 /* CAT_REST_* */
    int perspective;          /* the desk is seen at an angle */
} Layout;

typedef struct {
    int id, row, paw;
    float x;
} HeldKey;

typedef struct {
    int row;
    float x, left;
} Glow;

typedef struct {
    float x, y;
    int last_row;
    float last_x;
    double last_up;
} Paw;

typedef struct {
    char label[BUBBLE_LABEL];
    double born;
    float x, y; /* the key it came from (top centre, picture pixels) */
} Bubble;

typedef struct {
    char label[BUBBLE_LABEL];
    int alpha; /* 1..8 */
    int pop;   /* just appeared (clouds) */
    int x, y4; /* centre and top of a flying letter; y in quarter pixels */
} PoseBubble;

/* Everything that affects the picture, in whole pixels / discrete states. */
typedef struct {
    int style, left_handed, full;
    int paw_x[2], paw_y[2];
    int mouse_x, mouse_y;
    uint32_t keys[MAX_KEYS / 32]; /* lit key slots */
    int buttons;                  /* bit CAT_BUTTON_* */
    int wheel;                    /* 0 idle, 1 or 2 rolling */
    int eyes, look_x, look_y;
    int smile;                    /* being petted */
    int blocked;                  /* the app cannot see the keyboard */
    int coat;                     /* CAT_COAT_* */
    int colors[CAT_PART_COUNT];   /* colour choices */
    int outline;                  /* CAT_OUTLINE_* */
    int figure;                   /* CAT_BODY_* */
    int no_desk;                  /* the desk is hidden: keyboard and mouse float */
    int desk_length;              /* percent of the usual one */
    int eye_size;                 /* percent of the usual one */
    int no_pad;                   /* the mouse pad is hidden */
    int rest;                     /* CAT_REST_* */
    int perspective;              /* the desk is seen at an angle; paws and mouse are placed accordingly */
    int lean;                     /* the cat leans sideways towards a far paw, pixels */
    uint32_t odd_iris[2];         /* colours of odd eyes */
    uint32_t custom_letter;       /* the custom letter colour */
    int tail;
    int zzz;                      /* 0 awake, else number of Z's */
    PoseBubble bubbles[MAX_BUBBLES];
    int bubble_count;
    int bubble_mode;              /* CAT_BUBBLES_* */
    int letters;                  /* letter size: font pixels per picture pixel, 1..3 */
} Pose;

struct CatState {
    CatStats stats;
    double time;
    uint32_t rng;
    int style, left_handed, full_keyboard;

    HeldKey held[MAX_HELD];
    int held_count;
    Glow glow[MAX_GLOW];
    int glow_count;
    Paw paws[2];
    int last_paw;

    float mouse_x, mouse_y;
    float cursor_x, cursor_y;
    int has_cursor;
    double mouse_until;  /* the mouse paw stays on the mouse until then */
    int gripping;        /* the mouse paw is on the mouse */
    int buttons[3];
    float button_glow[3];
    float wheel_timer, wheel_travel;

    int look_x, look_y;
    double next_blink, blink_until;
    double last_activity, last_scroll;
    int petting;
    double pet_until;

    Bubble bubbles[MAX_BUBBLES];
    int bubble_count;
    int bubble_mode, pc_labels;
    int letters;
    int key_icons;
    int keyboard_blocked;
    int coat;
    int colors[CAT_PART_COUNT];
    int outline;
    int figure;
    int no_desk, no_pad, desk_length;
    int eye_size;
    int rest;
    int perspective;
    double mouse_hold, sleep_after; /* seconds; sleep_after 0 = never */
    float lean;
    uint32_t odd_iris[2];
    uint32_t custom_letter;

    Pose last_pose;
};


/* ---------------------------------------------------------------- canvas */

/* Drawing calls are shifted by (ox, oy), so the cat can be drawn in its own
   coordinates wherever it sits; composite() works on raw pixels. */
typedef struct {
    uint8_t px[MAX_W * H * 4];
    int ox, oy;
} Image;

static void clear(Image *im) { memset(im->px, 0, (size_t)W * H * 4); }

static void origin(Image *canvas, Image *layer, int ox, int oy) {
    canvas->ox = layer->ox = ox;
    canvas->oy = layer->oy = oy;
}

static void put(Image *im, int x, int y, uint32_t c) {
    uint8_t *p;
    x += im->ox;
    y += im->oy;
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    p = im->px + (y * W + x) * 4;
    p[0] = (uint8_t)(c >> 16);
    p[1] = (uint8_t)(c >> 8);
    p[2] = (uint8_t)c;
    p[3] = 255;
}

static void erase(Image *im, int x, int y) {
    x += im->ox;
    y += im->oy;
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    memset(im->px + (y * W + x) * 4, 0, 4);
}

static int opaque(const Image *im, int x, int y) {
    if (x < 0 || y < 0 || x >= W || y >= H) return 0;
    return im->px[(y * W + x) * 4 + 3] != 0;
}

static void fill_rect(Image *im, int x0, int y0, int x1, int y1, uint32_t c) {
    int x, y;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) put(im, x, y, c);
}

/* Shapes use continuous coordinates: pixel (x, y) is filled when its centre
   (x + 0.5, y + 0.5) is inside the shape. */
static void fill_ellipse(Image *im, float cx, float cy, float rx, float ry, uint32_t c) {
    int x, y;
    for (y = (int)floorf(cy - ry) - 1; y <= (int)ceilf(cy + ry) + 1; y++) {
        for (x = (int)floorf(cx - rx) - 1; x <= (int)ceilf(cx + rx) + 1; x++) {
            float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry;
            if (dx * dx + dy * dy <= 1.0f) put(im, x, y, c);
        }
    }
}

static void fill_capsule(Image *im, float ax, float ay, float bx, float by, float r, uint32_t c) {
    float vx = bx - ax, vy = by - ay, len2 = vx * vx + vy * vy;
    int x0 = (int)floorf(fminf(ax, bx) - r) - 1, x1 = (int)ceilf(fmaxf(ax, bx) + r) + 1;
    int y0 = (int)floorf(fminf(ay, by) - r) - 1, y1 = (int)ceilf(fmaxf(ay, by) + r) + 1;
    int x, y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            float px = x + 0.5f - ax, py = y + 0.5f - ay;
            float t = len2 > 0.0f ? (px * vx + py * vy) / len2 : 0.0f;
            float dx, dy;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            dx = px - t * vx;
            dy = py - t * vy;
            if (dx * dx + dy * dy <= r * r) put(im, x, y, c);
        }
    }
}

static float edge(float ax, float ay, float bx, float by, float px, float py) {
    return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

static void fill_triangle(Image *im, float ax, float ay, float bx, float by, float cx, float cy,
                          uint32_t c) {
    int x0 = (int)floorf(fminf(ax, fminf(bx, cx))), x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    int y0 = (int)floorf(fminf(ay, fminf(by, cy))), y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    int x, y;
    for (y = y0; y <= y1; y++) {
        for (x = x0; x <= x1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float e0 = edge(ax, ay, bx, by, px, py);
            float e1 = edge(bx, by, cx, cy, px, py);
            float e2 = edge(cx, cy, ax, ay, px, py);
            if ((e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0))
                put(im, x, y, c);
        }
    }
}

static void draw_line(Image *im, int x0, int y0, int x1, int y1, uint32_t c) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put(im, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        if (2 * err >= dy) { err += dy; x0 += sx; }
        if (2 * err <= dx) { err += dx; y0 += sy; }
    }
}

static uint32_t mix(uint32_t a, uint32_t b, float t) {
    int r = (int)(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t + 0.5f);
    int g = (int)(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t + 0.5f);
    int bl = (int)((a & 255) * (1 - t) + (b & 255) * t + 0.5f);
    return (uint32_t)(r << 16 | g << 8 | bl);
}

static float luma(uint32_t c) {
    return (0.30f * ((c >> 16) & 255) + 0.59f * ((c >> 8) & 255) + 0.11f * (c & 255)) / 255.0f;
}

/* Outline colour that follows the colour of the part ("tinted" outlines). */
static uint32_t darker(uint32_t c) { return mix(c, 0x1E141Cu, 0.55f); }

/* Outline style being drawn (set by the renderers). */
static int outline_mode = CAT_OUTLINE_NORMAL;

/* Straight-alpha "over": put colour (r, g, b) with opacity a onto pixel p. */
static void blend(uint8_t *p, int r, int g, int b, int a) {
    int da = p[3], oa;
    if (a >= 255 || da == 0) {
        p[0] = (uint8_t)r;
        p[1] = (uint8_t)g;
        p[2] = (uint8_t)b;
        p[3] = (uint8_t)(a >= 255 ? 255 : a);
        return;
    }
    oa = a + da * (255 - a) / 255;
    p[0] = (uint8_t)((r * a + p[0] * da * (255 - a) / 255) / oa);
    p[1] = (uint8_t)((g * a + p[1] * da * (255 - a) / 255) / oa);
    p[2] = (uint8_t)((b * a + p[2] * da * (255 - a) / 255) / oa);
    p[3] = (uint8_t)oa;
}

/* An opaque pixel of the layer next to (x, y) (also two pixels away when `far`). */
static const uint8_t *neighbour(const Image *layer, int x, int y, int far) {
    static const int near4[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    static const int far8[8][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    int i;
    for (i = 0; i < 4; i++)
        if (opaque(layer, x + near4[i][0], y + near4[i][1]))
            return layer->px + ((y + near4[i][1]) * W + x + near4[i][0]) * 4;
    for (i = 0; far && i < 8; i++)
        if (opaque(layer, x + far8[i][0], y + far8[i][1]))
            return layer->px + ((y + far8[i][1]) * W + x + far8[i][0]) * 4;
    return NULL;
}

/* Put `layer` onto `dst` with opacity `alpha` (0..255), adding an outline in the
   current style around its opaque pixels. */
static void composite_alpha(Image *dst, const Image *layer, uint32_t outline, int alpha) {
    int x, y;
    int far = outline_mode == CAT_OUTLINE_THICK;
    int line_alpha = outline_mode == CAT_OUTLINE_THIN ? alpha / 2 : alpha;
    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            uint8_t *p = dst->px + (y * W + x) * 4;
            const uint8_t *q;
            uint32_t c = outline;
            if (opaque(layer, x, y)) {
                q = layer->px + (y * W + x) * 4;
                blend(p, q[0], q[1], q[2], alpha);
                continue;
            }
            if (outline_mode == CAT_OUTLINE_NONE || !(q = neighbour(layer, x, y, far))) continue;
            if (outline_mode == CAT_OUTLINE_TINTED && outline != 0)
                c = darker((uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | q[2]);
            blend(p, (int)(c >> 16) & 255, (int)(c >> 8) & 255, (int)c & 255, line_alpha);
        }
    }
}

/* "Sticker" outlines: a white border around everything, like a die-cut sticker. */
static void sticker_pixels(Image *canvas) {
    static Image copy;
    int x, y;
    copy = *canvas;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++)
            if (!opaque(&copy, x, y) && neighbour(&copy, x, y, 0)) {
                uint8_t *p = canvas->px + (y * W + x) * 4;
                p[0] = p[1] = p[2] = p[3] = 255;
            }
}

static void composite(Image *dst, const Image *layer, uint32_t outline) {
    composite_alpha(dst, layer, outline, 255);
}

/* ---------------------------------------------------------------- long fur */

/* A tuft of a fluffy cat's fur: from the middle of its base to the tip, with
   half of the base's width. Those on the viewer's left; all are mirrored. */
typedef struct {
    float x, y, tip_x, tip_y, half;
} Tuft;
#define CHEEK_TUFTS 3
static const Tuft CHEEKS[CHEEK_TUFTS] = {{28.5f, 18.5f, 22.6f, 21.4f, 2.8f},
                                         {29.5f, 22.0f, 24.2f, 25.7f, 2.8f},
                                         {32.5f, 24.5f, 28.6f, 28.9f, 2.8f}};
#define CROWN_TUFTS 2
static const Tuft CROWN[CROWN_TUFTS] = {{38.4f, 7.0f, 36.9f, 4.7f, 1.5f}, {40.0f, 7.0f, 40.0f, 3.8f, 1.6f}};
#define EAR_TUFTS 2
static const Tuft EARS[EAR_TUFTS] = {{32.2f, 9.2f, 30.2f, 5.8f, 1.0f}, {30.4f, 10.6f, 28.6f, 7.8f, 1.0f}};
#define COLLAR_TUFTS 1
static const Tuft COLLAR[COLLAR_TUFTS] = {{29.0f, 25.0f, 24.2f, 29.0f, 3.2f}};

static void tuft_corners(const Tuft *t, float *v) {
    const float dx = t->tip_x - t->x, dy = t->tip_y - t->y, d = sqrtf(dx * dx + dy * dy);
    v[0] = t->x - dy / d * t->half;
    v[1] = t->y + dx / d * t->half;
    v[2] = t->tip_x;
    v[3] = t->tip_y;
    v[4] = t->x + dy / d * t->half;
    v[5] = t->y - dx / d * t->half;
}

/* The pixel style's tufts of a fluffy cat. */
static void fill_tufts(Image *layer, const Tuft *t, int count, uint32_t c) {
    int i;
    float v[6];
    for (i = 0; i < count; i++) {
        tuft_corners(&t[i], v);
        fill_triangle(layer, v[0], v[1], v[2], v[3], v[4], v[5], c);
        fill_triangle(layer, 80.0f - v[0], v[1], 80.0f - v[2], v[3], 80.0f - v[4], v[5], c);
    }
}

static void spline(const float (*p)[2], int n, float t, float *x, float *y) {
    int i = (int)t, k;
    float u, u2, u3, out[2];
    if (i > n - 2) i = n - 2;
    u = t - (float)i;
    u2 = u * u;
    u3 = u2 * u;
    for (k = 0; k < 2; k++) {
        float p0 = p[i > 0 ? i - 1 : 0][k], p1 = p[i][k], p2 = p[i + 1][k], p3 = p[i + 2 < n ? i + 2 : n - 1][k];
        out[k] = 0.5f * (2 * p1 + (p2 - p0) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u2 + (3 * p1 - p0 - 3 * p2 + p3) * u3);
    }
    *x = out[0];
    *y = out[1];
}

/* Thickness of the tail at u = 0 (root) ... 1 (tip): a fluffy one is a plume. */
static float tail_radius(float u) {
    if (!body->fluffy) return body->tail_r;
    return body->tail_r * (u < 0.65f ? 0.6f + 0.4f * sinf(u / 0.65f * 1.5708f) : sqrtf(1.0f - 0.8f * (u - 0.65f) / 0.35f));
}

/* ---------------------------------------------------------------- stripes of a banded coat */

/* A band across the line from (ax, ay) to (bx, by), at t along it; v gets its
   ends, half wide on either side of the line. */
static void band_across(float ax, float ay, float bx, float by, float t, float half, float *v) {
    const float dx = bx - ax, dy = by - ay, d = sqrtf(dx * dx + dy * dy) + 0.001f;
    const float x = ax + dx * t, y = ay + dy * t;
    v[0] = x - dy / d * half;
    v[1] = y + dx / d * half;
    v[2] = x + dy / d * half;
    v[3] = y - dx / d * half;
}

#define TAIL_RINGS 4
static void tail_ring(const float (*pts)[2], int i, float *v) {
    const float u = 0.34f + 0.15f * (float)i;
    float ax, ay, bx, by;
    spline(pts, 4, 3.0f * u - 0.05f, &ax, &ay);
    spline(pts, 4, 3.0f * u + 0.05f, &bx, &by);
    band_across(ax, ay, bx, by, 0.5f, tail_radius(u) - 0.55f, v);
}

/* Shoulder, elbow, paw: bands on the upper arm, then on the forearm. */
#define ARM_BANDS 4
static void arm_band(int i, float sx, float sy, float ex, float ey, float px, float py, float *v) {
    static const float at[ARM_BANDS] = {0.35f, 0.75f, 0.2f, 0.52f};
    const float half = body->arm_r - 0.42f;
    if (i < 2) band_across(sx, sy, ex, ey, at[i], half, v);
    else band_across(ex, ey, px, py, at[i], half, v);
}

/* Stripes on the viewer's left side of the body, from its edge inwards. */
#define BODY_BANDS 4
static void body_band(int i, float *v) {
    const float k = -0.3f + 0.25f * (float)i, edge = body->brx * sqrtf(1.0f - k * k);
    v[0] = 40.0f - edge + 0.5f;
    v[1] = body->by + k * body->bry;
    v[2] = v[0] + body->brx * 0.38f;
    v[3] = v[1] + 0.8f;
}

/* ---------------------------------------------------------------- scene parts */

/* Paint an ellipse only over pixels the layer already has (coat patches). */
static void paint_patch(Image *layer, float cx, float cy, float rx, float ry, uint32_t c) {
    int x, y;
    for (y = (int)floorf(cy - ry) - 1; y <= (int)ceilf(cy + ry) + 1; y++)
        for (x = (int)floorf(cx - rx) - 1; x <= (int)ceilf(cx + rx) + 1; x++) {
            float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry;
            if (dx * dx + dy * dy <= 1.0f && opaque(layer, x + layer->ox, y + layer->oy)) put(layer, x, y, c);
        }
}

/* Paint a one pixel wide line only over pixels the layer already has (stripes). */
static void paint_band(Image *layer, const float *v, uint32_t c) {
    int i;
    for (i = 0; i <= 16; i++) {
        const int x = (int)floorf(v[0] + (v[2] - v[0]) * (float)i / 16.0f);
        const int y = (int)floorf(v[1] + (v[3] - v[1]) * (float)i / 16.0f);
        if (opaque(layer, x + layer->ox, y + layer->oy)) put(layer, x, y, c);
    }
}

static void draw_tail(Image *dst, Image *layer, int sway) {
    float pts[4][2];
    int i;
    for (i = 0; i < 4; i++) {
        pts[i][0] = body->tail[i][0];
        pts[i][1] = body->tail[i][1];
    }
    pts[2][0] += sway * 0.5f;
    pts[3][0] += sway;
    clear(layer);
    if (body->fluffy) {
        for (i = 0; i <= 24; i++) {
            float x, y, r = tail_radius((float)i / 24.0f);
            spline((const float (*)[2])pts, 4, (float)i / 8.0f, &x, &y);
            fill_ellipse(layer, x, y, r, r, i > 18 ? coat->tail_tip : coat->tail);
        }
    } else {
        for (i = 0; i < 3; i++)
            fill_capsule(layer, pts[i][0], pts[i][1], pts[i + 1][0], pts[i + 1][1], body->tail_r, coat->tail);
        fill_ellipse(layer, pts[3][0], pts[3][1], body->tail_r + 0.3f, body->tail_r + 0.3f, coat->tail_tip);
    }
    for (i = 0; coat->banded && i < TAIL_RINGS; i++) {
        float v[4];
        tail_ring((const float (*)[2])pts, i, v);
        paint_band(layer, v, coat->stripe);
    }
    composite(dst, layer, coat->outline);
}

static void draw_body(Image *dst, Image *layer) {
    const BodyType *b = body;
    int i;
    clear(layer);
    fill_ellipse(layer, 40.0f, b->by, b->brx, b->bry, coat->fur);
    if (b->hips > 0.0f) {
        fill_ellipse(layer, 40.0f - b->hips_dx, b->by + b->hips_dy, b->hips, b->hips * 0.85f, coat->fur);
        fill_ellipse(layer, 40.0f + b->hips_dx, b->by + b->hips_dy, b->hips, b->hips * 0.85f, coat->fur);
    }
    if (coat->patch_a)
        paint_patch(layer, 40.0f + 0.71f * b->brx, b->by - 0.25f * b->bry, 0.43f * b->brx, 0.42f * b->bry, coat->patch_a);
    for (i = 0; coat->banded && i < BODY_BANDS; i++) {
        float v[4];
        body_band(i, v);
        paint_band(layer, v, coat->stripe);
        v[0] = 80.0f - v[0];
        v[2] = 80.0f - v[2];
        paint_band(layer, v, coat->stripe);
    }
    if (body_cut) {
        int x, y;
        for (y = body_cut + layer->oy; y < H; y++)
            for (x = 0; x < W; x++) memset(layer->px + (y * W + x) * 4, 0, 4);
    }
    composite(dst, layer, coat->outline);
    fill_ellipse(dst, 40.0f, b->chest[0], b->chest[1], b->chest[2], coat->chest);
}

/* The pixel style's pair of eyes: usually w x h pixels, around (cx, cy) on the
   viewer's left and mirrored on the right, then shifted by the look. */
static void draw_eyes(Image *im, float cx, float cy, int w, int h, int state, int look_x, int look_y) {
    int side;
    w = (int)fmaxf(2.0f, floorf((float)w * eye_scale + 0.5f));
    h = (int)fmaxf(2.0f, floorf((float)h * eye_scale + 0.5f));
    for (side = 0; side < 2; side++) {
        const int left = (int)floorf(cx - (float)w * 0.5f);
        const int x = (side ? 80 - left - w : left) + look_x, y = (int)floorf(cy - (float)h * 0.5f) + look_y;
        const int line = y + h * 2 / 3; /* where closed eyes are drawn */
        const uint32_t iris = eye_iris(side);
        if (state == EYES_OPEN) {
            const float mx = (float)x + (float)w * 0.5f, my = (float)y + (float)h * 0.5f;
            const int rim_x = w > 3, rim_y = h > 3, shine = w > 5 ? w / 4 + 1 : 1;
            fill_ellipse(im, mx, my, (float)w * 0.5f, (float)h * 0.5f, iris ? iris : C_EYE);
            if (iris && rim_x && rim_y) fill_ellipse(im, mx, my, (float)w * 0.5f - 1.0f, (float)h * 0.5f - 1.0f, C_EYE); /* pupil */
            else if (iris) fill_rect(im, x + 1, y, x + (w > 2 ? w - 2 : 1), y + h - 1, C_EYE);
            fill_rect(im, x + rim_x, y + rim_y, x + rim_x + shine - 1,
                      y + rim_y + (rim_x && rim_y && !iris ? shine : shine - 1), C_SHINE);
        } else if (state == EYES_BLINK) {
            fill_rect(im, x, line, x + w - 1, line, C_EYE);
        } else { /* happy ^ ^ or asleep */
            const int ends = state == EYES_HAPPY ? line : line - 1, middle = state == EYES_HAPPY ? line - 1 : line;
            put(im, x, ends, C_EYE);
            if (w > 2) fill_rect(im, x + 1, middle, x + w - 2, middle, C_EYE);
            put(im, x + w - 1, ends, C_EYE);
        }
    }
}

/* The face of a small head (pixel style), around the head centre. */
static void draw_small_face(Image *dst, int eyes, int look_x, int look_y, int smile, int whiskers) {
    int y = (int)floorf(body->hy + 0.5f);
    if (coat->stripe) {
        fill_rect(dst, 39, y - 6, 40, y - 5, coat->stripe);
        put(dst, 36, y - 5, coat->stripe);
        put(dst, 43, y - 5, coat->stripe);
    }
    fill_ellipse(dst, 40.0f, y + 3.5f, 3.4f, 2.2f, coat->muzzle);
    fill_rect(dst, 34, y + 3, 35, y + 3, coat->blush);
    fill_rect(dst, 44, y + 3, 45, y + 3, coat->blush);
    fill_rect(dst, 39, y + 2, 40, y + 2, coat->nose);
    if (smile) {
        fill_rect(dst, 38, y + 3, 41, y + 3, C_OUT);
        fill_rect(dst, 39, y + 4, 40, y + 4, C_PINK);
    } else {
        fill_rect(dst, 39, y + 3, 40, y + 3, coat->mouth);
        put(dst, 38, y + 4, coat->mouth);
        put(dst, 41, y + 4, coat->mouth);
    }
    draw_eyes(dst, 36.5f, y - 0.5f, 3, 3, eyes, look_x, look_y);
    if (whiskers && whiskers_shown()) {
        draw_line(dst, 37, y + 3, 31, y + 2, whisker_color());
        draw_line(dst, 37, y + 4, 31, y + 5, whisker_color());
        draw_line(dst, 42, y + 3, 48, y + 2, whisker_color());
        draw_line(dst, 42, y + 4, 48, y + 5, whisker_color());
    }
}

/* The classic face (pixel style), moved with the head. */
static void draw_big_face(Image *dst, int eyes, int look_x, int look_y, int smile, int whiskers) {
    const int dy = (int)floorf(body->hy - 17.0f + 0.5f);
    const int edge = (int)floorf(40.0f - body->hrx + 0.5f); /* left edge of the head */
    const int inset = body->eye_inset;
    if (coat->stripe) {
        fill_rect(dst, 39, 7 + dy, 40, 9 + dy, coat->stripe);
        fill_rect(dst, 35, 8 + dy, 35, 9 + dy, coat->stripe);
        fill_rect(dst, 44, 8 + dy, 44, 9 + dy, coat->stripe);
        fill_rect(dst, edge + 1, 16 + dy, edge + 2, 16 + dy, coat->stripe);
        fill_rect(dst, 77 - edge, 16 + dy, 78 - edge, 16 + dy, coat->stripe);
        put(dst, edge + 1, 18 + dy, coat->stripe);
        put(dst, 78 - edge, 18 + dy, coat->stripe);
        if (coat->banded) { /* a second row of dashes */
            fill_rect(dst, 37, 11 + dy, 37, 12 + dy, coat->stripe);
            fill_rect(dst, 42, 11 + dy, 42, 12 + dy, coat->stripe);
        }
    }

    /* muzzle, blush, nose, mouth */
    fill_ellipse(dst, 40.0f, 22.6f + dy, 5.6f, 3.6f, coat->muzzle);
    fill_rect(dst, edge + (smile ? 3 : 4), 21 + dy, edge + 5, 21 + dy, coat->blush);
    fill_rect(dst, 74 - edge, 21 + dy, (smile ? 76 : 75) - edge, 21 + dy, coat->blush);
    fill_rect(dst, 38, 20 + dy, 41, 20 + dy, coat->nose);
    fill_rect(dst, 39, 21 + dy, 40, 21 + dy, coat->nose);
    if (smile) { /* open happy mouth with a tongue */
        fill_rect(dst, 37, 22 + dy, 42, 22 + dy, C_OUT);
        put(dst, 37, 23 + dy, C_OUT);
        put(dst, 38, 23 + dy, C_EYE);
        fill_rect(dst, 39, 23 + dy, 40, 23 + dy, C_PINK);
        put(dst, 41, 23 + dy, C_EYE);
        put(dst, 42, 23 + dy, C_OUT);
        fill_rect(dst, 38, 24 + dy, 41, 24 + dy, C_OUT);
    } else { /* :3 */
        put(dst, 36, 22 + dy, coat->mouth);
        put(dst, 39, 22 + dy, coat->mouth);
        put(dst, 40, 22 + dy, coat->mouth);
        put(dst, 43, 22 + dy, coat->mouth);
        fill_rect(dst, 37, 23 + dy, 38, 23 + dy, coat->mouth);
        fill_rect(dst, 41, 23 + dy, 42, 23 + dy, coat->mouth);
    }

    draw_eyes(dst, 33.0f + inset, 16.5f + dy, 4, 5, eyes, look_x, look_y);

    if (whiskers && whiskers_shown()) {
        draw_line(dst, 33, 23 + dy, edge - 3, 22 + dy, whisker_color());
        draw_line(dst, 33, 24 + dy, edge - 3, 26 + dy, whisker_color());
        draw_line(dst, 46, 23 + dy, 82 - edge, 22 + dy, whisker_color());
        draw_line(dst, 46, 24 + dy, 82 - edge, 26 + dy, whisker_color());
    }
}

static void draw_head(Image *dst, Image *layer, int eyes, int look_x, int look_y, int smile, int whiskers) {
    const BodyType *b = body;
    const float *e = b->ear, *n = b->inner;
    clear(layer);
    fill_triangle(layer, e[0], e[1], e[2], e[3], e[4], e[5], coat->ear_l);
    fill_triangle(layer, 80.0f - e[0], e[1], 80.0f - e[2], e[3], 80.0f - e[4], e[5], coat->ear_r);
    if (b->fluffy) {
        fill_tufts(layer, CHEEKS, CHEEK_TUFTS, coat->fur);
        fill_tufts(layer, CROWN, CROWN_TUFTS, coat->fur);
    }
    fill_ellipse(layer, 40.0f, b->hy, b->hrx, b->hry, coat->fur);
    if (coat->patch_a) {
        paint_patch(layer, 40.0f - 0.6f * b->hrx, b->hy - 0.69f * b->hry, 0.57f * b->hrx, 0.6f * b->hry, coat->patch_a);
        paint_patch(layer, 40.0f + 0.73f * b->hrx, b->hy - 0.78f * b->hry, 0.43f * b->hrx, 0.47f * b->hry,
                    coat->patch_b);
    }
    composite(dst, layer, coat->outline);

    fill_triangle(dst, n[0], n[1], n[2], n[3], n[4], n[5], coat->inner_ear);
    fill_triangle(dst, 80.0f - n[0], n[1], 80.0f - n[2], n[3], 80.0f - n[4], n[5], coat->inner_ear);
    if (b->fluffy) fill_tufts(dst, EARS, EAR_TUFTS, coat->chest);

    if (b->small_face) draw_small_face(dst, eyes, look_x, look_y, smile, whiskers);
    else draw_big_face(dst, eyes, look_x, look_y, smile, whiskers);
}

/* Streaks of the wood grain on the front edge (x0, x1, y); they repeat along a
   long desk. Returns 0 for a streak that does not fit on this one. */
#define GRAIN_COUNT 12
static int desk_grain(const Layout *L, int i, int *x0, int *x1, int *y) {
    static const int streaks[4][3] = {{8, 14, 55}, {29, 33, 54}, {52, 60, 56}, {72, 77, 54}};
    int shift = (i / 4 - 1) * SCENE_W;
    *x0 = streaks[i % 4][0] + shift;
    *x1 = streaks[i % 4][1] + shift;
    *y = streaks[i % 4][2];
    return *x0 >= L->desk_x0 + 3 && *x1 <= L->desk_x1 - 3;
}

static void draw_desk(Image *dst, Image *layer, const Layout *L) {
    int i, a, b, y, x0 = L->desk_x0, x1 = L->desk_x1;
    clear(layer);
    fill_rect(layer, x0, 34, x1, 50, C_DESK);
    fill_rect(layer, x0, 51, x1, 51, C_DESK_L);
    fill_rect(layer, x0, 52, x1, 58, C_DESK_D);
    erase(layer, x0, 34);
    erase(layer, x1, 34);
    erase(layer, x0, 58);
    erase(layer, x1, 58);
    composite(dst, layer, C_OUT);
    for (i = 0; i < GRAIN_COUNT; i++)
        if (desk_grain(L, i, &a, &b, &y)) fill_rect(dst, a, y, b, y, C_GRAIN);
}

/* ---------------------------------------------------------------- tiny font */

/* Glyphs five rows tall, rows top to bottom; most are 3 wide, a few Cyrillic
   letters 4 or 5. Code points: ASCII, U+0001..4 = arrows, Cyrillic capitals. */
typedef struct {
    uint32_t cp;
    const char *rows;
} Glyph;

static const Glyph FONT[] = {
    {'A', ".#.#.#####.##.#"}, {'B', "##.#.###.#.###."}, {'C', ".###..#..#...##"}, {'D', "##.#.##.##.###."},
    {'E', "####..##.#..###"}, {'F', "####..##.#..#.."}, {'G', ".###..#.##.#.##"}, {'H', "#.##.#####.##.#"},
    {'I', "###.#..#..#.###"}, {'J', "..#..#..##.#.#."}, {'K', "#.##.###.#.##.#"}, {'L', "#..#..#..#..###"},
    {'M', "#...###.###.#.##...##...#"}, {'N', "##.#.##.##.##.#"}, {'O', ".#.#.##.##.#.#."}, {'P', "##.#.###.#..#.."},
    {'Q', ".#.#.##.###..##"}, {'R', "##.#.###.#.##.#"}, {'S', ".###...#...###."}, {'T', "###.#..#..#..#."},
    {'U', "#.##.##.##.####"}, {'V', "#.##.##.##.#.#."}, {'W', "#...##...##.#.##.#.#.#.#."}, {'X', "#.##.#.#.#.##.#"},
    {'Y', "#.##.#.#..#..#."}, {'Z', "###..#.#.#..###"}, {'0', "####.##.##.####"}, {'1', ".#.##..#..#.###"},
    {'2', "##...#.#.#..###"}, {'3', "##...#.#...###."}, {'4', "#.##.####..#..#"}, {'5', "####..##...###."},
    {'6', ".###..####.####"}, {'7', "###..#.#..#..#."}, {'8', "####.#####.####"}, {'9', "####.####..###."},
    {'`', "#...#.........."}, {'-', "......###......"}, {'=', "...###...###..."}, {'[', "##.#..#..#..##."},
    {']', ".##..#..#..#.##"}, {'\\', "#..#...#...#..#"}, {';', "....#.....#.#.."}, {'\'', ".#..#.........."},
    {',', "..........#.#.."}, {'.', ".............#."}, {'/', "..#..#.#.#..#.."}, {'*', "...#.#.#.#.#..."},
    {'+', "....#.###.#...."}, {0x1, "..#.#####.##..#"}, {0x2, ".#.###.#..#..#."}, {0x3, ".#..#..#.###.#."},
    {0x4, "#..##.#####.#.."}, {0x410, ".#.#.#####.##.#"}, {0x411, "####..##.#.###."},
    {0x412, "##.#.###.#.###."}, {0x413, "####..#..#..#.."}, {0x414, "..#...#.#..#.#.######...#"},
    {0x415, "####..##.#..###"}, {0x401, "#.######.#..###"}, {0x416, "#.#.#.###...#...###.#.#.#"},
    {0x417, "##...#.#...###."}, {0x418, "#..##..##.####.##..#"}, {0x419, ".#.#.#...##..###.#.###..#"},
    {0x41A, "#.##.###.#.##.#"}, {0x41B, ".###.#.#.#.#.#.###.#"}, {0x41C, "#...###.###.#.##...##...#"},
    {0x41D, "#.##.#####.##.#"}, {0x41E, ".#.#.##.##.#.#."}, {0x41F, "####.##.##.##.#"},
    {0x420, "##.#.###.#..#.."}, {0x421, ".###..#..#...##"}, {0x422, "###.#..#..#..#."},
    {0x423, "#.##.#.##..###."}, {0x424, ".###.#.#.##.#.#.###...#.."}, {0x425, "#.##.#.#.#.##.#"},
    {0x426, "#.#.#.#.#.#.####...#"}, {0x427, "#.##.####..#..#"}, {0x428, "#.#.##.#.##.#.##.#.######"},
    {0x429, "#.#.##.#.##.#.######....#"}, {0x42A, "##...#...##..#.#.##."},
    {0x42B, "#...##...###..##.#.###..#"}, {0x42C, "#..#..##.#.###."}, {0x42D, "##...#.##..###."},
    {0x42E, "#.####.#.####.##.#.##.###"}, {0x42F, ".###.#.###.##.#"},
    /* key icons */
    {0x21E7, "..#...#.#.#...#.#.#..###."},
    {0x21EA, "..#...#.#.#...#.###.#####"},
    {0x2318, "##.#######.#.#.#######.##"},
    {0x2325, "##.##..#.....#....#....##"},
    {0x2303, "..#...#.#.#...#.........."},
    {0x23CE, "....#....#.#..######.#..."},
    {0x232B, "..#...#...#####.#.....#.."},
    {0x2326, "..#.....#.#####...#...#.."},
    {0x21E5, "..#.#...#######...##..#.#"},
    {0x238B, "###..##...#.#.....#.....#"},
    {0x2423, ".....................#.....########"},
    {0x229E, "##.####.##.....##.####.##"},
    {0x2261, "#####.....#####.....#####"}
};

static const char *glyph(uint32_t cp, int *width) {
    size_t i;
    for (i = 0; i < sizeof FONT / sizeof FONT[0]; i++)
        if (FONT[i].cp == cp) {
            *width = (int)strlen(FONT[i].rows) / 5;
            return FONT[i].rows;
        }
    return NULL;
}

/* Next code point of a UTF-8 string (0 at the end). */
static uint32_t utf8_next(const char **text) {
    const unsigned char *p = (const unsigned char *)*text;
    if (!p[0]) return 0;
    if (p[0] < 0x80) {
        *text += 1;
        return p[0];
    }
    if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
        *text += 2;
        return (uint32_t)(p[0] & 0x1F) << 6 | (p[1] & 0x3F);
    }
    if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        *text += 3;
        return (uint32_t)(p[0] & 0x0F) << 12 | (uint32_t)(p[1] & 0x3F) << 6 | (p[2] & 0x3F);
    }
    *text += 1;
    return 0xFFFD;
}

static int utf8_put(uint32_t cp, char *out) {
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | cp >> 6);
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    out[0] = (char)(0xE0 | cp >> 12);
    out[1] = (char)(0x80 | (cp >> 6 & 0x3F));
    out[2] = (char)(0x80 | (cp & 0x3F));
    return 3;
}

static uint32_t to_upper(uint32_t cp) {
    if (cp >= 'a' && cp <= 'z') return cp - 32;
    if (cp >= 0x430 && cp <= 0x44F) return cp - 0x20; /* Cyrillic */
    if (cp == 0x451) return 0x401;                    /* ё */
    return cp;
}

/* Width of a text in font pixels. */
static int text_width(const char *text) {
    int total = 0, w;
    uint32_t cp;
    while ((cp = utf8_next(&text)))
        if (glyph(cp, &w)) total += w + 1;
    return total > 0 ? total - 1 : 0;
}

/* Text in the font, every font pixel k x k picture pixels. */
static void draw_text_k(Image *im, int x, int y, const char *text, uint32_t c, int k) {
    uint32_t cp;
    while ((cp = utf8_next(&text))) {
        int w, i;
        const char *rows = glyph(cp, &w);
        if (!rows) continue;
        for (i = 0; i < 5 * w; i++)
            if (rows[i] == '#') fill_rect(im, x + i % w * k, y + i / w * k, x + i % w * k + k - 1, y + i / w * k + k - 1, c);
        x += (w + 1) * k;
    }
}


/* Clouds are white, or dark under light letters. */
static uint32_t cloud_fill(void) { return letter_color() && luma(letter_color()) > 0.65f ? 0x3B2A35u : C_WHITE; }

/* Flying letters: white text with an outline, faded by the pose. */
static void draw_floaters(Image *canvas, Image *layer, const Pose *p) {
    int i, mode = outline_mode;
    outline_mode = CAT_OUTLINE_NORMAL;
    for (i = 0; i < p->bubble_count; i++) {
        const PoseBubble *b = &p->bubbles[i];
        clear(layer);
        const uint32_t fill = letter_color() ? letter_color() : C_SHINE;
        draw_text_k(layer, b->x - text_width(b->label) * p->letters / 2, b->y4 / 4, b->label, fill, p->letters);
        composite_alpha(canvas, layer, luma(fill) > 0.5f ? C_OUT : C_WHITE, b->alpha * 255 / 8);
    }
    outline_mode = mode;
}

/* Key bubbles: a row of little clouds above the cat, the newest on the right. */
/* Cloud geometry for a label at letter size k: padding, and the box (inclusive). */
static void cloud_box(const char *label, int k, int right, int pop, int *pad, int *x0, int *y0, int *x1, int *y1) {
    *pad = 1 + k;
    *x1 = right;
    *x0 = right - text_width(label) * k - 2 * *pad + 1;
    *y1 = TOP - 3 + pop;
    *y0 = *y1 - 5 * k - 2 * *pad + 1;
}

static void draw_bubbles(Image *canvas, Image *layer, const Pose *p, int right) {
    int i, k = p->letters;
    for (i = p->bubble_count - 1; i >= 0; i--) {
        const PoseBubble *b = &p->bubbles[i];
        int pad, x0, y0, x1, y1;
        cloud_box(b->label, k, right, b->pop, &pad, &x0, &y0, &x1, &y1);
        if (x0 < 1) break;
        clear(layer);
        fill_rect(layer, x0, y0, x1, y1, cloud_fill());
        erase(layer, x0, y0);
        erase(layer, x1, y0);
        erase(layer, x0, y1);
        erase(layer, x1, y1);
        draw_text_k(layer, x0 + pad, y0 + pad, b->label, letter_color() ? letter_color() : C_OUT, k);
        {
            int mode = outline_mode; /* bubbles always keep a plain outline */
            outline_mode = CAT_OUTLINE_NORMAL;
            composite_alpha(canvas, layer, C_OUT, b->alpha * 255 / 8);
            outline_mode = mode;
        }
        right = x0 - 3;
    }
}

/* ---------------------------------------------------------------- keyboard layouts */

static int round3(float u) { return (int)floorf(u * 3.0f + 0.5f); }

static void add_key(Key *keys, int *count, int row, float u0, float u1, int half,
                    int x0, int y0, int x1, int y1) {
    Key *k = &keys[(*count)++];
    k->row = row;
    k->u0 = u0;
    k->u1 = u1;
    k->half = half;
    k->local.x0 = x0;
    k->local.y0 = y0;
    k->local.x1 = x1;
    k->local.y1 = y1;
}

/* Full layout: a 15-unit laptop keyboard, 3 pixels per unit (2 key + 1 gap). */
static void label_last(const char *label, const char *pc_label) {
    full_keys[full_count - 1].label = label;
    full_keys[full_count - 1].pc_label = pc_label;
}

/* Labels may use A-Z 0-9 ` - = [ ] \ ; ' , . / * + and \1 \2 \3 \4 for the
   left, up, down and right arrows. pc_labels: Windows names where they differ. */
static void add_full_row(int row, const float *widths, int n, int y0, int y1,
                         const char *const *labels, const char *const *pc_labels) {
    float u = 0.0f;
    int i;
    for (i = 0; i < n; i++) {
        float u1 = u + widths[i];
        int x0 = round3(u), x1 = round3(u1) - 2;
        if (row == CAT_ROW_SPACE && i == 8) { /* up and down arrows share a cell */
            add_key(full_keys, &full_count, row, u, u1, 1, x0, y0, x1, y0);
            label_last("\2", NULL);
            add_key(full_keys, &full_count, row, u, u1, 2, x0, y1, x1, y1);
            label_last("\3", NULL);
        } else {
            add_key(full_keys, &full_count, row, u, u1, 0, x0, y0, x1, y1);
            label_last(labels[i], pc_labels ? pc_labels[i] : NULL);
        }
        u = u1;
    }
}

static void init_tables(void) {
    static int done = 0;
    static const float f_row[] = {1.5f, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1.5f};
    static const float num_row[] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2};
    static const float top_row[] = {1.5f, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1.5f};
    static const float home_row[] = {1.75f, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2.25f};
    static const float bottom_row[] = {2.25f, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2.75f};
    static const float space_row[] = {1, 1, 1, 1.25f, 5.5f, 1.25f, 1, 1, 1, 1};
    static const int shift[4] = {0, 1, 2, 0}; /* staggered like a real keyboard */
    static const char *const f_names[] = {"ESC", "F1", "F2", "F3", "F4", "F5", "F6", "F7",
                                          "F8", "F9", "F10", "F11", "F12", "PWR"};
    static const char *const num_names[] = {"`", "1", "2", "3", "4", "5", "6", "7",
                                            "8", "9", "0", "-", "=", "DEL"};
    static const char *const num_pc[] = {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
                                         NULL, NULL, NULL, NULL, NULL, "BKSP"};
    static const char *const top_names[] = {"TAB", "Q", "W", "E", "R", "T", "Y", "U",
                                            "I", "O", "P", "[", "]", "\\"};
    static const char *const home_names[] = {"CAPS", "A", "S", "D", "F", "G", "H",
                                             "J", "K", "L", ";", "'", "ENTER"};
    static const char *const bottom_names[] = {"SHIFT", "Z", "X", "C", "V", "B",
                                               "N", "M", ",", ".", "/", "SHIFT"};
    static const char *const space_names[] = {"FN", "CTRL", "OPT", "CMD", "SPACE",
                                              "CMD", "OPT", "\1", NULL, "\4"};
    static const char *const space_pc[] = {NULL, NULL, "WIN", "ALT", NULL,
                                           "ALT", "CTRL", NULL, NULL, NULL};
    int row, col;
    if (done) return;
    done = 1;

    add_full_row(CAT_ROW_FUNCTION, f_row, 14, 0, 0, f_names, NULL);
    add_full_row(CAT_ROW_NUMBER, num_row, 14, 1, 2, num_names, num_pc);
    add_full_row(CAT_ROW_TOP, top_row, 14, 3, 4, top_names, NULL);
    add_full_row(CAT_ROW_HOME, home_row, 13, 5, 6, home_names, NULL);
    add_full_row(CAT_ROW_BOTTOM, bottom_row, 12, 7, 8, bottom_names, NULL);
    add_full_row(CAT_ROW_SPACE, space_row, 10, 9, 10, space_names, space_pc);

    /* Simple layout: 7 big keys per row, three rows and a space row. */
    for (row = 0; row < 3; row++)
        for (col = 0; col < 7; col++) {
            int x0 = 4 * col + shift[row];
            add_key(simple_keys, &simple_count, row, 0, 0, 0, x0, row * 3, x0 + 2, row * 3 + 1);
        }
    add_key(simple_keys, &simple_count, 3, 0, 0, 0, 0, 9, 2, 10);   /* 21: left of space */
    add_key(simple_keys, &simple_count, 3, 0, 0, 0, 4, 9, 6, 10);   /* 22 */
    add_key(simple_keys, &simple_count, 3, 0, 0, 0, 8, 9, 22, 10);  /* 23: space bar */
    add_key(simple_keys, &simple_count, 3, 0, 0, 0, 24, 9, 26, 10); /* 24: right of space */
}

/* Which key slot of the layout a physical key (row, x in key units) lands on. */
/* On the simple keyboard D and K are the second keys from both ends, like the
   paws resting on them, and the other letters go along. */
static int find_key(int full, int row, float x) {
    if (full) {
        int i;
        if (x > 14.99f) x = 14.99f;
        for (i = 0; i < full_count; i++) {
            const Key *k = &full_keys[i];
            float mid = (k->u0 + k->u1) * 0.5f;
            if (k->row != row || x < k->u0 || x >= k->u1) continue;
            if ((k->half == 1 && x >= mid) || (k->half == 2 && x < mid)) continue;
            return i;
        }
        return 0;
    } else {
        int srow = row <= CAT_ROW_TOP ? 0 : row - CAT_ROW_TOP; /* F/digits/QWERTY share a row */
        if (srow < 3) {
            static const float middle[CAT_ROW_SPACE] = {7.5f, 6.25f, 6.5f, 6.75f, 7.25f}; /* of the letters above D..K */
            int col = (int)floorf(3.5f + (x - middle[row < 0 ? 0 : row]) * 0.7f);
            return srow * 7 + (col < 0 ? 0 : col > 6 ? 6 : col);
        }
        if (x >= 4.25f && x < 9.75f) return 23;
        if (x < 7.0f) return x < 2.0f ? 21 : 22;
        return 24;
    }
}

static void mirror(Rect *r) {
    int x0 = r->x0;
    r->x0 = SCENE_W - 1 - r->x1;
    r->x1 = SCENE_W - 1 - x0;
}

/* Length of a desk of `percent` of the usual one, in pixels (even). */
static int desk_pixels(int percent) { return DESK_W * percent / 200 * 2; }

static void set_picture_width(int no_desk, int desk_length) {
    int extra = (desk_pixels(desk_length) - DESK_W) / 2;
    picture_extra = no_desk || extra < 0 ? 0 : extra;
}

/*
 * The desk is laid out as seen from above. The perspective view tilts it: the
 * layout's rows from PLANE_Y0 to PLANE_Y1 end up between PLANE_FAR and
 * PLANE_NEAR, and the far edge is shorter than the near one.
 */
#define PLANE_Y0 34.0f
#define PLANE_Y1 51.5f
#define PLANE_FAR 40.5f
#define PLANE_NEAR 51.5f
#define PLANE_FAR_SCALE 0.84f

static void plane_to_screen(float X, float Y, float *x, float *y) {
    float t = (Y - PLANE_Y0) / (PLANE_Y1 - PLANE_Y0), s = PLANE_FAR_SCALE + (1.0f - PLANE_FAR_SCALE) * t;
    *x = SCENE_W * 0.5f + (X - SCENE_W * 0.5f) * s;
    *y = PLANE_FAR + (PLANE_NEAR - PLANE_FAR) * t;
}

static void screen_to_plane(float x, float y, float *X, float *Y) {
    float t = (y - PLANE_FAR) / (PLANE_NEAR - PLANE_FAR), s = PLANE_FAR_SCALE + (1.0f - PLANE_FAR_SCALE) * t;
    *X = SCENE_W * 0.5f + (x - SCENE_W * 0.5f) / s;
    *Y = PLANE_Y0 + (PLANE_Y1 - PLANE_Y0) * t;
}

static const Key *layout_key(const Layout *L, int slot) {
    return L->full ? &full_keys[slot] : &simple_keys[slot];
}

/* A key's place on screen: the keyboard faces the cat, so it is turned around
   (space bar next to the cat's body, Esc on the cat's left = viewer's right). */
static Rect key_rect(const Layout *L, const Key *k) {
    Rect r;
    r.x0 = L->keys_x0 + (L->keys_w - 1 - k->local.x1);
    r.x1 = L->keys_x0 + (L->keys_w - 1 - k->local.x0);
    r.y0 = KEYS_Y0 + (KEYS_H - 1 - k->local.y1);
    r.y1 = KEYS_Y0 + (KEYS_H - 1 - k->local.y0);
    return r;
}

/* Where the keyboard paw goes for a key slot. */
static void key_paw(const Layout *L, int slot, int mode, float *x, float *y) {
    Rect r = key_rect(L, layout_key(L, slot));
    *x = (float)((r.x0 + r.x1) / 2);
    *y = (float)(r.y0 - (mode == PAW_PRESS ? 4 : mode == PAW_HOVER ? 7 : 2));
}

/* Where a paw rests on the keyboard. */
static void home_paw(const Layout *L, int paw, float *x, float *y) {
    if (L->rest == CAT_REST_MOUSE) key_paw(L, find_key(L->full, CAT_ROW_TOP, GAME_X[paw]), PAW_REST, x, y);
    else key_paw(L, find_key(L->full, HOME_ROW, HOME_X[paw]), PAW_REST, x, y);
}

static void mouse_home(const Layout *L, float *x, float *travel) {
    *x = (L->pad.x0 + L->pad.x1) * 0.5f;
    *travel = (float)(L->pad.x1 - L->pad.x0 - 12);
}

static Layout make_layout(int left_handed, int full, int figure, int desk_length, int rest,
                          int perspective) {
    Layout L;
    float a, b, unused;
    L.full = full;
    L.perspective = perspective;
    L.keyboard.y0 = L.pad.y0 = DEVICE_Y0;
    L.keyboard.y1 = L.pad.y1 = DEVICE_Y1;
    /* Right-handed: the keyboard is in front of the cat, the mouse pad right
       next to it on the cat's right, which is the viewer's left. */
    if (full) {
        L.pad.x0 = 9;
        L.pad.x1 = 26;
        L.keyboard.x0 = 28;
        L.keyboard.x1 = 75;
        L.keys_w = 44;
    } else {
        L.pad.x0 = 14;
        L.pad.x1 = 33;
        L.keyboard.x0 = 36;
        L.keyboard.x1 = 68;
        L.keys_w = 29;
    }
    L.mouse_paw = PAW_RIGHT;
    if (left_handed) { /* everything mirrored */
        mirror(&L.pad);
        mirror(&L.keyboard);
        L.mouse_paw = PAW_LEFT;
    }
    /* The desk is centred, but never shorter than what stands on it. */
    L.desk_x0 = (SCENE_W - desk_pixels(desk_length)) / 2;
    L.desk_x1 = SCENE_W - 1 - L.desk_x0;
    if (L.desk_x0 > L.pad.x0 - 2 || L.desk_x0 > L.keyboard.x0 - 2)
        L.desk_x0 = (L.pad.x0 < L.keyboard.x0 ? L.pad.x0 : L.keyboard.x0) - 2;
    if (L.desk_x1 < L.pad.x1 + 2 || L.desk_x1 < L.keyboard.x1 + 2)
        L.desk_x1 = (L.pad.x1 > L.keyboard.x1 ? L.pad.x1 : L.keyboard.x1) + 2;
    L.keys_x0 = L.keyboard.x0 + 2;
    /* The cat sits in the middle between its resting paws. */
    L.rest = rest;
    home_paw(&L, 1 - L.mouse_paw, &a, &unused);
    if (rest == CAT_REST_MOUSE) mouse_home(&L, &b, &unused);
    else home_paw(&L, L.mouse_paw, &b, &unused);
    L.cat_ox = (int)floorf((a + b + 1.0f) * 0.5f + 0.5f) - CAT_CENTER_X;
    L.shoulder_x[PAW_RIGHT] = CAT_CENTER_X - BODIES[figure].shoulder_dx + L.cat_ox;
    L.shoulder_x[PAW_LEFT] = CAT_CENTER_X + BODIES[figure].shoulder_dx + L.cat_ox;
    L.cat_oy = perspective ? BODIES[figure].drop : 0;
    L.shoulder_y = BODIES[figure].shoulder_y + L.cat_oy;
    return L;
}

/* The cat leans sideways: its body and shoulders move, the desk does not. */
static void apply_lean(Layout *L, int lean) {
    L->cat_ox += lean;
    L->shoulder_x[0] += (float)lean;
    L->shoulder_x[1] += (float)lean;
}

static void draw_keyboard(Image *dst, Image *layer, const Layout *L, const uint32_t *lit) {
    int i, n = L->full ? full_count : simple_count;
    clear(layer);
    fill_rect(layer, L->keyboard.x0 + 1, L->keyboard.y0 + 1, L->keyboard.x1 - 1, L->keyboard.y1 - 1, C_CASE);
    composite(dst, layer, C_OUT);
    for (i = 0; i < n; i++) {
        const Key *k = layout_key(L, i);
        Rect r = key_rect(L, k);
        int hot = (lit[i >> 5] >> (i & 31)) & 1;
        if (r.y1 > r.y0) {
            fill_rect(dst, r.x0, r.y0, r.x1, r.y0, hot ? C_HOT : C_KEY);
            fill_rect(dst, r.x0, r.y0 + 1, r.x1, r.y1, hot ? C_HOT_S : C_KEY_S);
        } else if (k->half == 1) {
            fill_rect(dst, r.x0, r.y0, r.x1, r.y1, hot ? C_HOT_S : C_KEY_S);
        } else {
            fill_rect(dst, r.x0, r.y0, r.x1, r.y1, hot ? C_HOT : C_KEY);
        }
    }
}

static void draw_mouse(Image *dst, Image *layer, const Layout *L, const Pose *p) {
    int mx = p->mouse_x, my = p->mouse_y;
    uint32_t wheel_hi, wheel_lo;

    if (!p->no_pad) {
        clear(layer);
        fill_rect(layer, L->pad.x0 + 1, L->pad.y0 + 1, L->pad.x1 - 1, L->pad.y1 - 1, C_PAD);
        composite(dst, layer, C_OUT);
        fill_rect(dst, L->pad.x0 + 1, L->pad.y0 + 1, L->pad.x1 - 1, L->pad.y0 + 1, C_PAD_L);
    }

    /* Rows my-4 .. my+5. The mouse faces the cat: the paw lies on its back and
       reaches the long buttons, which point at the viewer, so the cat's left
       button is on our right. */
    clear(layer);
    fill_rect(layer, mx - 3, my - 4, mx + 3, my + 5, C_MOUSE);
    fill_rect(layer, mx - 2, my + 5, mx + 2, my + 5, C_MOUSE_S);
    erase(layer, mx - 3, my - 4);
    erase(layer, mx + 3, my - 4);
    erase(layer, mx - 3, my + 5);
    erase(layer, mx + 3, my + 5);
    composite(dst, layer, C_OUT);

    fill_rect(dst, mx - 3, my - 1, mx + 3, my - 1, C_OUT);
    fill_rect(dst, mx, my, mx, my + 5, C_OUT);
    if (p->buttons & (1 << CAT_BUTTON_LEFT)) fill_rect(dst, mx + 1, my, mx + 3, my + 4, C_HOT);
    if (p->buttons & (1 << CAT_BUTTON_RIGHT)) fill_rect(dst, mx - 3, my, mx - 1, my + 4, C_HOT);
    wheel_hi = (p->wheel || (p->buttons & (1 << CAT_BUTTON_MIDDLE))) ? C_HOT : C_WHEEL;
    wheel_lo = C_MOUSE_S;
    put(dst, mx, my + 3, p->wheel == 2 ? wheel_lo : wheel_hi);
    put(dst, mx, my + 4, p->wheel == 2 ? wheel_hi : wheel_lo);
}

/* ---- the same things in perspective (pixel style) */

/* The screen column of a layout x on a screen row. */
static int tilted_x(float X, int row) {
    float x, y, unused, Y;
    screen_to_plane(0.0f, row + 0.5f, &unused, &Y);
    plane_to_screen(X, Y, &x, &y);
    return (int)floorf(x + 0.5f);
}

/* Fill what lies between two layout columns (x1 excluded) on the given screen rows. */
static void fill_tilted(Image *im, int x0, int x1, int row0, int row1, uint32_t c) {
    int y;
    for (y = row0; y <= row1; y++) fill_rect(im, tilted_x((float)x0, y), y, tilted_x((float)x1, y) - 1, y, c);
}

static void draw_tilted_desk(Image *dst, Image *layer, const Layout *L) {
    int i, a, b, y, x0 = L->desk_x0, x1 = L->desk_x1;
    clear(layer);
    fill_tilted(layer, x0, x1 + 1, 41, 50, C_DESK);
    fill_rect(layer, x0, 51, x1, 51, C_DESK_L);
    fill_rect(layer, x0, 52, x1, 58, C_DESK_D);
    erase(layer, x0, 58);
    erase(layer, x1, 58);
    composite(dst, layer, C_OUT);
    for (i = 0; i < GRAIN_COUNT; i++)
        if (desk_grain(L, i, &a, &b, &y)) fill_rect(dst, a, y, b, y, C_GRAIN);
}

/* Keys are one row high: there is a row between them on the simple keyboard,
   on the full one rows take turns being lighter and darker. */
static void draw_tilted_keyboard(Image *dst, Image *layer, const Layout *L, const uint32_t *lit) {
    int i, n = L->full ? full_count : simple_count;
    clear(layer);
    fill_tilted(layer, L->keyboard.x0 + 1, L->keyboard.x1, 42, 48, C_CASE);
    fill_tilted(layer, L->keyboard.x0 + 1, L->keyboard.x1, 49, 49, darker(C_CASE));
    composite(dst, layer, C_OUT);
    for (i = 0; i < n; i++) {
        const Key *k = layout_key(L, i);
        Rect r = key_rect(L, k);
        int hot = (lit[i >> 5] >> (i & 31)) & 1;
        int step = r.y0 - KEYS_Y0, y = 42 + (L->full ? step / 2 : step * 2 / 3);
        int x0 = tilted_x((float)r.x0, y), x1 = tilted_x((float)r.x1 + 2.0f, y) - 2;
        if (k->half == 2 && !hot) continue; /* up and down arrows share this pixel */
        if (x1 < x0) x1 = x0;
        fill_rect(dst, x0, y, x1, y, hot ? C_HOT : L->full && (y & 1) ? C_KEY_S : C_KEY);
    }
}

static void draw_tilted_mouse(Image *dst, Image *layer, const Layout *L, const Pose *p) {
    const int mx = p->mouse_x, y = p->mouse_y; /* the middle of its near edge */
    const int rolling = p->wheel || (p->buttons & (1 << CAT_BUTTON_MIDDLE));
    if (!p->no_pad) {
        clear(layer);
        fill_tilted(layer, L->pad.x0 + 1, L->pad.x1, 42, 49, C_PAD);
        composite(dst, layer, C_OUT);
        fill_tilted(dst, L->pad.x0 + 1, L->pad.x1, 42, 42, C_PAD_L);
    }
    /* A hump: its back is where the paw lies, its buttons slope towards us. */
    clear(layer);
    fill_rect(layer, mx - 1, y - 7, mx + 1, y - 7, C_MOUSE);
    fill_rect(layer, mx - 2, y - 6, mx + 2, y - 6, C_MOUSE);
    fill_rect(layer, mx - 3, y - 5, mx + 3, y - 1, C_MOUSE);
    fill_rect(layer, mx - 3, y, mx + 3, y, C_MOUSE_S);
    composite(dst, layer, C_OUT);
    fill_rect(dst, mx - 1, y - 6, mx, y - 6, mix(C_MOUSE, 0xFFFFFFu, 0.35f));
    fill_rect(dst, mx - 3, y - 4, mx + 3, y - 4, C_OUT);
    fill_rect(dst, mx, y - 3, mx, y, C_OUT);
    if (p->buttons & (1 << CAT_BUTTON_LEFT)) fill_rect(dst, mx + 1, y - 3, mx + 3, y - 1, C_HOT);
    if (p->buttons & (1 << CAT_BUTTON_RIGHT)) fill_rect(dst, mx - 3, y - 3, mx - 1, y - 1, C_HOT);
    put(dst, mx, y - 2, p->wheel == 2 ? C_MOUSE_S : rolling ? C_HOT : C_WHEEL);
    put(dst, mx, y - 1, p->wheel == 2 ? C_HOT : C_MOUSE_S);
}

/* Where the elbow of an arm from the shoulder (sx, sy) to the paw (px, py) is:
   two segments of the figure's arm length, the elbow bent outwards (side is
   -1 for the viewer's left arm, +1 for the right one). A paw further than
   both segments together just gets a straight arm. */
static void elbow_of(float sx, float sy, float px, float py, float side, float *ex, float *ey) {
    const float seg = body->arm_len;
    float dx = px - sx, dy = py - sy, d = sqrtf(dx * dx + dy * dy), h, nx, ny;
    *ex = sx + dx * 0.5f;
    *ey = sy + dy * 0.5f;
    if (d < 0.01f || d >= 2.0f * seg) return;
    h = sqrtf(seg * seg - d * d * 0.25f);
    if (h > seg * 0.35f) h = seg * 0.35f; /* a paw close in comes towards us rather than out */
    nx = -dy / d;
    ny = dx / d;
    if (nx * side + ny * 0.25f < 0.0f) { /* outwards and a little down */
        nx = -nx;
        ny = -ny;
    }
    *ex += nx * h;
    *ey += ny * h;
}

static void draw_arm(Image *dst, Image *layer, float sx, float sy, int px, int py, float side) {
    float ex, ey;
    int i;
    elbow_of(sx, sy, px + 0.5f, py + 0.5f, side, &ex, &ey);
    clear(layer);
    fill_capsule(layer, sx, sy, ex, ey, body->arm_r, coat->leg);
    fill_capsule(layer, ex, ey, px + 0.5f, py + 0.5f, body->arm_r, coat->leg);
    for (i = 0; coat->banded && i < ARM_BANDS; i++) {
        float v[4];
        if (i == 2 && body->arm_len < 9.0f) continue; /* too tight at the elbow for whole pixels */
        arm_band(i, sx, sy, ex, ey, px + 0.5f, py + 0.5f, v);
        paint_band(layer, v, coat->stripe);
    }
    fill_ellipse(layer, px + 0.5f, py + 0.5f, body->paw_r, body->paw_r * 0.94f, coat->paw);
    composite(dst, layer, coat->outline);
    put(dst, px - 1, py + 2, coat->outline);
    put(dst, px + 1, py + 2, coat->outline);
}

/* A small padlock: the app has no access to the keyboard. */
static void draw_lock(Image *dst, Image *layer, int x, int y) {
    clear(layer);
    fill_rect(layer, x + 2, y, x + 4, y, C_SILVER);
    fill_rect(layer, x + 1, y + 1, x + 1, y + 3, C_SILVER);
    fill_rect(layer, x + 5, y + 1, x + 5, y + 3, C_SILVER);
    fill_rect(layer, x, y + 4, x + 6, y + 8, C_HOT);
    fill_rect(layer, x, y + 8, x + 6, y + 8, C_HOT_S);
    fill_rect(layer, x + 3, y + 5, x + 3, y + 6, C_OUT);
    composite(dst, layer, C_OUT);
}

/* A "Z" of size n x n (n >= 4). */
static void draw_z(Image *layer, int x, int y, int n) {
    int i;
    fill_rect(layer, x, y, x + n - 1, y, C_SHINE);
    for (i = 1; i < n - 1; i++) put(layer, x + n - 1 - i, y + i, C_SHINE);
    fill_rect(layer, x, y + n - 1, x + n - 1, y + n - 1, C_SHINE);
}

/* Point the drawing code at the coat and colours of a pose. */
static void use_colors(const Pose *p) {
    coat = &COATS[p->coat];
    eye_choice = p->colors[CAT_PART_EYES];
    eye_scale = (float)p->eye_size / 100.0f;
    whisker_choice = p->colors[CAT_PART_WHISKERS];
    odd_iris[0] = p->odd_iris[0];
    odd_iris[1] = p->odd_iris[1];
    letter_choice = p->colors[CAT_PART_LETTERS];
    custom_letter = p->custom_letter;
    desk_theme = &DESKS[p->colors[CAT_PART_DESK]];
    keyboard_theme = &KEYBOARDS[p->colors[CAT_PART_KEYBOARD]];
    mouse_theme = &MICE[p->colors[CAT_PART_MOUSE]];
    pad_theme = &PADS[p->colors[CAT_PART_PAD]];
    outline_mode = p->outline;
    body = &BODIES[p->figure];
    set_picture_width(p->no_desk, p->desk_length);
    body_cut = p->no_desk && !body->sits ? DEVICE_Y1 - 1 - (p->perspective ? body->drop : 0) : 0;
}

/* ---------------------------------------------------------------- cartoon skin */

/*
 * The cartoon cat is the same scene drawn with smooth, anti-aliased shapes at
 * the final resolution. Every shape is a signed distance function; a group of
 * shapes gets one outline by drawing all of them grown by OUTLINE_W in the
 * outline colour first, then all of them in their own colours.
 */

#define OUTLINE_W 0.55f /* normal outline width (Smooth.ow is the one in use) */
#define INK 0xFF000000u /* "outline colour": resolved by the style when drawn */

typedef struct {
    uint8_t *px;
    int w, h;
    float s;              /* pixels per picture pixel */
    float ox, oy;         /* drawing offset, picture pixels */
    float clip[4];        /* x0, y0, x1, y1 in picture pixels (after the offset) */
    float alpha;          /* opacity of what is drawn */
    uint32_t ink;         /* what INK means for the part being drawn */
    int mode;             /* CAT_STYLE_CARTOON, or _SKETCH */
    int exact;            /* draw colours as given (eyes) */
    int tilted;           /* shapes lie on the desk seen in perspective */
    float ow;             /* outline width for the current outline style */
} Smooth;

typedef float (*SdfFn)(const float *k, float x, float y);

static void sm_origin(Smooth *c, float ox, float oy) {
    c->ox = ox;
    c->oy = oy;
}

static void sm_clip(Smooth *c, float x0, float y0, float x1, float y1) {
    c->clip[0] = x0 + c->ox;
    c->clip[1] = y0 + c->oy;
    c->clip[2] = x1 + c->ox;
    c->clip[3] = y1 + c->oy;
}

static void sm_noclip(Smooth *c) {
    c->clip[0] = c->clip[1] = -1e9f;
    c->clip[2] = c->clip[3] = 1e9f;
}

/* sm_raw for a shape given in the desk's own (layout) coordinates. */
static void sm_raw_tilted(Smooth *c, SdfFn f, const float *k, float bx0, float by0, float bx1, float by1,
                          float grow, uint32_t color, float opacity) {
    const float pad = grow + 2.0f / c->s, e = 0.05f;
    const int r = (int)(color >> 16) & 255, g = (int)(color >> 8) & 255, b = (int)color & 255;
    float ax, ay, bx, by, cx, cy, dx, dy;
    int x0, x1, y0, y1, x, y;
    plane_to_screen(bx0 - pad, by0 - pad, &ax, &ay);
    plane_to_screen(bx1 + pad, by0 - pad, &bx, &by);
    plane_to_screen(bx0 - pad, by1 + pad, &cx, &cy);
    plane_to_screen(bx1 + pad, by1 + pad, &dx, &dy);
    x0 = (int)floorf((fminf(ax, cx) + c->ox) * c->s) - 1;
    x1 = (int)ceilf((fmaxf(bx, dx) + c->ox) * c->s) + 1;
    y0 = (int)floorf((ay + c->oy) * c->s) - 1;
    y1 = (int)ceilf((dy + c->oy) * c->s) + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->w - 1) x1 = c->w - 1;
    if (y1 > c->h - 1) y1 = c->h - 1;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float sx = (x + 0.5f) / c->s - c->ox, sy = (y + 0.5f) / c->s - c->oy, X, Y, X2, Y2, d, gx, gy, cov;
            screen_to_plane(sx, sy, &X, &Y);
            if (X + c->ox < c->clip[0] || X + c->ox > c->clip[2] || Y + c->oy < c->clip[1] || Y + c->oy > c->clip[3])
                continue;
            d = f(k, X, Y);
            if (d - grow > pad) continue;
            /* how fast the distance grows on screen, for even anti-aliasing */
            screen_to_plane(sx + e, sy, &X2, &Y2);
            gx = (f(k, X2, Y2) - d) / e;
            screen_to_plane(sx, sy + e, &X2, &Y2);
            gy = (f(k, X2, Y2) - d) / e;
            cov = 0.5f - (d - grow) / fmaxf(sqrtf(gx * gx + gy * gy), 0.5f) * c->s;
            if (cov <= 0.0f) continue;
            if (cov > 1.0f) cov = 1.0f;
            blend(c->px + ((size_t)y * c->w + x) * 4, r, g, b, (int)(cov * c->alpha * opacity * 255.0f + 0.5f));
        }
}

/* Blend colour over every pixel of the box (local picture pixels) by coverage. */
static void sm_raw(Smooth *c, SdfFn f, const float *k, float bx0, float by0, float bx1, float by1,
                   float grow, uint32_t color, float opacity) {
    float pad = grow + 1.0f / c->s;
    int x0 = (int)floorf((bx0 - pad + c->ox) * c->s) - 1, x1 = (int)ceilf((bx1 + pad + c->ox) * c->s) + 1;
    int y0 = (int)floorf((by0 - pad + c->oy) * c->s) - 1, y1 = (int)ceilf((by1 + pad + c->oy) * c->s) + 1;
    int x, y;
    int r, g, b;
    float alpha = c->alpha * opacity;
    if (c->tilted) {
        sm_raw_tilted(c, f, k, bx0, by0, bx1, by1, grow, color, opacity);
        return;
    }
    r = (int)(color >> 16) & 255;
    g = (int)(color >> 8) & 255;
    b = (int)color & 255;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->w - 1) x1 = c->w - 1;
    if (y1 > c->h - 1) y1 = c->h - 1;
    for (y = y0; y <= y1; y++) {
        float ay = (y + 0.5f) / c->s;
        if (ay < c->clip[1] || ay > c->clip[3]) continue;
        for (x = x0; x <= x1; x++) {
            float ax = (x + 0.5f) / c->s, d, cov;
            if (ax < c->clip[0] || ax > c->clip[2]) continue;
            d = f(k, ax - c->ox, ay - c->oy) - grow;
            cov = 0.5f - d * c->s;
            if (cov <= 0.0f) continue;
            if (cov > 1.0f) cov = 1.0f;
            blend(c->px + ((size_t)y * c->w + x) * 4, r, g, b, (int)(cov * alpha * 255.0f + 0.5f));
        }
    }
}

#define C_GRAPHITE 0x3C3C46u /* sketch lines */
#define C_PAPER 0xFFFCF4u    /* what sketch colours fade towards */


/* Draw a shape in the current style: INK means outline/line, anything else a fill. */
static void sm_shape(Smooth *c, SdfFn f, const float *k, float bx0, float by0, float bx1, float by1,
                     float grow, uint32_t color) {
    if (color == INK && outline_mode == CAT_OUTLINE_NONE && grow >= 0.5f * OUTLINE_W) return;
    if (c->mode == CAT_STYLE_SKETCH && !c->exact) {
        if (color == INK) { /* a pencil goes round a few times, never quite on the same line */
            static const float wobble[3][2] = {{0.17f, -0.11f}, {-0.13f, 0.15f}, {0.04f, 0.06f}};
            float ox = c->ox, oy = c->oy, g = grow > 0.3f ? grow * 0.55f : grow * 0.8f;
            uint32_t pencil = c->ink == 0 ? 0 : C_GRAPHITE;
            int i;
            for (i = 0; i < 3; i++) {
                c->ox = ox + wobble[i][0];
                c->oy = oy + wobble[i][1];
                sm_raw(c, f, k, bx0, by0, bx1, by1, g, pencil, i == 2 ? 0.9f : 0.5f);
            }
            c->ox = ox;
            c->oy = oy;
            return;
        }
        color = color ? mix(mix(color, 0xB8B8B8u, 0.15f), C_PAPER, 0.42f) : 0;
    } else if (color == INK) {
        color = c->ink;
    }
    sm_raw(c, f, k, bx0, by0, bx1, by1, grow, color, 1.0f);
}

/* Colour of a part's outline, which follows the part's own colour with tinted
   outlines. ink 0 (Vantablack) never changes. */
static void part_colors(Smooth *c, uint32_t base, uint32_t ink) {
    c->ink = outline_mode == CAT_OUTLINE_TINTED && ink != 0 ? darker(base) : ink;
}

/* "Sticker" outlines: a white border of `radius` pixels around the whole
   picture (exact distance, computed row by row then column by column). */
static void sticker_border(Smooth *c, float radius) {
    int w = c->w, h = c->h, R = (int)ceilf(radius) + 1, x, y, dy;
    float *dist = (float *)malloc(sizeof(float) * (size_t)w * h);
    if (!dist) return;
    for (y = 0; y < h; y++) {
        const uint8_t *row = c->px + (size_t)y * w * 4;
        float *d = dist + (size_t)y * w;
        int last = -1000000;
        for (x = 0; x < w; x++) {
            if (row[x * 4 + 3] >= 128) last = x;
            d[x] = (float)(x - last);
        }
        last = 1000000;
        for (x = w - 1; x >= 0; x--) {
            if (row[x * 4 + 3] >= 128) last = x;
            if ((float)(last - x) < d[x]) d[x] = (float)(last - x);
            if (d[x] > (float)R) d[x] = (float)R;
        }
    }
    for (x = 0; x < w; x++) {
        float *col = dist + x;
        float *best = (float *)malloc(sizeof(float) * (size_t)h);
        if (!best) break;
        for (y = 0; y < h; y++) {
            float b = (float)(R * R);
            for (dy = -R; dy <= R; dy++) {
                float dh, d2;
                if (y + dy < 0 || y + dy >= h) continue;
                dh = col[(size_t)(y + dy) * w];
                d2 = dh * dh + (float)(dy * dy);
                if (d2 < b) b = d2;
            }
            best[y] = b;
        }
        for (y = 0; y < h; y++) {
            uint8_t *p = c->px + ((size_t)y * w + x) * 4;
            float cov = radius + 0.5f - sqrtf(best[y]);
            int a = p[3], wa, oa;
            if (cov <= 0.0f || a == 255) continue;
            if (cov > 1.0f) cov = 1.0f;
            wa = (int)(cov * 255.0f);
            oa = a + wa * (255 - a) / 255;
            if (oa == 0) continue;
            /* the picture stays on top of the white */
            p[0] = (uint8_t)((p[0] * a + 255 * wa * (255 - a) / 255) / oa);
            p[1] = (uint8_t)((p[1] * a + 255 * wa * (255 - a) / 255) / oa);
            p[2] = (uint8_t)((p[2] * a + 255 * wa * (255 - a) / 255) / oa);
            p[3] = (uint8_t)oa;
        }
        free(best);
    }
    free(dist);
}

static float sdf_ellipse(const float *k, float x, float y) {
    float dx = x - k[0], dy = y - k[1];
    float k0 = sqrtf((dx / k[2]) * (dx / k[2]) + (dy / k[3]) * (dy / k[3]));
    float k1 = sqrtf((dx / (k[2] * k[2])) * (dx / (k[2] * k[2])) + (dy / (k[3] * k[3])) * (dy / (k[3] * k[3])));
    if (k1 < 1e-6f) return -fminf(k[2], k[3]);
    return k0 * (k0 - 1.0f) / k1;
}

static float sdf_capsule(const float *k, float x, float y) {
    float vx = k[2] - k[0], vy = k[3] - k[1], px = x - k[0], py = y - k[1];
    float len2 = vx * vx + vy * vy, t = len2 > 0.0f ? (px * vx + py * vy) / len2 : 0.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    px -= t * vx;
    py -= t * vy;
    return sqrtf(px * px + py * py) - k[4];
}

static float sdf_rrect(const float *k, float x, float y) {
    float cx = (k[0] + k[2]) * 0.5f, cy = (k[1] + k[3]) * 0.5f;
    float qx = fabsf(x - cx) - (k[2] - k[0]) * 0.5f + k[4];
    float qy = fabsf(y - cy) - (k[3] - k[1]) * 0.5f + k[4];
    float mx = fmaxf(qx, 0.0f), my = fmaxf(qy, 0.0f);
    return sqrtf(mx * mx + my * my) + fminf(fmaxf(qx, qy), 0.0f) - k[4];
}

static float sdf_triangle(const float *k, float x, float y) {
    /* exact distance to a triangle (after Inigo Quilez) */
    float e0x = k[2] - k[0], e0y = k[3] - k[1], e1x = k[4] - k[2], e1y = k[5] - k[3];
    float e2x = k[0] - k[4], e2y = k[1] - k[5];
    float v0x = x - k[0], v0y = y - k[1], v1x = x - k[2], v1y = y - k[3], v2x = x - k[4], v2y = y - k[5];
    float t0 = fminf(fmaxf((v0x * e0x + v0y * e0y) / (e0x * e0x + e0y * e0y), 0.0f), 1.0f);
    float t1 = fminf(fmaxf((v1x * e1x + v1y * e1y) / (e1x * e1x + e1y * e1y), 0.0f), 1.0f);
    float t2 = fminf(fmaxf((v2x * e2x + v2y * e2y) / (e2x * e2x + e2y * e2y), 0.0f), 1.0f);
    float p0x = v0x - e0x * t0, p0y = v0y - e0y * t0, p1x = v1x - e1x * t1, p1y = v1y - e1y * t1;
    float p2x = v2x - e2x * t2, p2y = v2y - e2y * t2;
    float sgn = e0x * e2y - e0y * e2x > 0.0f ? 1.0f : -1.0f;
    float d0 = p0x * p0x + p0y * p0y, s0 = sgn * (v0x * e0y - v0y * e0x);
    float d1 = p1x * p1x + p1y * p1y, s1 = sgn * (v1x * e1y - v1y * e1x);
    float d2 = p2x * p2x + p2y * p2y, s2 = sgn * (v2x * e2y - v2y * e2x);
    float d = fminf(d0, fminf(d1, d2)), s = fminf(s0, fminf(s1, s2));
    return -sqrtf(d) * (s > 0.0f ? 1.0f : -1.0f);
}

static void sm_ellipse(Smooth *c, float cx, float cy, float rx, float ry, float grow, uint32_t color) {
    float k[4];
    k[0] = cx; k[1] = cy; k[2] = rx; k[3] = ry;
    sm_shape(c, sdf_ellipse, k, cx - rx, cy - ry, cx + rx, cy + ry, grow, color);
}

static void sm_capsule(Smooth *c, float ax, float ay, float bx, float by, float r, float grow, uint32_t color) {
    float k[5];
    k[0] = ax; k[1] = ay; k[2] = bx; k[3] = by; k[4] = r;
    sm_shape(c, sdf_capsule, k, fminf(ax, bx) - r, fminf(ay, by) - r, fmaxf(ax, bx) + r, fmaxf(ay, by) + r, grow,
             color);
}

static void sm_rrect(Smooth *c, float x0, float y0, float x1, float y1, float radius, float grow, uint32_t color) {
    float k[5];
    k[0] = x0; k[1] = y0; k[2] = x1; k[3] = y1;
    k[4] = fminf(radius, fminf(x1 - x0, y1 - y0) * 0.5f);
    sm_shape(c, sdf_rrect, k, x0, y0, x1, y1, grow, color);
}

static void sm_triangle(Smooth *c, float ax, float ay, float bx, float by, float cx, float cy, float grow,
                        uint32_t color) {
    float k[6];
    k[0] = ax; k[1] = ay; k[2] = bx; k[3] = by; k[4] = cx; k[5] = cy;
    sm_shape(c, sdf_triangle, k, fminf(ax, fminf(bx, cx)), fminf(ay, fminf(by, cy)), fmaxf(ax, fmaxf(bx, cx)),
             fmaxf(ay, fmaxf(by, cy)), grow, color);
}

/* A smooth line through three points. */
static void sm_curve(Smooth *c, float x0, float y0, float x1, float y1, float x2, float y2, float r, uint32_t color) {
    int i;
    float px = x0, py = y0;
    for (i = 1; i <= 8; i++) {
        float t = i / 8.0f, u = 1.0f - t;
        float x = u * u * x0 + 2 * u * t * x1 + t * t * x2, y = u * u * y0 + 2 * u * t * y1 + t * t * y2;
        sm_capsule(c, px, py, x, y, r, 0.0f, color);
        px = x;
        py = y;
    }
}

/* ---- cartoon parts (same coordinates as the pixel skin) */

/* Point at t (0..n-1) on a Catmull-Rom spline through n points. */

/* Coat line colours equal to the outline colour follow the style's ink. */
static uint32_t ink_or(uint32_t color) { return color == C_OUT ? INK : color; }

/* A stripe across a leg, the tail or the side of the body. */
static void toon_band(Smooth *c, const float *v, float r) {
    sm_capsule(c, v[0], v[1], v[2], v[3], r, 0.0f, coat->stripe);
}

static void toon_tail(Smooth *c, int sway) {
    float pts[4][2];
    int pass, i;
    const int steps = 36;
    for (i = 0; i < 4; i++) {
        pts[i][0] = body->tail[i][0];
        pts[i][1] = body->tail[i][1];
    }
    pts[2][0] += sway * 0.5f;
    pts[3][0] += sway;
    for (pass = 0; pass < 2; pass++) {
        float g = pass ? 0.0f : c->ow, px, py;
        spline((const float (*)[2])pts, 4, 0.0f, &px, &py);
        for (i = 1; i <= steps; i++) {
            float x, y;
            spline((const float (*)[2])pts, 4, 3.0f * (float)i / (float)steps, &x, &y);
            sm_capsule(c, px, py, x, y, tail_radius((float)i / (float)steps), g,
                       !pass ? INK : body->fluffy && i > 28 ? coat->tail_tip : coat->tail);
            px = x;
            py = y;
        }
        if (!body->fluffy)
            sm_ellipse(c, pts[3][0], pts[3][1], body->tail_r + 0.3f, body->tail_r + 0.3f, g, pass ? coat->tail_tip : INK);
    }
    for (i = 0; coat->banded && i < TAIL_RINGS; i++) {
        float v[4];
        tail_ring((const float (*)[2])pts, i, v);
        toon_band(c, v, 0.55f);
    }
}

/* A coat patch: an ellipse kept inside another one (the head or the body). */
static float sdf_patch(const float *k, float x, float y) {
    return fmaxf(sdf_ellipse(k, x, y), sdf_ellipse(k + 4, x, y));
}

static void sm_patch(Smooth *c, float cx, float cy, float rx, float ry, float hx, float hy, float hrx, float hry,
                     uint32_t color) {
    float k[8];
    k[0] = cx; k[1] = cy; k[2] = rx; k[3] = ry;
    k[4] = hx; k[5] = hy; k[6] = hrx; k[7] = hry;
    sm_shape(c, sdf_patch, k, cx - rx, cy - ry, cx + rx, cy + ry, 0.0f, color);
}

/* The smooth styles' tufts of a fluffy cat, with soft tips. */
static void toon_tufts(Smooth *c, const Tuft *t, int count, float grow, uint32_t color) {
    int i;
    float v[6];
    for (i = 0; i < count; i++) {
        tuft_corners(&t[i], v);
        sm_triangle(c, v[0], v[1], v[2], v[3], v[4], v[5], grow + 0.4f, color);
        sm_triangle(c, 80.0f - v[0], v[1], 80.0f - v[2], v[3], 80.0f - v[4], v[5], grow + 0.4f, color);
    }
}

static void toon_body(Smooth *c) {
    const BodyType *b = body;
    int pass, i;
    if (body_cut) sm_clip(c, -1000.0f, -1000.0f, 1000.0f, (float)body_cut);
    for (pass = 0; pass < 2; pass++) {
        float g = pass ? 0.0f : c->ow;
        uint32_t col = pass ? coat->fur : INK;
        sm_ellipse(c, 40.0f, b->by, b->brx, b->bry, g, col);
        if (b->hips > 0.0f) {
            sm_ellipse(c, 40.0f - b->hips_dx, b->by + b->hips_dy, b->hips, b->hips * 0.85f, g, col);
            sm_ellipse(c, 40.0f + b->hips_dx, b->by + b->hips_dy, b->hips, b->hips * 0.85f, g, col);
        }
    }
    if (coat->patch_a)
        sm_patch(c, 40.0f + 0.71f * b->brx, b->by - 0.25f * b->bry, 0.43f * b->brx, 0.42f * b->bry, 40.0f, b->by,
                 b->brx, b->bry, coat->patch_a);
    for (i = 0; coat->banded && i < BODY_BANDS; i++) {
        float v[4];
        body_band(i, v);
        toon_band(c, v, 0.5f);
        v[0] = 80.0f - v[0];
        v[2] = 80.0f - v[2];
        toon_band(c, v, 0.5f);
    }
    sm_ellipse(c, 40.0f, b->chest[0], b->chest[1], b->chest[2], 0.0f, coat->chest);
    if (b->fluffy) {
        toon_tufts(c, COLLAR, COLLAR_TUFTS, c->ow, INK);
        toon_tufts(c, COLLAR, COLLAR_TUFTS, 0.0f, coat->chest);
    }
    sm_noclip(c);
}

static void toon_eye(Smooth *c, float x, float y, int state, uint32_t iris, float f) {
    const float line = f < 0.8f ? 0.26f : 0.32f;
    f *= eye_scale;
    c->exact = 1;
    if (state == EYES_OPEN) {
        sm_ellipse(c, x, y, 2.1f * f, 2.6f * f, 0.0f, iris ? iris : C_EYE);
        if (iris) sm_ellipse(c, x, y + 0.1f * f, 1.1f * f, 2.0f * f, 0.0f, C_EYE);
        sm_ellipse(c, x - 0.7f * f, y - 0.9f * f, 0.8f * f, 0.8f * f, 0.0f, C_SHINE);
        sm_ellipse(c, x + 0.7f * f, y + 0.9f * f, 0.38f * f, 0.38f * f, 0.0f, C_SHINE);
    } else if (state == EYES_BLINK) {
        sm_curve(c, x - 2.0f * f, y + 0.5f * f, x, y + 1.1f * f, x + 2.0f * f, y + 0.5f * f, line, C_EYE);
    } else if (state == EYES_HAPPY) {
        sm_curve(c, x - 1.9f * f, y + 1.0f * f, x, y - 1.2f * f, x + 1.9f * f, y + 1.0f * f, line + 0.04f, C_EYE);
    } else {
        sm_curve(c, x - 1.9f * f, y + 0.2f * f, x, y + 2.0f * f, x + 1.9f * f, y + 0.2f * f, line, C_EYE);
    }
    c->exact = 0;
}

/* Face coordinates: designed around the classic head (centre 40, 17), scaled
   to the figure's head. */
static float fx(float x) { return 40.0f + (x - 40.0f) * body->face; }
static float fy(float y) { return body->hy + (y - 17.0f) * body->face; }

/* A triangle drawn a little smaller and with rounded corners (inner ears). */
static void sm_round_triangle(Smooth *c, const float *t, float mirror, float grow, uint32_t color) {
    float cx = (t[0] + t[2] + t[4]) / 3.0f, cy = (t[1] + t[3] + t[5]) / 3.0f, v[6];
    int i;
    for (i = 0; i < 3; i++) {
        v[i * 2] = cx + (t[i * 2] - cx) * 0.9f;
        v[i * 2 + 1] = cy + (t[i * 2 + 1] - cy) * 0.9f;
        if (mirror) v[i * 2] = 80.0f - v[i * 2];
    }
    sm_triangle(c, v[0], v[1], v[2], v[3], v[4], v[5], grow, color);
}

/* An ear: its outer edge runs from the tip along the tangent to the head, so
   that it goes over into the cheek without a corner. */
static void toon_ear(Smooth *c, int mirror, float grow, uint32_t color) {
    const float r = body->fluffy ? 1.1f : 0.6f, *e = body->ear; /* r: how round the tip is */
    const float rx = body->hrx - r, ry = body->hry - r;
    const float mx = (e[0] + e[2] + e[4]) / 3.0f, my = (e[1] + e[3] + e[5]) / 3.0f;
    const float tx = mx + (e[2] - mx) * 0.9f, ty = my + (e[3] - my) * 0.9f;
    const float ix = mx + (e[4] - mx) * 0.9f, iy = my + (e[5] - my) * 0.9f;
    /* the tangent point, on a head squeezed into a unit circle */
    const float u = (tx - 40.0f) / rx, v = (ty - body->hy) / ry, d2 = u * u + v * v;
    const float q = sqrtf(fmaxf(d2 - 1.0f, 0.0f));
    const float ox = 40.0f + rx * (u + v * q) / d2, oy = body->hy + ry * (v - u * q) / d2;
    if (mirror) sm_triangle(c, 80.0f - tx, ty, 80.0f - ox, oy, 80.0f - ix, iy, grow + r, color);
    else sm_triangle(c, tx, ty, ox, oy, ix, iy, grow + r, color);
}

static void toon_head(Smooth *c, int eyes, int look_x, int look_y, int smile) {
    const BodyType *b = body;
    const float f = b->face, edge = 40.0f - b->hrx;
    int pass, i;
    for (pass = 0; pass < 2; pass++) {
        float g = pass ? 0.0f : c->ow;
        toon_ear(c, 0, g, pass ? coat->ear_l : INK);
        toon_ear(c, 1, g, pass ? coat->ear_r : INK);
        if (b->fluffy) {
            toon_tufts(c, CHEEKS, CHEEK_TUFTS, g, pass ? coat->fur : INK);
            toon_tufts(c, CROWN, CROWN_TUFTS, g, pass ? coat->fur : INK);
        }
        sm_ellipse(c, 40.0f, b->hy, b->hrx, b->hry, g, pass ? coat->fur : INK);
    }
    if (coat->patch_a) {
        sm_patch(c, 40.0f - 0.6f * b->hrx, b->hy - 0.69f * b->hry, 0.57f * b->hrx, 0.6f * b->hry, 40.0f, b->hy, b->hrx,
                 b->hry, coat->patch_a);
        sm_patch(c, 40.0f + 0.73f * b->hrx, b->hy - 0.78f * b->hry, 0.43f * b->hrx, 0.47f * b->hry, 40.0f, b->hy,
                 b->hrx, b->hry, coat->patch_b);
    }
    sm_round_triangle(c, b->inner, 0, 0.35f, coat->inner_ear);
    sm_round_triangle(c, b->inner, 1, 0.35f, coat->inner_ear);
    if (b->fluffy) toon_tufts(c, EARS, EAR_TUFTS, -0.2f, coat->chest);

    if (coat->stripe) {
        sm_capsule(c, fx(40.0f), fy(6.9f), fx(40.0f), fy(9.4f), 0.55f * f, 0.0f, coat->stripe);
        sm_capsule(c, fx(36.2f), fy(7.9f), fx(36.6f), fy(9.7f), 0.45f * f, 0.0f, coat->stripe);
        sm_capsule(c, fx(43.8f), fy(7.9f), fx(43.4f), fy(9.7f), 0.45f * f, 0.0f, coat->stripe);
        for (i = -1; coat->banded && i <= 1; i += 2) { /* a second row of dashes, and a line from the corner of the eye */
            const float m = 0.4f * f;
            sm_capsule(c, fx(40.0f + i * 2.0f), fy(11.0f), fx(40.0f + i * 1.8f), fy(12.7f), m, 0.0f, coat->stripe);
            sm_capsule(c, fx(40.0f + i * 5.7f), fy(10.4f), fx(40.0f + i * 5.2f), fy(12.0f), m, 0.0f, coat->stripe);
            sm_capsule(c, fx(40.0f + i * 10.3f), fy(15.8f), fx(40.0f + i * 12.4f), fy(15.0f), m, 0.0f, coat->stripe);
        }
        if (!b->small_face) { /* cheek stripes sit at the edge of the head */
            sm_capsule(c, edge + 0.7f, fy(16.4f), edge + 2.8f, fy(16.6f), 0.4f, 0.0f, coat->stripe);
            sm_capsule(c, edge + 0.9f, fy(18.5f), edge + 2.1f, fy(18.6f), 0.35f, 0.0f, coat->stripe);
            sm_capsule(c, 80.0f - edge - 0.7f, fy(16.4f), 80.0f - edge - 2.8f, fy(16.6f), 0.4f, 0.0f, coat->stripe);
            sm_capsule(c, 80.0f - edge - 0.9f, fy(18.5f), 80.0f - edge - 2.1f, fy(18.6f), 0.35f, 0.0f, coat->stripe);
        }
    }

    sm_ellipse(c, fx(37.7f), fy(22.9f), 3.0f * f, 2.5f * f, 0.0f, coat->muzzle);
    sm_ellipse(c, fx(42.3f), fy(22.9f), 3.0f * f, 2.5f * f, 0.0f, coat->muzzle);
    sm_ellipse(c, fx(40.0f), fy(24.0f), 2.4f * f, 1.9f * f, 0.0f, coat->muzzle);

    c->alpha = smile ? 0.9f : 0.55f;
    sm_ellipse(c, b->small_face ? fx(31.0f) : edge + 4.8f, fy(21.3f), (smile ? 2.2f : 1.7f) * f, 1.0f * f, 0.0f,
               coat->blush);
    sm_ellipse(c, b->small_face ? fx(49.0f) : 80.0f - edge - 4.8f, fy(21.3f), (smile ? 2.2f : 1.7f) * f, 1.0f * f, 0.0f,
               coat->blush);
    c->alpha = 1.0f;

    sm_triangle(c, fx(38.6f), fy(20.1f), fx(41.4f), fy(20.1f), fx(40.0f), fy(21.4f), 0.55f * f, INK);
    sm_triangle(c, fx(38.6f), fy(20.1f), fx(41.4f), fy(20.1f), fx(40.0f), fy(21.4f), 0.3f * f, coat->nose);

    if (smile) { /* open, happy mouth */
        sm_clip(c, 0.0f, fy(22.0f), (float)W, fy(40.0f));
        sm_ellipse(c, 40.0f, fy(22.0f), 2.6f * f, 2.5f * f, 0.3f * f, INK);
        sm_ellipse(c, 40.0f, fy(22.0f), 2.6f * f, 2.5f * f, 0.0f, C_EYE);
        sm_ellipse(c, 40.0f, fy(24.0f), 1.6f * f, 1.0f * f, 0.0f, C_PINK);
        sm_noclip(c);
        sm_capsule(c, fx(37.4f), fy(22.0f), fx(42.6f), fy(22.0f), 0.28f * f, 0.0f, INK);
    } else { /* :3 */
        const float r = f < 0.8f ? 0.2f : 0.24f;
        sm_capsule(c, 40.0f, fy(21.5f), 40.0f, fy(22.5f), r, 0.0f, ink_or(coat->mouth));
        sm_curve(c, 40.0f, fy(22.5f), fx(39.3f), fy(23.6f), fx(38.0f), fy(22.8f), r, ink_or(coat->mouth));
        sm_curve(c, 40.0f, fy(22.5f), fx(40.7f), fy(23.6f), fx(42.0f), fy(22.8f), r, ink_or(coat->mouth));
    }

    {
        const float ey = 16.5f;
        toon_eye(c, fx(33.0f) + look_x * 0.8f * f, fy(ey) + look_y * 0.8f * f, eyes, eye_iris(0), f);
        toon_eye(c, fx(47.0f) + look_x * 0.8f * f, fy(ey) + look_y * 0.8f * f, eyes, eye_iris(1), f);
    }

    if (!whiskers_shown()) return;
    {
        const float tip = b->small_face ? fx(26.0f) : edge - 2.8f;
        sm_capsule(c, fx(34.0f), fy(23.2f), tip, fy(22.0f), 0.18f, 0.0f, ink_or(whisker_color()));
        sm_capsule(c, fx(34.0f), fy(24.3f), tip, fy(26.3f), 0.18f, 0.0f, ink_or(whisker_color()));
        sm_capsule(c, fx(46.0f), fy(23.2f), 80.0f - tip, fy(22.0f), 0.18f, 0.0f, ink_or(whisker_color()));
        sm_capsule(c, fx(46.0f), fy(24.3f), 80.0f - tip, fy(26.3f), 0.18f, 0.0f, ink_or(whisker_color()));
    }
}

static void toon_desk(Smooth *c, const Layout *L) {
    float x0 = L->desk_x0 - 0.4f, x1 = L->desk_x1 + 1.4f;
    int i, a, b, y;
    sm_rrect(c, x0, 33.6f, x1, 59.4f, 1.6f, c->ow, INK);
    sm_rrect(c, x0, 33.6f, x1, 59.4f, 1.6f, 0.0f, C_DESK);
    sm_clip(c, x0, 51.0f, x1, 52.0f);
    sm_rrect(c, x0, 33.6f, x1, 59.4f, 1.6f, 0.0f, C_DESK_L);
    sm_clip(c, x0, 52.0f, x1, 61.0f);
    sm_rrect(c, x0, 33.6f, x1, 59.4f, 1.6f, 0.0f, C_DESK_D);
    sm_noclip(c);
    for (i = 0; i < GRAIN_COUNT; i++)
        if (desk_grain(L, i, &a, &b, &y))
            sm_capsule(c, a + 0.5f, y + 0.5f, b + 0.5f, y + 0.5f, 0.22f, 0.0f, C_GRAIN);
}

static void toon_tilted_desk(Smooth *c, const Layout *L) {
    const float x0 = L->desk_x0 - 0.4f, x1 = L->desk_x1 + 1.4f;
    int i, a, b, y;
    c->tilted = 1;
    sm_rrect(c, x0, PLANE_Y0, x1, PLANE_Y1 + 0.5f, 0.6f, c->ow, INK);
    c->tilted = 0;
    sm_rrect(c, x0, 51.0f, x1, 59.4f, 1.0f, c->ow, INK);
    c->tilted = 1;
    sm_rrect(c, x0, PLANE_Y0, x1, PLANE_Y1 + 0.5f, 0.6f, 0.0f, C_DESK);
    c->tilted = 0;
    sm_rrect(c, x0, 51.0f, x1, 59.4f, 1.0f, 0.0f, C_DESK_D);
    sm_rrect(c, x0, 51.0f, x1, 52.0f, 0.5f, 0.0f, C_DESK_L);
    for (i = 0; i < GRAIN_COUNT; i++)
        if (desk_grain(L, i, &a, &b, &y))
            sm_capsule(c, a + 0.5f, y + 0.5f, b + 0.5f, y + 0.5f, 0.22f, 0.0f, C_GRAIN);
}

/* The near side of a keyboard seen in perspective: it has some thickness. */
static void toon_keyboard_edge(Smooth *c, const Layout *L) {
    float x0, x1, y, unused;
    plane_to_screen(L->keyboard.x0 + 0.6f, L->keyboard.y1 - 0.6f, &x0, &y);
    plane_to_screen(L->keyboard.x1 + 0.4f, L->keyboard.y1 - 0.6f, &x1, &unused);
    sm_rrect(c, x0, y - 1.5f, x1, y + 1.4f, 0.7f, c->ow, INK);
    sm_rrect(c, x0, y - 1.5f, x1, y + 1.4f, 0.7f, 0.0f, darker(C_CASE));
}

static void toon_keyboard(Smooth *c, const Layout *L, const uint32_t *lit) {
    int i, n = L->full ? full_count : simple_count;
    float x0 = L->keyboard.x0 + 0.6f, y0 = L->keyboard.y0 + 0.6f;
    float x1 = L->keyboard.x1 + 0.4f, y1 = L->keyboard.y1 + 0.4f;
    sm_rrect(c, x0, y0, x1, y1, 1.3f, c->ow, INK);
    sm_rrect(c, x0, y0, x1, y1, 1.3f, 0.0f, C_CASE);
    for (i = 0; i < n; i++) {
        const Key *k = layout_key(L, i);
        Rect r = key_rect(L, k);
        int hot = (lit[i >> 5] >> (i & 31)) & 1;
        float kx0 = r.x0 + 0.08f, kx1 = r.x1 + 0.92f, ky0 = r.y0 + 0.05f, ky1 = r.y1 + 0.95f;
        if (r.y1 > r.y0) {
            sm_rrect(c, kx0, ky0, kx1, ky1, 0.45f, 0.0f, hot ? C_HOT_S : C_KEY_S);
            sm_rrect(c, kx0 + 0.1f, ky0, kx1 - 0.1f, ky1 - 0.7f, 0.4f, 0.0f, hot ? C_HOT : C_KEY);
        } else {
            sm_rrect(c, kx0, ky0, kx1, ky1, 0.35f, 0.0f,
                     k->half == 1 ? (hot ? C_HOT_S : C_KEY_S) : (hot ? C_HOT : C_KEY));
        }
    }
}

static void toon_pad(Smooth *c, const Layout *L) {
    float x0 = L->pad.x0 + 0.6f, y0 = L->pad.y0 + 0.6f, x1 = L->pad.x1 + 0.4f, y1 = L->pad.y1 + 0.4f;
    part_colors(c, C_PAD, C_OUT);
    sm_rrect(c, x0, y0, x1, y1, 1.5f, c->ow, INK);
    sm_rrect(c, x0, y0, x1, y1, 1.5f, 0.0f, C_PAD);
    sm_clip(c, 0.0f, y0, (float)W, y0 + 1.2f);
    sm_rrect(c, x0, y0, x1, y1, 1.5f, 0.0f, C_PAD_L);
    sm_noclip(c);
}

/* The mouse in perspective: a hump, highest under the palm, whose long buttons
   slope towards us. */
static void mouse_hump(Smooth *c, float x, float y, float grow, uint32_t color) {
    sm_ellipse(c, x, y - 4.2f, 3.9f, 3.9f, grow, color);
    sm_rrect(c, x - 4.2f, y - 5.2f, x + 4.2f, y, 2.4f, grow, color);
}

static void toon_tilted_mouse(Smooth *c, const Pose *p) {
    const float x = p->mouse_x + 0.5f, y = p->mouse_y + 1.0f; /* the middle of its near edge */
    const float roll = p->wheel == 2 ? 0.4f : 0.0f;
    const uint32_t wheel = (p->wheel || (p->buttons & (1 << CAT_BUTTON_MIDDLE))) ? C_HOT : C_WHEEL;
    const float far = (float)(W + H);
    int i;
    { /* its shadow on the desk */
        const float alpha = c->alpha;
        c->alpha = alpha * 0.25f;
        c->exact = 1;
        sm_ellipse(c, x + 0.6f, y - 0.4f, 5.2f, 1.7f, 0.0f, 0x000000u);
        c->exact = 0;
        c->alpha = alpha;
    }
    part_colors(c, C_MOUSE, C_OUT);
    mouse_hump(c, x, y, c->ow, INK);
    mouse_hump(c, x, y, 0.0f, C_MOUSE_S); /* the sides, in the shade */
    sm_ellipse(c, x, y - 4.4f, 3.6f, 3.6f, 0.0f, C_MOUSE);
    sm_rrect(c, x - 3.9f, y - 5.4f, x + 3.9f, y - 0.9f, 2.2f, 0.0f, C_MOUSE);
    for (i = 0; i < 2; i++) { /* the cat's left button is on our right */
        if (!(p->buttons & (1 << (i ? CAT_BUTTON_RIGHT : CAT_BUTTON_LEFT)))) continue;
        sm_clip(c, i ? -far : x, y - 4.9f, i ? x : far, far);
        sm_rrect(c, x - 3.9f, y - 7.0f, x + 3.9f, y - 0.9f, 2.2f, 0.0f, C_HOT);
        sm_noclip(c);
    }
    sm_ellipse(c, x - 1.1f, y - 6.6f, 1.2f, 0.5f, 0.0f, mix(C_MOUSE, 0xFFFFFFu, 0.45f)); /* shine on its back */
    sm_curve(c, x - 4.0f, y - 4.4f, x, y - 5.6f, x + 4.0f, y - 4.4f, 0.2f, INK);
    sm_capsule(c, x, y - 5.0f, x, y - 0.9f, 0.2f, 0.0f, INK);
    sm_rrect(c, x - 0.75f, y - 3.7f + roll, x + 0.75f, y - 1.9f + roll, 0.7f, 0.18f, INK);
    sm_rrect(c, x - 0.6f, y - 3.6f + roll, x + 0.6f, y - 2.0f + roll, 0.6f, 0.0f, wheel);
}

static void toon_mouse(Smooth *c, const Layout *L, const Pose *p) {
    float mx = (float)p->mouse_x, my = (float)p->mouse_y;
    float x0 = mx - 2.9f, x1 = mx + 3.9f, y0 = my - 3.9f, y1 = my + 5.9f;
    uint32_t wheel = (p->wheel || (p->buttons & (1 << CAT_BUTTON_MIDDLE))) ? C_HOT : C_WHEEL;

    if (!p->no_pad) toon_pad(c, L);

    part_colors(c, C_MOUSE, C_OUT);
    sm_rrect(c, x0, y0, x1, y1, 3.3f, c->ow, INK);
    sm_rrect(c, x0, y0, x1, y1, 3.3f, 0.0f, C_MOUSE);
    sm_clip(c, 0.0f, my + 5.0f, (float)W, 80.0f);
    sm_rrect(c, x0, y0, x1, y1, 3.3f, 0.0f, C_MOUSE_S);
    /* the mouse faces the cat, so the cat's left button is on our right */
    if (p->buttons & (1 << CAT_BUTTON_LEFT)) {
        sm_clip(c, mx + 0.5f, my - 0.5f, (float)W, 80.0f);
        sm_rrect(c, x0, y0, x1, y1, 3.3f, 0.0f, C_HOT);
    }
    if (p->buttons & (1 << CAT_BUTTON_RIGHT)) {
        sm_clip(c, 0.0f, my - 0.5f, mx + 0.5f, 80.0f);
        sm_rrect(c, x0, y0, x1, y1, 3.3f, 0.0f, C_HOT);
    }
    sm_clip(c, x0 + 0.3f, 0.0f, x1 - 0.3f, 80.0f);
    sm_capsule(c, x0, my - 0.5f, x1, my - 0.5f, 0.22f, 0.0f, INK);
    sm_noclip(c);
    sm_capsule(c, mx + 0.5f, my - 0.5f, mx + 0.5f, my + 5.7f, 0.2f, 0.0f, INK);
    sm_rrect(c, mx + 0.1f, my + 2.9f + (p->wheel == 2 ? 0.5f : 0.0f), mx + 0.9f,
             my + 4.4f + (p->wheel == 2 ? 0.5f : 0.0f), 0.35f, 0.0f, wheel);
}

static void toon_arm(Smooth *c, float sx, float sy, int px, int py, float side) {
    const float x = px + 0.5f, y = py + 0.5f, ar = body->arm_r, pr = body->paw_r, k = pr / 3.2f;
    const uint32_t toes = coat->paw == coat->leg ? ink_or(coat->whisker) : INK;
    float ex, ey;
    int i;
    elbow_of(sx, sy, x, y, side, &ex, &ey);
    sm_capsule(c, sx, sy, ex, ey, ar, c->ow, INK);
    sm_capsule(c, ex, ey, x, y, ar, c->ow, INK);
    sm_ellipse(c, x, y, pr, pr * 0.94f, c->ow, INK);
    sm_capsule(c, sx, sy, ex, ey, ar, 0.0f, coat->leg);
    sm_capsule(c, ex, ey, x, y, ar, 0.0f, coat->leg);
    for (i = 0; coat->banded && i < ARM_BANDS; i++) {
        float v[4];
        arm_band(i, sx, sy, ex, ey, x, y, v);
        toon_band(c, v, 0.42f);
    }
    sm_ellipse(c, x, y, pr, pr * 0.94f, 0.0f, coat->paw);
    sm_capsule(c, x - 0.95f * k, y + 1.4f * k, x - 1.05f * k, y + 2.6f * k, 0.18f, 0.0f, toes);
    sm_capsule(c, x + 0.95f * k, y + 1.4f * k, x + 1.05f * k, y + 2.6f * k, 0.18f, 0.0f, toes);
}

static void toon_lock(Smooth *c, float x, float y) {
    sm_curve(c, x + 1.6f, y + 5.0f, x + 3.5f, y - 2.0f, x + 5.4f, y + 5.0f, 0.6f + OUTLINE_W, INK);
    sm_curve(c, x + 1.6f, y + 5.0f, x + 3.5f, y - 2.0f, x + 5.4f, y + 5.0f, 0.6f, C_SILVER);
    sm_rrect(c, x, y + 4.0f, x + 7.0f, y + 9.0f, 1.0f, OUTLINE_W, INK);
    sm_rrect(c, x, y + 4.0f, x + 7.0f, y + 9.0f, 1.0f, 0.0f, C_HOT);
    sm_ellipse(c, x + 3.5f, y + 5.9f, 0.75f, 0.75f, 0.0f, INK);
    sm_capsule(c, x + 3.5f, y + 5.9f, x + 3.5f, y + 7.6f, 0.32f, 0.0f, INK);
}

static void toon_z(Smooth *c, float x, float y, float n) {
    int pass;
    for (pass = 0; pass < 2; pass++) {
        float r = pass ? 0.38f : 0.38f + OUTLINE_W;
        uint32_t col = pass ? C_SHINE : INK;
        sm_capsule(c, x, y, x + n, y, r, 0.0f, col);
        sm_capsule(c, x + n, y, x, y + n, r, 0.0f, col);
        sm_capsule(c, x, y + n, x + n, y + n, r, 0.0f, col);
    }
}

/* The 3x5 font drawn as round strokes: every lit cell joins its lit neighbours. */
static int glyph_cell(const char *rows, int w, int cx, int cy) {
    return cx >= 0 && cx < w && cy >= 0 && cy < 5 && rows[cy * w + cx] == '#';
}

static void toon_text(Smooth *c, float x, float y, const char *text, uint32_t color, float r, float k) {
    uint32_t cp;
    while ((cp = utf8_next(&text))) {
        int w, cx, cy;
        const char *rows = glyph(cp, &w);
        if (!rows) continue;
        for (cy = 0; cy < 5; cy++)
            for (cx = 0; cx < w; cx++) {
                float px = x + (cx + 0.5f) * k, py = y + (cy + 0.5f) * k;
                if (!glyph_cell(rows, w, cx, cy)) continue;
                sm_capsule(c, px, py, px, py, r, 0.0f, color);
                if (glyph_cell(rows, w, cx + 1, cy)) sm_capsule(c, px, py, px + k, py, r, 0.0f, color);
                if (glyph_cell(rows, w, cx, cy + 1)) sm_capsule(c, px, py, px, py + k, r, 0.0f, color);
                if (glyph_cell(rows, w, cx + 1, cy + 1) && !glyph_cell(rows, w, cx + 1, cy) && !glyph_cell(rows, w, cx, cy + 1))
                    sm_capsule(c, px, py, px + k, py + k, r, 0.0f, color);
                if (glyph_cell(rows, w, cx - 1, cy + 1) && !glyph_cell(rows, w, cx - 1, cy) && !glyph_cell(rows, w, cx, cy + 1))
                    sm_capsule(c, px, py, px - k, py + k, r, 0.0f, color);
            }
        x += (float)(w + 1) * k;
    }
}

/* Put a layer on the picture with an opacity, within a box of picture pixels. */
static void put_layer(Smooth *c, const uint8_t *layer, float x0, float y0, float x1, float y1, int alpha) {
    int bx0 = (int)(x0 * c->s), by0 = (int)(y0 * c->s), bx1 = (int)(x1 * c->s) + 1, by1 = (int)(y1 * c->s) + 1, x, y;
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 > c->w) bx1 = c->w;
    if (by1 > c->h) by1 = c->h;
    for (y = by0; y < by1; y++)
        for (x = bx0; x < bx1; x++) {
            const uint8_t *q = layer + ((size_t)y * c->w + x) * 4;
            if (q[3]) blend(c->px + ((size_t)y * c->w + x) * 4, q[0], q[1], q[2], q[3] * alpha / 255);
        }
}

/* Flying letters: round white strokes with an outline, faded by the pose. */
static void toon_floaters(Smooth *c, const Pose *p) {
    size_t bytes = (size_t)c->w * c->h * 4;
    uint8_t *layer = (uint8_t *)malloc(bytes);
    int i;
    if (!layer) return;
    for (i = 0; i < p->bubble_count; i++) {
        const PoseBubble *b = &p->bubbles[i];
        const float k = (float)p->letters;
        float tw = (float)text_width(b->label) * k, x = b->x - tw * 0.5f, y = b->y4 / 4.0f;
        Smooth L = *c;
        memset(layer, 0, bytes);
        L.px = layer;
        L.alpha = 1.0f;
        if (letter_color() && luma(letter_color()) <= 0.5f) { /* dark letters get a light outline */
            L.exact = 1;
            toon_text(&L, x, y, b->label, C_WHITE, 0.48f * k + c->ow, k);
        } else {
            toon_text(&L, x, y, b->label, INK, 0.48f * k + c->ow, k);
        }
        L.exact = letter_color() != 0;
        toon_text(&L, x, y, b->label, letter_color() ? letter_color() : C_SHINE, 0.48f * k, k);
        put_layer(c, layer, x - 3.0f, y - 3.0f, x + tw + 3.0f, y + 5.0f * k + 3.0f, b->alpha * 255 / 8);
    }
    free(layer);
}

static void toon_bubbles(Smooth *c, const Pose *p, int right) {
    size_t bytes = (size_t)c->w * c->h * 4;
    uint8_t *layer = (uint8_t *)malloc(bytes);
    int i;
    if (!layer) return;
    for (i = p->bubble_count - 1; i >= 0; i--) {
        const PoseBubble *b = &p->bubbles[i];
        const float k = (float)p->letters;
        int pad, x0, y0, x1, y1;
        Smooth L = *c;
        int bx0, by0, bx1, by1, x, y;
        cloud_box(b->label, p->letters, right, b->pop, &pad, &x0, &y0, &x1, &y1);
        if (x0 < 1) break;
        memset(layer, 0, bytes);
        L.px = layer;
        L.alpha = 1.0f;
        sm_rrect(&L, x0 + 0.1f, y0 + 0.1f, x1 + 0.9f, y1 + 0.9f, 1.2f + 0.4f * k, OUTLINE_W, INK);
        sm_rrect(&L, x0 + 0.1f, y0 + 0.1f, x1 + 0.9f, y1 + 0.9f, 1.2f + 0.4f * k, 0.0f, cloud_fill());
        L.exact = letter_color() != 0; /* chosen colours stay as they are in every style */
        toon_text(&L, (float)(x0 + pad), (float)(y0 + pad), b->label, letter_color() ? letter_color() : INK, 0.48f * k, k);
        /* put the bubble on the picture with its fade */
        bx0 = (int)((x0 - 1) * c->s); by0 = (int)((y0 - 1) * c->s);
        bx1 = (int)((x1 + 2) * c->s); by1 = (int)((y1 + 2) * c->s);
        if (bx0 < 0) bx0 = 0;
        if (by0 < 0) by0 = 0;
        if (bx1 > c->w) bx1 = c->w;
        if (by1 > c->h) by1 = c->h;
        for (y = by0; y < by1; y++)
            for (x = bx0; x < bx1; x++) {
                const uint8_t *q = layer + ((size_t)y * c->w + x) * 4;
                if (q[3]) blend(c->px + ((size_t)y * c->w + x) * 4, q[0], q[1], q[2], q[3] * b->alpha / 8);
            }
        right = x0 - 3;
    }
    free(layer);
}

static void render_cartoon(const Pose *p, Smooth *c) {
    Layout L = make_layout(p->left_handed, p->full, p->figure, p->desk_length, p->rest, p->perspective);
    int i;
    apply_lean(&L, p->lean);
    use_colors(p);
    memset(c->px, 0, (size_t)c->w * c->h * 4);
    c->alpha = 1.0f;
    c->ow = outline_mode == CAT_OUTLINE_THIN ? 0.3f : outline_mode == CAT_OUTLINE_THICK ? 1.0f : OUTLINE_W;
    sm_noclip(c);

    if (body->sits && !p->no_desk) {
        sm_origin(c, (float)SX, (float)TOP);
        part_colors(c, C_DESK, C_OUT);
        if (p->perspective) toon_tilted_desk(c, &L);
        else toon_desk(c, &L);
    }
    sm_origin(c, (float)(L.cat_ox + SX), (float)(L.cat_oy + TOP));
    part_colors(c, coat->fur, coat->outline);
    toon_tail(c, p->tail);
    toon_body(c);
    toon_head(c, p->eyes, p->look_x, p->look_y, p->smile);

    sm_origin(c, (float)SX, (float)TOP);
    if (!body->sits && !p->no_desk) {
        part_colors(c, C_DESK, C_OUT);
        if (p->perspective) toon_tilted_desk(c, &L);
        else toon_desk(c, &L);
    }
    part_colors(c, C_CASE, C_OUT);
    if (p->perspective) {
        toon_keyboard_edge(c, &L);
        c->tilted = 1;
        toon_keyboard(c, &L, p->keys);
        if (!p->no_pad) toon_pad(c, &L);
        c->tilted = 0;
        toon_tilted_mouse(c, p);
    } else {
        toon_keyboard(c, &L, p->keys);
        toon_mouse(c, &L, p);
    }
    part_colors(c, coat->fur, coat->outline);
    for (i = 0; i < 2; i++) toon_arm(c, L.shoulder_x[i], L.shoulder_y, p->paw_x[i], p->paw_y[i], i == PAW_RIGHT ? -1.0f : 1.0f);
    c->ink = C_OUT;
    if (p->blocked) toon_lock(c, (L.keyboard.x0 + L.keyboard.x1) * 0.5f - 3.0f, (float)DEVICE_Y1 - 6.0f);

    if (p->zzz) {
        sm_origin(c, (float)(L.cat_ox + SX), (float)(L.cat_oy + TOP));
        toon_z(c, body->zx + 0.5f, body->zy + 0.5f, 3.0f);
        if (p->zzz >= 2) toon_z(c, body->zx + 4.5f, body->zy - 5.5f, 3.0f);
        if (p->zzz >= 3) toon_z(c, body->zx + 8.5f, body->zy - 11.5f, 4.0f);
    }
    if (p->bubble_count) {
        int right = CAT_CENTER_X + L.cat_ox + SX + 26;
        sm_origin(c, 0.0f, 0.0f);
        if (p->bubble_mode == CAT_BUBBLES_FLOAT) toon_floaters(c, p);
        else toon_bubbles(c, p, right > W - 3 ? W - 3 : right);
    }
    if (outline_mode == CAT_OUTLINE_STICKER) sticker_border(c, 1.1f * c->s);
}

/* ---------------------------------------------------------------- state */

static float frand(CatState *c) {
    c->rng ^= c->rng << 13;
    c->rng ^= c->rng >> 17;
    c->rng ^= c->rng << 5;
    return (c->rng & 0xFFFFFF) / (float)0x1000000;
}

static Layout layout_of(const CatState *c) {
    set_picture_width(c->no_desk, c->desk_length);
    return make_layout(c->left_handed, c->full_keyboard, c->figure, c->desk_length, c->rest, c->perspective);
}

static void approach(float *value, float target, double dt, float speed) {
    *value += (target - *value) * (1.0f - expf(-(float)dt * speed));
}

static int sleeping(const CatState *c) {
    return c->sleep_after > 0.0 && c->time - c->last_activity > c->sleep_after;
}

static int petted(const CatState *c) { return c->petting || c->time < c->pet_until; }

static int mouse_mode(const CatState *c) {
    return !sleeping(c) && !c->petting && (c->time < c->mouse_until || c->buttons[0] || c->buttons[1] || c->buttons[2]);
}

/* Does the mouse paw belong on the mouse now (using it or resting on it)? */
static int holds_mouse(const CatState *c) { return c->rest == CAT_REST_MOUSE || mouse_mode(c); }

/* The cat copies the user from its own side of the desk: moving the cursor to
   the right (or up) makes it move its mouse to its right (or away from itself),
   which is our left (or down). */
static void mouse_target(const CatState *c, const Layout *L, float *x, float *y) {
    float home, travel;
    mouse_home(L, &home, &travel);
    *x = home - (c->cursor_x - 0.5f) * travel;
    *y = MOUSE_Y + (0.5f - c->cursor_y) * MOUSE_RANGE_Y;
}

static int mouse_press(const CatState *c) {
    return c->buttons[0] || c->buttons[1] || c->buttons[2] ||
           (c->wheel_timer > 0.0f && ((int)c->wheel_travel & 1));
}

/* Where a paw holding the mouse is. */
static void grip_position(const CatState *c, float *x, float *y) {
    *x = (float)(int)floorf(c->mouse_x + 0.5f);
    *y = (float)((int)floorf(c->mouse_y + 0.5f) - 3 + (mouse_press(c) ? 1 : 0)); /* toes on the buttons */
}

static void snap_to_layout(CatState *c) {
    Layout L = layout_of(c);
    int i;
    mouse_target(c, &L, &c->mouse_x, &c->mouse_y);
    for (i = 0; i < 2; i++) home_paw(&L, i, &c->paws[i].x, &c->paws[i].y);
    if (c->rest == CAT_REST_MOUSE) grip_position(c, &c->paws[L.mouse_paw].x, &c->paws[L.mouse_paw].y);
    c->gripping = 0;
}

/* Which paw presses a key: the cat's left paw takes the left half of the
   keyboard, the right paw the right half, thumbs take turns on the space bar.
   A paw that holds the mouse leaves its keys to the other one. */
static int choose_paw(const CatState *c, const Layout *L, int row, float x) {
    int paw;
    if (row == CAT_ROW_SPACE && x >= 4.25f && x < 9.75f) paw = 1 - c->last_paw;
    else paw = x >= PAW_SPLIT_X ? PAW_RIGHT : PAW_LEFT;
    /* The mouse paw also presses its own keys: it leaves the mouse for a moment
       rather than having the other paw reach across the whole keyboard. */
    if (row == CAT_ROW_SPACE && paw == L->mouse_paw && holds_mouse(c)) paw = 1 - paw; /* thumbs share */
    return paw;
}

static const HeldKey *latest_key_of(const CatState *c, int paw) {
    int i;
    for (i = c->held_count - 1; i >= 0; i--)
        if (c->held[i].paw == paw) return &c->held[i];
    return NULL;
}

static void make_pose(const CatState *c, Pose *p) {
    int i, slot;
    int asleep = sleeping(c);
    Layout L = layout_of(c);
    memset(p, 0, sizeof *p);
    p->style = c->style;
    p->blocked = c->keyboard_blocked;
    p->coat = c->coat;
    memcpy(p->colors, c->colors, sizeof p->colors);
    p->outline = c->outline;
    p->figure = c->figure;
    p->no_desk = c->no_desk;
    p->desk_length = c->desk_length;
    p->eye_size = c->eye_size;
    p->no_pad = c->no_pad;
    p->rest = c->rest;
    p->perspective = c->perspective;
    p->lean = (int)floorf(c->lean + 0.5f);
    p->odd_iris[0] = c->odd_iris[0];
    p->odd_iris[1] = c->odd_iris[1];
    /* The renderer reserves zero for automatic lettering. Keep true black in settings. */
    p->custom_letter = c->custom_letter ? c->custom_letter : 0x010101u;
    p->left_handed = c->left_handed;
    p->full = c->full_keyboard;
    p->mouse_x = (int)floorf(c->mouse_x + 0.5f);
    p->mouse_y = (int)floorf(c->mouse_y + 0.5f);
    for (i = 0; i < 2; i++) {
        p->paw_x[i] = (int)floorf(c->paws[i].x + 0.5f);
        p->paw_y[i] = (int)floorf(c->paws[i].y + 0.5f);
    }
    if (c->gripping) {
        float gx, gy;
        grip_position(c, &gx, &gy);
        p->paw_x[L.mouse_paw] = (int)gx;
        p->paw_y[L.mouse_paw] = (int)gy;
    }
    if (c->perspective) { /* the pose has the places on screen: of the paws, of the mouse's near edge */
        float x, y;
        for (i = 0; i < 2; i++) {
            /* a paw is above what it touches, PAW_REST pixels further down the desk */
            plane_to_screen(p->paw_x[i] + 0.5f, p->paw_y[i] + 2.5f, &x, &y);
            p->paw_x[i] = (int)floorf(x);
            p->paw_y[i] = (int)floorf(y - 2.0f);
        }
        plane_to_screen(p->mouse_x + 0.5f, p->mouse_y + 5.5f, &x, &y);
        p->mouse_x = (int)floorf(x);
        p->mouse_y = (int)floorf(y);
        if (c->gripping) {
            p->paw_x[L.mouse_paw] = p->mouse_x;
            p->paw_y[L.mouse_paw] = p->mouse_y - 7 + (mouse_press(c) ? 1 : 0);
        }
    }
    for (i = 0; i < c->held_count; i++) {
        slot = find_key(c->full_keyboard, c->held[i].row, c->held[i].x);
        p->keys[slot >> 5] |= 1u << (slot & 31);
    }
    for (i = 0; i < c->glow_count; i++) {
        slot = find_key(c->full_keyboard, c->glow[i].row, c->glow[i].x);
        p->keys[slot >> 5] |= 1u << (slot & 31);
    }
    for (i = 0; i < 3; i++)
        if (c->buttons[i] || c->button_glow[i] > 0.0f) p->buttons |= 1 << i;
    if (c->wheel_timer > 0.0f) p->wheel = 1 + ((int)c->wheel_travel & 1);
    p->eyes = asleep ? EYES_SLEEP : (c->time < c->blink_until ? EYES_BLINK : EYES_OPEN);
    p->bubble_mode = c->bubble_mode;
    p->letters = c->letters;
    for (i = 0; i < c->bubble_count; i++) {
        const Bubble *src = &c->bubbles[i];
        double age = c->time - src->born;
        PoseBubble *b = &p->bubbles[p->bubble_count++];
        memcpy(b->label, src->label, BUBBLE_LABEL);
        if (c->bubble_mode == CAT_BUBBLES_FLOAT) {
            /* flies up from its key, slowing down, sways a little and melts away */
            float t = (float)(age / FLOAT_LIFE), rise = FLOAT_RISE * (1.0f - (1.0f - t) * (1.0f - t));
            float sway = sinf((float)age * 5.0f + (float)src->born * 3.1f) * 1.2f * t;
            b->x = (int)floorf(src->x + sway + 0.5f);
            b->y4 = (int)floorf((src->y - 5.0f - rise) * 4.0f + 0.5f);
            b->alpha = t < 0.3f ? 8 : 1 + (int)((1.0f - t) / 0.7f * 7.0f);
        } else {
            double left = BUBBLE_LIFE - age;
            b->alpha = left >= BUBBLE_FADE ? 8 : 1 + (int)(left / BUBBLE_FADE * 7.0);
            b->pop = age < 0.06;
        }
    }
    if (petted(c)) {
        p->eyes = EYES_HAPPY;
        p->smile = 1;
        p->buttons = 0; /* the click that pets the cat is not the cat's click */
    }
    if (!asleep) {
        p->look_x = c->look_x;
        p->look_y = c->look_y;
        p->tail = (int)floorf(sinf((float)c->time * 1.7f) * 1.4f + 0.5f);
    } else {
        p->zzz = 1 + (int)((c->time - c->last_activity - c->sleep_after) * 1.2) % 3;
    }
}

static void render_pose(const Pose *p, Image *canvas) {
    Image layer;
    int i;
    Layout L = make_layout(p->left_handed, p->full, p->figure, p->desk_length, p->rest, p->perspective);
    apply_lean(&L, p->lean);
    use_colors(p);
    clear(canvas);

    if (body->sits && !p->no_desk) { /* a sitting cat sits on the desk, behind the keyboard */
        origin(canvas, &layer, SX, TOP);
        (p->perspective ? draw_tilted_desk : draw_desk)(canvas, &layer, &L);
    }
    origin(canvas, &layer, L.cat_ox + SX, L.cat_oy + TOP);
    draw_tail(canvas, &layer, p->tail);
    draw_body(canvas, &layer);
    draw_head(canvas, &layer, p->eyes, p->look_x, p->look_y, p->smile, 1);

    origin(canvas, &layer, SX, TOP);
    if (!body->sits && !p->no_desk) (p->perspective ? draw_tilted_desk : draw_desk)(canvas, &layer, &L);
    (p->perspective ? draw_tilted_keyboard : draw_keyboard)(canvas, &layer, &L, p->keys);
    (p->perspective ? draw_tilted_mouse : draw_mouse)(canvas, &layer, &L, p);
    for (i = 0; i < 2; i++)
        draw_arm(canvas, &layer, L.shoulder_x[i], L.shoulder_y, p->paw_x[i], p->paw_y[i], i == PAW_RIGHT ? -1.0f : 1.0f);
    if (p->blocked) draw_lock(canvas, &layer, (L.keyboard.x0 + L.keyboard.x1) / 2 - 3, DEVICE_Y1 - 6);

    if (p->zzz) {
        origin(canvas, &layer, L.cat_ox + SX, L.cat_oy + TOP);
        clear(&layer);
        draw_z(&layer, (int)body->zx, (int)body->zy, 4);
        if (p->zzz >= 2) draw_z(&layer, (int)body->zx + 4, (int)body->zy - 6, 4);
        if (p->zzz >= 3) draw_z(&layer, (int)body->zx + 8, (int)body->zy - 12, 5);
        composite(canvas, &layer, C_OUT);
    }

    if (p->bubble_count) {
        int right = CAT_CENTER_X + L.cat_ox + SX + 26;
        origin(canvas, &layer, 0, 0);
        if (p->bubble_mode == CAT_BUBBLES_FLOAT) draw_floaters(canvas, &layer, p);
        else draw_bubbles(canvas, &layer, p, right > W - 3 ? W - 3 : right);
    }
    if (outline_mode == CAT_OUTLINE_STICKER) sticker_pixels(canvas);
}

/* Icons for service keys, used instead of their names when the user wants. */
static const struct {
    const char *name;
    uint32_t icon;
} KEY_ICONS[] = {
    {"SHIFT", 0x21E7}, {"CAPS", 0x21EA}, {"CMD", 0x2318}, {"OPT", 0x2325}, {"ALT", 0x2325},
    {"CTRL", 0x2303}, {"ENTER", 0x23CE}, {"BKSP", 0x232B}, {"DEL", 0x232B}, {"TAB", 0x21E5},
    {"ESC", 0x238B}, {"SPACE", 0x2423}, {"WIN", 0x229E}, {"MENU", 0x2261},
};

/* The icon for a key name (0: none). The platforms name the forward Delete key
   "DEL" themselves, while "DEL" from the core is the Mac's backspace. */
static uint32_t key_icon(const char *name, int from_platform) {
    size_t i;
    if (from_platform && strcmp(name, "DEL") == 0) return 0x2326;
    for (i = 0; i < sizeof KEY_ICONS / sizeof KEY_ICONS[0]; i++)
        if (strcmp(name, KEY_ICONS[i].name) == 0) return KEY_ICONS[i].icon;
    return 0;
}

/* Can every character of a label be drawn (after making it upper case)? */
static int label_ok(const char *label) {
    uint32_t cp;
    int w, n = 0;
    while ((cp = utf8_next(&label))) {
        if (!glyph(to_upper(cp), &w) || ++n > 7) return 0;
    }
    return n > 0;
}

/* Copy a label in upper case (it fits: at most 7 characters of up to 3 bytes). */
static void copy_label(const char *label, char *out) {
    uint32_t cp;
    int n = 0;
    memset(out, 0, BUBBLE_LABEL);
    while ((cp = utf8_next(&label)) && n + 3 < BUBBLE_LABEL) n += utf8_put(to_upper(cp), out + n);
}

static const char *key_name(const CatState *c, int row, float x) {
    const Key *k = &full_keys[find_key(1, row, x)];
    return c->pc_labels && k->pc_label ? k->pc_label : k->label;
}

static void spawn_bubble(CatState *c, int row, float x, const char *label) {
    Bubble *b;
    char icon[4] = {0};
    int from_platform = label != NULL;
    Layout L = layout_of(c);
    Rect key = key_rect(&L, layout_key(&L, find_key(L.full, row, x)));
    if (c->bubble_mode == CAT_BUBBLES_OFF) return;
    if (!label) label = key_name(c, row, x);
    if (!label || !*label) return;
    if (!label_ok(label)) { /* a character the font cannot draw: use the key's own name */
        label = key_name(c, row, x);
        if (!label) return;
    }
    if (c->key_icons) {
        uint32_t cp = key_icon(label, from_platform);
        if (cp) {
            utf8_put(cp, icon);
            label = icon;
        }
    }
    if (c->bubble_count == MAX_BUBBLES) {
        memmove(c->bubbles, c->bubbles + 1, sizeof(Bubble) * (MAX_BUBBLES - 1));
        c->bubble_count--;
    }
    b = &c->bubbles[c->bubble_count++];
    copy_label(label, b->label);
    b->born = c->time;
    b->x = (key.x0 + key.x1 + 1) * 0.5f + SX;
    b->y = (float)(key.y0 + TOP);
    if (c->perspective) {
        plane_to_screen((key.x0 + key.x1 + 1) * 0.5f, (float)key.y0, &b->x, &b->y);
        b->x += SX;
        b->y += TOP;
    }
}

/* ---------------------------------------------------------------- public API */

CatState *cat_create(uint32_t seed) {
    CatState *c = (CatState *)calloc(1, sizeof *c);
    int i;
    if (!c) return NULL;
    init_tables();
    c->rng = seed ? seed : 0x9E3779B9u;
    for (i = 0; i < 2; i++) {
        c->paws[i].last_row = HOME_ROW;
        c->paws[i].last_x = HOME_X[i];
        c->paws[i].last_up = -100.0;
    }
    c->mouse_until = c->last_scroll = -100.0;
    c->bubble_mode = CAT_BUBBLES_CLOUDS;
    c->mouse_hold = MOUSE_HOLD;
    c->sleep_after = SLEEP_AFTER;
    c->letters = 2;
    c->desk_length = 100;
    c->eye_size = 100;
    c->cursor_x = c->cursor_y = 0.5f;
    c->next_blink = 2.0 + frand(c) * 3.0;
    cat_shuffle_odd_eyes(c);
    c->custom_letter = 0xFF8A3Du;
    snap_to_layout(c);
    return c;
}

CatStats *cat_stats_start(CatState *cat) {
    return &cat->stats;
}

void cat_destroy(CatState *cat) {
    if (cat) cat_stats_clear(&cat->stats);
    free(cat);
}

void cat_set_keyboard(CatState *c, int layout) {
    int full = layout == CAT_KEYBOARD_FULL;
    if (full == c->full_keyboard) return;
    c->full_keyboard = full;
    snap_to_layout(c);
}

void cat_set_left_handed(CatState *c, int left_handed) {
    left_handed = left_handed != 0;
    if (left_handed == c->left_handed) return;
    c->left_handed = left_handed;
    snap_to_layout(c);
}

static int in_ellipse(float x, float y, float cx, float cy, float rx, float ry) {
    float dx = (x - cx) / rx, dy = (y - cy) / ry;
    return dx * dx + dy * dy <= 1.0f;
}

static int in_triangle(float x, float y, float ax, float ay, float bx, float by, float cx, float cy) {
    float e0 = edge(ax, ay, bx, by, x, y), e1 = edge(bx, by, cx, cy, x, y), e2 = edge(cx, cy, ax, ay, x, y);
    return (e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0);
}

int cat_head_hit(const CatState *c, float x, float y) {
    Layout L = layout_of(c);
    apply_lean(&L, (int)floorf(c->lean + 0.5f));
    x -= (float)(L.cat_ox + SX); /* to cat coordinates */
    y -= (float)(L.cat_oy + TOP);
    {
        const BodyType *b = &BODIES[c->figure];
        const float *e = b->ear;
        if (in_triangle(x, y, e[0], e[1], e[2], e[3], e[4], e[5])) return 1;
        if (in_triangle(x, y, 80.0f - e[0], e[1], 80.0f - e[2], e[3], 80.0f - e[4], e[5])) return 1;
        return y < b->hy - 0.26f * b->hry && in_ellipse(x, y, 40.0f, b->hy, b->hrx + 0.5f, b->hry + 0.5f);
    }
}

void cat_pet(CatState *c, int on) {
    on = on != 0;
    if (on == c->petting) return;
    c->petting = on;
    c->last_activity = c->time;
    if (on) {
        int i;
        cat_stats_record(&c->stats, PET);
        c->mouse_until = -100.0;
        for (i = 0; i < 3; i++) {
            c->buttons[i] = 0;
            c->button_glow[i] = 0.0f;
        }
    } else {
        c->pet_until = c->time + PET_AFTERGLOW;
    }
}

void cat_face_position(const CatState *c, float *x, float *y) {
    Layout L = layout_of(c);
    apply_lean(&L, (int)floorf(c->lean + 0.5f));
    *x = (float)(CAT_CENTER_X + L.cat_ox + SX);
    *y = BODIES[c->figure].hy + L.cat_oy + TOP;
}

void cat_set_bubbles(CatState *c, int on) {
    on = on >= CAT_BUBBLES_OFF && on <= CAT_BUBBLES_FLOAT ? on : CAT_BUBBLES_CLOUDS;
    if (on == c->bubble_mode) return; /* the names on screen stay */
    c->bubble_mode = on;
    c->bubble_count = 0;
}

void cat_set_pc_labels(CatState *c, int on) { c->pc_labels = on != 0; }

void cat_set_key_icons(CatState *c, int on) { c->key_icons = on != 0; }

void cat_set_letter_size(CatState *c, int size) { c->letters = size < 1 ? 1 : size > 4 ? 4 : size; }

void cat_set_keyboard_blocked(CatState *c, int blocked) { c->keyboard_blocked = blocked != 0; }

void cat_set_desk(CatState *c, int shown) {
    if (c->no_desk == !shown) return;
    c->no_desk = !shown;
    c->bubble_count = 0; /* the picture may get wider or narrower */
}

void cat_set_desk_length(CatState *c, int percent) {
    percent = percent < CAT_DESK_LENGTH_MIN ? CAT_DESK_LENGTH_MIN : percent > CAT_DESK_LENGTH_MAX ? CAT_DESK_LENGTH_MAX : percent;
    if (percent == c->desk_length) return;
    c->desk_length = percent;
    c->bubble_count = 0;
}

void cat_set_eye_size(CatState *c, int percent) {
    c->eye_size = percent < CAT_EYE_SIZE_MIN ? CAT_EYE_SIZE_MIN : percent > CAT_EYE_SIZE_MAX ? CAT_EYE_SIZE_MAX : percent;
}

void cat_set_pad(CatState *c, int shown) { c->no_pad = !shown; }

int cat_picture_width(const CatState *c) {
    set_picture_width(c->no_desk, c->desk_length);
    return W;
}

void cat_set_mouse_hold(CatState *c, double seconds) { c->mouse_hold = seconds >= 0.1 ? seconds : 0.1; }

void cat_set_sleep_after(CatState *c, double seconds) { c->sleep_after = seconds > 0.0 ? seconds : 0.0; }

void cat_set_perspective(CatState *c, int on) { c->perspective = on != 0; }

void cat_set_rest(CatState *c, int rest) {
    rest = rest == CAT_REST_MOUSE ? CAT_REST_MOUSE : CAT_REST_KEYS;
    if (rest == c->rest) return;
    c->rest = rest;
    snap_to_layout(c);
}

void cat_set_figure(CatState *c, int figure) {
    figure = figure >= 0 && figure < CAT_BODY_COUNT ? figure : CAT_BODY_CLASSIC;
    if (figure == c->figure) return;
    c->figure = figure;
    snap_to_layout(c);
}

void cat_set_outline(CatState *c, int outline) {
    c->outline = outline >= 0 && outline < CAT_OUTLINE_COUNT ? outline : CAT_OUTLINE_NORMAL;
}

int cat_color_count(int part) { return part >= 0 && part < CAT_PART_COUNT ? COLOR_COUNTS[part] : 0; }

void cat_shuffle_odd_eyes(CatState *c) {
    int a = (int)(frand(c) * 8.0f) % 8, b = (a + 1 + (int)(frand(c) * 7.0f) % 7) % 8;
    c->odd_iris[0] = ODD_IRIS[a];
    c->odd_iris[1] = ODD_IRIS[b];
}

void cat_set_color(CatState *c, int part, int choice) {
    if (part < 0 || part >= CAT_PART_COUNT) return;
    choice = choice >= 0 && choice < COLOR_COUNTS[part] ? choice : 0;
    if (part == CAT_PART_EYES && choice == CAT_EYE_COLORS - 1 && c->colors[part] != choice)
        cat_shuffle_odd_eyes(c); /* new odd eyes every time they are chosen */
    c->colors[part] = choice;
}

void cat_set_custom_letter_color(CatState *c, uint32_t rgb) {
    c->custom_letter = rgb & 0xFFFFFFu;
}

void cat_set_coat(CatState *c, int which) {
    c->coat = which >= 0 && which < CAT_COAT_COUNT ? which : CAT_COAT_GINGER;
}

CatLook cat_capture_look(const CatState *c) {
    CatLook look = {0};
    look.version = 2;
    look.style = c->style;
    look.figure = c->figure;
    look.coat = c->coat;
    look.outline = c->outline;
    for (int i = 0; i < CAT_PART_COUNT; ++i) look.colors[i] = c->colors[i];
    look.letter_rgb = c->custom_letter;
    look.iris_left = c->odd_iris[0];
    look.iris_right = c->odd_iris[1];
    look.left_handed = c->left_handed;
    look.full_keyboard = c->full_keyboard;
    look.desk = !c->no_desk;
    look.desk_length = c->desk_length;
    look.eye_size = c->eye_size;
    look.pad = !c->no_pad;
    look.perspective = c->perspective;
    look.rest = c->rest;
    look.bubble_mode = c->bubble_mode;
    look.letter_size = c->letters;
    look.key_icons = c->key_icons;
    return look;
}

int cat_look_valid(const CatLook *l) {
    if (!l || l->version != 2) return 0;
    for (int i = 0; i < CAT_PART_COUNT; ++i)
        if (l->colors[i] < 0 || l->colors[i] >= cat_color_count(i)) return 0;
    return (unsigned)l->style < CAT_STYLE_COUNT && (unsigned)l->figure < CAT_BODY_COUNT &&
           (unsigned)l->coat < CAT_COAT_COUNT && (unsigned)l->outline < CAT_OUTLINE_COUNT &&
           l->letter_rgb <= 0xFFFFFFu && l->iris_left <= 0xFFFFFFu && l->iris_right <= 0xFFFFFFu &&
           (unsigned)l->left_handed <= 1 && (unsigned)l->full_keyboard <= 1 &&
           (unsigned)l->desk <= 1 && (unsigned)l->pad <= 1 && (unsigned)l->perspective <= 1 &&
           l->desk_length >= CAT_DESK_LENGTH_MIN && l->desk_length <= CAT_DESK_LENGTH_MAX &&
           l->eye_size >= CAT_EYE_SIZE_MIN && l->eye_size <= CAT_EYE_SIZE_MAX &&
           (unsigned)l->rest <= CAT_REST_MOUSE && (unsigned)l->bubble_mode <= CAT_BUBBLES_FLOAT &&
           l->letter_size >= 1 && l->letter_size <= 4 && (unsigned)l->key_icons <= 1;
}

int cat_apply_look(CatState *c, const CatLook *l) {
    if (!cat_look_valid(l)) return 0;
    cat_set_style(c, l->style);
    cat_set_figure(c, l->figure);
    cat_set_coat(c, l->coat);
    cat_set_outline(c, l->outline);
    for (int i = 0; i < CAT_PART_COUNT; ++i) cat_set_color(c, i, l->colors[i]);
    cat_set_custom_letter_color(c, l->letter_rgb);
    c->odd_iris[0] = l->iris_left;
    c->odd_iris[1] = l->iris_right;
    cat_set_left_handed(c, l->left_handed);
    cat_set_keyboard(c, l->full_keyboard);
    cat_set_desk(c, l->desk);
    cat_set_desk_length(c, l->desk_length);
    cat_set_eye_size(c, l->eye_size);
    cat_set_pad(c, l->pad);
    cat_set_perspective(c, l->perspective);
    cat_set_rest(c, l->rest);
    cat_set_bubbles(c, l->bubble_mode);
    cat_set_letter_size(c, l->letter_size);
    cat_set_key_icons(c, l->key_icons);
    return 1;
}

void cat_key(CatState *c, int key_id, int down, float x, int row) {
    cat_key_named(c, key_id, down, x, row, NULL);
}

void cat_key_named(CatState *c, int key_id, int down, float x, int row, const char *label) {
    int i;
    if (row < CAT_ROW_FUNCTION) row = CAT_ROW_FUNCTION;
    if (row > CAT_ROW_SPACE) row = CAT_ROW_SPACE;
    if (!(x >= 0.0f)) x = 0.0f; /* NaN too */
    if (x > (float)CAT_KEYBOARD_UNITS) x = (float)CAT_KEYBOARD_UNITS;
    c->last_activity = c->time;

    if (down) {
        Layout L = layout_of(c);
        int paw;
        for (i = 0; i < c->held_count; i++)
            if (c->held[i].id == key_id) return; /* auto-repeat */
        if (c->held_count == MAX_HELD) {
            memmove(c->held, c->held + 1, sizeof(HeldKey) * (MAX_HELD - 1));
            c->held_count--;
        }
        paw = choose_paw(c, &L, row, x);
        if (c->stats.enabled) {
            char name[BUBBLE_LABEL];
            const char *base = label ? label : key_name(c, row, x);
            copy_label(base ? base : "", name);
            cat_stats_key(&c->stats, paw == PAW_LEFT ? KEY_LEFT_PAW : KEY_RIGHT_PAW, name);
        }
        c->held[c->held_count].id = key_id;
        c->held[c->held_count].row = row;
        c->held[c->held_count].x = x;
        c->held[c->held_count].paw = paw;
        c->held_count++;
        c->last_paw = paw;
        spawn_bubble(c, row, x, label);
        /* typing should feel instant: the paw jumps onto the key */
        key_paw(&L, find_key(L.full, row, x), PAW_PRESS, &c->paws[paw].x, &c->paws[paw].y);
        return;
    }

    for (i = 0; i < c->held_count; i++) {
        if (c->held[i].id == key_id) {
            HeldKey k = c->held[i];
            Paw *paw = &c->paws[k.paw];
            memmove(c->held + i, c->held + i + 1, sizeof(HeldKey) * (c->held_count - i - 1));
            c->held_count--;
            if (c->glow_count == MAX_GLOW) {
                memmove(c->glow, c->glow + 1, sizeof(Glow) * (MAX_GLOW - 1));
                c->glow_count--;
            }
            c->glow[c->glow_count].row = k.row;
            c->glow[c->glow_count].x = k.x;
            c->glow[c->glow_count].left = KEY_GLOW;
            c->glow_count++;
            paw->last_row = k.row;
            paw->last_x = k.x;
            paw->last_up = c->time;
            return;
        }
    }
}

void cat_mouse_move(CatState *c, float x, float y) {
    if (!isfinite(x) || !isfinite(y)) return; /* e.g. a screen of no size */
    if (x < 0.0f) x = 0.0f;
    if (x > 1.0f) x = 1.0f;
    if (y < 0.0f) y = 0.0f;
    if (y > 1.0f) y = 1.0f;
    if (c->has_cursor && (fabsf(x - c->cursor_x) > 0.002f || fabsf(y - c->cursor_y) > 0.002f)) {
        c->last_activity = c->time;
        if (!c->petting) c->mouse_until = c->time + c->mouse_hold; /* stroking the cat is not mousing */
    }
    c->has_cursor = 1;
    c->cursor_x = x;
    c->cursor_y = y;
}

void cat_mouse_button(CatState *c, int button, int down) {
    static const CatAction clicks[] = {CLICK_LEFT, CLICK_RIGHT, CLICK_MIDDLE};
    if (button < 0 || button > 2) return;
    if (down && !c->buttons[button]) cat_stats_record(&c->stats, clicks[button]);
    if (c->petting) return;
    c->last_activity = c->time;
    c->mouse_until = c->time + c->mouse_hold;
    if (!down && c->buttons[button]) c->button_glow[button] = BUTTON_GLOW;
    c->buttons[button] = down ? 1 : 0;
}

void cat_scroll(CatState *c, float notches) {
    if (!isfinite(notches)) return;
    if (notches != 0) {
        /* A trackpad swipe comes as dozens of events: count it as one scroll. */
        if (c->time - c->last_scroll > 0.4) cat_stats_record(&c->stats, SCROLL);
        c->last_scroll = c->time;
    }
    c->last_activity = c->time;
    c->mouse_until = c->time + c->mouse_hold;
    c->wheel_travel = fmodf(c->wheel_travel + fminf(fabsf(notches), 100.0f), 2.0f); /* only its parity is drawn */
    c->wheel_timer = 0.25f;
}

void cat_look_at(CatState *c, float dx, float dy) {
    const float near_ = 80.0f;
    c->look_x = dx > near_ ? 1 : dx < -near_ ? -1 : 0;
    c->look_y = dy > near_ ? 1 : dy < -near_ ? -1 : 0;
}

int cat_tick(CatState *c, double dt) {
    int i, n, changed;
    float tx, ty, gx, gy, over, reach_max, lean_min, lean_max;
    Layout L = layout_of(c);
    int on_mouse;
    Pose pose;

    if (!(dt > 0.0)) dt = 0.0; /* NaN too */
    if (dt > 0.25) dt = 0.25;
    c->time += dt;

    for (i = 0, n = 0; i < c->glow_count; i++) {
        c->glow[i].left -= (float)dt;
        if (c->glow[i].left > 0.0f) c->glow[n++] = c->glow[i];
    }
    c->glow_count = n;
    for (i = 0, n = 0; i < c->bubble_count; i++)
        if (c->time - c->bubbles[i].born < (c->bubble_mode == CAT_BUBBLES_FLOAT ? FLOAT_LIFE : BUBBLE_LIFE))
            c->bubbles[n++] = c->bubbles[i];
    c->bubble_count = n;
    for (i = 0; i < 3; i++)
        if (c->button_glow[i] > 0.0f) c->button_glow[i] -= (float)dt;
    if (c->wheel_timer > 0.0f) c->wheel_timer -= (float)dt;

    on_mouse = holds_mouse(c);
    lean_min = -1e9f;
    lean_max = 1e9f;
    reach_max = REACH * BODIES[c->figure].arm_len;
    for (i = 0; i < 2; i++) {
        Paw *paw = &c->paws[i];
        const HeldKey *k = latest_key_of(c, i);
        float reach;
        if (k) {
            key_paw(&L, find_key(L.full, k->row, k->x), PAW_PRESS, &tx, &ty);
        } else if (i == L.mouse_paw && on_mouse && c->time - paw->last_up >= HOVER_TIME * 0.5) {
            grip_position(c, &tx, &ty);
        } else if (c->time - paw->last_up < HOVER_TIME) {
            key_paw(&L, find_key(L.full, paw->last_row, paw->last_x), PAW_HOVER, &tx, &ty);
        } else {
            home_paw(&L, i, &tx, &ty);
        }
        approach(&paw->x, tx, dt, 28.0f);
        approach(&paw->y, ty, dt, 28.0f);
        /* the lean that brings the paw's target within its comfortable reach */
        reach = tx - L.shoulder_x[i];
        lean_min = fmaxf(lean_min, reach - reach_max);
        lean_max = fminf(lean_max, reach + reach_max);
    }
    /* Lean towards a far paw so that arms do not stretch like rubber, no more
       than needed; with both paws far apart, stay in the middle between them. */
    over = lean_min > lean_max ? (lean_min + lean_max) * 0.5f : fminf(fmaxf(0.0f, lean_min), lean_max);
    if (!mouse_mode(c)) { /* a key out of reach: the paw that only rests on the mouse gives way */
        const float far = MAX_REACH * BODIES[c->figure].arm_len;
        const HeldKey *k = latest_key_of(c, 1 - L.mouse_paw);
        if (k) {
            float reach;
            key_paw(&L, find_key(L.full, k->row, k->x), PAW_PRESS, &tx, &ty);
            reach = tx - L.shoulder_x[1 - L.mouse_paw];
            over = fminf(fmaxf(over, reach - far), reach + far);
        }
        tx = L.shoulder_x[L.mouse_paw] + c->lean;
        c->paws[L.mouse_paw].x = fminf(fmaxf(c->paws[L.mouse_paw].x, tx - far), tx + far);
    }
    if (over > MAX_LEAN) over = MAX_LEAN;
    if (over < -MAX_LEAN) over = -MAX_LEAN;
    approach(&c->lean, over, dt, 7.0f);

    /* The mouse only follows the cursor while the paw is holding it. */
    grip_position(c, &gx, &gy);
    c->gripping = on_mouse && fabsf(c->paws[L.mouse_paw].x - gx) < GRIP_DISTANCE &&
                  fabsf(c->paws[L.mouse_paw].y - gy) < GRIP_DISTANCE;
    if (c->gripping && !c->petting) {
        mouse_target(c, &L, &tx, &ty);
        approach(&c->mouse_x, tx, dt, 25.0f);
        approach(&c->mouse_y, ty, dt, 25.0f);
    }

    if (c->time >= c->next_blink) {
        c->blink_until = c->time + 0.13;
        c->next_blink = c->time + 2.5 + frand(c) * 4.0;
    }

    make_pose(c, &pose);
    changed = memcmp(&pose, &c->last_pose, sizeof pose) != 0;
    c->last_pose = pose;
    return changed;
}

void cat_render(const CatState *c, uint8_t *rgba) {
    Pose pose;
    Image canvas;
    make_pose(c, &pose);
    render_pose(&pose, &canvas);
    memcpy(rgba, canvas.px, (size_t)W * H * 4);
}

void cat_set_style(CatState *c, int style) {
    c->style = style >= 0 && style < CAT_STYLE_COUNT ? style : CAT_STYLE_PIXEL;
}

void cat_render_scaled(const CatState *c, uint8_t *rgba, int scale) {
    Pose pose;
    if (scale < 1) scale = 1;
    make_pose(c, &pose);
    if (pose.style != CAT_STYLE_PIXEL) {
        Smooth sm;
        memset(&sm, 0, sizeof sm);
        sm.mode = pose.style;
        sm.px = rgba;
        sm.w = W * scale;
        sm.h = H * scale;
        sm.s = (float)scale;
        render_cartoon(&pose, &sm);
    } else {
        Image canvas;
        int x, y, w = W * scale;
        render_pose(&pose, &canvas);
        for (y = 0; y < H * scale; y++) {
            uint8_t *out = rgba + (size_t)y * w * 4;
            const uint8_t *row = canvas.px + (y / scale) * W * 4;
            for (x = 0; x < w; x++) memcpy(out + x * 4, row + (x / scale) * 4, 4);
        }
    }
}

void cat_render_icon(uint8_t *rgba) {
    Image canvas, layer;
    int y;
    coat = &COATS[CAT_COAT_GINGER];
    eye_choice = whisker_choice = 0;
    eye_scale = 1.0f;
    outline_mode = CAT_OUTLINE_NORMAL;
    body = &BODIES[CAT_BODY_CLASSIC];
    body_cut = 0;
    picture_extra = 0;
    origin(&canvas, &layer, 0, 0);
    clear(&canvas);
    draw_head(&canvas, &layer, EYES_OPEN, 0, 0, 0, 0);
    /* the head with its outline spans x 24..55, y 0..29 */
    memset(rgba, 0, CAT_ICON_SIZE * CAT_ICON_SIZE * 4);
    for (y = 0; y < 30; y++)
        memcpy(rgba + ((y + 1) * CAT_ICON_SIZE) * 4, canvas.px + (y * W + 24) * 4, CAT_ICON_SIZE * 4);
}
