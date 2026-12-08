#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "adventure.h"
#include "map.h"
#include "entity.h"
#include "lantern.h"
#include "utils.h"

#define COMMAND_LEN 16

#define KEY_UP 'W'
#define KEY_LEFT 'A'
#define KEY_DOWN 'S'
#define KEY_RIGHT 'D'
#define KEY_HOME 'Q'
#define KEY_LANTERN 'L'

/* Команды игрока в походе */
enum Command {
    CMD_NONE = 0,
    CMD_UP,
    CMD_DOWN,
    CMD_LEFT,
    CMD_RIGHT,
    CMD_LANTERN,
    CMD_HOME
};

/* Чем закончился очередной ход */
enum AdventureState {
    ADV_CONTINUE = 0, /* поход продолжается */
    ADV_RETURNED,     /* герой сам вернулся домой */
    ADV_FAINTED,      /* обморок: кончились силы, здоровье или наступила ночь */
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
    case KEY_LANTERN:
        return CMD_LANTERN;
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
        printf("Ход (%c - вверх, %c - влево, %c - вниз, %c - вправо, %c - фонарь, %c - вернуться домой): ",
               KEY_UP, KEY_LEFT, KEY_DOWN, KEY_RIGHT, KEY_LANTERN, KEY_HOME);
        if (!read_line(line, COMMAND_LEN)) {
            return 0;
        }
        if (single_symbol(line, &key)) {
            *command = key_to_command(key);
            if (*command != CMD_NONE) {
                return 1;
            }
        }
        printf("Неизвестная команда. Введите одну букву: %c, %c, %c, %c, %c или %c.\n",
               KEY_UP, KEY_LEFT, KEY_DOWN, KEY_RIGHT, KEY_LANTERN, KEY_HOME);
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

/* Герой падает без сил, если выносливость или здоровье на нуле либо наступила ночь */
static int is_fainted(const struct Player *player, const struct GameTime *now)
{
    return player->stamina == 0 || player->hp == 0 || time_is_night(now);
}

/* Золото за переход на этаж floor; яркий фонарь даёт прибавку */
static int floor_reward(const struct Player *player, int floor)
{
    return lantern_apply_gold_bonus(&player->lantern, GOLD_BASE_REWARD * floor);
}

/* Вариант 7: фонарь на каждом шаге сжигает масло, а без света герой бьётся о камни */
static void light_step(struct Player *player, struct Expedition *report)
{
    if (player->lantern.mode == LIGHT_OFF) {
        if (roll_chance(DARK_HIT_CHANCE)) {
            player_take_damage(player, DARK_HIT_HP);
            player_spend_stamina(player, DARK_HIT_STAMINA);
            snprintf(report->event, sizeof report->event,
                     "Во тьме вы налетели на камни: -%d HP, -%d выносливости.",
                     DARK_HIT_HP, DARK_HIT_STAMINA);
        }
        return;
    }
    if (lantern_burn(&player->lantern)) {
        snprintf(report->event, sizeof report->event, "Масло кончилось, фонарь погас.");
    }
}

/* Вариант 7: при ярком свете герой замечает тайник под ногами и забирает золото */
static void collect_cache(struct Player *player, struct Map *map, struct Expedition *report)
{
    int gold;

    if (map_cell(map, player->x, player->y) != CELL_CACHE || !lantern_shows_caches(&player->lantern)) {
        return;
    }
    gold = player_earn_gold(player, random_range(CACHE_GOLD_MIN, CACHE_GOLD_MAX));
    map_set_cell(map, player->x, player->y, CELL_FLOOR);
    snprintf(report->event, sizeof report->event, "В ярком свете найден тайник: +%d золота!", gold);
}

/* Спуск на следующий этаж: тратит силы и время, приносит золото, старая карта удаляется */
static enum AdventureState descend(struct Player *player, struct Map *map, struct GameTime *now,
                                     struct Expedition *report)
{
    int reward;
    time_t finished = time(NULL);

    if (!map_next_floor(map, &player->x, &player->y)) {
        printf("Ошибка: не хватило памяти для нового этажа!\n");
        return ADV_ERROR;
    }
    stats_complete_floor(&player->stats, report->floor_started, finished);
    stats_record_max(&player->stats.deepest_floor, map->floor);
    report->floor_started = time(NULL);
    player_spend_stamina(player, FLOOR_STAMINA_COST);
    time_add_hours(now, FLOOR_TIME_COST);
    reward = player_earn_gold(player, floor_reward(player, map->floor));
    printf("Вы спускаетесь на этаж %d: -%d выносливости, +%d ч., награда %d золота.\n",
           map->floor, FLOOR_STAMINA_COST, FLOOR_TIME_COST, reward);

    return is_fainted(player, now) ? ADV_FAINTED : ADV_CONTINUE;
}

/* Шаг по карте: тратит выносливость и масло; если герой встал на лестницу вниз - спуск */
static enum AdventureState make_step(struct Player *player, struct Map *map, struct GameTime *now,
                                     enum Direction direction, char names[][MAX_NAME_LEN],
                                     struct Expedition *report)
{
    int target_x, target_y;
    map_step_target(player->x, player->y, direction, &target_x, &target_y);
    struct Entity *entity = entity_at(map, target_x, target_y);
    if (entity != NULL) {
        entity_interact(map, entity, player, names, report);
        if (entity->type == ENT_HEAL) {
            light_step(player, report);
        }
        if (!is_fainted(player, now)) {
            monsters_update(map, player, report);
        }
        return is_fainted(player, now) ? ADV_FAINTED : ADV_CONTINUE;
    }
    /* Передаём адреса x и y: карта сможет поменять координаты героя. */
    if (!map_try_move(map, &player->x, &player->y, direction)) {
        snprintf(report->event, sizeof report->event, "Путь преграждён.");
        return ADV_CONTINUE;
    }
    snprintf(report->event, sizeof report->event, "Герой сделал шаг.");
    /* До этой строки доходим только после успешного шага. */
    stats_increment(&player->stats.steps);
    player_spend_stamina(player, STEP_STAMINA_COST);
    light_step(player, report);
    /* Проверяем тайник после расхода масла: фонарь мог уже погаснуть. */
    collect_cache(player, map, report);
    if (is_fainted(player, now)) {
        return ADV_FAINTED;
    }
    if (map_cell(map, player->x, player->y) == CELL_STAIRS_DOWN) {
        enum AdventureState state = descend(player, map, now, report);
        snprintf(report->event, sizeof report->event, "Спуск на этаж %d.", map->floor);
        if (state != ADV_CONTINUE) {
            return state;
        }
    }
    monsters_update(map, player, report);
    return is_fainted(player, now) ? ADV_FAINTED : ADV_CONTINUE;
}

/* Попытка уйти домой: работает только на лестнице вверх */
static enum AdventureState try_go_home(const struct Player *player, const struct Map *map,
                                       struct Expedition *report)
{
    if (map_cell(map, player->x, player->y) != CELL_STAIRS_UP) {
        snprintf(report->event, sizeof report->event,
                 "Вернуться домой можно только с лестницы вверх (%c)!", CELL_STAIRS_UP);
        return ADV_CONTINUE;
    }
    return ADV_RETURNED;
}

static enum AdventureState handle_command(struct Player *player, struct Map *map,
                                          struct GameTime *now, enum Command command,
                                          char names[][MAX_NAME_LEN], struct Expedition *report)
{
    if (command == CMD_HOME) {
        return try_go_home(player, map, report);
    }
    if (command == CMD_LANTERN) {
        lantern_choose_mode(&player->lantern);
        return ADV_CONTINUE;
    }
    return make_step(player, map, now, command_to_direction(command), names, report);
}

/* ---------- Вывод ---------- */

/* Строка состояния героя под картой */
static void print_hud(const struct Player *player, const struct Map *map, const struct GameTime *now)
{
    printf("HP: %d/%d | Выносливость: %d/%d | Золото: %d | Этаж: %d | Время: %02d:00\n",
           player->hp, player->max_hp, player->stamina, player->max_stamina,
           player->gold, map->floor, now->hour);
    lantern_print_status(&player->lantern);
}

/* ---------- Начало и конец похода ---------- */

/* Допуск к походу: нужен персонаж, силы, здоровье и не ночное время */
static int can_start_adventure(const struct Player *player, const struct GameTime *now)
{
    if (player == NULL) {
        printf("Персонаж ещё не создан.\n");
        return 0;
    }
    if (player->stamina == 0) {
        printf("Выносливость на нуле - в поход идти нельзя. Сначала отдохните.\n");
        return 0;
    }
    if (player->hp == 0) {
        printf("Здоровье на нуле - в поход идти нельзя. Сначала отдохните.\n");
        return 0;
    }
    if (time_is_night(now)) {
        printf("На часах %02d:00 - ночью в подземелье не ходят. Пора спать.\n", now->hour);
        return 0;
    }
    return 1;
}

/* Обморок: спасатели доставляют героя домой и забирают половину золота */
static void evacuate(struct Player *player, const struct GameTime *now)
{
    int fee = player->gold / EVACUATION_GOLD_DIVIDER;

    if (player->hp == 0) {
        printf("Здоровье на нуле - %s теряет сознание!\n", player->name);
    } else if (player->stamina == 0) {
        printf("Выносливость на нуле - %s падает без сил!\n", player->name);
    } else {
        printf("На часах %02d:00 - %s засыпает на ходу и падает без сил!\n", now->hour, player->name);
    }
    player->gold -= fee;
    printf("Спасательная служба доставила героя домой и забрала за услуги %d золота. Осталось: %d.\n",
           fee, player->gold);
}

/* Подводит итог похода в зависимости от того, чем он закончился */
static void finish_adventure(struct Player *player, const struct GameTime *now,
                             enum AdventureState state, int gold_before)
{
    if (state == ADV_FAINTED) {
        evacuate(player, now);
    } else if (state == ADV_RETURNED) {
        printf("%s поднимается по лестнице и возвращается на ферму. Заработано золота: %d.\n",
               player->name, player->gold - gold_before);
    }
}

/* ---------- Приключение ---------- */

static void write_expedition(const struct Player *player, const struct GameTime *now,
                             int floor, enum AdventureState state, const struct Expedition *report)
{
    FILE *diary = fopen(DIARY_FILE, "a");
    if (diary == NULL) {
        puts("Не удалось открыть дневник походов.");
        return;
    }
    int written = fprintf(diary, "Поход: %s | День %d, %02d:00 | Этаж %d | Ресурсы: %d | Монстры: %d | %s\n",
                          player->name, now->day, now->hour, floor, report->resources,
                          report->monsters, state == ADV_FAINTED ? "эвакуация" : "возвращение");
    if (fclose(diary) != 0 || written < 0) {
        puts("Не удалось записать отчёт о походе.");
    }
}

static void render_turn(const struct Player *player, const struct Map *map,
                        const struct GameTime *now, const struct Expedition *report)
{
    /* В терминале начинаем кадр с чистого экрана. */
    fputs("\033[2J\033[H", stdout);
    map_print(map, player->x, player->y, lantern_view_radius(player->lantern.mode),
              lantern_shows_caches(&player->lantern));
    print_hud(player, map, now);
    printf("Последнее событие: %s\n", report->event);
}

void run_adventure(struct Player *player, struct GameTime *now, char names[][MAX_NAME_LEN])
{
    struct Map *map;
    enum AdventureState state = ADV_CONTINUE;
    enum Command command;
    int gold_before;
    struct Expedition report = { .event = "Начало похода." };

    if (!can_start_adventure(player, now)) {
        return;
    }

    map = map_create();
    if (map == NULL || !map_next_floor(map, &player->x, &player->y)) {
        printf("Ошибка: не хватило памяти для карты!\n");
        map_destroy(&map);
        return;
    }
    report.floor_started = time(NULL);
    stats_record_max(&player->stats.deepest_floor, map->floor);
    gold_before = player->gold;
    printf("%s спускается в подземелье. Вокруг густой туман - видно только то, что освещает фонарь.\n",
           player->name);

    while (state == ADV_CONTINUE) {
        render_turn(player, map, now, &report);
        if (!read_command(&command)) {
            state = ADV_ERROR; /* ввод закончился */
        } else {
            state = handle_command(player, map, now, command, names, &report);
        }
    }

    if (state == ADV_RETURNED || state == ADV_FAINTED) {
        printf("Последнее событие: %s\n", report.event);
        write_expedition(player, now, map->floor, state, &report);
    }
    printf("Пройдено этажей: %d.\n", map->floor - 1);
    map_destroy(&map);
    finish_adventure(player, now, state, gold_before);
    if (state == ADV_FAINTED) {
        time_sleep_until_morning(now);
        player_rest(player);
        time_print(now);
    }
}
