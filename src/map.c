#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "map.h"
#include "entity.h"
#include "utils.h"

#define OBSTACLE_MIN_CHANCE 15 /* вероятность препятствия в процентах */
#define OBSTACLE_MAX_CHANCE 30
#define ROCK_CHANCE 50 /* доля камней среди препятствий, остальное - сталагмиты */
#define MAX_GENERATION_TRIES 100
#define DIRECTIONS 4

struct Point {
    int x; /* столбец */
    int y; /* строка */
};

/* ---------- Динамическая память ---------- */

/* Освобождает двумерный массив: сначала строки, потом массив указателей */
static void free_grid(char **grid, int height)
{
    int y;

    if (grid == NULL) {
        return;
    }
    for (y = 0; y < height; y++) {
        free(grid[y]);
    }
    free(grid);
}

/* Выделяет двумерный массив height x width; при нехватке памяти всё освобождает и возвращает NULL */
static char **alloc_grid(int height, int width)
{
    /* Как список списков в Python: здесь хранятся адреса строк карты. */
    char **grid = (char **)malloc(height * sizeof(char *));
    int y;

    if (grid == NULL) {
        return NULL;
    }
    for (y = 0; y < height; y++) {
        grid[y] = (char *)malloc(width * sizeof(char));
        if (grid[y] == NULL) {
            free_grid(grid, y); /* освобождаем только уже выделенные строки */
            return NULL;
        }
    }
    return grid;
}

/* Удаляет клетки текущего этажа, структура карты остаётся */
static void free_cells(struct Map *map)
{
    if (map->cells == NULL) {
        return;
    }
    printf("Память клеток карты (этаж %d) по адресу %p освобождена\n",
           map->floor, (void *)map->cells);
    free_grid(map->cells, map->height);
    map->cells = NULL;
}

struct Map *map_create(void)
{
    struct Map *map = (struct Map *)malloc(sizeof(struct Map));

    if (map == NULL) {
        return NULL;
    }
    map->entities = NULL;
    map->entity_count = 0;
    map->cells = NULL;
    map->width = 0;
    map->height = 0;
    map->floor = 0;
    printf("Память под структуру карты выделена по адресу %p\n", (void *)map);
    return map;
}

void map_destroy(struct Map **map)
{
    if (*map == NULL) {
        return;
    }
    entities_destroy(*map);
    free_cells(*map);
    printf("Память структуры по адресу %p освобождена\n", (void *)*map);
    free(*map);
    *map = NULL;
}

/* ---------- Вспомогательные проверки ---------- */

static int is_inside(const struct Map *map, int x, int y)
{
    return x >= 0 && x < map->width && y >= 0 && y < map->height;
}

static int is_border(const struct Map *map, int x, int y)
{
    return x == 0 || y == 0 || x == map->width - 1 || y == map->height - 1;
}

static int is_passable(char cell)
{
    return cell == CELL_FLOOR || cell == CELL_STAIRS_UP || cell == CELL_STAIRS_DOWN ||
           cell == CELL_CACHE;
}

/* Соседняя точка в направлении direction */
static struct Point step_from(struct Point from, enum Direction direction)
{
    struct Point to = from;

    switch (direction) {
    case DIR_UP:
        to.y--;
        break;
    case DIR_DOWN:
        to.y++;
        break;
    case DIR_LEFT:
        to.x--;
        break;
    case DIR_RIGHT:
        to.x++;
        break;
    default:
        break;
    }
    return to;
}

char map_cell(const struct Map *map, int x, int y)
{
    if (!is_inside(map, x, y)) {
        return CELL_WALL;
    }
    return map->cells[y][x];
}

void map_set_cell(struct Map *map, int x, int y, char cell)
{
    if (is_inside(map, x, y)) {
        map->cells[y][x] = cell;
    }
}

/* ---------- Генерация этажа ---------- */

/* Стены по краям, внутри пол и препятствия с вероятностью obstacle_chance процентов */
static void fill_floor(struct Map *map, int obstacle_chance)
{
    int x;
    int y;

    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            if (is_border(map, x, y)) {
                map->cells[y][x] = CELL_WALL;
            } else if (roll_chance(obstacle_chance)) {
                map->cells[y][x] = roll_chance(ROCK_CHANCE) ? CELL_ROCK : CELL_STALAGMITE;
            } else {
                map->cells[y][x] = CELL_FLOOR;
            }
        }
    }
}

/* Клетка пола, не совпадающая с exclude */
static int is_free_cell(const struct Map *map, int x, int y, struct Point exclude)
{
    return map->cells[y][x] == CELL_FLOOR && !(x == exclude.x && y == exclude.y);
}

/* Выбирает случайную клетку пола, кроме exclude; возвращает 0, если таких клеток нет */
static int pick_free_cell(const struct Map *map, struct Point exclude, struct Point *result)
{
    int count = 0;
    int target;
    int x;
    int y;

    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            if (is_free_cell(map, x, y, exclude)) {
                count++;
            }
        }
    }
    if (count == 0) {
        return 0;
    }

    target = rand() % count;
    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            if (is_free_cell(map, x, y, exclude)) {
                if (target == 0) {
                    result->x = x;
                    result->y = y;
                    return 1;
                }
                target--;
            }
        }
    }
    return 0;
}

/* Выбирает случайную клетку пола по соседству с center; возвращает 0, если таких нет */
static int pick_free_neighbour(const struct Map *map, struct Point center, struct Point *result)
{
    struct Point candidates[DIRECTIONS];
    struct Point next;
    int count = 0;
    int direction;

    for (direction = DIR_UP; direction <= DIR_RIGHT; direction++) {
        next = step_from(center, (enum Direction)direction);
        if (is_inside(map, next.x, next.y) && map->cells[next.y][next.x] == CELL_FLOOR) {
            candidates[count] = next;
            count++;
        }
    }
    if (count == 0) {
        return 0;
    }
    *result = candidates[rand() % count];
    return 1;
}

/* Обход в глубину от from; visited и stack - заранее выделенная рабочая память */
static int search_path(const struct Map *map, struct Point from, struct Point to,
                       char **visited, struct Point *stack)
{
    struct Point current;
    struct Point next;
    int top = 0;
    int direction;

    visited[from.y][from.x] = 1;
    stack[top++] = from;

    while (top > 0) {
        /* Берём последнюю добавленную клетку, как при pop() в Python. */
        current = stack[--top];
        if (current.x == to.x && current.y == to.y) {
            return 1;
        }
        for (direction = DIR_UP; direction <= DIR_RIGHT; direction++) {
            next = step_from(current, (enum Direction)direction);
            if (is_inside(map, next.x, next.y) && !visited[next.y][next.x] &&
                is_passable(map->cells[next.y][next.x])) {
                /* Отмечаем клетку сразу, чтобы не добавить её второй раз. */
                visited[next.y][next.x] = 1;
                stack[top++] = next;
            }
        }
    }
    return 0;
}

/* Проверяет, можно ли дойти от from до to */
static int is_reachable(const struct Map *map, struct Point from, struct Point to)
{
    char **visited = alloc_grid(map->height, map->width);
    struct Point *stack;
    int found;
    int y;

    if (visited == NULL) {
        return 0;
    }
    /* каждая клетка попадает в стек не больше одного раза */
    stack = (struct Point *)malloc(map->height * map->width * sizeof(struct Point));
    if (stack == NULL) {
        free_grid(visited, map->height);
        return 0;
    }
    for (y = 0; y < map->height; y++) {
        memset(visited[y], 0, map->width);
    }

    found = search_path(map, from, to, visited, stack);

    free(stack);
    free_grid(visited, map->height);
    return found;
}

/* Ставит героя, лестницу вверх рядом с ним и лестницу вниз; возвращает 1, если D достижима */
static int place_objects(struct Map *map, struct Point *hero)
{
    const struct Point nowhere = { -1, -1 };
    struct Point stairs_up;
    struct Point stairs_down;

    if (!pick_free_cell(map, nowhere, hero)) {
        return 0;
    }
    if (!pick_free_neighbour(map, *hero, &stairs_up)) {
        return 0;
    }
    map->cells[stairs_up.y][stairs_up.x] = CELL_STAIRS_UP;

    if (!pick_free_cell(map, *hero, &stairs_down)) {
        return 0;
    }
    map->cells[stairs_down.y][stairs_down.x] = CELL_STAIRS_DOWN;

    return is_reachable(map, *hero, stairs_down);
}

/* Заполняет уже выделенные клетки этажом, на котором от героя можно дойти до лестницы вниз */
static int build_floor(struct Map *map, struct Point *hero)
{
    int tries;

    for (tries = 0; tries < MAX_GENERATION_TRIES; tries++) {
        fill_floor(map, random_range(OBSTACLE_MIN_CHANCE, OBSTACLE_MAX_CHANCE));
        if (place_objects(map, hero)) {
            return 1;
        }
    }
    /* препятствия всё время перекрывали путь: делаем этаж без них, он всегда проходим */
    fill_floor(map, 0);
    return place_objects(map, hero);
}

/* Прячет на этаже несколько тайников с золотом (вариант 7: их видно только при ярком фонаре) */
static void place_caches(struct Map *map, struct Point hero)
{
    struct Point cache;
    int count = random_range(0, MAX_CACHES);
    int i;

    for (i = 0; i < count; i++) {
        if (!pick_free_cell(map, hero, &cache)) {
            return; /* свободные клетки закончились */
        }
        map->cells[cache.y][cache.x] = CELL_CACHE;
    }
}

int map_next_floor(struct Map *map, int *hero_x, int *hero_y)
{
    struct Point hero;

    entities_destroy(map);
    free_cells(map);
    map->floor++;
    map->height = random_range(MAP_MIN_SIZE, MAP_MAX_SIZE);
    map->width = random_range(MAP_MIN_SIZE, MAP_MAX_SIZE);
    map->cells = alloc_grid(map->height, map->width);
    if (map->cells == NULL) {
        return 0;
    }
    if (!build_floor(map, &hero)) {
        return 0;
    }
    place_caches(map, hero);
    if (!entities_create(map, hero.x, hero.y)) {
        return 0;
    }
    *hero_x = hero.x;
    *hero_y = hero.y;
    return 1;
}

/* ---------- Перемещение ---------- */

static const char *obstacle_name(char cell)
{
    switch (cell) {
    case CELL_WALL:
        return "стена";
    case CELL_ROCK:
        return "камень";
    case CELL_STALAGMITE:
        return "сталагмит";
    default:
        return "препятствие";
    }
}

void map_step_target(int x, int y, enum Direction direction, int *target_x, int *target_y)
{
    struct Point target = step_from((struct Point){x, y}, direction);
    *target_x = target.x;
    *target_y = target.y;
}

int map_try_move(const struct Map *map, int *x, int *y, enum Direction direction)
{
    struct Point from;
    struct Point to;

    from.x = *x;
    from.y = *y;
    to = step_from(from, direction);

    if (!is_inside(map, to.x, to.y)) {
        printf("Дальше пути нет.\n");
        return 0;
    }
    if (!is_passable(map->cells[to.y][to.x])) {
        printf("Путь преграждает %s.\n", obstacle_name(map->cells[to.y][to.x]));
        return 0;
    }
    *x = to.x;
    *y = to.y;
    return 1;
}

/* ---------- Вывод ---------- */

/* Туман войны: клетка видна, если она не дальше view_radius от героя */
static int is_visible(int hero_x, int hero_y, int x, int y, int view_radius)
{
    int dx = x - hero_x;
    int dy = y - hero_y;

    return dx * dx + dy * dy <= view_radius * view_radius;
}

/* Символ, которым клетка рисуется на экране; незамеченный тайник выглядит как обычный пол */
static char cell_symbol(char cell, int show_caches)
{
    if (cell == CELL_CACHE && !show_caches) {
        return CELL_FLOOR;
    }
    return cell;
}

void map_print(const struct Map *map, int hero_x, int hero_y, int view_radius, int show_caches)
{
    int x;
    int y;

    printf("\n--- Подземелье, этаж %d (%dx%d) ---\n", map->floor, map->width, map->height);
    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            if (x == hero_x && y == hero_y) {
                putchar(CELL_HERO);
            } else if (is_visible(hero_x, hero_y, x, y, view_radius)) {
                putchar(cell_symbol(map->cells[y][x], show_caches));
            } else {
                putchar(CELL_FOG);
            }
            putchar(' ');
        }
        putchar('\n');
    }
    printf("%c - вы, %c - стена, %c/%c - камень/дерево, %c - вниз, %c - вверх (домой), "
           "%c - тайник, %c - туман, %c - монстр, %c - аптечка\n",
           CELL_HERO, CELL_WALL, CELL_ROCK, CELL_STALAGMITE, CELL_STAIRS_DOWN, CELL_STAIRS_UP,
           CELL_CACHE, CELL_FOG, CELL_MONSTER, CELL_HEAL);
}
