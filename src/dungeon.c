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
