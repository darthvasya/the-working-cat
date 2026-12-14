#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>

#include "../core/src/cat_stats_internal.h"

static void test_days(void) {
    CatState *cat = cat_create(1);
    CatStats *s = cat_stats_start(cat);
    assert(cat_stats_date(s, 0) == cat_stats_today());
    assert(!cat_stats_date(s, 1));
    assert(cat_stats_report(s, 20241231).peak_hour == -1);

    cat_stats_record_at(s, KEY_LEFT_PAW, 20241231, 1439);
    cat_stats_record_at(s, KEY_RIGHT_PAW, 20250101, 0);
    cat_stats_record_at(s, KEY_RIGHT_PAW, 20250101, 0);
    cat_stats_record_at(s, CLICK_RIGHT, 20250101, 1);
    cat_stats_record_at(s, SCROLL, 20250101, 2);
    cat_stats_record_at(s, PET, 20250101, 60);
    cat_stats_record_at(s, CLICK_LEFT, 20241231, 1439);
    assert(cat_stats_date(s, 1) == 20250101);
    assert(cat_stats_date(s, 2) == 20241231);
    assert(cat_stats_date(s, 3) == 0);
    CatReport r = cat_stats_report(s, 20241231);
    assert(r.keys == 1 && r.left_paw == 1 && r.left == 1 && r.peak_hour == 23);
    r = cat_stats_report(s, 20250101);
    assert(r.keys == 2 && !r.left_paw && r.right == 1 && r.scrolls == 1 && r.pets == 1);
    assert(r.active_minutes == 4 && r.longest_run == 3 && r.peak_minute == 0 && r.peak_keys == 2);
    assert(cat_report_hour(&r, 0).keys == 2 && cat_report_hour(&r, 0).clicks == 1);
    assert(!cat_report_hour(&r, -1).keys && !cat_report_hour(&r, 24).clicks);
    cat_destroy(cat);
}

static void test_input_and_restart(void) {
    CatState *cat = cat_create(1);
    CatStats *s = cat_stats_start(cat);
    cat_key(cat, 9, 1, 2.25f, CAT_ROW_HOME);
    cat_key(cat, 9, 0, 2.25f, CAT_ROW_HOME);
    cat_mouse_button(cat, CAT_BUTTON_LEFT, 1);
    cat_mouse_button(cat, CAT_BUTTON_LEFT, 0);
    assert(!cat_stats_dirty(s)); /* off until the user turns it on */
    cat_stats_set_enabled(s, 1);
    cat_set_bubbles(cat, CAT_BUBBLES_OFF);
    int date = cat_stats_today();
    for (int i = 0; i < 2; ++i) {
        cat_key_named(cat, 1, 1, 2.25f, CAT_ROW_HOME, "ё");
        cat_key_named(cat, 1, 1, 2.25f, CAT_ROW_HOME, "ё"); /* repeat */
        cat_key(cat, 1, 0, 2.25f, CAT_ROW_HOME);
    }
    cat_key(cat, 2, 1, 2.25f, CAT_ROW_HOME);
    cat_key(cat, 3, 1, 7.0f, CAT_ROW_SPACE);
    cat_key(cat, 4, 1, CAT_X_ARROW_UP, CAT_ROW_SPACE);
    cat_key_named(cat, 5, 1, 7.5f, CAT_ROW_NUMBER, "7");
    cat_key_named(cat, 6, 1, 7.5f, CAT_ROW_NUMBER, "+");
    cat_mouse_button(cat, CAT_BUTTON_MIDDLE, 1);
    cat_mouse_button(cat, CAT_BUTTON_MIDDLE, 1);
    cat_mouse_button(cat, CAT_BUTTON_MIDDLE, 0);
    cat_scroll(cat, 0);
    cat_scroll(cat, -0.5f);
    cat_scroll(cat, -0.5f); /* the same swipe */
    cat_pet(cat, 1);
    cat_pet(cat, 1);
    cat_pet(cat, 0);
    assert(cat_stats_dirty(s));

    CatState *other = cat_create(2);
    CatStats *copy = cat_stats_start(other);
    CatKeyCount ranks[CAT_STATS_MAX_RANKS];
    size_t size;
    const void *bytes = cat_stats_data(s, &size);
    /* Too little typed: no ranking on the screen or in the saved data. */
    assert(!cat_stats_ranking_ready(s, date));
    assert(!cat_stats_ranking(s, date, CAT_STATS_LETTERS, ranks));
    assert(cat_stats_restore(copy, bytes, size));
    for (int i = 0; i < CAT_STATS_RANKING_MIN; ++i) {
        cat_key_named(other, 1, 1, 2.25f, CAT_ROW_HOME, "b");
        cat_key(other, 1, 0, 2.25f, CAT_ROW_HOME);
    }
    assert(!cat_stats_ranking_ready(copy, date)); /* still off */
    cat_stats_set_enabled(copy, 1);
    for (int i = 0; i < CAT_STATS_RANKING_MIN; ++i) {
        cat_key_named(other, 1, 1, 2.25f, CAT_ROW_HOME, "b");
        cat_key(other, 1, 0, 2.25f, CAT_ROW_HOME);
    }
    assert(cat_stats_ranking_ready(copy, date));
    assert(cat_stats_ranking(copy, date, CAT_STATS_LETTERS, ranks) == 1); /* the first A and Ё were not saved */
    assert(!strcmp(ranks[0].label, "B") && ranks[0].count == CAT_STATS_RANKING_MIN);

    for (int i = 0; i < CAT_STATS_RANKING_MIN; ++i) {
        cat_key_named(cat, 8, 1, 7.5f, CAT_ROW_NUMBER, "7");
        cat_key(cat, 8, 0, 7.5f, CAT_ROW_NUMBER);
    }
    bytes = cat_stats_data(s, &size);
    assert(!cat_stats_restore(copy, NULL, 0));
    assert(!cat_stats_restore(copy, bytes, size - 1));
    assert(cat_stats_restore(copy, bytes, size));
    cat_destroy(cat);
    assert(!cat_stats_dirty(copy));
    CatReport r = cat_stats_report(copy, date);
    assert(r.keys == 7 + CAT_STATS_RANKING_MIN && r.clicks == 1 && r.middle == 1 && r.pets == 1 && r.scrolls == 1);
    assert(cat_stats_ranking(copy, date, CAT_STATS_LETTERS, ranks) == 2);
    assert(!strcmp(ranks[0].label, "Ё") && ranks[0].count == 2);
    assert(!strcmp(ranks[1].label, "A") && ranks[1].count == 1);
    assert(cat_stats_ranking(copy, date, CAT_STATS_SYMBOLS, ranks) == 2);
    assert(!strcmp(ranks[0].label, "7") && !strcmp(ranks[1].label, "+"));
    assert(cat_stats_ranking(copy, date, CAT_STATS_CONTROLS, ranks) == 2);
    assert(!strcmp(ranks[0].label, "SPACE") && !strcmp(ranks[1].label, "↑"));
    cat_key(other, 7, 1, 7, CAT_ROW_SPACE);
    assert(cat_stats_report(copy, date).keys == 8 + CAT_STATS_RANKING_MIN);
    cat_stats_saved(copy);
    assert(!cat_stats_dirty(copy));
    cat_stats_set_enabled(copy, 0);
    cat_stats_clear(copy);
    cat_key(other, 8, 1, 7, CAT_ROW_SPACE);
    cat_mouse_button(other, CAT_BUTTON_LEFT, 1);
    assert(!cat_stats_dirty(copy) && !cat_stats_report(copy, date).keys);
    cat_stats_set_enabled(copy, 1);
    cat_scroll(other, 1);
    assert(cat_stats_report(copy, date).scrolls == 1);
    cat_destroy(other);
}

int main(void) {
    test_days();
    test_input_and_restart();
    return 0;
}
