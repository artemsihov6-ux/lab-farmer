#ifndef ADVENTURE_H
#define ADVENTURE_H

/*
 * Модуль adventure: поход героя в подземелье.
 * Связывает персонажа (player) и карту (map).
 */

#include "player.h"

/* Запускает приключение и возвращает управление в меню, когда герой окажется дома */
void run_adventure(struct Player *player);

#endif /* ADVENTURE_H */
