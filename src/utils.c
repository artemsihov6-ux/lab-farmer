#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>

#include "utils.h"

#define NUMBER_LINE_LEN 32
#define NUMBER_BASE 10

#define LINE_LEN 256
#define HIGHLIGHT_LEN (LINE_LEN * 3 + 1) /* запас на скобки вокруг каждого вхождения */
#define BRACKETS_AND_END 3               /* '[' + ']' + '\0' */
#define SEARCH_WORD_LEN 32
#define UTF8_CYRILLIC_BYTES 2      /* одна русская буква в UTF-8 занимает 2 байта */
#define ITEM_LINE_FORMAT "%d %31s" /* 31 = MAX_NAME_LEN - 1 */
#define ITEM_LINE_FIELDS 2           /* в строке каталога два поля: ID и название */

/* ---------- Ввод ---------- */

int cut_newline(char str[])
{
    int len = (int)strlen(str);
    int found = 0;

    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r')) {
        if (str[len - 1] == '\n') {
            found = 1;
        }
        str[len - 1] = '\0';
        len--;
    }
    return found;
}

int read_line(char str[], int size)
{
    int c;

    fflush(stdout); /* приглашение к вводу должно появиться на экране до чтения */
    if (fgets(str, size, stdin) == NULL) {
        str[0] = '\0';
        return 0;
    }
    if (!cut_newline(str)) {
        /* строка длиннее буфера: выбрасываем остаток */
        while ((c = getchar()) != '\n' && c != EOF) {
        }
    }
    return 1;
}

/* Строка пустая или состоит из одних пробелов */
static int is_blank(const char str[])
{
    int i;

    for (i = 0; str[i] != '\0'; i++) {
        if (!isspace((unsigned char)str[i])) {
            return 0;
        }
    }
    return 1;
}

int read_nonempty_line(const char prompt[], char str[], int size)
{
    while (1) {
        printf("%s", prompt);
        if (!read_line(str, size)) {
            return 0;
        }
        if (!is_blank(str)) {
            return 1;
        }
        printf("Строка не может быть пустой.\n");
    }
}

/* Превращает строку в целое число; возвращает 0, если в строке не число или есть мусор */
static int parse_int(const char line[], int *value)
{
    char *end;
    long number;

    errno = 0;
    /* strtol читает число с начала строки. end указывает, где чтение остановилось. */
    number = strtol(line, &end, NUMBER_BASE);
    if (end == line || errno == ERANGE || number < INT_MIN || number > INT_MAX) {
        return 0;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    if (*end != '\0') {
        return 0; /* после числа остались лишние символы, например "12abc" */
    }
    /* Записываем число в переменную, адрес которой передали в функцию. */
    *value = (int)number;
    return 1;
}

int read_int(int *value)
{
    char line[NUMBER_LINE_LEN];

    while (1) {
        if (!read_line(line, NUMBER_LINE_LEN)) {
            return 0;
        }
        if (parse_int(line, value)) {
            return 1;
        }
        printf("Ошибка! Введите целое число: ");
    }
}

int read_int_in_range(int min, int max, int *value)
{
    while (1) {
        if (!read_int(value)) {
            return 0;
        }
        if (*value >= min && *value <= max) {
            return 1;
        }
        printf("Ошибка! Введите число от %d до %d: ", min, max);
    }
}

/* ---------- Случайные числа ---------- */

int random_range(int min, int max)
{
    return min + rand() % (max - min + 1);
}

int roll_chance(int percent)
{
    return rand() % PERCENT < percent;
}

/* ---------- Время ---------- */

void time_reset(struct GameTime *time)
{
    time->day = START_DAY;
    time->hour = START_HOUR;
}

void time_print(const struct GameTime *time)
{
    printf("Текущее время: День %d, %02d:00\n", time->day, time->hour);
}

void time_add_hours(struct GameTime *time, int hours)
{
    int total_hours = time->hour + hours;

    time->day += total_hours / HOURS_IN_DAY;
    time->hour = total_hours % HOURS_IN_DAY;
}

int time_is_night(const struct GameTime *time)
{
    return time->hour >= NIGHT_LIMIT_HOUR && time->hour < WAKE_HOUR;
}

int time_hours_until_night(const struct GameTime *time)
{
    if (time_is_night(time)) {
        return 0;
    }
    if (time->hour < NIGHT_LIMIT_HOUR) {
        return NIGHT_LIMIT_HOUR - time->hour; /* уже после полуночи */
    }
    return HOURS_IN_DAY - time->hour + NIGHT_LIMIT_HOUR;
}

void time_sleep_until_morning(struct GameTime *time)
{
    /* после полуночи номер дня уже сменился, второй раз его прибавлять не нужно */
    if (time->hour >= WAKE_HOUR) {
        time->day++;
    }
    time->hour = WAKE_HOUR;
}

/* ---------- Каталог предметов ---------- */

/* Заполняет каталог названиями по умолчанию */
static void set_default_names(char names[][MAX_NAME_LEN])
{
    const char *defaults[MAX_ITEMS] = {
        "Пусто", "Дерево", "Камень", "Семена", "Лейка",
        "Мотыга", "Морковь", "Пшеница", "Яйцо", "Молоко"
    };
    int i;

    for (i = 0; i < MAX_ITEMS; i++) {
        strcpy(names[i], defaults[i]);
    }
}

int load_item_names(char names[][MAX_NAME_LEN])
{
    FILE *file = fopen(ITEMS_FILE, "r");
    char name[MAX_NAME_LEN];
    int id;

    set_default_names(names);
    if (file == NULL) {
        return 0;
    }

    while (fscanf(file, ITEM_LINE_FORMAT, &id, name) == ITEM_LINE_FIELDS) {
        if (id >= 0 && id < MAX_ITEMS) {
            strcpy(names[id], name);
        }
    }
    fclose(file);
    return 1;
}

int find_item_id(char names[][MAX_NAME_LEN], const char name[])
{
    int i;

    for (i = 0; i < MAX_ITEMS; i++) {
        if (strcmp(names[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

/* ---------- Энциклопедия фермера ---------- */

/*
 * Записывает в result слово с первой буквой другого регистра:
 * "полив" -> "Полив", "Полив" -> "полив". Работает для латиницы и русских букв (UTF-8).
 */
static void swap_first_letter_case(const char word[], char result[])
{
    const char lower[] = "абвгдеёжзийклмнопрстуфхцчшщъыьэюя";
    const char upper[] = "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ";
    int letters_count = (int)strlen(lower) / UTF8_CYRILLIC_BYTES;
    int offset;
    int i;

    strcpy(result, word);

    if (islower((unsigned char)word[0])) {
        result[0] = (char)toupper((unsigned char)word[0]);
        return;
    }
    if (isupper((unsigned char)word[0])) {
        result[0] = (char)tolower((unsigned char)word[0]);
        return;
    }

    for (i = 0; i < letters_count; i++) {
        offset = i * UTF8_CYRILLIC_BYTES;
        if (strncmp(word, &lower[offset], UTF8_CYRILLIC_BYTES) == 0) {
            memcpy(result, &upper[offset], UTF8_CYRILLIC_BYTES);
            return;
        }
        if (strncmp(word, &upper[offset], UTF8_CYRILLIC_BYTES) == 0) {
            memcpy(result, &lower[offset], UTF8_CYRILLIC_BYTES);
            return;
        }
    }
}

/*
 * Копирует line в result, заключая каждое найденное слово в квадратные скобки.
 * Ищет слово word и его вариант word_alt (другой регистр первой буквы).
 * Возвращает количество найденных вхождений.
 */
static int highlight_word(const char line[], const char word[], const char word_alt[],
                          char result[], int result_size)
{
    int word_len = (int)strlen(word);
    int pos = 0;
    int out = 0;
    int count = 0;
    int k;

    while (line[pos] != '\0' && out + word_len + BRACKETS_AND_END <= result_size) {
        if (strncmp(&line[pos], word, word_len) == 0 ||
            strncmp(&line[pos], word_alt, word_len) == 0) {
            result[out++] = '[';
            for (k = 0; k < word_len; k++) {
                result[out++] = line[pos + k];
            }
            result[out++] = ']';
            pos += word_len;
            count++;
        } else {
            result[out++] = line[pos++];
        }
    }
    result[out] = '\0';
    return count;
}

/* Читает одну статью из файла; возвращает 0, когда статьи закончились */
static int read_article(FILE *input, char line[])
{
    int c;

    if (fgets(line, LINE_LEN, input) == NULL) {
        return 0;
    }
    if (!cut_newline(line) && !feof(input)) {
        /* статья длиннее буфера: пропускаем остаток строки */
        while ((c = fgetc(input)) != '\n' && c != EOF) {
        }
    }
    return 1;
}

/* Ищет слово во всех статьях, печатает найденное на экран и в файл; возвращает число статей */
static int search_articles(FILE *input, FILE *output, const char word[])
{
    char word_alt[SEARCH_WORD_LEN];
    char line[LINE_LEN];
    char marked[HIGHLIGHT_LEN];
    int line_number = 0;
    int found = 0;

    swap_first_letter_case(word, word_alt);
    while (read_article(input, line)) {
        line_number++;
        if (highlight_word(line, word, word_alt, marked, HIGHLIGHT_LEN) > 0) {
            printf("%d. %s\n", line_number, marked);
            fprintf(output, "%d. %s\n", line_number, marked);
            found++;
        }
    }
    return found;
}

/*
 * Читает статьи из input.txt, находит строки с поисковым словом (без учёта регистра
 * первой буквы), выделяет слово квадратными скобками и выводит результат
 * с номерами статей на экран и в output.txt.
 */
void run_encyclopedia_search(void)
{
    char word[SEARCH_WORD_LEN];
    FILE *input;
    FILE *output;
    int found;

    input = fopen(INPUT_FILE, "r");
    if (input == NULL) {
        printf("Ошибка: не удалось открыть файл %s!\n", INPUT_FILE);
        return;
    }
    if (!read_nonempty_line("Введите поисковое слово: ", word, SEARCH_WORD_LEN)) {
        fclose(input);
        return;
    }
    output = fopen(OUTPUT_FILE, "w");
    if (output == NULL) {
        printf("Ошибка: не удалось создать файл %s!\n", OUTPUT_FILE);
        fclose(input);
        return;
    }

    found = search_articles(input, output, word);
    if (found == 0) {
        printf("Статей со словом \"%s\" не найдено.\n", word);
        fprintf(output, "Статей со словом \"%s\" не найдено.\n", word);
    } else {
        printf("Найдено статей: %d. Результат записан в %s.\n", found, OUTPUT_FILE);
    }

    fclose(input);
    fclose(output);
}
