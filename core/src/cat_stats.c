#include "cat_stats_internal.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Fixed-width local format on both supported platforms. No raw labels or
   event stream. One bit per minute keeps activity and streaks
   accurate across restarts and repeated local hours. */
#define DAY_VERSION 1
#define MINUTES (24 * 60)
typedef struct { uint32_t keys, clicks; } CatHour;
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

/* Count civil days from Monday 0001-01-01. No timestamps, so a change of
   UTC offset or a 23-hour day cannot shift a week boundary. */
static int year_start(int year) {
    int y = year - 1;
    return 365 * y + y / 4 - y / 100 + y / 400;
}

static int ordinal(int date) {
    static const int offsets[] = {0,31,59,90,120,151,181,212,243,273,304,334};
    int y = date / 10000, m = date / 100 % 100;
    if (m < 1 || m > 12) return -1;
    int leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
    return year_start(y) + offsets[m - 1] + (leap && m > 2) + date % 100 - 1;
}

static int civil_date(int day) {
    int y = 1, end = 10000;
    while (y + 1 < end) {
        int mid = (y + end) / 2;
        if (year_start(mid) <= day) y = mid;
        else end = mid;
    }
    int first = y * 10000 + 101;
    while (first % 10000 < 1201 && ordinal(first + 100) <= day) first += 100;
    return first + day - ordinal(first);
}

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

CatPeriod cat_stats_period(const CatStats *s, int mode, int first, int last, int today) {
    CatPeriod p = {mode, first, last};
    if (first < 19000101 || first > today) p.first = today;
    if (last < 19000101 || last > today) p.last = today;
    if (mode == CAT_PERIOD_ALL) {
        p.first = s->count && (int)s->days[0].date < today ? (int)s->days[0].date : today;
        p.last = today;
    } else if (mode == CAT_PERIOD_RANGE) {
        if (p.last < p.first) p.last = p.first;
    } else if (mode >= CAT_PERIOD_THIS_WEEK && mode <= CAT_PERIOD_WEEK) {
        int current = ordinal(today) / 7 * 7;
        int monday = mode == CAT_PERIOD_THIS_WEEK ? current :
                     mode == CAT_PERIOD_LAST_WEEK ? current - 7 : ordinal(p.first) / 7 * 7;
        p.first = civil_date(monday);
        p.last = civil_date(monday + 6);
        p.mode = monday == current ? CAT_PERIOD_THIS_WEEK :
                 monday == current - 7 ? CAT_PERIOD_LAST_WEEK : CAT_PERIOD_WEEK;
    } else {
        p.last = p.first;
    }
    return p;
}

CatPeriod cat_stats_shift(const CatStats *s, CatPeriod p, int direction, int today) {
    if (p.mode == CAT_PERIOD_ALL || (direction > 0 && p.last >= today)) return p;
    if (p.mode == CAT_PERIOD_DAY) { /* Skip empty dates when using the arrows. */
        int i = position(s, (uint32_t)p.first);
        if (direction < 0 && !i) return p;
        if (direction > 0 && i < s->count && (int)s->days[i].date == p.first) ++i;
        int next = direction < 0 ? (int)s->days[i - 1].date :
                   i < s->count ? (int)s->days[i].date : today;
        return cat_stats_period(s, p.mode, next, next, today);
    }
    int start = ordinal(p.first), end = ordinal(p.last);
    int delta = (end - start + 1) * direction;
    if (start + delta < ordinal(19000101)) return p;
    if (p.mode == CAT_PERIOD_RANGE && end + delta > ordinal(today)) delta = ordinal(today) - end;
    return cat_stats_period(s, p.mode == CAT_PERIOD_RANGE ? p.mode : CAT_PERIOD_WEEK,
                            civil_date(start + delta), civil_date(end + delta), today);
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
    cat_stats_key_at(s, action, label, date_of(now), now.tm_hour * 60 + now.tm_min);
}

void cat_stats_key_at(CatStats *s, CatAction action, const char *label, int date, int minute) {
    CatDay *day = record_at(s, action, date, minute);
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
    CatPeriod p = {CAT_PERIOD_DAY, date, date};
    return cat_stats_period_ranking(s, p, group, out);
}

int cat_stats_period_ranking(const CatStats *s, CatPeriod p, int group, CatKeyCount *out) {
    if (group < 1 || group > 3 || !out) return 0;
    --group;
    uint64_t totals[CAT_STATS_MAX_RANKS] = {0};
    for (int i = position(s, (uint32_t)p.first); i < s->count && (int)s->days[i].date <= p.last; ++i) {
        const CatDay *day = &s->days[i];
        if (!ranking_ready(day)) continue; /* Apply the privacy threshold before summing. */
        for (int k = 0; k < CAT_STATS_MAX_RANKS; ++k) totals[k] += day->frequencies[group][k];
    }
    int count = 0;
    for (int i = 0; i < CAT_STATS_MAX_RANKS && names[group][i]; ++i) {
        if (!totals[i]) continue;
        int j = count++;
        while (j > 0 && totals[i] > out[j - 1].count) {
            out[j] = out[j - 1];
            --j;
        }
        out[j].label = names[group][i];
        out[j].count = totals[i];
    }
    return count;
}

CatReport cat_stats_report(const CatStats *s, int date) {
    CatPeriod p = {CAT_PERIOD_DAY, date, date};
    return cat_stats_summary(s, p);
}

CatReport cat_stats_summary(const CatStats *s, CatPeriod p) {
    CatReport r = {0};
    r.peak_index = -1;
    if (p.first > p.last) return r;
    int start = ordinal(p.first), length = ordinal(p.last) - start + 1;
    if (length <= 0) return r;
    /* Fit long periods into the chart without dropping empty dates.
       Split at whole weeks where possible, and keep the last partial group. */
    int width = length <= CAT_CHART_MAX ? 1 : 7 * ((length - 1) / (7 * CAT_CHART_MAX) + 1);
    r.bucket_count = length == 1 ? 24 : (length + width - 1) / width;
    for (int i = 0; length > 1 && i < r.bucket_count; ++i) {
        r.buckets[i].first = civil_date(start + i * width);
        r.buckets[i].last = i == r.bucket_count - 1 ? p.last : civil_date(start + (i + 1) * width - 1);
    }

    uint32_t run = 0;
    int previous = -1;
    for (int i = position(s, (uint32_t)p.first); i < s->count && (int)s->days[i].date <= p.last; ++i) {
        const CatDay *d = &s->days[i];
        int day = ordinal((int)d->date);
        ++r.active_days;
        r.ranked_days += ranking_ready(d);
        r.left_paw += d->left_paw;
        r.left += d->left;
        r.right += d->right;
        r.middle += d->middle;
        r.scrolls += d->scrolls;
        r.pets += d->pets;
        if (d->peak_keys > r.peak_keys) {
            r.peak_keys = d->peak_keys;
            r.peak_minute = d->peak_minute;
            r.peak_date = (int)d->date;
        }
        for (int h = 0; h < 24; ++h) {
            CatBucket *bucket = &r.buckets[length == 1 ? h : (day - start) / width];
            bucket->keys += d->hours[h].keys;
            bucket->clicks += d->hours[h].clicks;
            r.keys += d->hours[h].keys;
            r.clicks += d->hours[h].clicks;
        }
        if (day != previous + 1) run = 0;
        previous = day;
        for (int m = 0; m < MINUTES; ++m) {
            if (d->active[m / 32] & (1u << (m % 32))) {
                ++r.active_minutes;
                if (++run > r.longest_run) r.longest_run = run;
            } else run = 0;
        }
    }
    uint64_t best = 0;
    for (int i = 0; i < r.bucket_count; ++i) {
        uint64_t total = r.buckets[i].keys + r.buckets[i].clicks;
        if (total > best) {
            r.peak_index = i;
            best = total;
        }
    }
    return r;
}

CatBucket cat_report_bucket(const CatReport *r, int index) {
    CatBucket empty = {0};
    return index >= 0 && index < r->bucket_count ? r->buckets[index] : empty;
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
            civil_date(ordinal((int)d->date)) != (int)d->date ||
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
