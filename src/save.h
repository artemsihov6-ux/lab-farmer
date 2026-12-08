#ifndef SAVE_H
#define SAVE_H

#include "player.h"

#define SAVE_SLOT_COUNT 3
#define SAVE_PATH_LEN sizeof "slot1.sav"
#define SAVE_TIMESTAMP_LEN sizeof "2026-12-08 09:30"

enum SaveResult {
    SAVE_OK,
    SAVE_MISSING,
    SAVE_INVALID,
    SAVE_IO_ERROR
};

struct SaveProfile {
    struct Player player;
    struct GameTime now;
    char saved_at[SAVE_TIMESTAMP_LEN];
};

void save_slot_path(int slot, char path[SAVE_PATH_LEN]);
enum SaveResult save_read(const char path[], struct SaveProfile *profile);
enum SaveResult save_write_slot(int slot, const struct Player *player, const struct GameTime *now);
void save_print_slots(void);
const char *save_error(enum SaveResult result);

#endif
