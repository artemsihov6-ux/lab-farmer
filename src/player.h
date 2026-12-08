#ifndef PLAYER_H
#define PLAYER_H

/*
 * Модуль player: структура персонажа, его характеристики и инвентарь.
 */

#include "utils.h"
#include "lantern.h"
#include "stats.h"

#define PLAYER_NAME_LEN 33 /* 32 символа + '\0' */
#define INVENTORY_SIZE 10

#define START_HP 100
#define START_STAMINA 100
#define START_GOLD 20
#define START_ATTACK 5
#define START_DEFENSE 2

/* Коды предметов (совпадают с ID в items.txt) */
enum ItemId {
    ITEM_EMPTY = 0,
    ITEM_WOOD,
    ITEM_STONE,
    ITEM_SEEDS,
    ITEM_WATERING_CAN,
    ITEM_HOE,
    ITEM_CARROT,
    ITEM_WHEAT,
    ITEM_EGG,
    ITEM_MILK
};

struct Player {
    char name[PLAYER_NAME_LEN];
    int hp;
    int max_hp;
    int stamina;
    int max_stamina;
    int gold;
    int attack;
    int defense;
    int x; /* координаты на карте приключения: столбец */
    int y; /* и строка */
    int inventory[INVENTORY_SIZE];
    struct Stats stats;
    time_t session_started; /* начало текущей сессии, в файл не записывается */
    struct Lantern lantern; /* вариант 7: походный фонарь */
};

/* ---------- Жизненный цикл ---------- */

int player_name_valid(const char name[]);

/* Выделяет память под персонажа и задаёт стартовые характеристики; NULL, если памяти нет */
struct Player *player_create(const char name[]);

/* Освобождает память персонажа, печатает адрес и обнуляет указатель */
void player_destroy(struct Player **player);

/* ---------- Характеристики ---------- */

/* Отдых: полностью восстанавливает здоровье и выносливость */
int player_add_item(struct Player *player, int item_id);

void player_rest(struct Player *player);

/* Тратит выносливость (не ниже нуля) */
void player_spend_stamina(struct Player *player, int amount);

/* Отнимает здоровье (не ниже нуля) */
void player_take_damage(struct Player *player, int amount);
int player_earn_gold(struct Player *player, int amount);

/* ---------- Вывод ---------- */

void player_print_card(const struct Player *player, const struct GameTime *now,
                       char names[][MAX_NAME_LEN]);

/* ---------- Инвентарь ---------- */

void player_put_item(struct Player *player);
void player_drop_item(struct Player *player);
void player_invert_inventory(struct Player *player);
void player_find_item(const struct Player *player, char names[][MAX_NAME_LEN]);

/* ---------- Дневник ---------- */

/* Дописывает состояние персонажа в diary.txt; возвращает 1 при успехе, 0 при ошибке файла */
int player_write_diary(const struct Player *player, const struct GameTime *now,
                       char names[][MAX_NAME_LEN]);

#endif /* PLAYER_H */
