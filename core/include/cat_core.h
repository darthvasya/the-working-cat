/*
 * The Working Cat: platform-independent core.
 *
 * The core keeps the cat's state (what its paws, mouse and keyboard are doing),
 * animates it over time and renders it into a small RGBA picture. The macOS and
 * Windows apps only feed input events in and put the picture on the screen.
 */
#ifndef CAT_CORE_H
#define CAT_CORE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Size of the rendered picture in "cat pixels". A desk longer than usual makes
   it wider, the same on both sides: ask cat_picture_width(). */
#define CAT_WIDTH 92
#define CAT_HEIGHT 94

/* Size of the square head-only picture used for app icons. */
#define CAT_ICON_SIZE 32

/*
 * Keys are described as on a laptop-style keyboard 15 key units wide:
 * a row (CAT_ROW_*) and the centre of the key in key units from the left edge.
 *   Function: Esc 1.5u, F1..F12, Power 1.5u
 *   Number:   ` 1 2 3 4 5 6 7 8 9 0 - =, Backspace 2u
 *   Top:      Tab 1.5u, Q W E R T Y U I O P [ ], \ 1.5u
 *   Home:     Caps 1.75u, A S D F G H J K L ; ', Enter 2.25u
 *   Bottom:   Shift 2.25u, Z X C V B N M , . /, Shift 2.75u
 *   Space:    Fn, Ctrl, Alt, Cmd 1.25u, Space 5.5u, Cmd 1.25u, Alt, Left, Up/Down, Right
 */
#define CAT_ROW_FUNCTION 0
#define CAT_ROW_NUMBER 1
#define CAT_ROW_TOP 2
#define CAT_ROW_HOME 3
#define CAT_ROW_BOTTOM 4
#define CAT_ROW_SPACE 5
#define CAT_KEYBOARD_UNITS 15

/* Up and Down share one cell of the space row (13..14). */
#define CAT_X_ARROW_LEFT 12.5f
#define CAT_X_ARROW_UP 13.25f
#define CAT_X_ARROW_DOWN 13.75f
#define CAT_X_ARROW_RIGHT 14.5f

/* What the cat's keyboard looks like. */
#define CAT_KEYBOARD_SIMPLE 0 /* seven big keys per row */
#define CAT_KEYBOARD_FULL 1   /* every key of the layout above */

#define CAT_BUTTON_LEFT 0
#define CAT_BUTTON_RIGHT 1
#define CAT_BUTTON_MIDDLE 2

typedef struct CatState CatState;

CatState *cat_create(uint32_t seed);
void cat_destroy(CatState *cat);

/* CAT_KEYBOARD_SIMPLE (default) or CAT_KEYBOARD_FULL. */
void cat_set_keyboard(CatState *cat, int layout);

/* 0: right-handed (default), the mouse is in the cat's right paw; 1: left-handed. */
void cat_set_left_handed(CatState *cat, int left_handed);

/*
 * A key went down or up.
 *   key_id: any id unique per physical key (auto-repeat of a held key is ignored);
 *   x:      centre of the key in key units from the left edge (0..CAT_KEYBOARD_UNITS);
 *   row:    one of CAT_ROW_*.
 */
void cat_key(CatState *cat, int key_id, int down, float x, int row);

/*
 * Same as cat_key(), with the name to show in the key bubble (NULL: the core
 * names the key from its layout). Names may use A-Z 0-9 ` - = [ ] \ ; ' , . / * +
 * and "\1".."\4" for the left, up, down and right arrows; up to 7 characters.
 */
void cat_key_named(CatState *cat, int key_id, int down, float x, int row, const char *label);

/* How the names of pressed keys are shown. */
#define CAT_BUBBLES_OFF 0
#define CAT_BUBBLES_CLOUDS 1 /* a row of clouds above the cat (default) */
#define CAT_BUBBLES_FLOAT 2  /* each name flies up from its key and fades away */
void cat_set_bubbles(CatState *cat, int mode);

/* Size of the letters in clouds and flying letters: 1 small, 2 medium (default), 3 large, 4 huge. */
void cat_set_letter_size(CatState *cat, int size);

/* 1: service keys and the space bar show icons (⇧ ⌘ ⌥ ⌃ ⏎ ⌫ ⇥ ␣ ...) instead of names. */
void cat_set_key_icons(CatState *cat, int on);

/* Name modifier keys the Windows way (Ctrl, Win, Alt, Backspace) in key bubbles. */
void cat_set_pc_labels(CatState *cat, int on);

/* 1: the app cannot see the keyboard (no permission) - a padlock appears on it. */
void cat_set_keyboard_blocked(CatState *cat, int blocked);

/* Cursor position on its screen, 0..1, (0, 0) = top-left corner. */
void cat_mouse_move(CatState *cat, float x, float y);

/* A mouse button (CAT_BUTTON_*) went down or up. */
void cat_mouse_button(CatState *cat, int button, int down);

/* Scroll by `notches` wheel steps (sign does not matter). */
void cat_scroll(CatState *cat, float notches);

/* Where the cat's face is on the picture (in picture pixels), for cat_look_at(). */
void cat_face_position(const CatState *cat, float *x, float *y);

/* Where the cursor is relative to the cat's face, in screen points (+y is down). */
void cat_look_at(CatState *cat, float dx, float dy);

/* Is (x, y), in picture pixels, on the top of the cat's head? Platforms pet the
   cat when the user presses there, and drag the window otherwise. */
int cat_head_hit(const CatState *cat, float x, float y);

/* The user started (1) or stopped (0) petting the cat: it closes its eyes and smiles. */
void cat_pet(CatState *cat, int on);

/* Advance the animation by `dt` seconds. Returns 1 if the picture changed. */
int cat_tick(CatState *cat, double dt);

/* How the cat is drawn. */
#define CAT_STYLE_PIXEL 0   /* pixel art (default) */
#define CAT_STYLE_CARTOON 1 /* smooth cartoon drawn at the final resolution */
#define CAT_STYLE_SKETCH 2  /* pencil sketch: pastel colours, wobbly double lines */
#define CAT_STYLE_COUNT 3
void cat_set_style(CatState *cat, int style);

/* Coat colours. */
#define CAT_COAT_GINGER 0 /* default */
#define CAT_COAT_GREY_TABBY 1
#define CAT_COAT_BLACK 2
#define CAT_COAT_TUXEDO 3
#define CAT_COAT_WHITE 4
#define CAT_COAT_SIAMESE 5
#define CAT_COAT_VANTABLACK 6 /* absorbs all light: a silhouette with eyes */
#define CAT_COAT_CALICO 7
#define CAT_COAT_STREET 8 /* the usual brown tabby: dashes on the forehead, striped legs, a ringed tail */
#define CAT_COAT_COUNT 9
void cat_set_coat(CatState *cat, int coat);

/* The cat's figure. */
#define CAT_BODY_CLASSIC 0 /* big round head over the desk (default) */
#define CAT_BODY_KITTEN 1
#define CAT_BODY_SLENDER 2 /* oriental: small head, tall ears */
#define CAT_BODY_FLUFFY 3  /* long fur: shaggy cheeks, a plume of a tail */
#define CAT_BODY_UPRIGHT 4 /* sits upright on the desk like a person, arms forward */
#define CAT_BODY_COUNT 5
void cat_set_figure(CatState *cat, int figure);

/* Show (1, default) or hide (0) the desk; without it the keyboard and mouse float. */
void cat_set_desk(CatState *cat, int shown);

/* Length of the desk, percent of the usual one (default 100). It never gets
   shorter than the keyboard with the mouse pad. */
#define CAT_DESK_LENGTH_MIN 60
#define CAT_DESK_LENGTH_MAX 300
void cat_set_desk_length(CatState *cat, int percent);

/* Width of the picture now: CAT_WIDTH, or more with a long desk. It changes only
   with cat_set_desk() and cat_set_desk_length(). */
int cat_picture_width(const CatState *cat);

/* Size of the eyes, percent of the figure's usual ones (default 100). */
#define CAT_EYE_SIZE_MIN 50
#define CAT_EYE_SIZE_MAX 200
void cat_set_eye_size(CatState *cat, int percent);

/* Show (1, default) or hide (0) the mouse pad. */
void cat_set_pad(CatState *cat, int shown);

/* See the desk straight from above (0, default) or at an angle (1): the far
   edge is shorter, the keyboard lies flat and the mouse is a hump. */
void cat_set_perspective(CatState *cat, int on);

/* Where the paws rest while nothing happens. */
#define CAT_REST_KEYS 0  /* typing: both on the keyboard, on D and K (default) */
#define CAT_REST_MOUSE 1 /* one on the mouse, the other on W (left-handed: on O) */
void cat_set_rest(CatState *cat, int rest);

/* How long the paw keeps the mouse after it stops (seconds, default 1.5). */
void cat_set_mouse_hold(CatState *cat, double seconds);

/* Seconds without any input before the cat falls asleep (default 30; 0 = never). */
void cat_set_sleep_after(CatState *cat, double seconds);

/* How outlines are drawn (in every style). */
#define CAT_OUTLINE_NORMAL 0
#define CAT_OUTLINE_THIN 1
#define CAT_OUTLINE_THICK 2
#define CAT_OUTLINE_TINTED 3  /* a darker shade of each part's own colour */
#define CAT_OUTLINE_STICKER 4 /* plus a white border around everything */
#define CAT_OUTLINE_NONE 5
#define CAT_OUTLINE_COUNT 6
void cat_set_outline(CatState *cat, int outline);

/* Colours of the parts; choice 0 is the default, the comments list the choices. */
#define CAT_PART_EYES 0
#define CAT_PART_WHISKERS 1
#define CAT_PART_DESK 2
#define CAT_PART_KEYBOARD 3
#define CAT_PART_MOUSE 4
#define CAT_PART_PAD 5
#define CAT_PART_LETTERS 6
#define CAT_PART_COUNT 7
#define CAT_EYE_COLORS 7      /* coat's, dark, yellow, green, blue, amber, odd (two random colours) */
#define CAT_WHISKER_COLORS 6  /* coat's, dark, white, silver, gold, none */
#define CAT_DESK_COLORS 6     /* wood, dark wood, white, grey, pink, mint */
#define CAT_KEYBOARD_COLORS 6 /* slate, white, black, pink, mint, retro */
#define CAT_MOUSE_COLORS 6    /* slate, white, black, pink, mint, red */
#define CAT_PAD_COLORS 6      /* blue, red, green, purple, black, pink */
#define CAT_LETTER_COLORS 9   /* automatic, black, white, yellow, pink, blue, green, coat's, custom */
#define CAT_LETTER_CUSTOM 8   /* the colour given to cat_set_custom_letter_color() */
int cat_color_count(int part);
void cat_set_color(CatState *cat, int part, int choice);

/* The custom letter colour (choice CAT_LETTER_CUSTOM), 0xRRGGBB. */
void cat_set_custom_letter_color(CatState *cat, uint32_t rgb);

/* Odd eyes (the last eye colour) are two random colours; this picks a new pair.
   It also happens whenever odd eyes are chosen and when the cat is created. */
void cat_shuffle_odd_eyes(CatState *cat);

/* A saved appearance contains no live input, diary data or window settings.
   Both apps persist this fixed-width record alongside a user-supplied name. */
typedef struct {
    uint32_t version;
    int32_t style, figure, coat, outline;
    int32_t colors[CAT_PART_COUNT];
    uint32_t letter_rgb, iris_left, iris_right;
    int32_t left_handed, full_keyboard, desk, desk_length, eye_size, pad, perspective, rest;
    int32_t bubble_mode, letter_size, key_icons;
} CatLook;

CatLook cat_capture_look(const CatState *cat);
int cat_look_valid(const CatLook *look);
/* Returns 0 and leaves the cat unchanged for an unknown or damaged record. */
int cat_apply_look(CatState *cat, const CatLook *look);

/* Render (cat_picture_width() * scale) x (CAT_HEIGHT * scale) pixels, 4 bytes each:
   R, G, B, A (straight alpha), ready to show 1:1 on screen. */
void cat_render_scaled(const CatState *cat, uint8_t *rgba, int scale);

/* Render cat_picture_width() x CAT_HEIGHT pixels, 4 bytes each: R, G, B, A (straight alpha). */
void cat_render(const CatState *cat, uint8_t *rgba);

/* Render the cat's head into CAT_ICON_SIZE x CAT_ICON_SIZE RGBA pixels. */
void cat_render_icon(uint8_t *rgba);

#ifdef __cplusplus
}
#endif

#endif /* CAT_CORE_H */
