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

#define ACTION_COST 2
#define HEAL_HP 20
#define HEAL_STAMINA 12
#define DEFENSE_DIVISOR 2
#define MONSTER_GOLD 12
#define TROPHY_CHANCE 35

static void remove_entity(struct Map *map, struct Entity *entity)
{
    entity->is_alive = 0;
    map_set_cell(map, entity->x, entity->y, CELL_FLOOR);
}

static const char *drop_item(struct Player *player, int id, char names[][MAX_NAME_LEN])
{
    return player_add_item(player, id) ? names[id] : "Рюкзак полон!";
}

static int damage(int attack, int defense)
{
    int hit = attack - defense / DEFENSE_DIVISOR;
    return hit > 0 ? hit : 1;
}

static void use_heal(struct Map *map, struct Entity *entity, struct Player *player,
                     struct Expedition *report)
{
    int hp_before = player->hp;
    int stamina_before = player->stamina;
    player->x = entity->x;
    player->y = entity->y;
    int hp_space = player->max_hp - player->hp;
    int stamina_space = player->max_stamina - player->stamina;
    player->hp += hp_space < HEAL_HP ? hp_space : HEAL_HP;
    player->stamina += stamina_space < HEAL_STAMINA ? stamina_space : HEAL_STAMINA;
    stats_increment(&player->stats.steps);
    stats_increment(&player->stats.heals);
    remove_entity(map, entity);
    snprintf(report->event, sizeof report->event, "Аптечка: +%d HP, +%d выносливости.",
             player->hp - hp_before, player->stamina - stamina_before);
}

static void mine(struct Map *map, struct Entity *entity, struct Player *player,
                 char names[][MAX_NAME_LEN], struct Expedition *report)
{
    int hit = player->attack < entity->hp ? player->attack : entity->hp;
    entity->hp -= hit;
    stats_record_max(&player->stats.max_hit_dealt, hit);
    if (entity->hp <= 0) {
        remove_entity(map, entity);
        report->resources++;
        if (entity->type == ENT_TREE) {
            stats_increment(&player->stats.trees);
        } else {
            stats_increment(&player->stats.rocks);
        }
        snprintf(report->event, sizeof report->event, "Удар %d. Ресурс добыт: %s",
                 hit, drop_item(player, entity->drop_item_id, names));
    } else {
        snprintf(report->event, sizeof report->event, "Удар %d. Прочность %c: %d/%d.",
                 hit, entity->symbol, entity->hp, entity->max_hp);
    }
}

static void fight(struct Map *map, struct Entity *entity, struct Player *player,
                  char names[][MAX_NAME_LEN], struct Expedition *report)
{
    int hit = damage(player->attack, entity->defense);
    if (hit > entity->hp) {
        hit = entity->hp;
    }
    entity->hp -= hit;
    stats_record_max(&player->stats.max_hit_dealt, hit);
    if (entity->hp == 0) {
        int gold = scaled(MONSTER_GOLD, map->floor);
        remove_entity(map, entity);
        report->monsters++;
        stats_increment(&player->stats.monsters);
        gold = player_earn_gold(player, gold);
        const char *drop = roll_chance(TROPHY_CHANCE)
            ? drop_item(player, entity->drop_item_id, names) : "нет";
        snprintf(report->event, sizeof report->event,
                 "Удар %d. Монстр побеждён: +%d золота. Трофей: %s", hit, gold, drop);
    } else {
        int counter = damage(entity->attack, player->defense);
        int hp_before = player->hp;
        player_take_damage(player, counter);
        snprintf(report->event, sizeof report->event,
                 "Удар %d. HP монстра %d/%d. Ответный удар: −%d HP.",
                 hit, entity->hp, entity->max_hp, hp_before - player->hp);
    }
}

void entity_interact(struct Map *map, struct Entity *entity, struct Player *player,
                     char names[][MAX_NAME_LEN], struct Expedition *report)
{
    player_spend_stamina(player, ACTION_COST);
    if (entity->type == ENT_HEAL) {
        use_heal(map, entity, player, report);
    } else if (player->stamina == 0) {
        snprintf(report->event, sizeof report->event, "На действие ушли последние силы.");
    } else if (entity->type == ENT_MONSTER) {
        fight(map, entity, player, names, report);
    } else {
        mine(map, entity, player, names, report);
    }
}

void monsters_update(struct Map *map, struct Player *player, struct Expedition *report)
{
    int hp_before = player->hp;
    int hits = 0;

    /* Каждый живой хищник выбирает одно направление за ход. */
    for (int i = 0; i < map->entity_count && player->hp > 0; i++) {
        struct Entity *entity = &map->entities[i];
        if (!entity->is_alive || entity->type != ENT_MONSTER) {
            continue;
        }
        int x, y;
        enum Direction direction = (enum Direction)random_range(DIR_UP, DIR_RIGHT);
        map_step_target(entity->x, entity->y, direction, &x, &y);
        if (x == player->x && y == player->y) {
            /* Хищник ударил первым и остался на своей клетке. */
            player_take_damage(player, damage(entity->attack, player->defense));
            hits++;
        } else if (map_cell(map, x, y) == CELL_FLOOR) {
            map_set_cell(map, entity->x, entity->y, CELL_FLOOR);
            entity->x = x;
            entity->y = y;
            map_set_cell(map, x, y, entity->symbol);
        }
    }

    if (hits > 0) {
        size_t used = 0;
        while (report->event[used] != '\0') {
            used++;
        }
        snprintf(report->event + used, sizeof report->event - used,
                 " Хищники ударили первыми (%d): −%d HP.", hits, hp_before - player->hp);
    }
}
