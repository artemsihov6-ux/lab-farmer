#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "dungeon.h"

#define MAP_MIN_SIZE 5
#define MAP_MAX_SIZE 30
#define OBSTACLE_MIN_CHANCE 15 /* вероятность препятствия в процентах */
#define OBSTACLE_MAX_CHANCE 30
#define PERCENT 100
#define FOG_RADIUS 4 /* радиус видимости вокруг героя (вариант 2: от 3 до 5) */
#define MAX_GENERATION_TRIES 100
#define COMMAND_LEN 16
#define DIRECTIONS 4

#define CELL_WALL '#'
#define CELL_FLOOR '.'
#define CELL_ROCK 'R'
#define CELL_STALAGMITE 'T'
#define CELL_STAIRS_DOWN 'D'
#define CELL_STAIRS_UP 'U'
#define CELL_HERO '@'
#define CELL_FOG '?'

#define KEY_UP 'W'
#define KEY_LEFT 'A'
#define KEY_DOWN 'S'
#define KEY_RIGHT 'D'
#define KEY_HOME 'Q'

typedef struct {
    int x; /* столбец */
    int y; /* строка */
} Point;

typedef struct {
    char **cells; /* cells[y][x], хранится только в динамической памяти */
    int width;
    int height;
} Map;

/* Смещения для шагов вверх, вниз, влево, вправо */
static const int STEP_DX[DIRECTIONS] = { 0, 0, -1, 1 };
static const int STEP_DY[DIRECTIONS] = { -1, 1, 0, 0 };

/* Счётчики блоков памяти: по ним видно, что всё выделенное освобождено */
static int alloc_count = 0;
static int free_count = 0;

/* ---------- Динамическая память ---------- */

static void *counted_malloc(size_t size)
{
    void *block = malloc(size);

    if (block != NULL) {
        alloc_count++;
    }
    return block;
}

static void counted_free(void *block)
{
    if (block != NULL) {
        free(block);
        free_count++;
    }
}

/* Освобождает двумерный массив: сначала строки, потом массив указателей; обнуляет указатель */
static void free_grid(char ***grid, int height)
{
    int y;

    if (*grid == NULL) {
        return;
    }
    for (y = 0; y < height; y++) {
        counted_free((*grid)[y]);
    }
    counted_free(*grid);
    *grid = NULL;
}

/* Выделяет двумерный массив height x width; при нехватке памяти всё освобождает и возвращает NULL */
static char **alloc_grid(int height, int width)
{
    char **grid = (char **)counted_malloc(height * sizeof(char *));
    int y;

    if (grid == NULL) {
        return NULL;
    }
    for (y = 0; y < height; y++) {
        grid[y] = (char *)counted_malloc(width * sizeof(char));
        if (grid[y] == NULL) {
            free_grid(&grid, y); /* освобождаем только уже выделенные строки */
            return NULL;
        }
    }
    return grid;
}

static void free_map(Map *map)
{
    free_grid(&map->cells, map->height);
}

static void print_memory_report(void)
{
    printf("Память: выделено блоков - %d, освобождено - %d. ", alloc_count, free_count);
    if (alloc_count == free_count) {
        printf("Утечек нет.\n");
    } else {
        printf("ВНИМАНИЕ: утечка %d блоков!\n", alloc_count - free_count);
    }
}

/* ---------- Генерация этажа ---------- */

static int random_range(int min, int max)
{
    return min + rand() % (max - min + 1);
}

static int is_inside(const Map *map, int x, int y)
{
    return x >= 0 && x < map->width && y >= 0 && y < map->height;
}

static int is_border(const Map *map, int x, int y)
{
    return x == 0 || y == 0 || x == map->width - 1 || y == map->height - 1;
}

static int is_passable(char cell)
{
    return cell == CELL_FLOOR || cell == CELL_STAIRS_UP || cell == CELL_STAIRS_DOWN;
}

static int same_point(Point a, Point b)
{
    return a.x == b.x && a.y == b.y;
}

/* Стены по краям, внутри пол и препятствия с вероятностью obstacle_chance процентов */
static void fill_floor(Map *map, int obstacle_chance)
{
    int x;
    int y;

    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            if (is_border(map, x, y)) {
                map->cells[y][x] = CELL_WALL;
            } else if (rand() % PERCENT < obstacle_chance) {
                map->cells[y][x] = (rand() % 2 == 0) ? CELL_ROCK : CELL_STALAGMITE;
            } else {
                map->cells[y][x] = CELL_FLOOR;
            }
        }
    }
}

/* Выбирает случайную клетку пола, кроме exclude; возвращает 0, если таких клеток нет */
static int pick_free_cell(const Map *map, Point exclude, Point *result)
{
    int count = 0;
    int target;
    int x;
    int y;

    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            if (map->cells[y][x] == CELL_FLOOR && !(x == exclude.x && y == exclude.y)) {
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
            if (map->cells[y][x] == CELL_FLOOR && !(x == exclude.x && y == exclude.y)) {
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
static int pick_free_neighbour(const Map *map, Point center, Point *result)
{
    Point candidates[DIRECTIONS];
    int count = 0;
    int nx;
    int ny;
    int i;

    for (i = 0; i < DIRECTIONS; i++) {
        nx = center.x + STEP_DX[i];
        ny = center.y + STEP_DY[i];
        if (is_inside(map, nx, ny) && map->cells[ny][nx] == CELL_FLOOR) {
            candidates[count].x = nx;
            candidates[count].y = ny;
            count++;
        }
    }
    if (count == 0) {
        return 0;
    }
    *result = candidates[rand() % count];
    return 1;
}

/* Проверяет обходом в глубину, можно ли дойти от from до to */
static int is_reachable(const Map *map, Point from, Point to)
{
    char **visited = alloc_grid(map->height, map->width);
    Point *stack;
    Point current;
    int top = 0;
    int found = 0;
    int nx;
    int ny;
    int i;

    if (visited == NULL) {
        return 0;
    }
    /* каждая клетка попадает в стек не больше одного раза */
    stack = (Point *)counted_malloc(map->height * map->width * sizeof(Point));
    if (stack == NULL) {
        free_grid(&visited, map->height);
        return 0;
    }

    for (i = 0; i < map->height; i++) {
        memset(visited[i], 0, map->width);
    }
    visited[from.y][from.x] = 1;
    stack[top++] = from;

    while (top > 0 && !found) {
        current = stack[--top];
        if (same_point(current, to)) {
            found = 1;
        }
        for (i = 0; i < DIRECTIONS && !found; i++) {
            nx = current.x + STEP_DX[i];
            ny = current.y + STEP_DY[i];
            if (is_inside(map, nx, ny) && !visited[ny][nx] && is_passable(map->cells[ny][nx])) {
                visited[ny][nx] = 1;
                stack[top].x = nx;
                stack[top].y = ny;
                top++;
            }
        }
    }

    counted_free(stack);
    free_grid(&visited, map->height);
    return found;
}

/* Ставит героя, лестницу вверх рядом с ним и лестницу вниз; возвращает 1, если D достижима */
static int place_objects(Map *map, Point *hero)
{
    Point nowhere = { -1, -1 };
    Point stairs_up;
    Point stairs_down;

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

/* Выделяет память под этаж случайного размера и генерирует его; возвращает 0 при нехватке памяти */
static int create_floor(Map *map, Point *hero)
{
    int tries;

    map->height = random_range(MAP_MIN_SIZE, MAP_MAX_SIZE);
    map->width = random_range(MAP_MIN_SIZE, MAP_MAX_SIZE);
    map->cells = alloc_grid(map->height, map->width);
    if (map->cells == NULL) {
        return 0;
    }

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

/* ---------- Вывод ---------- */

/* Вариант 2: герой видит клетки только в радиусе FOG_RADIUS */
static int is_visible(Point hero, int x, int y)
{
    int dx = x - hero.x;
    int dy = y - hero.y;

    return dx * dx + dy * dy <= FOG_RADIUS * FOG_RADIUS;
}

static void print_map(const Map *map, Point hero, int depth)
{
    int x;
    int y;

    printf("\n--- Подземелье, глубина %d (этаж %dx%d) ---\n", depth, map->width, map->height);
    for (y = 0; y < map->height; y++) {
        for (x = 0; x < map->width; x++) {
            if (x == hero.x && y == hero.y) {
                putchar(CELL_HERO);
            } else if (is_visible(hero, x, y)) {
                putchar(map->cells[y][x]);
            } else {
                putchar(CELL_FOG);
            }
            putchar(' ');
        }
        putchar('\n');
    }
    printf("%c - вы, %c - стена, %c/%c - камень/сталагмит, %c - вниз, %c - вверх (домой), %c - туман\n",
           CELL_HERO, CELL_WALL, CELL_ROCK, CELL_STALAGMITE, CELL_STAIRS_DOWN, CELL_STAIRS_UP, CELL_FOG);
}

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

/* ---------- Ввод и ходы ---------- */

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

static int is_command(char key)
{
    return key == KEY_UP || key == KEY_LEFT || key == KEY_DOWN || key == KEY_RIGHT || key == KEY_HOME;
}

/* Спрашивает команду, пока не будет введена правильная; возвращает 0, если ввод закончился */
static int read_command(char *command)
{
    char line[COMMAND_LEN];
    char key;
    int c;

    while (1) {
        printf("Ход (%c - вверх, %c - влево, %c - вниз, %c - вправо, %c - сбежать домой): ",
               KEY_UP, KEY_LEFT, KEY_DOWN, KEY_RIGHT, KEY_HOME);
        if (fgets(line, COMMAND_LEN, stdin) == NULL) {
            return 0;
        }
        if (strchr(line, '\n') == NULL) {
            /* строка длиннее буфера: выбрасываем остаток */
            while ((c = getchar()) != '\n' && c != EOF) {
            }
            printf("Слишком длинная команда.\n");
            continue;
        }
        if (single_symbol(line, &key)) {
            key = (char)toupper((unsigned char)key);
            if (is_command(key)) {
                *command = key;
                return 1;
            }
        }
        printf("Неизвестная команда. Введите одну букву: %c, %c, %c, %c или %c.\n",
               KEY_UP, KEY_LEFT, KEY_DOWN, KEY_RIGHT, KEY_HOME);
    }
}

/* Номер направления в STEP_DX/STEP_DY для клавиши движения */
static int direction_index(char command)
{
    switch (command) {
    case KEY_UP:
        return 0;
    case KEY_DOWN:
        return 1;
    case KEY_LEFT:
        return 2;
    default:
        return 3;
    }
}

/* Пытается сделать шаг; возвращает 1, если герой сдвинулся */
static int try_move(const Map *map, Point *hero, char command)
{
    int dir = direction_index(command);
    int nx = hero->x + STEP_DX[dir];
    int ny = hero->y + STEP_DY[dir];

    if (!is_inside(map, nx, ny)) {
        printf("Дальше пути нет.\n");
        return 0;
    }
    if (!is_passable(map->cells[ny][nx])) {
        printf("Путь преграждает %s.\n", obstacle_name(map->cells[ny][nx]));
        return 0;
    }
    hero->x = nx;
    hero->y = ny;
    return 1;
}

/* Удаляет старую карту и создаёт следующий этаж; возвращает 0 при нехватке памяти */
static int descend(Map *map, Point *hero, int *depth)
{
    free_map(map);
    (*depth)++;
    if (!create_floor(map, hero)) {
        return 0;
    }
    printf("Вы спускаетесь по лестнице на глубину %d. Старый этаж стёрт из памяти.\n", *depth);
    return 1;
}

/* ---------- Приключение ---------- */

void run_dungeon_adventure(const char farmer_name[])
{
    Map map = { NULL, 0, 0 };
    Point hero;
    int depth = 1;
    int running = 1;
    char command;

    alloc_count = 0;
    free_count = 0;

    if (!create_floor(&map, &hero)) {
        printf("Ошибка: не хватило памяти для карты!\n");
        free_map(&map);
        return;
    }
    printf("%s спускается в подземелье. Вокруг густой туман - видно лишь на %d клетки.\n",
           farmer_name, FOG_RADIUS);

    while (running) {
        print_map(&map, hero, depth);
        if (!read_command(&command)) {
            break;
        }

        if (command == KEY_HOME) {
            if (map.cells[hero.y][hero.x] == CELL_STAIRS_UP) {
                printf("%s поднимается по лестнице и возвращается на ферму.\n", farmer_name);
                running = 0;
            } else {
                printf("Сбежать домой можно только с лестницы вверх (%c)!\n", CELL_STAIRS_UP);
            }
        } else if (try_move(&map, &hero, command) &&
                   map.cells[hero.y][hero.x] == CELL_STAIRS_DOWN) {
            if (!descend(&map, &hero, &depth)) {
                printf("Ошибка: не хватило памяти для нового этажа!\n");
                running = 0;
            }
        }
    }

    free_map(&map);
    printf("Достигнутая глубина: %d.\n", depth);
    print_memory_report();
}
