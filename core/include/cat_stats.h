#ifndef CAT_STATS_H
#define CAT_STATS_H

#include "cat_core.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CatStats CatStats;

#define CAT_PERIOD_DAY 0
#define CAT_PERIOD_THIS_WEEK 1
#define CAT_PERIOD_LAST_WEEK 2
#define CAT_PERIOD_WEEK 3
#define CAT_PERIOD_RANGE 4
#define CAT_PERIOD_ALL 5
#define CAT_PERIOD_THIS_YEAR 6
#define CAT_PERIOD_LAST_YEAR 7
#define CAT_PERIOD_YEAR 8

/* Inclusive local calendar dates, YYYYMMDD. Week selections always cover
   Monday through Sunday, even if the current week is still in progress. */
typedef struct {
    int mode, first, last;
} CatPeriod;

CatPeriod cat_stats_period(const CatStats *stats, int mode, int first, int last, int today);
CatPeriod cat_stats_shift(const CatStats *stats, CatPeriod period, int direction, int today);

#define CAT_CHART_MAX 31
typedef struct {
    uint64_t keys, clicks;
    int first, last; /* inclusive dates, both zero for hourly bars */
} CatBucket;

typedef struct {
    uint64_t keys, left_paw, clicks, left, right, middle, scrolls, pets;
    uint32_t active_minutes, longest_run, peak_keys, peak_minute;
    int peak_date, active_days, ranked_days;
    int peak_index, bucket_count; /* peak_index is -1 until the first key or click */
    CatBucket buckets[CAT_CHART_MAX];
} CatReport;

/* Attach once before processing input. The cat owns the returned history.
   Nothing is counted until cat_stats_set_enabled(stats, 1): the apps call it
   only after the user has agreed to keep the diary. */
CatStats *cat_stats_start(CatState *cat);
void cat_stats_set_enabled(CatStats *stats, int enabled);
void cat_stats_clear(CatStats *stats);

/* Local YYYYMMDD, newest first. Today is always available, even before
   the first event. Other dates with no activity are skipped. Zero ends the list. */
int cat_stats_today(void);
int cat_stats_date(const CatStats *stats, int index);
CatReport cat_stats_report(const CatStats *stats, int date);
CatReport cat_stats_summary(const CatStats *stats, CatPeriod period);
CatBucket cat_report_bucket(const CatReport *report, int index);

/* Peaks are rolling counts at one-second resolution. Bands count clock
   minutes with 1–29, 30–59, 60–119, 120–179 and 180+ presses respectively. */
typedef struct {
    uint32_t sprint, minute, five;
    int sprint_date, minute_date, five_date;
    uint64_t measured_keys, minutes, bands[5];
    uint64_t prior_keys, prior_minutes;
    uint32_t record;
} CatSpeed;
CatSpeed cat_stats_speed(const CatStats *stats, CatPeriod period);
uint64_t cat_speed_band(const CatSpeed *speed, int band);

typedef struct { uint64_t keys, clicks; } CatActivity;
typedef struct {
    CatActivity cells[7 * 24];
    int peak_cell, peak_hour, peak_weekday;
    uint64_t peak_hour_total, peak_weekday_total;
    int peak_block;
    uint64_t block_total;
} CatPatterns;
CatPatterns cat_stats_patterns(const CatStats *stats, CatPeriod period);
CatActivity cat_pattern_cell(const CatPatterns *patterns, int index);

/* Six awards per page. Progress is cumulative through the selected end
   date. No separate profile or unlock file survives clearing the diary. */
#define CAT_AWARD_SLOTS 6
#define CAT_AWARD_COUNT 90
#define CAT_AWARD_PAGES 17
typedef struct {
    const char *name, *detail;
    uint64_t value, goal;
    int earned, collection;
} CatAward;
int cat_stats_awards(const CatStats *stats, int through, int russian, CatAward *out);
/* Page 0 lists the closest locked goals, 1 the latest unlocks. Remaining
   pages are collections. Supply CAT_AWARD_SLOTS entries in out. */
const char *cat_award_page_name(int page, int russian);
int cat_award_page(const CatAward *all, int page, CatAward *out);

/* Logical US/RU keycaps. Only days eligible for the regular ranking count. */
#define CAT_CAP_MAX 96
typedef struct {
    const char *label, *alternate;
    uint64_t count;
    int row, units;
} CatCap;
int cat_stats_keyboard(const CatStats *stats, CatPeriod period, CatCap *out);
CatPeriod cat_stats_previous_period(CatPeriod period);

#define CAT_STATS_LETTERS 1
#define CAT_STATS_SYMBOLS 2
#define CAT_STATS_CONTROLS 3
#define CAT_STATS_MAX_RANKS 64
typedef struct {
    const char *label;
    uint64_t count;
} CatKeyCount;

/* Keys typed into password fields are counted too, and on a quiet day a ranking
   would give away which characters a password has. So a day has no rankings,
   neither here nor in the snapshot, until this many letters, digits and symbols
   have been typed. */
#define CAT_STATS_RANKING_MIN 200
int cat_stats_ranking_ready(const CatStats *stats, int date);

/* Fill up to CAT_STATS_MAX_RANKS entries in descending order. Labels point
   to constants, never to user input. Empty until the ranking is ready. */
int cat_stats_ranking(const CatStats *stats, int date, int group, CatKeyCount *out);
int cat_stats_period_ranking(const CatStats *stats, CatPeriod period, int group, CatKeyCount *out);

/* Opaque, versioned snapshot. Copy it before processing further input.
   Call saved only after successfully writing it to local storage.
   cat_stats_restore returns 0 for damaged data or an unknown version: keep
   such a file aside instead of overwriting it. cat_stats_data returns NULL
   when there is nothing to save or no memory. */
int cat_stats_restore(CatStats *stats, const void *bytes, size_t size);
int cat_stats_dirty(const CatStats *stats);
const void *cat_stats_data(CatStats *stats, size_t *size);
void cat_stats_saved(CatStats *stats);

#ifdef __cplusplus
}
#endif
#endif
