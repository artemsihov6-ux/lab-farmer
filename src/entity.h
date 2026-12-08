#ifndef ENTITY_H
#define ENTITY_H

#include "player.h"

struct Map;

enum EntityType { ENT_TREE, ENT_ROCK, ENT_HEAL, ENT_MONSTER };

struct Entity {
    enum EntityType type;
    char symbol;
    int x, y;
    int hp, max_hp, attack, defense, drop_item_id, is_alive;
};

int entities_create(struct Map *map, int hero_x, int hero_y);
void entities_destroy(struct Map *map);
struct Entity *entity_at(const struct Map *map, int x, int y);

#endif
