#include "cat_stats.h"

typedef enum {
    KEY_LEFT_PAW, KEY_RIGHT_PAW, CLICK_LEFT, CLICK_RIGHT, CLICK_MIDDLE, SCROLL, PET
} CatAction;

typedef struct CatDay CatDay;
struct CatStats {
    CatDay *days, *snapshot;
    int count, dirty, enabled;
};

void cat_stats_record(CatStats *stats, CatAction action);
void cat_stats_key(CatStats *stats, CatAction action, const char *label);
void cat_stats_key_at(CatStats *stats, CatAction action, const char *label, int date, int minute);
void cat_stats_record_at(CatStats *stats, CatAction action, int date, int minute);
