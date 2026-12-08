#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#include "player.h"

/* ---------- Жизненный цикл ---------- */

/* Кладёт в рюкзак стартовый набор предметов */
static void fill_start_inventory(int inventory[])
{
    const int start_items[INVENTORY_SIZE] = {
        ITEM_WOOD, ITEM_STONE, ITEM_SEEDS, ITEM_WATERING_CAN, ITEM_HOE,
        ITEM_CARROT, ITEM_WHEAT, ITEM_EGG, ITEM_MILK, ITEM_EMPTY
    };
    int i;

    for (i = 0; i < INVENTORY_SIZE; i++) {
        inventory[i] = start_items[i];
    }
}

int player_name_valid(const char name[])
{
    size_t length = strlen(name);
    int has_text = 0;

    if (length == 0 || length >= PLAYER_NAME_LEN) {
        return 0;
    }
    /* Имя может быть русским. Проверяем целые символы UTF-8 и управляющие коды. */
    for (size_t i = 0; i < length;) {
        unsigned char first = (unsigned char)name[i++];
        if (first < 0x80) {
            if (first < ' ' || first == 0x7f) {
                return 0;
            }
            has_text |= first != ' ';
            continue;
        }
        size_t extra = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        if (first < 0xc2 || first > 0xf4 || extra > length - i) {
            return 0;
        }
        unsigned char next = (unsigned char)name[i];
        if ((first == 0xc2 && next < 0xa0) || (first == 0xe0 && next < 0xa0) ||
            (first == 0xed && next >= 0xa0) || (first == 0xf0 && next < 0x90) ||
            (first == 0xf4 && next > 0x8f)) {
            return 0;
        }
        for (size_t j = 0; j < extra; j++) {
            if (((unsigned char)name[i++] & 0xc0) != 0x80) {
                return 0;
            }
        }
        if (first != 0xc2 || next != 0xa0) {
            has_text = 1;
        }
    }
    return has_text;
}

struct Player *player_create(const char name[])
{
    /* malloc выделяет место под одного героя и возвращает адрес этого места. */
    struct Player *player = (struct Player *)malloc(sizeof(struct Player));

    if (player == NULL) {
        return NULL;
    }

    strncpy(player->name, name, PLAYER_NAME_LEN - 1);
    player->name[PLAYER_NAME_LEN - 1] = '\0';
    player->max_hp = START_HP;
    player->hp = player->max_hp;
    player->max_stamina = START_STAMINA;
    player->stamina = player->max_stamina;
    player->gold = START_GOLD;
    player->attack = START_ATTACK;
    player->defense = START_DEFENSE;
    player->x = 0;
    player->y = 0;
    player->stats = (struct Stats){ .fastest_floor_seconds = NO_FLOOR_RECORD };
    player->session_started = time(NULL);
    fill_start_inventory(player->inventory);
    /* Стрелка открывает поле по адресу героя. & берёт адрес фонаря внутри него. */
    lantern_init(&player->lantern);

    printf("Память под структуру персонажа выделена по адресу %p\n", (void *)player);
    return player;
}

void player_destroy(struct Player **player)
{
    if (*player == NULL) {
        return;
    }
    printf("Итоги персонажа %s\n", (*player)->name);
    stats_print(&(*player)->stats, (*player)->session_started);
    printf("Память структуры по адресу %p освобождена\n", (void *)*player);
    free(*player);
    /* Обнуляем указатель у вызывающего кода: после free героя по старому адресу уже нет. */
    *player = NULL;
}

/* ---------- Характеристики ---------- */

/* Нулевой ID означает свободный карман. */
int player_add_item(struct Player *player, int item_id)
{
    for (int i = 0; i < INVENTORY_SIZE; i++) {
        if (player->inventory[i] == ITEM_EMPTY) {
            player->inventory[i] = item_id;
            return 1;
        }
    }
    return 0;
}

void player_rest(struct Player *player)
{
    player->hp = player->max_hp;
    player->stamina = player->max_stamina;
}

void player_spend_stamina(struct Player *player, int amount)
{
    player->stamina -= amount;
    if (player->stamina < 0) {
        player->stamina = 0;
    }
}

void player_take_damage(struct Player *player, int amount)
{
    int lost = amount < player->hp ? amount : player->hp;
    player->hp -= lost;
    stats_record_max(&player->stats.max_hit_taken, lost);
}

int player_earn_gold(struct Player *player, int amount)
{
    /* Загруженный баланс может уже быть близок к пределу int. */
    int available = INT_MAX - player->gold;
    int earned = amount < available ? amount : available;
    player->gold += earned;
    return earned;
}

/* ---------- Вывод ---------- */

static void print_inventory(const struct Player *player, char names[][MAX_NAME_LEN])
{
    int i;

    for (i = 0; i < INVENTORY_SIZE; i++) {
        printf("  Слот %d: [%d] - %s\n", i, player->inventory[i], names[player->inventory[i]]);
    }
}

static void print_inventory_ids(const struct Player *player)
{
    int i;

    for (i = 0; i < INVENTORY_SIZE; i++) {
        printf("%d ", player->inventory[i]);
    }
    printf("\n");
}

void player_print_card(const struct Player *player, const struct GameTime *now,
                       char names[][MAX_NAME_LEN])
{
    printf("\n===== Карточка персонажа =====\n");
    printf("Имя:          %s\n", player->name);
    printf("Здоровье:     %d/%d\n", player->hp, player->max_hp);
    printf("Выносливость: %d/%d\n", player->stamina, player->max_stamina);
    printf("Золото:       %d\n", player->gold);
    printf("Атака: %d | Защита: %d\n", player->attack, player->defense);
    lantern_print_status(&player->lantern);
    time_print(now);
    printf("Инвентарь:\n");
    print_inventory(player, names);
}

/* ---------- Инвентарь ---------- */

/* Спрашивает номер слота; возвращает 0, если ввод закончился */
static int ask_slot(int *slot)
{
    printf("Введите индекс слота (от 0 до %d): ", INVENTORY_SIZE - 1);
    return read_int_in_range(0, INVENTORY_SIZE - 1, slot);
}

void player_put_item(struct Player *player)
{
    int slot;
    int item;

    if (!ask_slot(&slot)) {
        return;
    }
    printf("Введите ID предмета (от %d до %d): ", ITEM_EMPTY, MAX_ITEMS - 1);
    if (!read_int_in_range(ITEM_EMPTY, MAX_ITEMS - 1, &item)) {
        return;
    }
    player->inventory[slot] = item;
    printf("Предмет [%d] положен в слот %d.\n", item, slot);
}

void player_drop_item(struct Player *player)
{
    int slot;

    if (!ask_slot(&slot)) {
        return;
    }
    player->inventory[slot] = ITEM_EMPTY;
    printf("Слот %d теперь пуст.\n", slot);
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

void player_invert_inventory(struct Player *player)
{
    printf("Инвентарь до: ");
    print_inventory_ids(player);
    reverse_inventory(player->inventory);
    printf("Инвентарь после: ");
    print_inventory_ids(player);
}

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

/* Спрашивает название предмета и показывает, в каких слотах он лежит */
void player_find_item(const struct Player *player, char names[][MAX_NAME_LEN])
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

    count = find_slots(player->inventory, item_id, found_slots);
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

int player_write_diary(const struct Player *player, const struct GameTime *now,
                       char names[][MAX_NAME_LEN])
{
    FILE *file = fopen(DIARY_FILE, "a");
    int i;

    if (file == NULL) {
        return 0;
    }

    fprintf(file, "=== Дневник фермера %s ===\n", player->name);
    fprintf(file, "Время: День %d, %02d:00\n", now->day, now->hour);
    fprintf(file, "Здоровье: %d/%d, выносливость: %d/%d, золото: %d\n",
            player->hp, player->max_hp, player->stamina, player->max_stamina, player->gold);
    fprintf(file, "Фонарь: %s, масло: %d/%d\n",
            lantern_mode_name(player->lantern.mode), player->lantern.oil, OIL_MAX);
    fprintf(file, "Инвентарь:\n");
    for (i = 0; i < INVENTORY_SIZE; i++) {
        fprintf(file, "  Слот %d: %s\n", i, names[player->inventory[i]]);
    }
    fprintf(file, "\n");

    fclose(file);
    return 1;
}
