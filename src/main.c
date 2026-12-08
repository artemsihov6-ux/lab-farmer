#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "utils.h"
#include "player.h"
#include "adventure.h"
#include "save.h"

#ifdef _WIN32
#include <windows.h>
#endif

/* Пункты главного меню */
#define MENU_LINE_LEN 64

enum MenuItem {
    MENU_EXIT = 0,
    MENU_CREATE_PLAYER,
    MENU_PLAYER_CARD,
    MENU_TIME,
    MENU_PUT_ITEM,
    MENU_DROP_ITEM,
    MENU_INVERT,
    MENU_FIND_ITEM,
    MENU_DIARY,
    MENU_ENCYCLOPEDIA,
    MENU_ADVENTURE,
    MENU_BUY_OIL,
    MENU_SAVE = 'S',
    MENU_LOAD = 'L',
    MENU_STATS = 'P'
};

/* Пункты подменю времени */
enum TimeMenuItem {
    TIME_MENU_BACK = 0,
    TIME_MENU_CLOCK,
    TIME_MENU_WAIT,
    TIME_MENU_SLEEP
};

/* Состояние всей игры: персонаж, время и каталог названий предметов */
struct GameState {
    struct Player *player; /* NULL, пока персонаж не создан */
    struct GameTime now;
    char item_names[MAX_ITEMS][MAX_NAME_LEN];
};

/* ---------- Запуск и завершение ---------- */

static void setup_console(void)
{
#ifdef _WIN32
    /* русские буквы в консоли Windows: ввод и вывод в UTF-8 */
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
}

static void game_init(struct GameState *game)
{
    game->player = NULL;
    time_reset(&game->now);
    if (!load_item_names(game->item_names)) {
        printf("Предупреждение: файл %s не найден, использованы названия по умолчанию.\n", ITEMS_FILE);
    }
}

/* Освобождает всю динамическую память перед выходом */
static void game_shutdown(struct GameState *game)
{
    player_destroy(&game->player);
    printf("До встречи на ферме!\n");
}

/* ---------- Персонаж ---------- */

/* Проверяет, что персонаж создан; если нет - печатает предупреждение */
static int has_player(const struct GameState *game)
{
    if (game->player == NULL) {
        printf("Персонаж ещё не создан. Сначала выберите пункт [%d].\n", MENU_CREATE_PLAYER);
        return 0;
    }
    return 1;
}

/* Спрашивает подтверждение удаления старого персонажа; возвращает 1, если игрок согласен */
static int confirm_player_removal(const struct Player *player)
{
    int answer;

    printf("Персонаж %s уже существует. Точно удалить его и создать нового? (1 - да, 0 - нет): ",
           player->name);
    if (!read_int_in_range(0, 1, &answer)) {
        return 0;
    }
    return answer;
}

/* Пункт меню: создать персонажа или пересоздать существующего */
static void run_create_player(struct GameState *game)
{
    char name[PLAYER_NAME_LEN];

    if (game->player != NULL) {
        if (!confirm_player_removal(game->player)) {
            printf("Персонаж %s остаётся на ферме.\n", game->player->name);
            return;
        }
    }

    do {
        if (!read_nonempty_line("Как вас зовут, фермер? ", name, PLAYER_NAME_LEN)) {
            return;
        }
        if (player_name_valid(name)) {
            break;
        }
        puts("Имя должно содержать печатный текст в UTF-8.");
    } while (1);

    struct Player *created = player_create(name);
    if (created == NULL) {
        printf("Ошибка: не хватило памяти для персонажа!\n");
        return;
    }
    player_destroy(&game->player);
    game->player = created;
    time_reset(&game->now);
    printf("Добро пожаловать на ферму, %s!\n", game->player->name);
}

static void run_diary(struct GameState *game)
{
    if (player_write_diary(game->player, &game->now, game->item_names)) {
        printf("Запись добавлена в %s.\n", DIARY_FILE);
    } else {
        printf("Ошибка: не удалось открыть файл %s!\n", DIARY_FILE);
    }
}

/* Смена героя начинается только после полной проверки и выделения новой памяти. */
static void load_profile(struct GameState *game, const char path[])
{
    struct SaveProfile profile;
    enum SaveResult result = save_read(path, &profile);
    if (result != SAVE_OK) {
        printf("Не удалось загрузить %s: %s.\n", path, save_error(result));
        return;
    }
    struct Player *loaded = malloc(sizeof *loaded);
    if (loaded == NULL) {
        puts("Не удалось выделить память для загруженного героя.");
        return;
    }
    *loaded = profile.player;
    player_destroy(&game->player);
    loaded->session_started = time(NULL);
    game->player = loaded;
    game->now = profile.now;
    printf("Загружен персонаж %s из %s.\n", loaded->name, path);
}

static int choose_slot(void)
{
    int slot;
    save_print_slots();
    printf("Выберите слот (1–%d, 0 — отмена): ", SAVE_SLOT_COUNT);
    return read_int_in_range(0, SAVE_SLOT_COUNT, &slot) ? slot : 0;
}

static void run_save(const struct GameState *game)
{
    int slot = choose_slot();
    if (slot == 0) {
        return;
    }
    char path[SAVE_PATH_LEN];
    struct SaveProfile previous;
    save_slot_path(slot, path);
    if (save_read(path, &previous) != SAVE_MISSING) {
        int overwrite;
        printf("Перезаписать %s? (1 — да, 0 — нет): ", path);
        if (!read_int_in_range(0, 1, &overwrite) || !overwrite) {
            return;
        }
    }
    enum SaveResult result = save_write_slot(slot, game->player, &game->now);
    if (result == SAVE_OK) {
        printf("Персонаж сохранён в %s.\n", path);
    } else {
        printf("Не удалось сохранить в %s: %s.\n", path, save_error(result));
    }
}

static void run_load(struct GameState *game)
{
    int slot = choose_slot();
    if (slot != 0) {
        char path[SAVE_PATH_LEN];
        save_slot_path(slot, path);
        load_profile(game, path);
    }
}

/* ---------- Подменю времени ---------- */

static void print_time_menu(void)
{
    printf("\n--- Время и режим дня ---\n");
    printf("[%d] Назад в главное меню\n", TIME_MENU_BACK);
    printf("[%d] Посмотреть на часы\n", TIME_MENU_CLOCK);
    printf("[%d] Пропустить время (Ждать)\n", TIME_MENU_WAIT);
    printf("[%d] Отдых (Лечь спать)\n", TIME_MENU_SLEEP);
    printf("Выберите пункт: ");
}

/* Проматывает время вперёд, но не дальше ближайших 02:00 ночи */
static void run_wait(struct GameTime *now)
{
    int max_hours = time_hours_until_night(now);
    int hours;

    if (max_hours == 0) {
        printf("На часах уже %02d:00 - ждать больше нельзя, фермеру пора спать.\n", now->hour);
        return;
    }
    printf("Сколько часов подождать (от 1 до %d, 0 - отмена)? До %02d:00 ночи дольше нельзя: ",
           max_hours, NIGHT_LIMIT_HOUR);
    if (!read_int_in_range(0, max_hours, &hours) || hours == 0) {
        return;
    }
    time_add_hours(now, hours);
    time_print(now);
    if (time_is_night(now)) {
        printf("Наступила глубокая ночь - пора ложиться спать.\n");
    }
}

/* Сон до утра: время переводится на утро, силы героя восстанавливаются */
static void run_sleep(struct GameState *game)
{
    if (!has_player(game)) {
        return;
    }
    time_sleep_until_morning(&game->now);
    player_rest(game->player);
    printf("Фермер %s выспался. Здоровье и выносливость полностью восстановлены.\n", game->player->name);
    time_print(&game->now);
}

static void run_time_menu(struct GameState *game)
{
    int choice;

    while (1) {
        print_time_menu();
        if (!read_int(&choice)) {
            return;
        }
        switch (choice) {
        case TIME_MENU_BACK:
            return;
        case TIME_MENU_CLOCK:
            time_print(&game->now);
            break;
        case TIME_MENU_WAIT:
            run_wait(&game->now);
            break;
        case TIME_MENU_SLEEP:
            run_sleep(game);
            break;
        default:
            printf("Такого пункта меню нет.\n");
            break;
        }
    }
}

/* ---------- Главное меню ---------- */

static void print_menu(const struct GameState *game)
{
    if (game->player != NULL) {
        printf("\n===== Ферма: %s =====\n", game->player->name);
    } else {
        printf("\n===== Ферма: персонаж не создан =====\n");
    }
    printf("[%d] Выход\n", MENU_EXIT);
    printf("[%d] Создать / пересоздать персонажа\n", MENU_CREATE_PLAYER);
    printf("[%d] Карточка персонажа\n", MENU_PLAYER_CARD);
    printf("[%d] Время и режим дня\n", MENU_TIME);
    printf("[%d] Положить предмет в слот\n", MENU_PUT_ITEM);
    printf("[%d] Выбросить предмет\n", MENU_DROP_ITEM);
    printf("[%d] Инверсия карманов\n", MENU_INVERT);
    printf("[%d] Поиск предмета в рюкзаке по названию\n", MENU_FIND_ITEM);
    printf("[%d] Записать состояние в дневник фермера\n", MENU_DIARY);
    printf("[%d] Поиск по Энциклопедии фермера\n", MENU_ENCYCLOPEDIA);
    printf("[%d] Отправиться в приключение (подземелье)\n", MENU_ADVENTURE);
    printf("[%d] Купить масло для фонаря\n", MENU_BUY_OIL);
    printf("[%c] Сохранить персонажа\n", MENU_SAVE);
    printf("[%c] Загрузить персонажа\n", MENU_LOAD);
    printf("[%c] Показать статистику\n", MENU_STATS);
    printf("Выберите пункт: ");
}

/* Нужен ли для этого пункта меню созданный персонаж */
static int menu_needs_player(int choice)
{
    switch (choice) {
    case MENU_PLAYER_CARD:
    case MENU_PUT_ITEM:
    case MENU_DROP_ITEM:
    case MENU_INVERT:
    case MENU_FIND_ITEM:
    case MENU_DIARY:
    case MENU_ADVENTURE:
    case MENU_BUY_OIL:
    case MENU_SAVE:
    case MENU_STATS:
        return 1;
    default:
        return 0;
    }
}

/* Выполняет выбранный пункт меню; возвращает 0, если пора выходить из программы */
static int handle_menu_choice(struct GameState *game, int choice)
{
    if (menu_needs_player(choice) && !has_player(game)) {
        return 1;
    }

    switch (choice) {
    case MENU_EXIT:
        return 0;
    case MENU_CREATE_PLAYER:
        run_create_player(game);
        break;
    case MENU_PLAYER_CARD:
        player_print_card(game->player, &game->now, game->item_names);
        break;
    case MENU_TIME:
        run_time_menu(game);
        break;
    case MENU_PUT_ITEM:
        player_put_item(game->player);
        break;
    case MENU_DROP_ITEM:
        player_drop_item(game->player);
        break;
    case MENU_INVERT:
        player_invert_inventory(game->player);
        break;
    case MENU_FIND_ITEM:
        player_find_item(game->player, game->item_names);
        break;
    case MENU_DIARY:
        run_diary(game);
        break;
    case MENU_ENCYCLOPEDIA:
        run_encyclopedia_search();
        break;
    case MENU_ADVENTURE:
        run_adventure(game->player, &game->now, game->item_names);
        break;
    case MENU_BUY_OIL:
        lantern_buy_oil(&game->player->lantern, &game->player->gold);
        break;
    case MENU_SAVE:
        run_save(game);
        break;
    case MENU_LOAD:
        run_load(game);
        break;
    case MENU_STATS:
        stats_print(&game->player->stats, game->player->session_started);
        break;
    default:
        printf("Такого пункта меню нет.\n");
        break;
    }
    return 1;
}

/* ---------- Главная функция ---------- */

static int read_menu_choice(void)
{
    char line[MENU_LINE_LEN];
    while (read_line(line, (int)sizeof line)) {
        int option;
        if (parse_int(line, &option) && option >= MENU_EXIT && option <= MENU_BUY_OIL) {
            return option;
        }
        const unsigned char *key = (const unsigned char *)line;
        while (isspace(*key)) key++;
        if (*key != '\0') {
            option = toupper(*key++);
            while (isspace(*key)) key++;
            if (*key == '\0' && (option == MENU_SAVE || option == MENU_LOAD || option == MENU_STATS)) {
                return option;
            }
        }
        printf("Введите номер пункта или букву S, L, P: ");
    }
    return MENU_EXIT;
}

int main(int argc, char *argv[])
{
    struct GameState game;
    int running = 1;

    setup_console();
    if (argc > 2) {
        fprintf(stderr, "Использование: %s [файл сохранения]\n", argv[0]);
        return EXIT_FAILURE;
    }
    srand((unsigned int)time(NULL));
    game_init(&game);
    if (argc == 2) {
        load_profile(&game, argv[1]);
    }

    /* Меню повторяется, пока running не станет равным 0. */
    while (running) {
        print_menu(&game);
        /* При EOF чтение возвращает пункт выхода, и герой освобождается. */
        running = handle_menu_choice(&game, read_menu_choice());
    }

    game_shutdown(&game);
    return 0;
}
