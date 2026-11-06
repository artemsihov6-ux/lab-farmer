#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define START_DAY 1
#define START_HOUR 8
#define HOURS_IN_DAY 24
#define INVENTORY_SIZE 10
#define FARMER_NAME_LEN 33 /* 32 символа + '\0' */

#define MAX_ITEMS 10
#define MAX_NAME_LEN 32 /* 31 символ + '\0' */
#define ITEMS_FILE "items.txt"
#define DIARY_FILE "diary.txt"
#define INPUT_FILE "input.txt"
#define OUTPUT_FILE "output.txt"

#define LINE_LEN 256
#define HIGHLIGHT_LEN (LINE_LEN * 3 + 1) /* запас на скобки вокруг каждого вхождения */
#define SEARCH_WORD_LEN 32
#define UTF8_CYRILLIC_BYTES 2 /* одна русская буква в UTF-8 занимает 2 байта */
#define ITEM_LINE_FORMAT "%d %31s" /* 31 = MAX_NAME_LEN - 1 */

#define ITEM_EMPTY 0
#define ITEM_WOOD 1
#define ITEM_STONE 2
#define ITEM_SEEDS 3
#define ITEM_WATERING_CAN 4
#define ITEM_HOE 5
#define ITEM_CARROT 6
#define ITEM_WHEAT 7
#define ITEM_EGG 8
#define ITEM_MILK 9

#define MENU_EXIT 0
#define MENU_CLOCK 1
#define MENU_WORK 2
#define MENU_SHOW_INVENTORY 3
#define MENU_PUT_ITEM 4
#define MENU_DROP_ITEM 5
#define MENU_INVERT 6
#define MENU_FIND_ITEM 7
#define MENU_DIARY 8
#define MENU_VARIANT 9

/* ---------- Ввод ---------- */

/* Читает целое число; при вводе букв просит повторить */
int read_int(void)
{
    int value;
    int c;

    while (scanf("%d", &value) != 1) {
        if (feof(stdin)) {
            exit(0);
        }
        printf("Ошибка! Введите целое число: ");
        while ((c = getchar()) != '\n' && c != EOF) {
        }
    }
    /* убираем из буфера всё, что осталось в строке после числа */
    while ((c = getchar()) != '\n' && c != EOF) {
    }
    return value;
}

int ask_work_hours(void)
{
    printf("Сколько часов поработать? ");
    return read_int();
}

int ask_slot(void)
{
    printf("Введите индекс слота (от 0 до %d): ", INVENTORY_SIZE - 1);
    return read_int();
}

int ask_item_id(void)
{
    printf("Введите ID предмета (от %d до %d): ", ITEM_EMPTY, MAX_ITEMS - 1);
    return read_int();
}

/* Убирает из строки символы конца строки; возвращает 1, если '\n' был найден */
int cut_newline(char str[])
{
    int len = strlen(str);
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

/* Читает строку целиком (с пробелами), не более size - 1 символа */
void read_line(char str[], int size)
{
    int c;

    if (fgets(str, size, stdin) == NULL) {
        exit(0);
    }
    if (!cut_newline(str)) {
        /* строка длиннее буфера: выбрасываем остаток */
        while ((c = getchar()) != '\n' && c != EOF) {
        }
    }
}

/* Спрашивает имя, пока не будет введено непустое */
void ask_farmer_name(char name[])
{
    while (1) {
        printf("Как вас зовут, фермер? ");
        read_line(name, FARMER_NAME_LEN);
        if (strlen(name) > 0) {
            return;
        }
        printf("Имя не может быть пустым.\n");
    }
}

/* Спрашивает поисковое слово, пока не будет введено непустое */
void ask_search_word(char word[])
{
    while (1) {
        printf("Введите поисковое слово: ");
        read_line(word, SEARCH_WORD_LEN);
        if (strlen(word) > 0) {
            return;
        }
        printf("Слово не может быть пустым.\n");
    }
}

/* ---------- Обработка данных ---------- */

/* Номер дня после того, как прошло hours_to_add часов */
int calc_new_day(int day, int hour, int hours_to_add)
{
    int day_shift = hours_to_add / HOURS_IN_DAY;

    if (hour + hours_to_add % HOURS_IN_DAY >= HOURS_IN_DAY) {
        day_shift++;
    }
    return day + day_shift;
}

/* Час после того, как прошло hours_to_add часов */
int calc_new_hour(int hour, int hours_to_add)
{
    return (hour + hours_to_add % HOURS_IN_DAY) % HOURS_IN_DAY;
}

int is_valid_slot(int slot)
{
    return slot >= 0 && slot < INVENTORY_SIZE;
}

int is_valid_item(int item)
{
    return item >= ITEM_EMPTY && item < MAX_ITEMS;
}

/* Заполняет каталог названиями по умолчанию */
void set_default_names(char names[][MAX_NAME_LEN])
{
    const char defaults[MAX_ITEMS][MAX_NAME_LEN] = {
        "Пусто", "Дерево", "Камень", "Семена", "Лейка",
        "Мотыга", "Морковь", "Пшеница", "Яйцо", "Молоко"
    };
    int i;

    for (i = 0; i < MAX_ITEMS; i++) {
        strcpy(names[i], defaults[i]);
    }
}

/*
 * Загружает названия предметов из items.txt (строки вида "ID Название").
 * Возвращает 1, если файл найден, и 0, если его нет -
 * в этом случае каталог остаётся с названиями по умолчанию.
 */
int load_item_names(char names[][MAX_NAME_LEN])
{
    FILE *file = fopen(ITEMS_FILE, "r");
    char name[MAX_NAME_LEN];
    int id;

    set_default_names(names);
    if (file == NULL) {
        return 0;
    }

    while (fscanf(file, ITEM_LINE_FORMAT, &id, name) == 2) {
        if (id >= 0 && id < MAX_ITEMS) {
            strcpy(names[id], name);
        }
    }
    fclose(file);
    return 1;
}

/* ID предмета с таким названием в каталоге или -1, если такого названия нет */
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

/* Записывает в found_slots номера слотов с предметом item_id, возвращает их количество */
int find_slots(const int inventory[], int item_id, int found_slots[])
{
    int count = 0;
    int i;

    for (i = 0; i < INVENTORY_SIZE; i++) {
        if (inventory[i] == item_id) {
            found_slots[count] = i;
            count++;
        }
    }
    return count;
}

/* Дописывает в diary.txt имя, время и инвентарь; возвращает 1 при успехе, 0 при ошибке файла */
int write_diary(const char farmer_name[], int day, int hour,
                const int inventory[], char names[][MAX_NAME_LEN])
{
    FILE *file = fopen(DIARY_FILE, "a");
    int i;

    if (file == NULL) {
        return 0;
    }

    fprintf(file, "=== Дневник фермера %s ===\n", farmer_name);
    fprintf(file, "Время: День %d, %02d:00\n", day, hour);
    fprintf(file, "Инвентарь:\n");
    for (i = 0; i < INVENTORY_SIZE; i++) {
        fprintf(file, "  Слот %d: %s\n", i, names[inventory[i]]);
    }
    fprintf(file, "\n");

    fclose(file);
    return 1;
}

/*
 * Записывает в result слово с первой буквой другого регистра:
 * "полив" -> "Полив", "Полив" -> "полив". Работает для латиницы и русских букв (UTF-8).
 */
void swap_first_letter_case(const char word[], char result[])
{
    const char lower[] = "абвгдеёжзийклмнопрстуфхцчшщъыьэюя";
    const char upper[] = "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ";
    int letters_count = strlen(lower) / UTF8_CYRILLIC_BYTES;
    int offset;
    int i;

    strcpy(result, word);

    if (islower((unsigned char)word[0])) {
        result[0] = toupper((unsigned char)word[0]);
        return;
    }
    if (isupper((unsigned char)word[0])) {
        result[0] = tolower((unsigned char)word[0]);
        return;
    }

    for (i = 0; i < letters_count; i++) {
        offset = i * UTF8_CYRILLIC_BYTES;
        if (strncmp(word, &lower[offset], UTF8_CYRILLIC_BYTES) == 0) {
            strncpy(result, &upper[offset], UTF8_CYRILLIC_BYTES);
            return;
        }
        if (strncmp(word, &upper[offset], UTF8_CYRILLIC_BYTES) == 0) {
            strncpy(result, &lower[offset], UTF8_CYRILLIC_BYTES);
            return;
        }
    }
}

/*
 * Копирует line в result, заключая каждое найденное слово в квадратные скобки.
 * Ищет слово word и его вариант word_alt (другой регистр первой буквы).
 * Возвращает количество найденных вхождений.
 */
int highlight_word(const char line[], const char word[], const char word_alt[],
                   char result[], int result_size)
{
    int word_len = strlen(word);
    int pos = 0;
    int out = 0;
    int count = 0;
    int k;

    while (line[pos] != '\0' && out + word_len + 3 <= result_size) {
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

/* Разворачивает инвентарь без дополнительных массивов */
void reverse_inventory(int inventory[])
{
    int temp;
    int i;

    for (i = 0; i < INVENTORY_SIZE / 2; i++) {
        temp = inventory[i];
        inventory[i] = inventory[INVENTORY_SIZE - 1 - i];
        inventory[INVENTORY_SIZE - 1 - i] = temp;
    }
}

/* ---------- Вывод ---------- */

void print_menu(const char farmer_name[])
{
    printf("\n===== Ферма: %s =====\n", farmer_name);
    printf("[%d] Выход\n", MENU_EXIT);
    printf("[%d] Посмотреть на часы\n", MENU_CLOCK);
    printf("[%d] Промотать время (Поработать)\n", MENU_WORK);
    printf("[%d] Посмотреть инвентарь\n", MENU_SHOW_INVENTORY);
    printf("[%d] Положить предмет в слот\n", MENU_PUT_ITEM);
    printf("[%d] Выбросить предмет\n", MENU_DROP_ITEM);
    printf("[%d] Инверсия карманов\n", MENU_INVERT);
    printf("[%d] Поиск предмета в рюкзаке по названию\n", MENU_FIND_ITEM);
    printf("[%d] Записать состояние в дневник фермера\n", MENU_DIARY);
    printf("[%d] Поиск по Энциклопедии фермера\n", MENU_VARIANT);
    printf("Выберите пункт: ");
}

void print_clock(int day, int hour)
{
    printf("Текущее время: День %d, %02d:00\n", day, hour);
}

void print_inventory(const int inventory[], char names[][MAX_NAME_LEN])
{
    int i;

    for (i = 0; i < INVENTORY_SIZE; i++) {
        printf("Слот %d: [%d] - %s\n", i, inventory[i], names[inventory[i]]);
    }
}

/* Спрашивает название предмета и показывает, в каких слотах он лежит */
void run_find_item(const int inventory[], char names[][MAX_NAME_LEN])
{
    char name[MAX_NAME_LEN];
    int found_slots[INVENTORY_SIZE];
    int item_id;
    int count;
    int i;

    printf("Введите название предмета: ");
    read_line(name, MAX_NAME_LEN);

    item_id = find_item_id(names, name);
    if (item_id < 0) {
        printf("В каталоге нет предмета \"%s\".\n", name);
        return;
    }

    count = find_slots(inventory, item_id, found_slots);
    if (count == 0) {
        printf("Предмета \"%s\" нет в рюкзаке.\n", name);
        return;
    }

    printf("Предмет \"%s\" лежит в слотах:", name);
    for (i = 0; i < count; i++) {
        printf(" %d", found_slots[i]);
    }
    printf("\n");
}

/*
 * Вариант 3: поиск по «Энциклопедии фермера».
 * Читает статьи из input.txt, находит строки с поисковым словом (без учёта регистра
 * первой буквы), выделяет слово квадратными скобками и выводит результат
 * с номерами статей на экран и в output.txt.
 */
void run_encyclopedia_search(void)
{
    char word[SEARCH_WORD_LEN];
    char word_alt[SEARCH_WORD_LEN];
    char line[LINE_LEN];
    char marked[HIGHLIGHT_LEN];
    FILE *input;
    FILE *output;
    int line_number = 0;
    int found = 0;
    int c;

    input = fopen(INPUT_FILE, "r");
    if (input == NULL) {
        printf("Ошибка: не удалось открыть файл %s!\n", INPUT_FILE);
        return;
    }
    output = fopen(OUTPUT_FILE, "w");
    if (output == NULL) {
        printf("Ошибка: не удалось создать файл %s!\n", OUTPUT_FILE);
        fclose(input);
        return;
    }

    ask_search_word(word);
    swap_first_letter_case(word, word_alt);

    while (fgets(line, LINE_LEN, input) != NULL) {
        if (!cut_newline(line) && !feof(input)) {
            /* статья длиннее буфера: пропускаем остаток строки */
            while ((c = fgetc(input)) != '\n' && c != EOF) {
            }
        }
        line_number++;

        if (highlight_word(line, word, word_alt, marked, HIGHLIGHT_LEN) > 0) {
            printf("%d. %s\n", line_number, marked);
            fprintf(output, "%d. %s\n", line_number, marked);
            found++;
        }
    }

    if (found == 0) {
        printf("Статей со словом \"%s\" не найдено.\n", word);
        fprintf(output, "Статей со словом \"%s\" не найдено.\n", word);
    } else {
        printf("Найдено статей: %d. Результат записан в %s.\n", found, OUTPUT_FILE);
    }

    fclose(input);
    fclose(output);
}

void print_inventory_ids(const int inventory[])
{
    int i;

    for (i = 0; i < INVENTORY_SIZE; i++) {
        printf("%d ", inventory[i]);
    }
    printf("\n");
}

/* ---------- Главная функция ---------- */

int main(void)
{
    int current_day = START_DAY;
    int current_hour = START_HOUR;
    int inventory[INVENTORY_SIZE] = {
        ITEM_WOOD, ITEM_STONE, ITEM_SEEDS, ITEM_WATERING_CAN, ITEM_HOE,
        ITEM_CARROT, ITEM_WHEAT, ITEM_EGG, ITEM_MILK, ITEM_EMPTY
    };
    char farmer_name[FARMER_NAME_LEN];
    char item_names[MAX_ITEMS][MAX_NAME_LEN];
    int choice;
    int hours;
    int slot;
    int item;

#ifdef _WIN32
    /* русские буквы в консоли Windows: ввод и вывод в UTF-8 */
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif

    ask_farmer_name(farmer_name);
    printf("Добро пожаловать на ферму, %s!\n", farmer_name);

    if (!load_item_names(item_names)) {
        printf("Предупреждение: файл %s не найден, использованы названия по умолчанию.\n", ITEMS_FILE);
    }

    while (1) {
        print_menu(farmer_name);
        choice = read_int();

        switch (choice) {
        case MENU_EXIT:
            return 0;
        case MENU_CLOCK:
            print_clock(current_day, current_hour);
            break;
        case MENU_WORK:
            hours = ask_work_hours();
            if (hours < 0) {
                printf("Часы не могут быть отрицательными.\n");
                break;
            }
            current_day = calc_new_day(current_day, current_hour, hours);
            current_hour = calc_new_hour(current_hour, hours);
            print_clock(current_day, current_hour);
            break;
        case MENU_SHOW_INVENTORY:
            print_inventory(inventory, item_names);
            break;
        case MENU_PUT_ITEM:
            slot = ask_slot();
            if (!is_valid_slot(slot)) {
                printf("Такого слота нет.\n");
                break;
            }
            item = ask_item_id();
            if (!is_valid_item(item)) {
                printf("Такого предмета нет.\n");
                break;
            }
            inventory[slot] = item;
            break;
        case MENU_DROP_ITEM:
            slot = ask_slot();
            if (!is_valid_slot(slot)) {
                printf("Такого слота нет.\n");
                break;
            }
            inventory[slot] = ITEM_EMPTY;
            break;
        case MENU_INVERT:
            printf("Инвентарь до: ");
            print_inventory_ids(inventory);
            reverse_inventory(inventory);
            printf("Инвентарь после: ");
            print_inventory_ids(inventory);
            break;
        case MENU_FIND_ITEM:
            run_find_item(inventory, item_names);
            break;
        case MENU_DIARY:
            if (write_diary(farmer_name, current_day, current_hour, inventory, item_names)) {
                printf("Запись добавлена в %s.\n", DIARY_FILE);
            } else {
                printf("Ошибка: не удалось открыть файл %s!\n", DIARY_FILE);
            }
            break;
        case MENU_VARIANT:
            run_encyclopedia_search();
            break;
        default:
            printf("Такого пункта меню нет.\n");
            break;
        }
    }
}
