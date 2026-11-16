#ifndef LANTERN_H
#define LANTERN_H

/*
 * Модуль lantern: лабораторная №5, вариант 7 - «Походный фонарь».
 * Фонарь вложен в структуру игрока, в походе сжигает масло и влияет на обзор.
 */

#define OIL_MAX 100
#define OIL_START 70
#define OIL_PRICE 1 /* золота за 1 ед. масла */

/* Расход масла за один шаг в каждом режиме */
#define OIL_COST_OFF 0
#define OIL_COST_ECONOMY 1
#define OIL_COST_NORMAL 2
#define OIL_COST_BRIGHT 3

/* Радиус видимости в подземелье в каждом режиме (клеток) */
#define VIEW_RADIUS_OFF 1
#define VIEW_RADIUS_ECONOMY 3
#define VIEW_RADIUS_NORMAL 4
#define VIEW_RADIUS_BRIGHT 5

#define BRIGHT_GOLD_BONUS 50 /* процентов золота сверху за этаж при ярком свете */

/* Во тьме (фонарь погашен) герой может удариться о камни */
#define DARK_HIT_CHANCE 20 /* вероятность на каждом шаге, процентов */
#define DARK_HIT_HP 5
#define DARK_HIT_STAMINA 2

/* Режимы горения фонаря */
enum LightMode {
    LIGHT_OFF = 0, /* Погашен */
    LIGHT_ECONOMY, /* Экономный */
    LIGHT_NORMAL,  /* Обычный */
    LIGHT_BRIGHT   /* Яркий */
};

struct Lantern {
    int oil; /* запас масла от 0 до OIL_MAX */
    enum LightMode mode;
};

/* Новый фонарь: стартовый запас масла, обычный режим */
void lantern_init(struct Lantern *lantern);

const char *lantern_mode_name(enum LightMode mode);
int lantern_oil_per_step(enum LightMode mode);
int lantern_view_radius(enum LightMode mode);

/* Видит ли герой тайники (только при ярком свете) */
int lantern_shows_caches(const struct Lantern *lantern);

/* Сжигает масло за один шаг; возвращает 1, если на этом шаге масло кончилось и фонарь погас */
int lantern_burn(struct Lantern *lantern);

/* Награда за этаж с учётом бонуса яркого режима */
int lantern_apply_gold_bonus(const struct Lantern *lantern, int gold);

/* Печатает одну строку: режим и запас масла */
void lantern_print_status(const struct Lantern *lantern);

/* Подменю выбора режима (вызывается во время приключения) */
void lantern_choose_mode(struct Lantern *lantern);

/* Покупка масла за золото героя (пункт главного меню) */
void lantern_buy_oil(struct Lantern *lantern, int *gold);

#endif /* LANTERN_H */
