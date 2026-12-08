#include <stdio.h>

#include "lantern.h"
#include "utils.h"

void lantern_init(struct Lantern *lantern)
{
    lantern->oil = OIL_START;
    lantern->mode = LIGHT_NORMAL;
}

const char *lantern_mode_name(enum LightMode mode)
{
    switch (mode) {
    case LIGHT_OFF:
        return "Погашен";
    case LIGHT_ECONOMY:
        return "Экономный";
    case LIGHT_NORMAL:
        return "Обычный";
    case LIGHT_BRIGHT:
        return "Яркий";
    default:
        return "Неизвестный";
    }
}

int lantern_oil_per_step(enum LightMode mode)
{
    switch (mode) {
    case LIGHT_ECONOMY:
        return OIL_COST_ECONOMY;
    case LIGHT_NORMAL:
        return OIL_COST_NORMAL;
    case LIGHT_BRIGHT:
        return OIL_COST_BRIGHT;
    default:
        return OIL_COST_OFF;
    }
}

int lantern_view_radius(enum LightMode mode)
{
    switch (mode) {
    case LIGHT_ECONOMY:
        return VIEW_RADIUS_ECONOMY;
    case LIGHT_NORMAL:
        return VIEW_RADIUS_NORMAL;
    case LIGHT_BRIGHT:
        return VIEW_RADIUS_BRIGHT;
    default:
        return VIEW_RADIUS_OFF;
    }
}

int lantern_shows_caches(const struct Lantern *lantern)
{
    return lantern->mode == LIGHT_BRIGHT;
}

int lantern_burn(struct Lantern *lantern)
{
    int cost = lantern_oil_per_step(lantern->mode);

    if (lantern->mode == LIGHT_OFF) {
        return 0;
    }
    if (lantern->oil >= cost) {
        lantern->oil -= cost;
        if (lantern->oil == 0) {
            lantern->mode = LIGHT_OFF;
            return 1;
        }
        return 0;
    }
    /* масла не осталось: фонарь гаснет сам */
    lantern->oil = 0;
    lantern->mode = LIGHT_OFF;
    return 1;
}

int lantern_apply_gold_bonus(const struct Lantern *lantern, int gold)
{
    if (lantern->mode == LIGHT_BRIGHT) {
        /* Прибавляем половину награды в целых монетах. Из 20 получится 30. */
        return gold + gold * BRIGHT_GOLD_BONUS / PERCENT;
    }
    return gold;
}

void lantern_print_status(const struct Lantern *lantern)
{
    printf("Фонарь: %s | Масло: %d/%d\n", lantern_mode_name(lantern->mode), lantern->oil, OIL_MAX);
}

/* ---------- Подменю режимов ---------- */

static void print_mode_menu(const struct Lantern *lantern)
{
    int mode;

    printf("\n--- Походный фонарь ---\n");
    lantern_print_status(lantern);
    for (mode = LIGHT_OFF; mode <= LIGHT_BRIGHT; mode++) {
        printf("[%d] %s: %d ед. масла за шаг, обзор %d кл.\n", mode,
               lantern_mode_name((enum LightMode)mode),
               lantern_oil_per_step((enum LightMode)mode),
               lantern_view_radius((enum LightMode)mode));
    }
    printf("Погашен - во тьме шанс %d%% на шаг удариться о камни (-%d HP, -%d выносливости).\n",
           DARK_HIT_CHANCE, DARK_HIT_HP, DARK_HIT_STAMINA);
    printf("Яркий - видны тайники и +%d%% золота за этаж.\n", BRIGHT_GOLD_BONUS);
    printf("Выберите режим: ");
}

void lantern_choose_mode(struct Lantern *lantern)
{
    int mode;

    print_mode_menu(lantern);
    if (!read_int_in_range(LIGHT_OFF, LIGHT_BRIGHT, &mode)) {
        return;
    }
    if (mode != LIGHT_OFF && lantern->oil == 0) {
        printf("В фонаре нет масла - зажечь его не получится.\n");
        return;
    }
    lantern->mode = (enum LightMode)mode;
    printf("Режим фонаря: %s.\n", lantern_mode_name(lantern->mode));
}

/* ---------- Покупка масла ---------- */

void lantern_buy_oil(struct Lantern *lantern, int *gold)
{
    int free_space = OIL_MAX - lantern->oil;
    int affordable = *gold / OIL_PRICE;
    /* Как min(free_space, affordable) в Python: выбираем меньший предел. */
    int max_amount = free_space < affordable ? free_space : affordable;
    int amount;

    printf("Масло в фонаре: %d/%d. Цена: %d золота за 1 ед. У вас %d золота.\n",
           lantern->oil, OIL_MAX, OIL_PRICE, *gold);
    if (free_space == 0) {
        printf("Фонарь уже заправлен доверху.\n");
        return;
    }
    if (max_amount == 0) {
        printf("Не хватает золота даже на 1 ед. масла.\n");
        return;
    }

    printf("Сколько единиц купить (от 1 до %d, 0 - отмена)? ", max_amount);
    if (!read_int_in_range(0, max_amount, &amount) || amount == 0) {
        return;
    }
    lantern->oil += amount;
    *gold -= amount * OIL_PRICE;
    printf("Куплено %d ед. масла за %d золота. Масло: %d/%d, золота осталось: %d.\n",
           amount, amount * OIL_PRICE, lantern->oil, OIL_MAX, *gold);
}
