#include <limits.h>
#include <stdio.h>

#include "stats.h"

int stats_elapsed_seconds(time_t start, time_t end)
{
    if (start == (time_t)-1 || end == (time_t)-1) {
        return NO_FLOOR_RECORD;
    }
    double seconds = difftime(end, start);
    if (seconds < 0) {
        return NO_FLOOR_RECORD;
    }
    return seconds >= INT_MAX ? INT_MAX : (int)seconds;
}

int stats_total_seconds(const struct Stats *stats, time_t session_start)
{
    int elapsed = stats_elapsed_seconds(session_start, time(NULL));
    if (elapsed < 0) {
        return stats->total_seconds;
    }
    return elapsed > INT_MAX - stats->total_seconds ? INT_MAX : stats->total_seconds + elapsed;
}

void stats_increment(int *counter)
{
    if (*counter < INT_MAX) {
        (*counter)++;
    }
}

void stats_record_max(int *record, int value)
{
    if (value > *record) {
        *record = value;
    }
}

void stats_complete_floor(struct Stats *stats, time_t start, time_t end)
{
    int seconds = stats_elapsed_seconds(start, end);
    if (seconds >= 0 &&
        (stats->fastest_floor_seconds == NO_FLOOR_RECORD || seconds < stats->fastest_floor_seconds)) {
        stats->fastest_floor_seconds = seconds;
    }
}

void stats_print(const struct Stats *stats, time_t session_start)
{
    puts("--- Статистика героя ---");
    printf("Шагов: %d | Деревьев: %d | Камней: %d | Аптечек: %d | Монстров: %d\n",
           stats->steps, stats->trees, stats->rocks, stats->heals, stats->monsters);
    printf("Максимальный этаж: %d | Макс. нанесённый урон: %d | Макс. полученный урон: %d\n",
           stats->deepest_floor, stats->max_hit_dealt, stats->max_hit_taken);
    if (stats->fastest_floor_seconds == NO_FLOOR_RECORD) {
        puts("Рекорд скорости этажа: пока нет");
    } else {
        printf("Рекорд скорости этажа: %d сек.\n", stats->fastest_floor_seconds);
    }
    printf("Общее время игры: %d сек.\n", stats_total_seconds(stats, session_start));
}
