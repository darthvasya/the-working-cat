#ifndef CAT_STATS_H
#define CAT_STATS_H

#include "cat_core.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CatStats CatStats;

typedef struct {
    uint32_t keys, clicks;
} CatHour;

typedef struct {
    uint32_t keys, left_paw, clicks, left, right, middle, scrolls, pets;
    uint32_t active_minutes, longest_run, peak_keys, peak_minute;
    int peak_hour; /* -1 until the first key or click */
    CatHour hours[24];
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
CatHour cat_report_hour(const CatReport *report, int hour);

#define CAT_STATS_LETTERS 1
#define CAT_STATS_SYMBOLS 2
#define CAT_STATS_CONTROLS 3
#define CAT_STATS_MAX_RANKS 64
typedef struct {
    const char *label;
    uint32_t count;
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
