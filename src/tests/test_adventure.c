#include <assert.h>
#include <limits.h>
#include <stdlib.h>

/* Проверяем игровое действие напрямую, без случайного маршрута по терминалу. */
#include "../adventure.c"

static void test_clock(void)
{
    struct Stats stats = { .fastest_floor_seconds = NO_FLOOR_RECORD };
    stats_complete_floor(&stats, 100, 103);
    stats_complete_floor(&stats, 100, 120);
    assert(stats.fastest_floor_seconds == 3);
    stats_complete_floor(&stats, 100, 99);
    assert(stats.fastest_floor_seconds == 3);
    stats_complete_floor(&stats, 100, 100);
    assert(stats.fastest_floor_seconds == 0);
    assert(stats_elapsed_seconds((time_t)-1, 100) == NO_FLOOR_RECORD);

    stats.steps = INT_MAX;
    stats_increment(&stats.steps);
    assert(stats.steps == INT_MAX);
    stats.total_seconds = INT_MAX;
    assert(stats_total_seconds(&stats, time(NULL) - 5) == INT_MAX);

    struct GameTime clock = { .day = INT_MAX, .hour = HOURS_IN_DAY - 1 };
    time_add_hours(&clock, 1);
    assert(clock.day == INT_MAX && clock.hour == 0);
    clock.hour = WAKE_HOUR;
    time_sleep_until_morning(&clock);
    assert(clock.day == INT_MAX && clock.hour == WAKE_HOUR);
}

static void test_turns(void)
{
    struct Player *p = player_create("Проверка");
    struct Map *map = map_create();
    struct GameTime now;
    struct Expedition report = { .floor_started = time(NULL) - 3 };
    char names[MAX_ITEMS][MAX_NAME_LEN];
    assert(p != NULL && map != NULL);
    time_reset(&now);
    load_item_names(names);

    srand(7);
    for (int i = 0; i < 400; i++) {
        map->floor = i % 20;
        assert(map_next_floor(map, &p->x, &p->y));
        for (int j = 0; j < map->entity_count; j++) {
            struct Entity *entity = &map->entities[j];
            assert(entity_at(map, entity->x, entity->y) == entity);
            assert(map_cell(map, entity->x, entity->y) == entity->symbol);
        }
    }

    /* Готовим один коридор и один объект для воспроизводимых действий. */
    entities_destroy(map);
    map->floor = 1;
    p->x = 1;
    p->y = 1;
    map_set_cell(map, 2, 1, CELL_WALL);
    assert(make_step(p, map, &now, DIR_RIGHT, names, &report) == ADV_CONTINUE);
    assert(p->stats.steps == 0 && p->lantern.oil == OIL_START);
    map_set_cell(map, 2, 1, CELL_FLOOR);
    assert(make_step(p, map, &now, DIR_RIGHT, names, &report) == ADV_CONTINUE);
    assert(p->stats.steps == 1 && p->lantern.oil == OIL_START - OIL_COST_NORMAL);

    map->entities = malloc(sizeof *map->entities);
    assert(map->entities != NULL);
    map->entity_count = 1;
    struct Entity *e = &map->entities[0];
    *e = (struct Entity){ .type = ENT_TREE, .symbol = 'T', .x = 3, .y = 1,
                         .hp = 8, .max_hp = 8, .drop_item_id = ITEM_WOOD, .is_alive = 1 };
    map_set_cell(map, 3, 1, CELL_STALAGMITE);
    assert(make_step(p, map, &now, DIR_RIGHT, names, &report) == ADV_CONTINUE);
    assert(p->x == 2 && e->hp == 3 && p->stats.max_hit_dealt == START_ATTACK);
    assert(make_step(p, map, &now, DIR_RIGHT, names, &report) == ADV_CONTINUE);
    assert(!e->is_alive && p->stats.trees == 1 && p->inventory[INVENTORY_SIZE - 1] == ITEM_WOOD);

    e->type = ENT_ROCK;
    e->symbol = 'R';
    e->hp = 1;
    e->is_alive = 1;
    e->drop_item_id = ITEM_STONE;
    map_set_cell(map, 3, 1, CELL_ROCK);
    assert(make_step(p, map, &now, DIR_RIGHT, names, &report) == ADV_CONTINUE);
    assert(!e->is_alive && p->stats.rocks == 1 && strstr(report.event, "Рюкзак полон!"));

    p->max_hp = INT_MAX;
    p->hp = INT_MAX - 1;
    p->max_stamina = INT_MAX;
    p->stamina = INT_MAX - 1;
    e->type = ENT_HEAL;
    e->is_alive = 1;
    map_set_cell(map, 3, 1, CELL_HEAL);
    assert(make_step(p, map, &now, DIR_RIGHT, names, &report) == ADV_CONTINUE);
    assert(p->hp == INT_MAX && p->stamina == INT_MAX);
    assert(p->x == 3 && p->stats.heals == 1 && p->stats.steps == 2);

    p->x = 2;
    e->type = ENT_MONSTER;
    e->symbol = 'M';
    e->hp = 5;
    e->max_hp = 5;
    e->attack = 10;
    e->defense = 2;
    e->is_alive = 1;
    map_set_cell(map, 3, 1, CELL_MONSTER);
    entity_interact(map, e, p, names, &report);
    assert(e->hp == 1 && p->stats.max_hit_taken == 9);
    int took_first_hit = 0;
    for (unsigned seed = 0; seed < 100 && !took_first_hit; seed++) {
        e->x = 3;
        e->y = 1;
        map_set_cell(map, 3, 1, CELL_MONSTER);
        map_set_cell(map, 2, 1, CELL_FLOOR);
        map_set_cell(map, 3, 2, CELL_WALL);
        map_set_cell(map, 4, 1, CELL_WALL);
        int before = p->hp;
        srand(seed);
        monsters_update(map, p, &report);
        took_first_hit = before - p->hp == 9;
    }
    assert(took_first_hit && strstr(report.event, "ударили первыми"));
    p->gold = INT_MAX - 1;
    entity_interact(map, e, p, names, &report);
    assert(!e->is_alive && p->gold == INT_MAX && p->stats.monsters == 1);

    map_set_cell(map, 3, 1, CELL_STAIRS_DOWN);
    assert(make_step(p, map, &now, DIR_RIGHT, names, &report) == ADV_CONTINUE);
    assert(map->floor == 2 && p->stats.deepest_floor == 2 && p->gold == INT_MAX);
    assert(p->stats.fastest_floor_seconds >= 3 && p->stats.steps == 3);

    now.hour = NIGHT_LIMIT_HOUR - 1;
    assert(descend(p, map, &now, &report) == ADV_FAINTED);
    assert(map->floor == 3 && p->stats.deepest_floor == 3 && now.hour == NIGHT_LIMIT_HOUR);
    write_expedition(p, &now, map->floor, ADV_FAINTED, &report);
    finish_adventure(p, &now, ADV_FAINTED, INT_MAX);
    assert(p->gold == INT_MAX - INT_MAX / 2);
    map_destroy(&map);
    player_destroy(&p);
    assert(map == NULL && p == NULL);
}

int main(void)
{
    test_clock();
    test_turns();
}
