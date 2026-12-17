#include "cat_stats_internal.h"
#include <string.h>

/* Each goal names a metric. The first 30 goals retain their original
   order and rules. First unlock dates are reconstructed in one pass. */
typedef enum {
    KeyTotal, DailyKeys, ActiveDays, Sprint, Minute, Five, Encore,
    Streak, Dawn, Night, Weekdays, Letters, Digits, Signs, Labels,
    Dual, PawMinimum, ClickTotal, MiddleTotal, ScrollTotal, PetTotal,
    PetDays, ThousandDays, FiveKDays, TenKDays, ThreeDayWeeks, FiveDayWeeks,
    TenDayMonths, TwentyDayMonths, Months, WeekRun, Sprint40, Sprint60,
    Sprint80, Minute180, Five600, FastMinutes, DawnDays, MorningDays,
    NoonDays, TeaDays, DuskDays, WeekendDays, AlphabetDays, DigitDays,
    SignDays, DualDays, PaletteDays, ControlDays, RightTotal, MouseTrio,
    ClickDays, PetRun, PetWeeks, PetFiveDays, BothPaws, TwoKPerPaw,
    MixedDays, FullDesk, HourDays, TwoHourDays, ActiveMinutes, TypingMinutes,
    MetricCount
} Metric;

typedef struct {
    Metric metric;
    uint64_t goal;
    const char *name, *ru_name, *detail, *ru_detail;
} Goal;

static const Goal goals[] = {
    {KeyTotal, 100, "Soft landing", "Мягкая посадка", "100 key presses", "100 нажатий клавиш"},
    {KeyTotal, 10000, "Inkwell", "Чернильница", "10,000 key presses", "10 000 нажатий клавиш"},
    {KeyTotal, 1000000, "Millionaire", "Миллионер", "1 million key presses", "Миллион нажатий"},
    {DailyKeys, 5000, "Busy paws", "Деловые лапки", "5,000 presses in one day", "5 000 нажатий за день"},
    {ActiveDays, 100, "Old friends", "Старые друзья", "100 days with activity", "100 активных дней"},
    {ActiveDays, 365, "Nine lives", "Девять жизней", "365 days with activity", "365 активных дней"},

    {Sprint, 30, "Quick step", "Лёгкая рысь", "30 presses in 10 seconds", "30 нажатий за 10 секунд"},
    {Sprint, 60, "Pounce", "Прыжок", "60 presses in 10 seconds", "60 нажатий за 10 секунд"},
    {Sprint, 100, "Lightning", "Молния", "100 presses in 10 seconds", "100 нажатий за 10 секунд"},
    {Minute, 180, "Full gallop", "Галоп", "180 presses in 60 seconds", "180 нажатий за 60 секунд"},
    {Five, 600, "Long distance", "Стайер", "600 presses in 5 minutes", "600 нажатий за 5 минут"},
    {Encore, 10, "Encore", "На бис", "10 days with a 120-key minute", "10 дней с минутой от 120 нажатий"},

    {Streak, 3, "Hat trick", "Хет-трик", "3 active days in a row", "3 активных дня подряд"},
    {Streak, 7, "Seven suns", "Семь солнц", "7 active days in a row", "7 активных дней подряд"},
    {Streak, 30, "In orbit", "На орбите", "30 active days in a row", "30 активных дней подряд"},
    {Dawn, 500, "Early bird", "Жаворонок", "500 keys 06–09 in one day", "500 нажатий с 6 до 9 за день"},
    {Night, 1000, "Night owl", "Ночной кот", "1,000 keys 00–04 in one day", "1 000 нажатий с 0 до 4 за день"},
    {Weekdays, 7, "Weekday tour", "Вся неделя", "Visit every day of the week", "Активность во все дни недели"},

    {Letters, 26, "Alphabet soup", "Азбука", "26 different letters in a day", "26 разных букв за день"},
    {Digits, 10, "Number wizard", "Счётовод", "All ten digits in a day", "Все десять цифр за день"},
    {Signs, 12, "Typesetter", "Наборщик", "12 non-digit symbols in a day", "12 разных знаков за день"},
    {Labels, 70, "Pianist", "Пианист", "70 key labels in a day", "70 разных клавиш за день"},
    {Dual, 10, "Interpreter", "Переводчик", "10 Latin and 10 Cyrillic letters/day", "По 10 разных букв RU и EN за день"},
    {PawMinimum, 1000, "Duet", "Дуэт", "1,000 keys per paw in a day", "По 1 000 нажатий каждой лапой за день"},

    {ClickTotal, 5000, "Mouse hunter", "Мышелов", "5,000 mouse clicks", "5 000 кликов мышью"},
    {MiddleTotal, 100, "Third button", "Третья кнопка", "100 middle clicks", "100 нажатий колёсика"},
    {ScrollTotal, 10000, "Scroll keeper", "Хранитель свитков", "10,000 scrolls", "10 000 прокруток"},
    {PetTotal, 1, "First purr", "Первое мурчание", "Pet the cat once", "Погладить кота один раз"},
    {PetTotal, 1000, "Favourite human", "Любимый человек", "1,000 head pats", "1 000 поглаживаний"},
    {PetDays, 30, "Best friends", "Лучшие друзья", "Pet the cat on 30 different days", "Погладить кота в 30 разных дней"},

    {KeyTotal, 50000, "Pocket novel", "Карманный роман", "50,000 key presses", "50 000 нажатий"},
    {KeyTotal, 250000, "Bookbinder", "Переплётчик", "250,000 key presses", "250 000 нажатий"},
    {KeyTotal, 500000, "First edition", "Первый тираж", "500,000 key presses", "500 000 нажатий"},
    {ThousandDays, 10, "Ten chapters", "Десять глав", "10 days with 1,000+ keys", "10 дней по 1 000+ нажатий"},
    {FiveKDays, 25, "Columnist", "Обозреватель", "25 days with 5,000+ keys", "25 дней по 5 000+ нажатий"},
    {TenKDays, 50, "Novelist", "Романист", "50 days with 10,000+ keys", "50 дней по 10 000+ нажатий"},

    {ThreeDayWeeks, 4, "Weekly visitor", "Завсегдатай", "4 weeks with 3+ active days", "4 недели по 3+ активных дня"},
    {FiveDayWeeks, 12, "Clockwork", "Как по часам", "12 weeks with 5+ active days", "12 недель по 5+ активных дней"},
    {TenDayMonths, 3, "Quarterly", "Квартальный отчёт", "3 months with 10+ active days", "3 месяца по 10+ активных дней"},
    {TwentyDayMonths, 6, "Season ticket", "Абонемент", "6 months with 20+ active days", "6 месяцев по 20+ активных дней"},
    {Months, 12, "Wall calendar", "Календарь", "Activity in 12 different months", "Активность в 12 разных месяцах"},
    {WeekRun, 26, "Orbit keeper", "Хранитель орбиты", "26 consecutive active weeks", "26 активных недель подряд"},

    {Sprint40, 7, "Quick paws", "Шустрые лапки", "7 days with 40 keys in 10 s", "7 дней по 40 нажатий за 10 с"},
    {Sprint60, 30, "Lynx", "Рысь", "30 days with 60 keys in 10 s", "30 дней по 60 нажатий за 10 с"},
    {Sprint80, 60, "Cheetah", "Гепард", "60 days with 80 keys in 10 s", "60 дней по 80 нажатий за 10 с"},
    {Minute180, 20, "Allegro", "Аллегро", "20 days with 180 keys in 60 s", "20 дней по 180 нажатий за 60 с"},
    {Five600, 15, "Second wind", "Второе дыхание", "15 days with 600 keys in 5 min", "15 дней по 600 нажатий за 5 мин"},
    {FastMinutes, 1000, "Virtuoso", "Виртуоз", "1,000 minutes with 180+ keys", "1 000 минут по 180+ нажатий"},

    {DawnDays, 10, "Dawn patrol", "На рассвете", "10 days with 200 keys 06–09", "10 дней по 200 нажатий с 6 до 9"},
    {MorningDays, 20, "Coffee break", "Утренний кофе", "20 days with 500 keys 09–12", "20 дней по 500 нажатий с 9 до 12"},
    {NoonDays, 30, "Sundial", "Солнечные часы", "30 days with 500 keys 12–15", "30 дней по 500 нажатий с 12 до 15"},
    {TeaDays, 20, "Tea time", "Время чая", "20 days with 500 keys 15–18", "20 дней по 500 нажатий с 15 до 18"},
    {DuskDays, 15, "Golden hour", "Золотой час", "15 days with 300 keys 18–21", "15 дней по 300 нажатий с 18 до 21"},
    {WeekendDays, 24, "Weekend cat", "Кот выходного дня", "24 active weekend days", "24 активных выходных дня"},

    {AlphabetDays, 10, "Wordsmith", "Словесник", "10 days with 26 distinct letters", "10 дней по 26 разных букв"},
    {DigitDays, 25, "Accountant", "Бухгалтер", "All 10 digits on 25 days", "Все 10 цифр в 25 разных днях"},
    {SignDays, 15, "Punctuation pro", "Корректор", "15 days with 10 different signs", "15 дней по 10 разных знаков"},
    {DualDays, 30, "Two voices", "Два голоса", "30 days with 10 letters per script", "30 дней по 10 разных букв RU и EN"},
    {PaletteDays, 50, "Full palette", "Вся палитра", "50 days with 40 key labels", "50 дней по 40 разных клавиш"},
    {ControlDays, 20, "Conductor", "Дирижёр", "20 days with 12 special keys", "20 дней по 12 разных спецклавиш"},

    {ClickTotal, 50000, "On the trail", "По следу", "50,000 mouse clicks", "50 000 кликов мышью"},
    {ClickTotal, 250000, "Cat and mouse", "Кошки-мышки", "250,000 mouse clicks", "250 000 кликов мышью"},
    {RightTotal, 10000, "Context expert", "Мастер меню", "10,000 right clicks", "10 000 правых кликов"},
    {ScrollTotal, 100000, "Endless scroll", "Длинный свиток", "100,000 scrolls", "100 000 прокруток"},
    {MouseTrio, 14, "Three buttons", "Три кнопки", "All three buttons on 14 days", "Все три кнопки мыши в 14 днях"},
    {ClickDays, 30, "Pointer pilot", "Пилот курсора", "30 days with 1,000 clicks", "30 дней по 1 000 кликов"},

    {PetDays, 7, "Purring week", "Неделя мурчания", "Pet the cat on 7 different days", "Погладить кота в 7 разных днях"},
    {PetDays, 100, "Trusted friend", "Свой человек", "Pet the cat on 100 days", "Гладить кота в 100 разных днях"},
    {PetRun, 5, "Daily hello", "Приветствие", "Pet the cat 5 days in a row", "Гладить кота 5 дней подряд"},
    {PetRun, 21, "Ritual", "Ритуал", "Pet the cat 21 days in a row", "Гладить кота 21 день подряд"},
    {PetWeeks, 12, "Weekly club", "Кружок друзей", "Pet the cat in 12 different weeks", "Гладить кота в 12 разных неделях"},
    {PetFiveDays, 50, "Purr orchestra", "Оркестр мурчания", "50 days with 5+ head pats", "50 дней по 5+ поглаживаний"},

    {BothPaws, 10, "Tandem", "Тандем", "10 days with 500 keys per paw", "10 дней по 500 нажатий на лапу"},
    {BothPaws, 60, "Mirror paws", "Зеркальные лапки", "60 days with 500 keys per paw", "60 дней по 500 нажатий на лапу"},
    {TwoKPerPaw, 30, "Four hands", "В четыре руки", "30 days with 2,000 keys per paw", "30 дней по 2 000 нажатий на лапу"},
    {MixedDays, 7, "Two instruments", "Два инструмента", "7 days with 500 keys + 100 clicks", "7 дней по 500 нажатий и 100 кликов"},
    {MixedDays, 90, "Multitasker", "Универсал", "90 days with 500 keys + 100 clicks", "90 дней по 500 нажатий и 100 кликов"},
    {FullDesk, 30, "The whole desk", "Весь стол", "30 days of keys, clicks, scrolls, pats", "30 дней — ввод, клик, скролл и ласка"},

    {ActiveDays, 14, "Two weeks", "Две недели", "14 active days", "14 активных дней"},
    {ActiveDays, 50, "Half century", "Полсотни", "50 active days", "50 активных дней"},
    {HourDays, 20, "Golden hours", "Час за часом", "20 days with 60 active minutes", "20 дней по 60 активных минут"},
    {TwoHourDays, 60, "Long play", "Долгая игра", "60 days with 120 active minutes", "60 дней по 120 активных минут"},
    {ActiveMinutes, 6000, "Time keeper", "Хранитель времени", "6,000 active minutes", "6 000 активных минут"},
    {TypingMinutes, 10000, "Rhythm master", "Мастер ритма", "10,000 measured typing minutes", "10 000 минут печати с замерами"},

    {KeyTotal, 5000000, "Saga", "Сага", "5 million key presses", "5 миллионов нажатий"},
    {KeyTotal, 10000000, "Living library", "Живая библиотека", "10 million key presses", "10 миллионов нажатий"},
    {ClickTotal, 1000000, "Big game", "Большая охота", "1 million mouse clicks", "Миллион кликов мышью"},
    {ActiveMinutes, 60000, "Time traveller", "Путешественник", "60,000 active minutes", "60 000 активных минут"},
    {ActiveDays, 730, "Twin stars", "Двойная звезда", "730 active days", "730 активных дней"},
    {ThreeDayWeeks, 100, "Legend", "Легенда", "100 weeks with 3+ active days", "100 недель по 3+ активных дня"},
};

static const char *const pages[][2] = {
    {"Up next", "Ближайшие цели"}, {"Latest awards", "Недавние награды"},
    {"Milestones", "Большой путь"}, {"Speed", "Скорость"},
    {"Habits", "Привычки"}, {"Keyboard", "Клавиатура"},
    {"Mouse & friendship", "Мышка и дружба"}, {"Writing", "Писательство"},
    {"Calendar", "Календарь"}, {"Tempo", "Темп"},
    {"Time of day", "Время суток"}, {"Key mastery", "Мастерство ввода"},
    {"Mouse", "Мышка"}, {"Friendship", "Дружба"},
    {"Teamwork", "Командная игра"}, {"Active time", "Активное время"},
    {"Legends", "Легенды"}
};

const char *cat_award_page_name(int page, int ru) {
    _Static_assert(sizeof(pages)/sizeof(*pages) == CAT_AWARD_PAGES, "award page count");
    return page >= 0 && page < CAT_AWARD_PAGES ? pages[page][ru != 0] : "";
}

static void advance(CatAward *a, uint64_t value, int date) {
    if (value > a->value) a->value = value;
    if (!a->earned && a->value >= a->goal) a->earned = date;
}

static uint32_t distinct(const uint32_t *counts, int n) {
    uint32_t total = 0;
    for (int i = 0; i < n; ++i) total += counts[i] != 0;
    return total;
}

static void ranked_metrics(const CatDay *d, uint64_t *m) {
    if (!cat_day_ranked(d)) return;
    const uint32_t *letters = d->frequencies[0], *symbols = d->frequencies[1];
    uint32_t en = distinct(letters, 26), ru = distinct(letters + 26, 33);
    uint32_t controls = distinct(d->frequencies[2], 37); /* exclude OTHER */
    m[Letters] = en + ru;
    m[Digits] = distinct(symbols, 10);
    m[Signs] = distinct(symbols+10, CAT_STATS_MAX_RANKS-10);
    m[Labels] = m[Letters] + m[Digits] + m[Signs] + controls;
    m[Dual] = en < ru ? en : ru;
    m[AlphabetDays] += m[Letters] >= 26;
    m[DigitDays] += m[Digits] == 10;
    m[SignDays] += m[Signs] >= 10;
    m[DualDays] += m[Dual] >= 10;
    m[PaletteDays] += m[Labels] >= 40;
    m[ControlDays] += controls >= 12;
}

static void activity_metrics(const CatDay *d, uint64_t *m) {
    uint64_t keys = 0, blocks[8] = {0};
    for (int h = 0; h < 24; ++h) {
        keys += d->hours[h].keys;
        blocks[h/3] += d->hours[h].keys;
    }
    m[DailyKeys] = keys;
    m[KeyTotal] += keys;
    m[ThousandDays] += keys >= 1000;
    m[FiveKDays] += keys >= 5000;
    m[TenKDays] += keys >= 10000;
    m[Dawn] = blocks[2];
    m[Night] = blocks[0] + d->hours[3].keys;
    m[DawnDays] += blocks[2] >= 200;
    m[MorningDays] += blocks[3] >= 500;
    m[NoonDays] += blocks[4] >= 500;
    m[TeaDays] += blocks[5] >= 500;
    m[DuskDays] += blocks[6] >= 300;

    m[Sprint] = d->sprint;
    m[Minute] = d->minute;
    m[Five] = d->five;
    m[Encore] += d->peak_keys >= 120;
    m[Sprint40] += d->sprint >= 40;
    m[Sprint60] += d->sprint >= 60;
    m[Sprint80] += d->sprint >= 80;
    m[Minute180] += d->minute >= 180;
    m[Five600] += d->five >= 600;
    m[FastMinutes] += d->bands[4];
    for (int i = 0; i < 5; ++i) m[TypingMinutes] += d->bands[i];
    int minutes = 0;
    for (int i = 0; i < 1440/32; ++i)
        for (uint32_t bits = d->active[i]; bits; bits &= bits-1) ++minutes;
    m[ActiveMinutes] += minutes;
    m[HourDays] += minutes >= 60;
    m[TwoHourDays] += minutes >= 120;

    uint64_t right = keys >= d->left_paw ? keys - d->left_paw : 0;
    uint64_t clicks = (uint64_t)d->left + d->right + d->middle;
    m[PawMinimum] = d->left_paw < right ? d->left_paw : right;
    m[BothPaws] += m[PawMinimum] >= 500;
    m[TwoKPerPaw] += m[PawMinimum] >= 2000;
    m[MixedDays] += keys >= 500 && clicks >= 100;
    m[FullDesk] += keys && clicks && d->scrolls && d->pets;
    m[ClickTotal] += clicks;
    m[ClickDays] += clicks >= 1000;
    m[MouseTrio] += d->left && d->right && d->middle;
    m[MiddleTotal] += d->middle;
    m[RightTotal] += d->right;
    m[ScrollTotal] += d->scrolls;
    m[PetTotal] += d->pets;
    m[PetDays] += d->pets > 0;
    m[PetFiveDays] += d->pets >= 5;
}

int cat_stats_awards(const CatStats *s, int through, int ru, CatAward *out) {
    _Static_assert(sizeof(goals) / sizeof(*goals) == CAT_AWARD_COUNT, "award count");
    _Static_assert(CAT_AWARD_COUNT == (CAT_AWARD_PAGES-2)*CAT_AWARD_SLOTS, "page size");
    if (!out) return 0;
    for (int i = 0; i < CAT_AWARD_COUNT; ++i) {
        const Goal *g = goals + i;
        CatAward award = {ru ? g->ru_name : g->name, ru ? g->ru_detail : g->detail,
                          0, g->goal, 0, i / CAT_AWARD_SLOTS};
        out[i] = award;
    }
    uint64_t m[MetricCount] = {0};
    uint32_t weekdays[7] = {0};
    int previous = -1, week = -1, month = -1, pet_week = -1;
    int week_days = 0, month_days = 0;
    for (int i = 0; i < s->count && (int)s->days[i].date <= through; ++i) {
        const CatDay *d = &s->days[i];
        int date = (int)d->date, day = cat_stats_ordinal(date);
        ++m[ActiveDays];
        m[Streak] = previous + 1 == day ? m[Streak] + 1 : 1;
        m[PetRun] = !d->pets ? 0 : previous + 1 == day ? m[PetRun] + 1 : 1;
        previous = day;
        weekdays[day%7] = 1;
        m[Weekdays] = distinct(weekdays, 7);
        m[WeekendDays] += day%7 >= 5;

        /* One credit on the day a calendar bucket first meets its quota. */
        if (week != day/7) {
            m[WeekRun] = week + 1 == day/7 ? m[WeekRun] + 1 : 1;
            week = day/7;
            week_days = 0;
        }
        if (d->pets && pet_week != week) {
            pet_week = week;
            ++m[PetWeeks];
        }
        if (month != date/100) {
            month = date/100;
            month_days = 0;
            ++m[Months];
        }
        ++week_days;
        ++month_days;
        m[ThreeDayWeeks] += week_days == 3;
        m[FiveDayWeeks] += week_days == 5;
        m[TenDayMonths] += month_days == 10;
        m[TwentyDayMonths] += month_days == 20;
        activity_metrics(d, m);
        ranked_metrics(d, m);
        for (int k = 0; k < CAT_AWARD_COUNT; ++k)
            advance(&out[k], m[goals[k].metric], date);
    }
    int earned = 0;
    for (int i = 0; i < CAT_AWARD_COUNT; ++i) earned += out[i].earned != 0;
    return earned;
}

/* Return up to six unearned or recent awards, or a full themed page.
   Ties stay in catalog order. Locked progress is always below its goal. */
int cat_award_page(const CatAward *all, int page, CatAward *out) {
    if (!all || !out || page < 0 || page >= CAT_AWARD_PAGES) return 0;
    if (page >= 2) {
        memcpy(out, all + (page-2)*CAT_AWARD_SLOTS, CAT_AWARD_SLOTS*sizeof(*out));
        return CAT_AWARD_SLOTS;
    }
    int n = 0;
    for (int i = 0; i < CAT_AWARD_COUNT; ++i) {
        const CatAward *a = &all[i];
        if ((a->earned != 0) != (page == 1)) continue;
        int j = n;
        while (j > 0) {
            const CatAward *b = &out[j-1];
            if (page == 1 ? a->earned <= b->earned : a->value*b->goal <= b->value*a->goal) break;
            if (j < CAT_AWARD_SLOTS) out[j] = *b;
            --j;
        }
        if (j < CAT_AWARD_SLOTS) out[j] = *a;
        if (n < CAT_AWARD_SLOTS) ++n;
    }
    return n;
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
