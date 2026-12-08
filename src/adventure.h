#ifndef ADVENTURE_H
#define ADVENTURE_H

/*
 * Модуль adventure: поход героя в подземелье.
 * Связывает персонажа (player) и карту (map).
 */

#include "player.h"
#include "utils.h"

#define STEP_STAMINA_COST 1  /* выносливость за один успешный шаг */
#define FLOOR_STAMINA_COST 5 /* выносливость за переход на новый этаж */
#define FLOOR_TIME_COST 1    /* часов уходит на переход на новый этаж */
#define GOLD_BASE_REWARD 20  /* награда за этаж = GOLD_BASE_REWARD * номер этажа */
#define EVACUATION_GOLD_DIVIDER 2 /* спасатели забирают половину золота */
#define CACHE_GOLD_MIN 10 /* золото в тайнике (вариант 7) */
#define CACHE_GOLD_MAX 30

/*
 * Запускает приключение и возвращает управление в меню, когда герой окажется дома.
 * В поход не пускают без персонажа, с нулевой выносливостью или здоровьем и ночью (с 02:00).
 */
void run_adventure(struct Player *player, struct GameTime *now, char names[][MAX_NAME_LEN]);

#endif /* ADVENTURE_H */
