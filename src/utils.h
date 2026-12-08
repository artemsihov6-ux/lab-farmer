#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>

/*
 * Модуль utils: ввод пользователя, строки, игровое время и работа с файлами.
 */

#define HOURS_IN_DAY 24
#define NIGHT_LIMIT_HOUR 2 /* в 02:00 фермер обязан лечь спать */
#define WAKE_HOUR 8        /* час, в который фермер просыпается */
#define START_DAY 1
#define START_HOUR WAKE_HOUR

#define MAX_ITEMS 10
#define MAX_NAME_LEN 32 /* 31 символ + '\0' */
#define ITEMS_FILE "items.txt"
#define DIARY_FILE "diary.txt"
#define INPUT_FILE "input.txt"
#define OUTPUT_FILE "output.txt"

#define PERCENT 100

/* Игровое время: номер дня и час (минут в игре нет) */
struct GameTime {
    int day;
    int hour;
};

/* ---------- Ввод ---------- */

/* Убирает из строки символы конца строки; возвращает 1, если '\n' был найден */
int cut_newline(char str[]);

/* 1 — строка прочитана, 0 — конец файла, -1 — строка повреждена или слишком длинная. */
int read_text_line(FILE *stream, char str[], size_t size);
int parse_int(const char line[], int *value);

/* Читает строку целиком (с пробелами); возвращает 0, если ввод закончился */
int read_line(char str[], int size);

/* Спрашивает строку, пока не будет введена непустая; возвращает 0, если ввод закончился */
int read_nonempty_line(const char prompt[], char str[], int size);

/* Читает целое число, при ошибке просит повторить; возвращает 0, если ввод закончился */
int read_int(int *value);

/* Читает целое число от min до max включительно; возвращает 0, если ввод закончился */
int read_int_in_range(int min, int max, int *value);

/* ---------- Случайные числа ---------- */

/* Случайное число от min до max включительно */
int random_range(int min, int max);

/* Возвращает 1 с вероятностью percent процентов */
int roll_chance(int percent);

/* ---------- Время ---------- */

void time_reset(struct GameTime *time);
void time_print(const struct GameTime *time);
void time_add_hours(struct GameTime *time, int hours);

/* Ночь (с 02:00 до подъёма): пора спать, ждать и гулять нельзя */
int time_is_night(const struct GameTime *time);

/* Сколько часов осталось до ближайших 02:00 ночи (0, если уже ночь) */
int time_hours_until_night(const struct GameTime *time);

/* Переводит часы на утро следующего дня */
void time_sleep_until_morning(struct GameTime *time);

/* ---------- Файлы ---------- */

/*
 * Загружает названия предметов из items.txt (строки вида "ID Название").
 * Возвращает 1, если файл найден, и 0, если его нет -
 * в этом случае каталог остаётся с названиями по умолчанию.
 */
int load_item_names(char names[][MAX_NAME_LEN]);

/* ID предмета с таким названием в каталоге или -1, если такого названия нет */
int find_item_id(char names[][MAX_NAME_LEN], const char name[]);

/* Лабораторная №3, вариант 3: поиск по «Энциклопедии фермера» */
void run_encyclopedia_search(void);

#endif /* UTILS_H */
