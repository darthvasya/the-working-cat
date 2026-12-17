#include "cat_stats.h"

typedef enum {
    KEY_LEFT_PAW, KEY_RIGHT_PAW, CLICK_LEFT, CLICK_RIGHT, CLICK_MIDDLE, SCROLL, PET
} CatAction;

typedef struct { uint32_t keys, clicks; } CatHour;
typedef struct {
    uint32_t version, date;
    CatHour hours[24];
    uint32_t left_paw, left, right, middle, scrolls, pets;
    uint32_t last_minute, minute_keys, peak_keys, peak_minute;
    uint32_t active[1440 / 32];
    uint32_t frequencies[3][CAT_STATS_MAX_RANKS];
    /* Version 2 starts here. The prefix is the complete v1 record. */
    uint32_t sprint, minute, five, measured_keys, bands[5];
    uint32_t measured_minute, measured_count;
} CatDay;

typedef struct {
    int date, second;
    uint32_t seconds[300], sprint, minute, five;
} CatPace;
struct CatStats {
    CatDay *days, *snapshot;
    int count, dirty, enabled;
    CatPace pace; /* reset on disable, day change or restart, never serialized */
};

void cat_stats_key_second(CatStats *s, CatAction action, const char *label, int date, int second);
int cat_stats_ordinal(int date);
void cat_stats_record(CatStats *stats, CatAction action);
void cat_stats_key(CatStats *stats, CatAction action, const char *label);
void cat_stats_key_at(CatStats *stats, CatAction action, const char *label, int date, int minute);
void cat_stats_record_at(CatStats *stats, CatAction action, int date, int minute);
int cat_day_ranked(const CatDay *day);
