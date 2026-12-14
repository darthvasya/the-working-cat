#include "cat_stats_internal.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Fixed-width local format on both supported platforms. No raw labels or
   event stream. One bit per minute keeps activity and streaks
   accurate across restarts and repeated local hours. */
#define DAY_VERSION 1
#define MINUTES (24 * 60)
struct CatDay {
    uint32_t version, date;
    CatHour hours[24];
    uint32_t left_paw, left, right, middle, scrolls, pets;
    uint32_t last_minute, minute_keys, peak_keys, peak_minute;
    uint32_t active[MINUTES / 32];
    uint32_t frequencies[3][CAT_STATS_MAX_RANKS];
};

/* Indices are part of DAY_VERSION. Only aggregate counts from this fixed
   vocabulary, never arbitrary strings from the platform. */
static const char *const names[3][CAT_STATS_MAX_RANKS] = {
    {"A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z",
     "А","Б","В","Г","Д","Е","Ё","Ж","З","И","Й","К","Л","М","Н","О","П","Р","С","Т","У","Ф","Х","Ц","Ч",
     "Ш","Щ","Ъ","Ы","Ь","Э","Ю","Я"},
    {"0","1","2","3","4","5","6","7","8","9","~","`","!","@","#","$","%","^","&","*","(",")","-","_","=","+",
     "[","]","{","}","\\","|",";",":","'","\"",",",".","/","<",">","?","№","§"},
    {"SPACE","ENTER","BKSP","TAB","SHIFT","CTRL","ALT","WIN","CMD","OPT","CAPS","FN","ESC","DEL","INS",
     "HOME","END","PGUP","PGDN","MENU","HELP","←","↑","↓","→","F1","F2","F3","F4","F5","F6","F7","F8",
     "F9","F10","F11","F12","OTHER"}
};

static struct tm local_now(void) {
    time_t now = time(NULL);
    struct tm result = {0};
#ifdef _WIN32
    localtime_s(&result, &now);
#else
    localtime_r(&now, &result);
#endif
    return result;
}

static int date_of(struct tm t) {
    return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

int cat_stats_today(void) { return date_of(local_now()); }

void cat_stats_set_enabled(CatStats *s, int enabled) { s->enabled = enabled != 0; }

void cat_stats_clear(CatStats *s) {
    free(s->days);
    free(s->snapshot);
    s->days = s->snapshot = NULL;
    s->count = s->dirty = 0;
}

/* Sorted oldest first: most events hit the last entry immediately. */
static int position(const CatStats *s, uint32_t date) {
    int i = s->count;
    while (i && s->days[i - 1].date >= date) --i;
    return i;
}

int cat_stats_date(const CatStats *s, int index) {
    int today = cat_stats_today();
    if (index == 0) return today;
    int i = position(s, (uint32_t)today);
    return index > 0 && index <= i ? (int)s->days[i - index].date : 0;
}

void cat_stats_record(CatStats *s, CatAction action) {
    if (!s->enabled) return;
    struct tm now = local_now();
    cat_stats_record_at(s, action, date_of(now), now.tm_hour * 60 + now.tm_min);
}

static CatDay *record_at(CatStats *s, CatAction action, int date, int minute) {
    if (minute < 0 || minute >= MINUTES || date <= 0) return NULL;
    int i = position(s, (uint32_t)date);
    if (i == s->count || s->days[i].date != (uint32_t)date) {
        CatDay *days = realloc(s->days, (s->count + 1) * sizeof(*days));
        if (!days) return NULL;
        s->days = days;
        memmove(days + i + 1, days + i, (s->count - i) * sizeof(*days));
        memset(&days[i], 0, sizeof(*days));
        days[i].version = DAY_VERSION;
        days[i].date = (uint32_t)date;
        ++s->count;
    }
    CatDay *day = &s->days[i];
    CatHour *hour = &day->hours[minute / 60];
    s->dirty = 1;
    day->active[minute / 32] |= 1u << (minute % 32);
    switch (action) {
    case KEY_LEFT_PAW:
    case KEY_RIGHT_PAW:
        ++hour->keys;
        if (action == KEY_LEFT_PAW) ++day->left_paw;
        if (day->last_minute != (uint32_t)minute) {
            day->last_minute = (uint32_t)minute;
            day->minute_keys = 0;
        }
        if (++day->minute_keys > day->peak_keys) {
            day->peak_keys = day->minute_keys;
            day->peak_minute = (uint32_t)minute;
        }
        break;
    case CLICK_LEFT: ++day->left; ++hour->clicks; break;
    case CLICK_RIGHT: ++day->right; ++hour->clicks; break;
    case CLICK_MIDDLE: ++day->middle; ++hour->clicks; break;
    case SCROLL: ++day->scrolls; break;
    case PET: ++day->pets; break;
    }
    return day;
}

void cat_stats_record_at(CatStats *s, CatAction action, int date, int minute) {
    record_at(s, action, date, minute);
}

void cat_stats_key(CatStats *s, CatAction action, const char *label) {
    if (!s->enabled) return;
    struct tm now = local_now();
    CatDay *day = record_at(s, action, date_of(now), now.tm_hour * 60 + now.tm_min);
    if (!day) return;
    if (label[0] >= 1 && label[0] <= 4) {
        static const char *const arrows[] = {"←","↑","↓","→"};
        label = arrows[label[0] - 1];
    }
    for (int group = 0; group < 3; ++group) {
        for (int i = 0; i < CAT_STATS_MAX_RANKS && names[group][i]; ++i) {
            const char *name = names[group][i];
            if (!strcmp(label, name) || !strcmp(name, "OTHER")) {
                ++day->frequencies[group][i];
                return;
            }
        }
    }
}

static int ranking_ready(const CatDay *day) {
    uint32_t typed = 0;
    for (int group = 0; group < 2; ++group) /* letters and symbols */
        for (int i = 0; i < CAT_STATS_MAX_RANKS; ++i) typed += day->frequencies[group][i];
    return typed >= CAT_STATS_RANKING_MIN;
}

int cat_stats_ranking_ready(const CatStats *s, int date) {
    int index = position(s, (uint32_t)date);
    return index < s->count && s->days[index].date == (uint32_t)date && ranking_ready(&s->days[index]);
}

int cat_stats_ranking(const CatStats *s, int date, int group, CatKeyCount *out) {
    int index = position(s, (uint32_t)date), count = 0;
    if (index == s->count || s->days[index].date != (uint32_t)date ||
        group < 1 || group > 3 || !out || !ranking_ready(&s->days[index])) return 0;
    --group;
    for (int i = 0; i < CAT_STATS_MAX_RANKS && names[group][i]; ++i) {
        uint32_t n = s->days[index].frequencies[group][i];
        if (!n) continue;
        int j = count++;
        while (j > 0 && n > out[j - 1].count) {
            out[j] = out[j - 1];
            --j;
        }
        out[j].label = names[group][i];
        out[j].count = n;
    }
    return count;
}

CatReport cat_stats_report(const CatStats *s, int date) {
    CatReport r = {0};
    r.peak_hour = -1;
    int index = position(s, (uint32_t)date);
    if (index == s->count || s->days[index].date != (uint32_t)date) return r;
    const CatDay *d = &s->days[index];
    r.left_paw = d->left_paw;
    r.left = d->left;
    r.right = d->right;
    r.middle = d->middle;
    r.scrolls = d->scrolls;
    r.pets = d->pets;
    r.peak_keys = d->peak_keys;
    r.peak_minute = d->peak_minute;
    uint32_t best = 0, run = 0;
    for (int h = 0; h < 24; ++h) {
        CatHour hour = d->hours[h];
        r.hours[h] = hour;
        r.keys += hour.keys;
        r.clicks += hour.clicks;
        if (hour.keys + hour.clicks > best) {
            best = hour.keys + hour.clicks;
            r.peak_hour = h;
        }
    }
    for (int m = 0; m < MINUTES; ++m) {
        if (d->active[m / 32] & (1u << (m % 32))) {
            ++r.active_minutes;
            if (++run > r.longest_run) r.longest_run = run;
        } else run = 0;
    }
    return r;
}

CatHour cat_report_hour(const CatReport *r, int hour) {
    CatHour empty = {0};
    return hour >= 0 && hour < 24 ? r->hours[hour] : empty;
}

int cat_stats_restore(CatStats *s, const void *bytes, size_t size) {
    if (!bytes || !size || size % sizeof(CatDay) || size / sizeof(CatDay) > 100000) return 0;
    CatDay *days = malloc(size);
    if (!days) return 0;
    memcpy(days, bytes, size);
    int count = (int)(size / sizeof(CatDay));
    for (int i = 0; i < count; ++i) {
        const CatDay *d = &days[i];
        if (d->version != DAY_VERSION || d->date < 19000101 || d->date > 99991231 ||
            (i && days[i - 1].date >= d->date) || d->peak_minute >= MINUTES) {
            free(days);
            return 0;
        }
    }
    free(s->days);
    s->days = days;
    s->count = count;
    s->dirty = 0;
    return 1;
}

int cat_stats_dirty(const CatStats *s) { return s->dirty; }

const void *cat_stats_data(CatStats *s, size_t *size) {
    *size = 0;
    if (!s->count) return NULL;
    CatDay *copy = realloc(s->snapshot, s->count * sizeof(*copy));
    if (!copy) return NULL;
    s->snapshot = copy;
    memcpy(copy, s->days, s->count * sizeof(*copy));
    for (int i = 0; i < s->count; ++i)
        if (!ranking_ready(&copy[i])) memset(copy[i].frequencies, 0, sizeof(copy[i].frequencies));
    *size = s->count * sizeof(*copy);
    return copy;
}

void cat_stats_saved(CatStats *s) { s->dirty = 0; }
