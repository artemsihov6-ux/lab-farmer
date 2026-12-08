#include <stdio.h>
#include <stdlib.h>

#include "entity.h"
#include "map.h"

#define DEPTH_BONUS_PERCENT 25
#define MONSTER_AREA_PER_ENTITY 45
#define HEAL_AREA_PER_ENTITY 100
#define TREE_HP 8
#define ROCK_HP 13
#define MONSTER_HP 12
#define MONSTER_ATTACK 5
#define MONSTER_DEFENSE 2

static int scaled(int base, int floor)
{
    return base + base * (floor - 1) * DEPTH_BONUS_PERCENT / PERCENT;
}

static void place(struct Map *map, enum EntityType type, char symbol,
                  int x, int y, int hp, int attack, int defense, int drop)
{
    hp = scaled(hp, map->floor);
    map->entities[map->entity_count++] = (struct Entity){
        .type = type, .symbol = symbol, .x = x, .y = y,
        .hp = hp, .max_hp = hp, .attack = scaled(attack, map->floor),
        .defense = scaled(defense, map->floor), .drop_item_id = drop, .is_alive = 1
    };
    map_set_cell(map, x, y, symbol);
}

int entities_create(struct Map *map, int hero_x, int hero_y)
{
    int area = (map->width - 2) * (map->height - 2);
    int monsters = 1 + area / MONSTER_AREA_PER_ENTITY;
    int heals = 1 + area / HEAL_AREA_PER_ENTITY;
    int free_cells = 0;

    /* Максимум одна сущность на клетку. Лестницы, тайники и старт сохраняем. */
    map->entities = malloc((size_t)area * sizeof *map->entities);
    if (map->entities == NULL) {
        return 0;
    }
    for (int y = 1; y < map->height - 1; y++) {
        for (int x = 1; x < map->width - 1; x++) {
            char cell = map_cell(map, x, y);
            if (cell == CELL_STALAGMITE) {
                place(map, ENT_TREE, cell, x, y, TREE_HP, 0, 0, ITEM_WOOD);
            } else if (cell == CELL_ROCK) {
                place(map, ENT_ROCK, cell, x, y, ROCK_HP, 0, 0, ITEM_STONE);
            } else if (cell == CELL_FLOOR && (x != hero_x || y != hero_y)) {
                free_cells++;
            }
        }
    }

    /* Если места мало, оставляем место и для аптечки, если есть две клетки. */
    if (monsters >= free_cells && free_cells > 1) {
        monsters = free_cells - 1;
    }
    for (int y = 1; y < map->height - 1 && free_cells > 0; y++) {
        for (int x = 1; x < map->width - 1; x++) {
            if (map_cell(map, x, y) != CELL_FLOOR || (x == hero_x && y == hero_y)) {
                continue;
            }
            if (monsters > 0 && random_range(1, free_cells) <= monsters) {
                place(map, ENT_MONSTER, CELL_MONSTER, x, y, MONSTER_HP,
                      MONSTER_ATTACK, MONSTER_DEFENSE, ITEM_MILK);
                monsters--;
            } else if (heals > 0 && free_cells > monsters &&
                       random_range(1, free_cells - monsters) <= heals) {
                place(map, ENT_HEAL, CELL_HEAL, x, y, 0, 0, 0, ITEM_EMPTY);
                heals--;
            }
            free_cells--;
        }
    }
    return 1;
}

void entities_destroy(struct Map *map)
{
    if (map->entities != NULL) {
        printf("Память массива сущностей по адресу %p освобождена\n", (void *)map->entities);
        free(map->entities);
    }
    map->entities = NULL;
    map->entity_count = 0;
}

struct Entity *entity_at(const struct Map *map, int x, int y)
{
    for (int i = 0; i < map->entity_count; i++) {
        struct Entity *entity = &map->entities[i];
        if (entity->is_alive && entity->x == x && entity->y == y) {
            return entity;
        }
    }
    return NULL;
}
