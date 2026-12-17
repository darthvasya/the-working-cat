#include "cat_stats_internal.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Fixed-width local format on both supported platforms. No raw labels or
   event stream. One bit per minute keeps activity and streaks
   accurate across restarts and repeated local hours. */
#define DAY_VERSION 2
#define MINUTES (24 * 60)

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

int cat_stats_ordinal(int date) {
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
    while (first % 10000 < 1201 && cat_stats_ordinal(first + 100) <= day) first += 100;
    return first + day - cat_stats_ordinal(first);
}

CatPeriod cat_stats_previous_period(CatPeriod p) {
    if (p.mode >= CAT_PERIOD_THIS_YEAR && p.mode <= CAT_PERIOD_YEAR && p.first > 19000101) {
        CatPeriod last_year = {CAT_PERIOD_YEAR, p.first - 10000, p.last - 10000};
        return last_year;
    }
    int start = cat_stats_ordinal(p.first), length = cat_stats_ordinal(p.last) - start + 1;
    CatPeriod prev = {CAT_PERIOD_RANGE, 0, 0};
    if (length > 0 && start - length >= cat_stats_ordinal(19000101)) {
        prev.first = civil_date(start - length);
        prev.last = civil_date(start - 1);
    }
    return prev;
}

void cat_stats_set_enabled(CatStats *s, int enabled) {
    s->enabled = enabled != 0;
    if (!enabled) memset(&s->pace, 0, sizeof(s->pace));
}

void cat_stats_clear(CatStats *s) {
    free(s->days);
    free(s->snapshot);
    s->days = s->snapshot = NULL;
    s->count = s->dirty = 0;
    memset(&s->pace, 0, sizeof(s->pace));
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
    } else if (mode >= CAT_PERIOD_THIS_YEAR && mode <= CAT_PERIOD_YEAR) {
        int current = today / 10000;
        int year = mode == CAT_PERIOD_THIS_YEAR ? current :
                   mode == CAT_PERIOD_LAST_YEAR ? current - 1 : p.first / 10000;
        p.first = year * 10000 + 101;
        p.last = year * 10000 + 1231;
        p.mode = year == current ? CAT_PERIOD_THIS_YEAR :
                 year == current - 1 ? CAT_PERIOD_LAST_YEAR : CAT_PERIOD_YEAR;
    } else if (mode == CAT_PERIOD_RANGE) {
        if (p.last < p.first) p.last = p.first;
    } else if (mode >= CAT_PERIOD_THIS_WEEK && mode <= CAT_PERIOD_WEEK) {
        int current = cat_stats_ordinal(today) / 7 * 7;
        int monday = mode == CAT_PERIOD_THIS_WEEK ? current :
                     mode == CAT_PERIOD_LAST_WEEK ? current - 7 : cat_stats_ordinal(p.first) / 7 * 7;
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
    if (p.mode >= CAT_PERIOD_THIS_YEAR && p.mode <= CAT_PERIOD_YEAR) {
        int first = p.first + direction * 10000;
        if (first < 19000101) return p;
        return cat_stats_period(s, CAT_PERIOD_YEAR, first, first, today);
    }
    if (p.mode == CAT_PERIOD_DAY) { /* Skip empty dates when using the arrows. */
        int i = position(s, (uint32_t)p.first);
        if (direction < 0 && !i) return p;
        if (direction > 0 && i < s->count && (int)s->days[i].date == p.first) ++i;
        int next = direction < 0 ? (int)s->days[i - 1].date :
                   i < s->count ? (int)s->days[i].date : today;
        return cat_stats_period(s, p.mode, next, next, today);
    }
    int start = cat_stats_ordinal(p.first), end = cat_stats_ordinal(p.last);
    int delta = (end - start + 1) * direction;
    if (start + delta < cat_stats_ordinal(19000101)) return p;
    if (p.mode == CAT_PERIOD_RANGE && end + delta > cat_stats_ordinal(today)) delta = cat_stats_ordinal(today) - end;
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
    cat_stats_key_second(s, action, label, date_of(now),
                         now.tm_hour * 3600 + now.tm_min * 60 + now.tm_sec);
}

void cat_stats_key_at(CatStats *s, CatAction action, const char *label, int date, int minute) {
    if (minute >= 0 && minute < MINUTES) cat_stats_key_second(s, action, label, date, minute * 60);
}

static int band(uint32_t n) {
    return (n >= 30) + (n >= 60) + (n >= 120) + (n >= 180);
}

static void measure(CatPace *p, CatDay *day, int second) {
    if (p->date != (int)day->date || second < p->second || second - p->second >= 300) {
        memset(p, 0, sizeof(*p));
        p->date = (int)day->date;
        p->second = second;
    }
    while (p->second < second) {
        int t = ++p->second;
        p->sprint -= p->seconds[(t + 290) % 300];
        p->minute -= p->seconds[(t + 240) % 300];
        p->five -= p->seconds[t % 300];
        p->seconds[t % 300] = 0;
    }
    ++p->seconds[second % 300];
    if (++p->sprint > day->sprint) day->sprint = p->sprint;
    if (++p->minute > day->minute) day->minute = p->minute;
    if (++p->five > day->five) day->five = p->five;

    uint32_t minute = (uint32_t)second / 60;
    if (day->measured_minute != minute) {
        day->measured_minute = minute;
        day->measured_count = 0;
    }
    if (day->measured_count) --day->bands[band(day->measured_count)];
    ++day->measured_keys;
    ++day->bands[band(++day->measured_count)];
}

void cat_stats_key_second(CatStats *s, CatAction action, const char *label, int date, int second) {
    if (second < 0 || second >= 86400) return;
    CatDay *day = record_at(s, action, date, second / 60);
    if (!day) return;
    measure(&s->pace, day, second);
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

int cat_day_ranked(const CatDay *day) {
    uint32_t typed = 0;
    for (int group = 0; group < 2; ++group) /* letters and symbols */
        for (int i = 0; i < CAT_STATS_MAX_RANKS; ++i) typed += day->frequencies[group][i];
    return typed >= CAT_STATS_RANKING_MIN;
}

int cat_stats_ranking_ready(const CatStats *s, int date) {
    int index = position(s, (uint32_t)date);
    return index < s->count && s->days[index].date == (uint32_t)date && cat_day_ranked(&s->days[index]);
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
        if (!cat_day_ranked(day)) continue; /* Apply the privacy threshold before summing. */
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
    int start = cat_stats_ordinal(p.first), length = cat_stats_ordinal(p.last) - start + 1;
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
        int day = cat_stats_ordinal((int)d->date);
        ++r.active_days;
        r.ranked_days += cat_day_ranked(d);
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

CatSpeed cat_stats_speed(const CatStats *s, CatPeriod p) {
    CatSpeed speed = {0};
    int start = cat_stats_ordinal(p.first) - 30;
    for (int i = 0; i < s->count; ++i) {
        const CatDay *day = &s->days[i];
        int date = (int)day->date;
        if (day->minute > speed.record) speed.record = day->minute;
        if (date > p.last || cat_stats_ordinal(date) < start) continue;
        if (date < p.first) {
            speed.prior_keys += day->measured_keys;
            for (int j = 0; j < 5; ++j) speed.prior_minutes += day->bands[j];
            continue;
        }
        if (day->sprint > speed.sprint) { speed.sprint = day->sprint; speed.sprint_date = date; }
        if (day->minute > speed.minute) { speed.minute = day->minute; speed.minute_date = date; }
        if (day->five > speed.five) { speed.five = day->five; speed.five_date = date; }
        speed.measured_keys += day->measured_keys;
        for (int j = 0; j < 5; ++j) {
            speed.bands[j] += day->bands[j];
            speed.minutes += day->bands[j];
        }
    }
    return speed;
}

uint64_t cat_speed_band(const CatSpeed *s, int i) { return i >= 0 && i < 5 ? s->bands[i] : 0; }

CatPatterns cat_stats_patterns(const CatStats *s, CatPeriod p) {
    CatPatterns a = {0};
    uint64_t hours[24] = {0}, weekdays[7] = {0}, best = 0;
    a.peak_cell = a.peak_hour = a.peak_weekday = a.peak_block = -1;
    for (int i = position(s, (uint32_t)p.first); i < s->count && (int)s->days[i].date <= p.last; ++i) {
        const CatDay *d = &s->days[i];
        int w = cat_stats_ordinal((int)d->date) % 7;
        for (int h = 0; h < 24; ++h) {
            CatActivity *cell = &a.cells[w * 24 + h];
            cell->keys += d->hours[h].keys;
            cell->clicks += d->hours[h].clicks;
        }
    }
    for (int i = 0; i < 168; ++i) {
        uint64_t n = a.cells[i].keys + a.cells[i].clicks;
        hours[i % 24] += n;
        weekdays[i / 24] += n;
        if (n > best) { best = n; a.peak_cell = i; }
    }
    for (int i = 0; i < 24; ++i)
        if (hours[i] > a.peak_hour_total) { a.peak_hour_total = hours[i]; a.peak_hour = i; }
    for (int i = 0; i < 7; ++i)
        if (weekdays[i] > a.peak_weekday_total) { a.peak_weekday_total = weekdays[i]; a.peak_weekday = i; }
    for (int i = 0; i < 24; ++i) {
        uint64_t sum = hours[i] + hours[(i+1)%24] + hours[(i+2)%24];
        if (sum > a.block_total) { a.block_total = sum; a.peak_block = i; }
    }
    return a;
}

CatActivity cat_pattern_cell(const CatPatterns *a, int i) {
    CatActivity empty = {0};
    return i >= 0 && i < 168 ? a->cells[i] : empty;
}

int cat_stats_restore(CatStats *s, const void *bytes, size_t size) {
    uint32_t version;
    if (!bytes || size < sizeof(version)) return 0;
    memcpy(&version, bytes, sizeof(version));
    if (version != 1 && version != DAY_VERSION) return 0;
    size_t stride = version == 1 ? offsetof(CatDay, sprint) : sizeof(CatDay);
    if (size % stride || size / stride > 100000) return 0;
    int count = (int)(size / stride);
    CatDay *days = calloc(count, sizeof(*days));
    if (!days) return 0;
    for (int i = 0; i < count; ++i) {
        memcpy(&days[i], (const unsigned char *)bytes + i * stride, stride);
        const CatDay *d = &days[i];
        if (d->version != version || d->date < 19000101 || d->date > 99991231 ||
            civil_date(cat_stats_ordinal((int)d->date)) != (int)d->date ||
            (i && days[i - 1].date >= d->date) || d->peak_minute >= MINUTES ||
            d->measured_minute >= MINUTES || (d->measured_count && !d->bands[band(d->measured_count)]) ||
            d->sprint > d->minute || d->minute > d->five || d->five > d->measured_keys) {
            free(days);
            return 0;
        }
        days[i].version = DAY_VERSION;
    }
    memset(&s->pace, 0, sizeof(s->pace));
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
        if (!cat_day_ranked(&copy[i])) memset(copy[i].frequencies, 0, sizeof(copy[i].frequencies));
    *size = s->count * sizeof(*copy);
    return copy;
}

void cat_stats_saved(CatStats *s) { s->dirty = 0; }
