#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "cat_core.h"
#include "cat_stats.h"

static void check_look(const CatState *cat, const CatLook *expected) {
    CatLook actual = cat_capture_look(cat);
    assert(!memcmp(expected, &actual, sizeof(actual)));
}

int main(void) {
    CatState *cat = cat_create(1), *other = cat_create(42);
    CatLook initial = cat_capture_look(cat);
    assert(cat_look_valid(&initial));
    cat_set_style(cat, CAT_STYLE_CARTOON);
    cat_set_figure(cat, CAT_BODY_FLUFFY);
    cat_set_coat(cat, CAT_COAT_CALICO);
    cat_set_outline(cat, CAT_OUTLINE_STICKER);
    for (int i = 0; i < CAT_PART_COUNT; ++i) cat_set_color(cat, i, cat_color_count(i) - 1);
    cat_set_custom_letter_color(cat, 0);
    cat_set_left_handed(cat, 1);
    cat_set_keyboard(cat, CAT_KEYBOARD_FULL);
    cat_set_desk_length(cat, CAT_DESK_LENGTH_MAX);
    cat_set_eye_size(cat, CAT_EYE_SIZE_MAX);
    cat_set_pad(cat, 0);
    cat_set_perspective(cat, 1);
    cat_set_rest(cat, CAT_REST_MOUSE);
    cat_set_bubbles(cat, CAT_BUBBLES_FLOAT);
    cat_set_letter_size(cat, 4);
    cat_set_key_icons(cat, 1);
    CatLook saved = cat_capture_look(cat);
    assert(saved.letter_rgb == 0 && saved.colors[CAT_PART_LETTERS] == CAT_LETTER_CUSTOM);
    assert(saved.iris_left != saved.iris_right);
    assert(cat_apply_look(other, &saved));
    check_look(other, &saved);
    assert(cat_picture_width(cat) == cat_picture_width(other));
    size_t size = (size_t)cat_picture_width(cat) * CAT_HEIGHT * 4;
    uint8_t *a = malloc(size), *b = malloc(size);
    assert(a && b);
    cat_render_scaled(cat, a, 1);
    cat_render_scaled(other, b, 1);
    assert(!memcmp(a, b, size));
    free(a);
    free(b);

    CatStats *stats = cat_stats_start(cat);
    cat_stats_set_enabled(stats, 1);
    cat_key_named(cat, 10, 1, 5, CAT_ROW_HOME, "Q");
    check_look(cat, &saved);
    cat_shuffle_odd_eyes(cat);
    assert(cat_apply_look(cat, &initial));
    assert(cat_apply_look(cat, &saved));
    check_look(cat, &saved);
    assert(cat_stats_report(stats, cat_stats_today()).keys == 1);

    CatLook bad = initial;
    bad.version = 1; /* counted the figures and styles differently */
    assert(!cat_apply_look(cat, &bad));
    bad = initial;
    bad.colors[CAT_PART_EYES] = CAT_EYE_COLORS;
    assert(!cat_apply_look(cat, &bad));
    bad = initial;
    bad.desk_length = CAT_DESK_LENGTH_MAX + 1;
    assert(!cat_apply_look(cat, &bad));
    bad = initial;
    bad.eye_size = CAT_EYE_SIZE_MIN - 1;
    assert(!cat_apply_look(cat, &bad));
    check_look(cat, &saved);
    cat_destroy(cat);
    cat_destroy(other);
    return 0;
}
