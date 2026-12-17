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
    assert(!awards[54].value && !awards[55].value && !awards[58].value);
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

static void test_award_pages(void) {
    CatState *cat = cat_create(1);
    CatStats *s = cat_stats_start(cat);
    CatAward all[CAT_AWARD_COUNT], page[CAT_AWARD_SLOTS];
    assert(!cat_stats_awards(s, 20250131, 0, all));
    assert(!cat_award_page(all, 1, page));
    assert(!cat_award_page(all, CAT_AWARD_PAGES, page));
    assert(!cat_award_page(all, -1, page));
    for (int i = 0; i < CAT_AWARD_PAGES; ++i) {
        assert(*cat_award_page_name(i, 1) && *cat_award_page_name(i, 0));
        if (i < 2) continue;
        assert(cat_award_page(all, i, page) == CAT_AWARD_SLOTS);
        for (int j = 0; j < CAT_AWARD_SLOTS; ++j) {
            assert(page[j].collection == i-2);
            assert(page[j].goal && page[j].name && page[j].detail);
        }
    }

    /* A Monday–Sunday week counts once even when it spans two years. */
    int dates[] = {20241230, 20241231, 20250101, 20250102, 20250103, 20250104, 20250106, 20250120};
    for (int i = 0; i < 8; ++i) cat_stats_record_at(s, PET, dates[i], 0);
    cat_stats_awards(s, 20250102, 0, all);
    assert(all[36].value == 1 && !all[37].value && !all[68].earned);
    cat_stats_awards(s, 20250120, 1, all);
    assert(all[36].value == 1 && all[37].value == 1 && all[40].value == 2);
    assert(all[41].value == 2 && all[68].earned == 20250103 && all[69].value == 6);
    assert(all[70].value == 3 && all[66].earned == 20250106);
    int shown = cat_award_page(all, 1, page);
    assert(shown > 0 && page[0].earned == 20250106);
    for (int i = 1; i < shown; ++i) assert(page[i].earned && page[i].earned <= page[i-1].earned);
    assert(cat_award_page(all, 0, page) == CAT_AWARD_SLOTS);
    for (int i = 0; i < CAT_AWARD_SLOTS; ++i) {
        assert(!page[i].earned);
        if (i) assert(page[i-1].value * page[i].goal >= page[i].value * page[i-1].goal);
    }
    cat_destroy(cat);
}

static void test_full_collection(void) {
    /* Synthetic daily aggregates keep the test fast even for multi-year goals. */
    CatState *cat = cat_create(1);
    CatStats *s = cat_stats_start(cat);
    CatAward all[CAT_AWARD_COUNT], page[CAT_AWARD_SLOTS];
    const int lengths[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    for (int year = 2025; year <= 2026; ++year)
        for (int month = 1; month <= 12; ++month)
            for (int day = 1; day <= lengths[month-1]; ++day) {
                int date = year*10000 + month*100 + day;
                cat_stats_record_at(s, PET, date, 0);
                CatDay *d = &s->days[s->count-1];
                for (int h = 0; h < 21; h += 3) {
                    d->hours[h].keys = 2000;
                    d->hours[h].clicks = 200;
                    d->active[h*60/32] = 0xffffffffu;
                }
                d->left_paw = 7000;
                d->left = 1200;
                d->right = d->middle = 100;
                d->pets = 5;
                d->scrolls = 200;
                d->sprint = 100;
                d->minute = d->peak_keys = 300;
                d->five = 1000;
                d->measured_keys = 14000;
                d->bands[2] = 140;
                d->bands[4] = 2;
                for (int k = 0; k < 59; ++k) d->frequencies[0][k] = 200;
                for (int k = 0; k < 25; ++k) d->frequencies[1][k] = 20;
                for (int k = 0; k < 17; ++k) d->frequencies[2][k] = 100;
            }
    cat_stats_awards(s, 20250103, 0, all);
    for (int i = 30; i < CAT_AWARD_COUNT; ++i) assert(!all[i].earned);
    assert(cat_stats_awards(s, 20261230, 0, all) == CAT_AWARD_COUNT-1);
    assert(cat_award_page(all, 0, page) == 1 && page[0].goal == 730);
    assert(cat_stats_awards(s, 20261231, 1, all) == CAT_AWARD_COUNT);
    assert(!cat_award_page(all, 0, page));
    assert(all[36].earned == 20250122 && all[38].earned == 20250310);
    assert(all[88].earned == 20261231 && all[89].earned == 20261125);
    size_t size;
    const void *snapshot = cat_stats_data(s, &size);
    assert(cat_stats_restore(s, snapshot, size));
    assert(cat_stats_awards(s, 20261231, 0, all) == CAT_AWARD_COUNT);
    cat_stats_clear(s);
    assert(!cat_stats_awards(s, 20261231, 0, all));
    cat_destroy(cat);
}

int main(void) {
    test_award_pages();
    test_full_collection();
    test_insights();
    test_speed();
    test_periods();
    test_days();
    test_input_and_restart();
    return 0;
}
