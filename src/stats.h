#ifndef STATS_H
#define STATS_H

#include <time.h>

#define NO_FLOOR_RECORD (-1)

struct Stats {
    int steps;
    int trees;
    int rocks;
    int heals;
    int monsters;
    int deepest_floor;
    int max_hit_dealt;
    int max_hit_taken;
    int fastest_floor_seconds;
    int total_seconds; /* время из прошлых сессий на момент загрузки */
};

int stats_elapsed_seconds(time_t start, time_t end);
int stats_total_seconds(const struct Stats *stats, time_t session_start);
void stats_increment(int *counter);
void stats_record_max(int *record, int value);
void stats_complete_floor(struct Stats *stats, time_t start, time_t end);
void stats_print(const struct Stats *stats, time_t session_start);

#endif
