#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "adventure.h"
#include "map.h"
#include "utils.h"

#define COMMAND_LEN 16

#define KEY_UP 'W'
#define KEY_LEFT 'A'
#define KEY_DOWN 'S'
#define KEY_RIGHT 'D'
#define KEY_HOME 'Q'

/* Команды игрока в походе */
enum Command {
    CMD_NONE = 0,
    CMD_UP,
    CMD_DOWN,
    CMD_LEFT,
    CMD_RIGHT,
    CMD_HOME
};

/* Чем закончился очередной ход */
enum AdventureState {
    ADV_CONTINUE = 0, /* поход продолжается */
    ADV_RETURNED,     /* герой сам вернулся домой */
    ADV_ERROR         /* не хватило памяти или закончился ввод */
};

/* ---------- Ввод команд ---------- */

/* Достаёт из строки единственный непробельный символ; возвращает 0, если их нет или больше одного */
static int single_symbol(const char line[], char *symbol)
{
    int count = 0;
    int i;

    for (i = 0; line[i] != '\0'; i++) {
        if (!isspace((unsigned char)line[i])) {
            *symbol = line[i];
            count++;
        }
    }
    return count == 1;
}

/* Переводит нажатую клавишу в команду; CMD_NONE, если такой клавиши нет */
static enum Command key_to_command(char key)
{
    switch (toupper((unsigned char)key)) {
    case KEY_UP:
        return CMD_UP;
    case KEY_DOWN:
        return CMD_DOWN;
    case KEY_LEFT:
        return CMD_LEFT;
    case KEY_RIGHT:
        return CMD_RIGHT;
    case KEY_HOME:
        return CMD_HOME;
    default:
        return CMD_NONE;
    }
}

/* Спрашивает команду, пока не будет введена правильная; возвращает 0, если ввод закончился */
static int read_command(enum Command *command)
{
    char line[COMMAND_LEN];
    char key;

    while (1) {
        printf("Ход (%c - вверх, %c - влево, %c - вниз, %c - вправо, %c - вернуться домой): ",
               KEY_UP, KEY_LEFT, KEY_DOWN, KEY_RIGHT, KEY_HOME);
        if (!read_line(line, COMMAND_LEN)) {
            return 0;
        }
        if (single_symbol(line, &key)) {
            *command = key_to_command(key);
            if (*command != CMD_NONE) {
                return 1;
            }
        }
        printf("Неизвестная команда. Введите одну букву: %c, %c, %c, %c или %c.\n",
               KEY_UP, KEY_LEFT, KEY_DOWN, KEY_RIGHT, KEY_HOME);
    }
}

static enum Direction command_to_direction(enum Command command)
{
    switch (command) {
    case CMD_UP:
        return DIR_UP;
    case CMD_DOWN:
        return DIR_DOWN;
    case CMD_LEFT:
        return DIR_LEFT;
    case CMD_RIGHT:
        return DIR_RIGHT;
    default:
        return DIR_NONE;
    }
}

/* ---------- Ходы ---------- */

/* Спуск на следующий этаж: старая карта удаляется, генерируется новая */
static enum AdventureState descend(struct Player *player, struct Map *map)
{
    if (!map_next_floor(map, &player->x, &player->y)) {
        printf("Ошибка: не хватило памяти для нового этажа!\n");
        return ADV_ERROR;
    }
    printf("Вы спускаетесь по лестнице на этаж %d. Старый этаж стёрт из памяти.\n", map->floor);
    return ADV_CONTINUE;
}

/* Шаг по карте; если герой встал на лестницу вниз - спуск */
static enum AdventureState make_step(struct Player *player, struct Map *map, enum Direction direction)
{
    if (!map_try_move(map, &player->x, &player->y, direction)) {
        return ADV_CONTINUE;
    }
    if (map_cell(map, player->x, player->y) == CELL_STAIRS_DOWN) {
        return descend(player, map);
    }
    return ADV_CONTINUE;
}

/* Попытка уйти домой: работает только на лестнице вверх */
static enum AdventureState try_go_home(const struct Player *player, const struct Map *map)
{
    if (map_cell(map, player->x, player->y) != CELL_STAIRS_UP) {
        printf("Вернуться домой можно только с лестницы вверх (%c)!\n", CELL_STAIRS_UP);
        return ADV_CONTINUE;
    }
    printf("%s поднимается по лестнице и возвращается на ферму.\n", player->name);
    return ADV_RETURNED;
}

static enum AdventureState handle_command(struct Player *player, struct Map *map, enum Command command)
{
    if (command == CMD_HOME) {
        return try_go_home(player, map);
    }
    return make_step(player, map, command_to_direction(command));
}

/* ---------- Приключение ---------- */

void run_adventure(struct Player *player)
{
    struct Map *map;
    enum AdventureState state = ADV_CONTINUE;
    enum Command command;

    if (player == NULL) {
        printf("Персонаж ещё не создан.\n");
        return;
    }

    map = map_create();
    if (map == NULL || !map_next_floor(map, &player->x, &player->y)) {
        printf("Ошибка: не хватило памяти для карты!\n");
        map_destroy(&map);
        return;
    }
    printf("%s спускается в подземелье. Вокруг густой туман - видно лишь на %d клетки.\n",
           player->name, FOG_RADIUS);

    while (state == ADV_CONTINUE) {
        map_print(map, player->x, player->y, FOG_RADIUS);
        if (!read_command(&command)) {
            state = ADV_ERROR; /* ввод закончился */
        } else {
            state = handle_command(player, map, command);
        }
    }

    printf("Пройдено этажей: %d.\n", map->floor - 1);
    map_destroy(&map);
}
