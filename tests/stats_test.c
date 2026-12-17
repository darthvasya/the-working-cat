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
    assert(cat_stats_report(s, 20241231).peak_index == -1);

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
    assert(r.keys == 1 && r.left_paw == 1 && r.left == 1 && r.peak_index == 23);
    r = cat_stats_report(s, 20250101);
    assert(r.keys == 2 && !r.left_paw && r.right == 1 && r.scrolls == 1 && r.pets == 1);
    assert(r.active_minutes == 4 && r.longest_run == 3 && r.peak_minute == 0 && r.peak_keys == 2);
    assert(cat_report_bucket(&r, 0).keys == 2 && cat_report_bucket(&r, 0).clicks == 1);
    assert(!cat_report_bucket(&r, -1).keys && !cat_report_bucket(&r, 24).clicks);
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

static void test_periods(void) {
    CatState *cat = cat_create(1);
    CatStats *s = cat_stats_start(cat);
    const int today = 20250105; /* Sunday */
    CatPeriod week = cat_stats_period(s, CAT_PERIOD_THIS_WEEK, 0, 0, today);
    assert(week.first == 20241230 && week.last == today);
    CatPeriod prev = cat_stats_shift(s, week, -1, today);
    assert(prev.mode == CAT_PERIOD_LAST_WEEK && prev.first == 20241223 && prev.last == 20241229);
    CatPeriod year = cat_stats_period(s, CAT_PERIOD_LAST_YEAR, 0, 0, today);
    assert(year.first == 20240101 && year.last == 20241231);
    assert(cat_stats_previous_period(year).first == 20230101);
    assert(cat_stats_shift(s, year, 1, today).first == 20250101);
    assert(cat_stats_shift(s, year, -1, today).last == 20231231);
    assert(cat_stats_shift(s, prev, 1, today).first == week.first);
    assert(cat_stats_shift(s, week, 1, today).first == week.first);
    CatPeriod leap = cat_stats_period(s, CAT_PERIOD_WEEK, 20240229, 0, today);
    assert(leap.first == 20240226 && leap.last == 20240303);
    CatPeriod all = cat_stats_period(s, CAT_PERIOD_ALL, 0, 0, today);
    assert(all.first == today && !cat_stats_summary(s, all).active_days);

    cat_stats_record_at(s, CLICK_RIGHT, 20240229, 100);
    cat_stats_record_at(s, KEY_LEFT_PAW, 20241230, 1439);
    cat_stats_record_at(s, CLICK_MIDDLE, 20241231, 0);
    cat_stats_record_at(s, CLICK_LEFT, 20241231, 1);
    cat_stats_record_at(s, SCROLL, 20250102, 0);
    cat_stats_record_at(s, PET, 20250105, 0);
    CatReport r = cat_stats_summary(s, week);
    assert(r.active_days == 4 && r.active_minutes == 5 && r.longest_run == 3);
    assert(r.keys == 1 && r.left_paw == 1 && r.clicks == 2 && r.middle == 1 && !r.right);
    assert(r.scrolls == 1 && r.pets == 1 && r.peak_date == 20241230 && r.peak_minute == 1439);
    assert(r.bucket_count == 7 && r.peak_index == 1 && r.buckets[1].clicks == 2);
    assert(r.buckets[2].first == 20250101 && r.buckets[2].keys == 0);
    CatPeriod range = cat_stats_period(s, CAT_PERIOD_RANGE, 20241231, 20250102, today);
    r = cat_stats_summary(s, range);
    assert(r.active_days == 2 && !r.keys && !r.pets && r.scrolls == 1 && r.longest_run == 2);
    assert(cat_stats_shift(s, range, 1, today).first == 20250103);
    all = cat_stats_period(s, CAT_PERIOD_ALL, 0, 0, today);
    r = cat_stats_summary(s, all);
    assert(r.active_days == 5 && r.clicks == 3 && r.bucket_count <= CAT_CHART_MAX);
    assert(r.buckets[0].first == 20240229 && r.buckets[r.bucket_count - 1].last == today);
    uint64_t clicks = 0;
    for (int i = 0; i < r.bucket_count; ++i) clicks += r.buckets[i].clicks;
    assert(clicks == r.clicks);
    CatPeriod day = cat_stats_period(s, CAT_PERIOD_DAY, today, today, today);
    assert(cat_stats_shift(s, day, -1, today).first == 20250102);

    CatKeyCount ranks[CAT_STATS_MAX_RANKS];
    for (int i = 0; i < CAT_STATS_RANKING_MIN - 1; ++i) {
        cat_stats_key_at(s, KEY_LEFT_PAW, "A", 20250101, 50);
        cat_stats_key_at(s, KEY_LEFT_PAW, "B", 20250102, 60);
    }
    assert(!cat_stats_period_ranking(s, week, CAT_STATS_LETTERS, ranks));
    cat_stats_key_at(s, KEY_LEFT_PAW, "A", 20250101, 50);
    assert(cat_stats_period_ranking(s, week, CAT_STATS_LETTERS, ranks) == 1);
    assert(!strcmp(ranks[0].label, "A") && ranks[0].count == CAT_STATS_RANKING_MIN);
    cat_stats_key_at(s, KEY_LEFT_PAW, "A", 20250102, 60);
    assert(cat_stats_period_ranking(s, week, CAT_STATS_LETTERS, ranks) == 2);
    assert(ranks[0].count == CAT_STATS_RANKING_MIN + 1 && ranks[1].count == CAT_STATS_RANKING_MIN - 1);
    assert(cat_stats_summary(s, week).ranked_days == 2);
    cat_destroy(cat);
}

static void test_speed(void) {
    CatState *cat = cat_create(1);
    CatStats *s = cat_stats_start(cat);
    CatPeriod p = {CAT_PERIOD_DAY, 20250106, 20250106}; /* Monday */
    for (int i = 0; i < 305; ++i)
        cat_stats_key_second(s, KEY_LEFT_PAW, "K", p.first, i);
    CatSpeed speed = cat_stats_speed(s, p);
    assert(speed.sprint == 10 && speed.minute == 60 && speed.five == 300);
    assert(speed.measured_keys == 305 && speed.minutes == 6);
    assert(cat_speed_band(&speed, 2) == 5 && speed.bands[0] == 1);
    cat_stats_key_second(s, KEY_LEFT_PAW, "K", p.first, 4000);
    assert(s->pace.sprint == 1 && s->pace.five == 1);
    cat_stats_key_second(s, KEY_LEFT_PAW, "K", p.first, 3999);
    assert(s->pace.sprint == 1);
    cat_stats_record_at(s, CLICK_LEFT, p.first, 5);
    CatPatterns a = cat_stats_patterns(s, p);
    assert(a.peak_cell == 0 && a.peak_hour == 0 && a.peak_weekday == 0);
    assert(a.peak_hour_total == 306 && a.peak_weekday_total == 308);
    assert(cat_pattern_cell(&a, 0).clicks == 1 && !cat_pattern_cell(&a, -1).keys);
    cat_stats_record_at(s, CLICK_RIGHT, p.first, 1439);
    a = cat_stats_patterns(s, p);
    assert(a.peak_block == 23 && a.block_total == 309);
    cat_stats_key_second(s, KEY_RIGHT_PAW, "A", 20250107, 0);
    assert(s->pace.five == 1);
    CatPeriod next = {CAT_PERIOD_DAY, 20250107, 20250107};
    speed = cat_stats_speed(s, next);
    assert(speed.prior_minutes == 7 && speed.prior_keys == 307 && speed.record == 60);
    size_t size;
    const void *snapshot = cat_stats_data(s, &size);
    assert(cat_stats_restore(s, snapshot, size));
    assert(!s->pace.date && cat_stats_speed(s, p).five == 300);
    /* A real v1 record ended just before the new metrics. */
    CatDay old = s->days[0];
    old.version = 1;
    assert(offsetof(CatDay, sprint) == 1188);
    assert(cat_stats_restore(s, &old, offsetof(CatDay, sprint)));
    assert(!cat_stats_speed(s, p).minutes && cat_stats_summary(s, p).keys == 307);
    assert(cat_stats_ranking_ready(s, p.first));
    cat_stats_key_second(s, KEY_LEFT_PAW, "J", p.first, 3999);
    assert(cat_stats_speed(s, p).sprint == 1);
    cat_stats_set_enabled(s, 0);
    assert(!s->pace.date);
    cat_destroy(cat);
}

static void test_insights(void) {
    CatState *cat = cat_create(1);
    CatStats *s = cat_stats_start(cat);
    CatPeriod week = {CAT_PERIOD_WEEK, 20241230, 20250105};
    CatPeriod prev = cat_stats_previous_period(week);
    assert(prev.first == 20241223 && prev.last == 20241229);
    CatAward awards[CAT_AWARD_COUNT];
    CatCap caps[CAT_CAP_MAX];
    for (int i = 0; i < 199; ++i)
        cat_stats_key_second(s, KEY_LEFT_PAW, i % 2 ? "A" : "Ф", week.first, 3600+i/10);
    cat_stats_key_at(s, KEY_RIGHT_PAW, "K", 20241231, 0);
    cat_stats_record_at(s, PET, 20250101, 1);
    cat_stats_record_at(s, PET, 20250103, 1);
    assert(cat_stats_awards(s, week.last, 1, awards) > 0);
    assert(awards[0].earned == week.first && awards[8].earned == week.first);
    assert(awards[12].earned == 20250101 && awards[12].value == 3 && !awards[13].earned);
    assert(!awards[18].value && awards[29].value == 2);
    int n = cat_stats_keyboard(s, week, caps);
    for (int i = 0; i < n; ++i) assert(!caps[i].count);
    cat_stats_key_at(s, KEY_LEFT_PAW, "A", week.first, 61);
    n = cat_stats_keyboard(s, week, caps);
    uint64_t mapped = 0;
    for (int i = 0; i < n; ++i) {
        mapped += caps[i].count;
        if (!strcmp(caps[i].label, "A")) assert(caps[i].count == 200);
    }
    assert(mapped == 200);
    cat_stats_awards(s, week.first, 0, awards);
    assert(awards[18].value == 2 && !awards[27].earned);
    cat_stats_clear(s);
    assert(!cat_stats_awards(s, week.last, 0, awards));
    cat_destroy(cat);
}

int main(void) {
    test_insights();
    test_speed();
    test_periods();
    test_days();
    test_input_and_restart();
    return 0;
}
