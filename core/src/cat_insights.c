#include "cat_stats_internal.h"
#include <string.h>

/* Achievements are derived from day totals. A day's progress can only
   increase, so reaching a target never requires freezing a live percentage. */
typedef struct {
    uint64_t goal;
    const char *name, *ru_name, *detail, *ru_detail;
} Goal;

static const Goal goals[] = {
    {100, "Soft landing", "Мягкая посадка", "100 key presses", "100 нажатий клавиш"},
    {10000, "Inkwell", "Чернильница", "10,000 key presses", "10 000 нажатий клавиш"},
    {1000000, "Millionaire", "Миллионер", "1 million key presses", "Миллион нажатий"},
    {5000, "Busy paws", "Деловые лапки", "5,000 presses in one day", "5 000 нажатий за день"},
    {100, "Old friends", "Старые друзья", "100 days with activity", "100 активных дней"},
    {365, "Nine lives", "Девять жизней", "365 days with activity", "365 активных дней"},

    {30, "Quick step", "Лёгкая рысь", "30 presses in 10 seconds", "30 нажатий за 10 секунд"},
    {60, "Pounce", "Прыжок", "60 presses in 10 seconds", "60 нажатий за 10 секунд"},
    {100, "Lightning", "Молния", "100 presses in 10 seconds", "100 нажатий за 10 секунд"},
    {180, "Full gallop", "Галоп", "180 presses in 60 seconds", "180 нажатий за 60 секунд"},
    {600, "Long distance", "Стайер", "600 presses in 5 minutes", "600 нажатий за 5 минут"},
    {10, "Encore", "На бис", "10 days with a 120-key minute", "10 дней с минутой от 120 нажатий"},

    {3, "Hat trick", "Хет-трик", "3 active days in a row", "3 активных дня подряд"},
    {7, "Seven suns", "Семь солнц", "7 active days in a row", "7 активных дней подряд"},
    {30, "In orbit", "На орбите", "30 active days in a row", "30 активных дней подряд"},
    {500, "Early bird", "Жаворонок", "500 keys 06–09 in one day", "500 нажатий с 6 до 9 за день"},
    {1000, "Night owl", "Ночной кот", "1,000 keys 00–04 in one day", "1 000 нажатий с 0 до 4 за день"},
    {7, "Weekday tour", "Вся неделя", "Visit every day of the week", "Активность во все дни недели"},

    {26, "Alphabet soup", "Азбука", "26 different letters in a day", "26 разных букв за день"},
    {10, "Number wizard", "Счётовод", "All ten digits in a day", "Все десять цифр за день"},
    {12, "Typesetter", "Наборщик", "12 non-digit symbols in a day", "12 разных знаков за день"},
    {70, "Pianist", "Пианист", "70 key labels in a day", "70 разных клавиш за день"},
    {10, "Interpreter", "Переводчик", "10 Latin and 10 Cyrillic letters/day", "По 10 разных букв RU и EN за день"},
    {1000, "Duet", "Дуэт", "1,000 keys per paw in a day", "По 1 000 нажатий каждой лапой за день"},

    {5000, "Mouse hunter", "Мышелов", "5,000 mouse clicks", "5 000 кликов мышью"},
    {100, "Third button", "Третья кнопка", "100 middle clicks", "100 нажатий колёсика"},
    {10000, "Scroll keeper", "Хранитель свитков", "10,000 scrolls", "10 000 прокруток"},
    {1, "First purr", "Первое мурчание", "Pet the cat once", "Погладить кота один раз"},
    {1000, "Favourite human", "Любимый человек", "1,000 head pats", "1 000 поглаживаний"},
    {30, "Best friends", "Лучшие друзья", "Pet the cat on 30 different days", "Погладить кота в 30 разных дней"}
};

static void advance(CatAward *a, uint64_t value, int date) {
    if (value > a->value) a->value = value;
    if (!a->earned && a->value >= a->goal) a->earned = date;
}

static uint32_t distinct(const uint32_t *counts, int n) {
    uint32_t total = 0;
    for (int i = 0; i < n; ++i) total += counts[i] != 0;
    return total;
}

int cat_stats_awards(const CatStats *s, int through, int ru, CatAward *out) {
    _Static_assert(sizeof(goals) / sizeof(*goals) == CAT_AWARD_COUNT, "award count");
    if (!out) return 0;
    for (int i = 0; i < CAT_AWARD_COUNT; ++i) {
        const Goal *g = goals + i;
        CatAward award = {ru ? g->ru_name : g->name, ru ? g->ru_detail : g->detail, 0, g->goal, 0};
        out[i] = award;
    }
    int previous = -1;
    uint32_t streak = 0, weekdays[7] = {0};
    for (int i = 0; i < s->count && (int)s->days[i].date <= through; ++i) {
        const CatDay *d = &s->days[i];
        int date = (int)d->date, day = cat_stats_ordinal(date);
        uint64_t keys = 0, morning = 0, night = 0;
        for (int h = 0; h < 24; ++h) {
            keys += d->hours[h].keys;
            if (h < 4) night += d->hours[h].keys;
            if (h >= 6 && h < 9) morning += d->hours[h].keys;
        }
        for (int k = 0; k < 3; ++k) advance(out+k, out[k].value + keys, date);
        advance(out+3, keys, date);
        advance(out+4, i+1, date);
        advance(out+5, i+1, date);
        for (int k = 6; k < 9; ++k) advance(out+k, d->sprint, date);
        advance(out+9, d->minute, date);
        advance(out+10, d->five, date);
        advance(out+11, out[11].value + (d->peak_keys >= 120), date);
        streak = previous + 1 == day ? streak + 1 : 1;
        previous = day;
        weekdays[day % 7] = 1;
        for (int k = 12; k < 15; ++k) advance(out+k, streak, date);
        advance(out+15, morning, date);
        advance(out+16, night, date);
        advance(out+17, distinct(weekdays, 7), date);
        if (cat_day_ranked(d)) {
            const uint32_t *letters = d->frequencies[0], *symbols = d->frequencies[1];
            uint32_t en = distinct(letters, 26), ru_count = distinct(letters + 26, 33);
            uint32_t digits = distinct(symbols, 10), signs = distinct(symbols+10, CAT_STATS_MAX_RANKS-10);
            advance(out+18, en + ru_count, date);
            advance(out+19, digits, date);
            advance(out+20, signs, date);
            advance(out+21, en + ru_count + digits + signs + distinct(d->frequencies[2], 37), date);
            advance(out+22, en < ru_count ? en : ru_count, date);
        }
        uint64_t right = keys >= d->left_paw ? keys - d->left_paw : 0;
        advance(out+23, d->left_paw < right ? d->left_paw : right, date);
        advance(out+24, out[24].value + d->left + d->right + d->middle, date);
        advance(out+25, out[25].value + d->middle, date);
        advance(out+26, out[26].value + d->scrolls, date);
        advance(out+27, out[27].value + d->pets, date);
        advance(out+28, out[28].value + d->pets, date);
        advance(out+29, out[29].value + (d->pets > 0), date);
    }
    int earned = 0;
    for (int i = 0; i < CAT_AWARD_COUNT; ++i) earned += out[i].earned != 0;
    return earned;
}

/* The diary knows base labels, not physical scan codes. Fold the standard
   English/Russian pairs and show modifiers only once. Keep punctuation
   which has ambiguous placement in the symbol ranking. */
typedef struct { const char *label, *alternate; int row, units; } Cap;
#define KEY(name) {name, "", 0, 2}
#define PAIR(name, alt, row) {name, alt, row, 2}
static const Cap layout[] = {
    KEY("ESC"), KEY("F1"), KEY("F2"), KEY("F3"), KEY("F4"), KEY("F5"), KEY("F6"),
    KEY("F7"), KEY("F8"), KEY("F9"), KEY("F10"), KEY("F11"), KEY("F12"), KEY("DEL"),
    PAIR("`","Ё",1), PAIR("1","",1), PAIR("2","",1), PAIR("3","",1), PAIR("4","",1),
    PAIR("5","",1), PAIR("6","",1), PAIR("7","",1), PAIR("8","",1), PAIR("9","",1),
    PAIR("0","",1), PAIR("-","",1), PAIR("=","",1), {"BKSP","",1,4},
    {"TAB","",2,3}, PAIR("Q","Й",2), PAIR("W","Ц",2), PAIR("E","У",2), PAIR("R","К",2),
    PAIR("T","Е",2), PAIR("Y","Н",2), PAIR("U","Г",2), PAIR("I","Ш",2), PAIR("O","Щ",2),
    PAIR("P","З",2), PAIR("[","Х",2), PAIR("]","Ъ",2), {"\\","",2,3},
    {"CAPS","",3,4}, PAIR("A","Ф",3), PAIR("S","Ы",3), PAIR("D","В",3), PAIR("F","А",3),
    PAIR("G","П",3), PAIR("H","Р",3), PAIR("J","О",3), PAIR("K","Л",3), PAIR("L","Д",3),
    PAIR(";","Ж",3), PAIR("'","Э",3), {"ENTER","",3,4},
    {"SHIFT","",4,5}, PAIR("Z","Я",4), PAIR("X","Ч",4), PAIR("C","С",4), PAIR("V","М",4),
    PAIR("B","И",4), PAIR("N","Т",4), PAIR("M","Ь",4), PAIR(",","Б",4), PAIR(".","Ю",4),
    PAIR("/","",4), {"↑","",4,3}, {"END","",4,2},
    {"CTRL","",5,4}, {"WIN","CMD",5,3}, {"ALT","OPT",5,3}, {"SPACE","",5,11},
    {"←","",5,3}, {"↓","",5,3}, {"→","",5,3}
};

int cat_stats_keyboard(const CatStats *s, CatPeriod p, CatCap *out) {
    _Static_assert(sizeof(layout) / sizeof(*layout) <= CAT_CAP_MAX, "keyboard size");
    if (!out) return 0;
    int n = (int)(sizeof(layout) / sizeof(*layout));
    for (int i = 0; i < n; ++i) {
        CatCap cap = {layout[i].label, layout[i].alternate, 0, layout[i].row, layout[i].units};
        out[i] = cap;
    }
    if (!s) return n; /* layout only, e.g. for hit testing */
    for (int group = 1; group <= 3; ++group) {
        CatKeyCount ranks[CAT_STATS_MAX_RANKS];
        int count = cat_stats_period_ranking(s, p, group, ranks);
        for (int j = 0; j < count; ++j) {
            for (int i = 0; i < n; ++i) {
                if (!strcmp(ranks[j].label, out[i].label) || !strcmp(ranks[j].label, out[i].alternate)) {
                    out[i].count += ranks[j].count;
                    break;
                }
            }
        }
    }
    return n;
}
