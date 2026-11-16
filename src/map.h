#ifndef MAP_H
#define MAP_H

/*
 * Модуль map: структура карты подземелья, генерация этажей,
 * перемещение по карте и вывод с «туманом войны» (лабораторная №4, вариант 2).
 */

#define MAP_MIN_SIZE 5
#define MAP_MAX_SIZE 30
#define FOG_RADIUS 4 /* радиус видимости вокруг героя (вариант 2: от 3 до 5) */

/* Типы клеток карты; значение - символ, которым клетка рисуется на экране */
enum CellType {
    CELL_WALL = '#',
    CELL_FLOOR = '.',
    CELL_ROCK = 'R',
    CELL_STALAGMITE = 'T',
    CELL_STAIRS_DOWN = 'D',
    CELL_STAIRS_UP = 'U',
    CELL_HERO = '@',
    CELL_FOG = '?'
};

/* Направления движения */
enum Direction {
    DIR_NONE = 0,
    DIR_UP,
    DIR_DOWN,
    DIR_LEFT,
    DIR_RIGHT
};

struct Map {
    char **cells; /* cells[y][x] - двумерный динамический массив клеток */
    int width;
    int height;
    int floor; /* номер текущего этажа; пройдено этажей: floor - 1 */
};

/* Выделяет память под структуру карты (без клеток); NULL, если памяти нет */
struct Map *map_create(void);

/*
 * Удаляет клетки старого этажа и генерирует следующий; записывает в hero_x, hero_y
 * стартовую клетку героя. Возвращает 0 при нехватке памяти.
 */
int map_next_floor(struct Map *map, int *hero_x, int *hero_y);

/* Освобождает клетки и саму структуру, печатает адреса и обнуляет указатель */
void map_destroy(struct Map **map);

/* Символ клетки с координатами x, y */
char map_cell(const struct Map *map, int x, int y);

/* Пытается сдвинуть точку (x, y) в направлении direction; возвращает 1, если шаг сделан */
int map_try_move(const struct Map *map, int *x, int *y, enum Direction direction);

/* Рисует карту: герой видит клетки только в радиусе view_radius */
void map_print(const struct Map *map, int hero_x, int hero_y, int view_radius);

#endif /* MAP_H */
