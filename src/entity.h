#ifndef ENTITY_H
#define ENTITY_H

#include "player.h"

struct Map;

#define EVENT_LEN 512
struct Expedition {
    int resources;
    int monsters;
    time_t floor_started;
    char event[EVENT_LEN];
};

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

void entity_interact(struct Map *map, struct Entity *entity, struct Player *player,
                     char names[][MAX_NAME_LEN], struct Expedition *report);

void monsters_update(struct Map *map, struct Player *player, struct Expedition *report);

#endif
