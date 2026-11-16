#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "utils.h"
#include "dungeon.h"

#ifdef _WIN32
#include <windows.h>
#endif

#define INVENTORY_SIZE 10
#define FARMER_NAME_LEN 33 /* 32 символа + '\0' */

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
#define MENU_ADVENTURE 10

/* ---------- Инвентарь ---------- */

/* Записывает в found_slots номера слотов с предметом item_id, возвращает их количество */
static int find_slots(const int inventory[], int item_id, int found_slots[])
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

/* Разворачивает инвентарь без дополнительных массивов */
static void reverse_inventory(int inventory[])
{
    int temp;
    int i;

    for (i = 0; i < INVENTORY_SIZE / 2; i++) {
        temp = inventory[i];
        inventory[i] = inventory[INVENTORY_SIZE - 1 - i];
        inventory[INVENTORY_SIZE - 1 - i] = temp;
    }
}

static void print_inventory(const int inventory[], char names[][MAX_NAME_LEN])
{
    int i;

    for (i = 0; i < INVENTORY_SIZE; i++) {
        printf("Слот %d: [%d] - %s\n", i, inventory[i], names[inventory[i]]);
    }
}

static void print_inventory_ids(const int inventory[])
{
    int i;

    for (i = 0; i < INVENTORY_SIZE; i++) {
        printf("%d ", inventory[i]);
    }
    printf("\n");
}

static void run_put_item(int inventory[])
{
    int slot;
    int item;

    printf("Введите индекс слота (от 0 до %d): ", INVENTORY_SIZE - 1);
    if (!read_int_in_range(0, INVENTORY_SIZE - 1, &slot)) {
        return;
    }
    printf("Введите ID предмета (от %d до %d): ", ITEM_EMPTY, MAX_ITEMS - 1);
    if (!read_int_in_range(ITEM_EMPTY, MAX_ITEMS - 1, &item)) {
        return;
    }
    inventory[slot] = item;
}

static void run_drop_item(int inventory[])
{
    int slot;

    printf("Введите индекс слота (от 0 до %d): ", INVENTORY_SIZE - 1);
    if (!read_int_in_range(0, INVENTORY_SIZE - 1, &slot)) {
        return;
    }
    inventory[slot] = ITEM_EMPTY;
}

static void run_invert(int inventory[])
{
    printf("Инвентарь до: ");
    print_inventory_ids(inventory);
    reverse_inventory(inventory);
    printf("Инвентарь после: ");
    print_inventory_ids(inventory);
}

/* Спрашивает название предмета и показывает, в каких слотах он лежит */
static void run_find_item(const int inventory[], char names[][MAX_NAME_LEN])
{
    char name[MAX_NAME_LEN];
    int found_slots[INVENTORY_SIZE];
    int item_id;
    int count;
    int i;

    printf("Введите название предмета: ");
    if (!read_line(name, MAX_NAME_LEN)) {
        return;
    }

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

/* ---------- Дневник ---------- */

/* Дописывает в diary.txt имя, время и инвентарь; возвращает 1 при успехе, 0 при ошибке файла */
static int write_diary(const char farmer_name[], const struct GameTime *now,
                       const int inventory[], char names[][MAX_NAME_LEN])
{
    FILE *file = fopen(DIARY_FILE, "a");
    int i;

    if (file == NULL) {
        return 0;
    }

    fprintf(file, "=== Дневник фермера %s ===\n", farmer_name);
    fprintf(file, "Время: День %d, %02d:00\n", now->day, now->hour);
    fprintf(file, "Инвентарь:\n");
    for (i = 0; i < INVENTORY_SIZE; i++) {
        fprintf(file, "  Слот %d: %s\n", i, names[inventory[i]]);
    }
    fprintf(file, "\n");

    fclose(file);
    return 1;
}

/* ---------- Время ---------- */

static void run_work(struct GameTime *now)
{
    int hours;

    printf("Сколько часов поработать? ");
    if (!read_int(&hours)) {
        return;
    }
    if (hours < 0) {
        printf("Часы не могут быть отрицательными.\n");
        return;
    }
    time_add_hours(now, hours);
    time_print(now);
}

/* ---------- Меню ---------- */

static void print_menu(const char farmer_name[])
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
    printf("[%d] Отправиться в приключение (подземелье)\n", MENU_ADVENTURE);
    printf("Выберите пункт: ");
}

/* ---------- Главная функция ---------- */

int main(void)
{
    struct GameTime now;
    int inventory[INVENTORY_SIZE] = {
        ITEM_WOOD, ITEM_STONE, ITEM_SEEDS, ITEM_WATERING_CAN, ITEM_HOE,
        ITEM_CARROT, ITEM_WHEAT, ITEM_EGG, ITEM_MILK, ITEM_EMPTY
    };
    char farmer_name[FARMER_NAME_LEN];
    char item_names[MAX_ITEMS][MAX_NAME_LEN];
    int choice;

#ifdef _WIN32
    /* русские буквы в консоли Windows: ввод и вывод в UTF-8 */
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    srand((unsigned int)time(NULL));
    time_reset(&now);

    if (!read_nonempty_line("Как вас зовут, фермер? ", farmer_name, FARMER_NAME_LEN)) {
        return 0;
    }
    printf("Добро пожаловать на ферму, %s!\n", farmer_name);

    if (!load_item_names(item_names)) {
        printf("Предупреждение: файл %s не найден, использованы названия по умолчанию.\n", ITEMS_FILE);
    }

    while (1) {
        print_menu(farmer_name);
        if (!read_int(&choice)) {
            return 0; /* ввод закончился */
        }

        switch (choice) {
        case MENU_EXIT:
            return 0;
        case MENU_CLOCK:
            time_print(&now);
            break;
        case MENU_WORK:
            run_work(&now);
            break;
        case MENU_SHOW_INVENTORY:
            print_inventory(inventory, item_names);
            break;
        case MENU_PUT_ITEM:
            run_put_item(inventory);
            break;
        case MENU_DROP_ITEM:
            run_drop_item(inventory);
            break;
        case MENU_INVERT:
            run_invert(inventory);
            break;
        case MENU_FIND_ITEM:
            run_find_item(inventory, item_names);
            break;
        case MENU_DIARY:
            if (write_diary(farmer_name, &now, inventory, item_names)) {
                printf("Запись добавлена в %s.\n", DIARY_FILE);
            } else {
                printf("Ошибка: не удалось открыть файл %s!\n", DIARY_FILE);
            }
            break;
        case MENU_VARIANT:
            run_encyclopedia_search();
            break;
        case MENU_ADVENTURE:
            run_dungeon_adventure(farmer_name);
            break;
        default:
            printf("Такого пункта меню нет.\n");
            break;
        }
    }
}
