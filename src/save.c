#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

#include "save.h"

#define SAVE_HEADER "FARMER_SAVE 1"
#define SAVE_LINE_LEN 64
#define SAVE_MAX_BYTES 4096
#define SAVE_TEMP_SUFFIX ".XXXXXX"
#define SLOT_NAME_FORMAT "slot%d.sav"
#define TIMESTAMP_FORMAT "%Y-%m-%d %H:%M"
#define TIMESTAMP_FIELDS 5
#define MONTHS_IN_YEAR 12
#define MINUTES_IN_HOUR 60

struct SaveField {
    const char *name;
    int *value;
    int min;
    int max;
};

void save_slot_path(int slot, char path[SAVE_PATH_LEN])
{
    if (slot < 1 || slot > SAVE_SLOT_COUNT) {
        path[0] = '\0';
        return;
    }
    snprintf(path, SAVE_PATH_LEN, SLOT_NAME_FORMAT, slot);
}

static int read_value(FILE *file, const char key[], char value[], size_t size)
{
    char line[SAVE_LINE_LEN];
    size_t key_length = strlen(key);
    if (read_text_line(file, line, sizeof line) != 1 ||
        strncmp(line, key, key_length) != 0 || line[key_length] != '=') {
        return 0;
    }
    const char *text = line + key_length + 1;
    if (strlen(text) >= size) {
        return 0;
    }
    strcpy(value, text);
    return 1;
}

static int transfer_int(FILE *file, const struct SaveField *field, int writing)
{
    char text[SAVE_LINE_LEN];
    if (writing) {
        return fprintf(file, "%s=%d\n", field->name, *field->value) >= 0;
    }
    return read_value(file, field->name, text, sizeof text) &&
           parse_int(text, field->value) &&
           *field->value >= field->min && *field->value <= field->max;
}

/* Чтение и запись используют один порядок и одни имена полей. */
static int transfer_numbers(FILE *file, struct SaveProfile *profile, int writing)
{
    struct Player *p = &profile->player;
    struct Stats *s = &p->stats;
    int mode = p->lantern.mode;
    const struct SaveField fields[] = {
        { "max_hp", &p->max_hp, 1, INT_MAX },
        { "hp", &p->hp, 0, INT_MAX },
        { "max_stamina", &p->max_stamina, 1, INT_MAX },
        { "stamina", &p->stamina, 0, INT_MAX },
        { "gold", &p->gold, 0, INT_MAX },
        { "attack", &p->attack, 1, INT_MAX },
        { "defense", &p->defense, 0, INT_MAX },
        { "day", &profile->now.day, START_DAY, INT_MAX },
        { "hour", &profile->now.hour, 0, HOURS_IN_DAY - 1 },
        { "oil", &p->lantern.oil, 0, OIL_MAX },
        { "light_mode", &mode, LIGHT_OFF, LIGHT_BRIGHT },
        { "steps", &s->steps, 0, INT_MAX },
        { "trees", &s->trees, 0, INT_MAX },
        { "rocks", &s->rocks, 0, INT_MAX },
        { "heals", &s->heals, 0, INT_MAX },
        { "monsters", &s->monsters, 0, INT_MAX },
        { "deepest_floor", &s->deepest_floor, 0, INT_MAX },
        { "max_hit_dealt", &s->max_hit_dealt, 0, INT_MAX },
        { "max_hit_taken", &s->max_hit_taken, 0, INT_MAX },
        { "fastest_floor_seconds", &s->fastest_floor_seconds, NO_FLOOR_RECORD, INT_MAX },
        { "total_seconds", &s->total_seconds, 0, INT_MAX },
    };
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) {
        if (!transfer_int(file, &fields[i], writing)) {
            return 0;
        }
    }
    for (int i = 0; i < INVENTORY_SIZE; i++) {
        char key[sizeof "item_99"];
        snprintf(key, sizeof key, "item_%d", i);
        const struct SaveField item = { key, &p->inventory[i], ITEM_EMPTY, MAX_ITEMS - 1 };
        if (!transfer_int(file, &item, writing)) {
            return 0;
        }
    }
    p->lantern.mode = (enum LightMode)mode;
    return p->hp <= p->max_hp && p->stamina <= p->max_stamina &&
           (p->lantern.oil > 0 || p->lantern.mode == LIGHT_OFF) &&
           (s->fastest_floor_seconds == NO_FLOOR_RECORD || s->deepest_floor > 1) &&
           s->heals <= s->steps;
}

static int timestamp_valid(const char text[])
{
    const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int year, month, day, hour, minute;
    if (strlen(text) != SAVE_TIMESTAMP_LEN - 1 ||
        sscanf(text, "%4d-%2d-%2d %2d:%2d", &year, &month, &day, &hour, &minute) != TIMESTAMP_FIELDS ||
        year < 1 || month < 1 || month > MONTHS_IN_YEAR || day < 1 ||
        hour < 0 || hour >= HOURS_IN_DAY || minute < 0 || minute >= MINUTES_IN_HOUR) {
        return 0;
    }
    int leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    int max_day = days[month - 1] + (month == 2 && leap);
    char normalized[SAVE_LINE_LEN];
    snprintf(normalized, sizeof normalized, "%04d-%02d-%02d %02d:%02d",
             year, month, day, hour, minute);
    return day <= max_day && strcmp(text, normalized) == 0;
}

/* На macOS и Linux открываем с O_NONBLOCK, чтобы случайный FIFO не подвесил игру. */
static FILE *open_profile(const char path[], enum SaveResult *result)
{
#ifdef _WIN32
    struct _stat info;
    if (_stat(path, &info) == 0 &&
        ((info.st_mode & _S_IFMT) != _S_IFREG || info.st_size > SAVE_MAX_BYTES)) {
        *result = SAVE_INVALID;
        return NULL;
    }
    FILE *file = fopen(path, "rb");
#else
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    FILE *file = NULL;
    if (fd >= 0) {
        struct stat info;
        if (fstat(fd, &info) != 0) {
            close(fd);
            *result = SAVE_IO_ERROR;
            return NULL;
        }
        if (!S_ISREG(info.st_mode) || info.st_size > SAVE_MAX_BYTES) {
            close(fd);
            *result = SAVE_INVALID;
            return NULL;
        }
        file = fdopen(fd, "rb");
        if (file == NULL) {
            close(fd);
            *result = SAVE_IO_ERROR;
            return NULL;
        }
    }
#endif
    if (file == NULL) {
        *result = errno == ENOENT ? SAVE_MISSING : SAVE_IO_ERROR;
    }
    return file;
}

enum SaveResult save_read(const char path[], struct SaveProfile *profile)
{
    enum SaveResult result = SAVE_IO_ERROR;
    FILE *file = open_profile(path, &result);
    if (file == NULL) {
        return result;
    }

    /* Меняем профиль вызывающего кода только после проверки всего файла. */
    struct SaveProfile candidate = {0};
    char header[SAVE_LINE_LEN];
    int valid = read_text_line(file, header, sizeof header) == 1 &&
                strcmp(header, SAVE_HEADER) == 0 &&
                read_value(file, "name", candidate.player.name, sizeof candidate.player.name) &&
                player_name_valid(candidate.player.name) &&
                read_value(file, "saved_at", candidate.saved_at, sizeof candidate.saved_at) &&
                timestamp_valid(candidate.saved_at) &&
                transfer_numbers(file, &candidate, 0) &&
                fgetc(file) == EOF;
    int io_error = ferror(file);
    if (fclose(file) != 0 || io_error) {
        return SAVE_IO_ERROR;
    }
    if (!valid) {
        return SAVE_INVALID;
    }
    *profile = candidate;
    return SAVE_OK;
}

static FILE *open_temporary(char path[])
{
#ifdef _WIN32
    /* Эксклюзивное создание защищает уже существующий временный файл. */
    return fopen(path, "wbx");
#else
    int fd = mkstemp(path);
    if (fd < 0) {
        return NULL;
    }
    FILE *file = fdopen(fd, "wb");
    if (file == NULL) {
        close(fd);
        remove(path);
    }
    return file;
#endif
}

static int replace_slot(const char source[], const char target[])
{
#ifdef _WIN32
    return MoveFileExA(source, target, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(source, target) == 0;
#endif
}

enum SaveResult save_write_slot(int slot, const struct Player *player, const struct GameTime *now)
{
    if (slot < 1 || slot > SAVE_SLOT_COUNT) {
        return SAVE_INVALID;
    }
    struct SaveProfile profile = { .player = *player, .now = *now };
    time_t timestamp = time(NULL);
    const struct tm *date = timestamp == (time_t)-1 ? NULL : localtime(&timestamp);
    if (date == NULL ||
        strftime(profile.saved_at, sizeof profile.saved_at, TIMESTAMP_FORMAT, date) == 0) {
        return SAVE_IO_ERROR;
    }
    profile.player.stats.total_seconds = stats_total_seconds(&player->stats, player->session_started);

    char target[SAVE_PATH_LEN];
    char temporary[SAVE_PATH_LEN + sizeof SAVE_TEMP_SUFFIX - 1];
    save_slot_path(slot, target);
    snprintf(temporary, sizeof temporary, "%s" SAVE_TEMP_SUFFIX, target);
    FILE *file = open_temporary(temporary);
    if (file == NULL) {
        return SAVE_IO_ERROR;
    }
    int written = player_name_valid(player->name) &&
                  fprintf(file, SAVE_HEADER "\nname=%s\nsaved_at=%s\n",
                          player->name, profile.saved_at) >= 0 &&
                  transfer_numbers(file, &profile, 1);
    /* Сначала проверяем закрытие файла, только потом заменяем старое сохранение. */
    if (fclose(file) != 0 || !written || !replace_slot(temporary, target)) {
        remove(temporary);
        return SAVE_IO_ERROR;
    }
    return SAVE_OK;
}

const char *save_error(enum SaveResult result)
{
    switch (result) {
    case SAVE_MISSING: return "файл сохранения не найден";
    case SAVE_INVALID: return "файл сохранения повреждён или имеет неизвестный формат";
    case SAVE_IO_ERROR: return "ошибка доступа к файлу сохранения";
    default: return "";
    }
}

void save_print_slots(void)
{
    for (int slot = 1; slot <= SAVE_SLOT_COUNT; slot++) {
        char path[SAVE_PATH_LEN];
        struct SaveProfile profile;
        save_slot_path(slot, path);
        enum SaveResult result = save_read(path, &profile);
        printf("[Слот %d]: ", slot);
        if (result == SAVE_OK) {
            printf("%s | День %d | Золото: %d | Сохранено: %s\n", profile.player.name,
                   profile.now.day, profile.player.gold, profile.saved_at);
        } else if (result == SAVE_MISSING) {
            puts("ПУСТО");
        } else {
            puts(save_error(result));
        }
    }
}
