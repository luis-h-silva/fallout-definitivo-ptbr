#include "game/hints.h"

#include <stdio.h>
#include <string.h>

#include "game/critter.h"
#include "game/game.h"
#include "game/game_vars.h"
#include "game/guide.h"
#include "game/inventry.h"
#include "game/map.h"
#include "game/object.h"
#include "game/proto_types.h"
#include "game/scripts.h"
#include "game/worldmap.h"

namespace fallout {

// Messages of `modptbr.msg`: every hint has a title, a clue and a solution.
#define HINT_MESSAGE 1000
#define HINT_MESSAGES_COUNT 3
#define HINT_MESSAGE_WATER_DAYS 990

#define HINT_PID_WATER_CHIP 55
#define HINT_PID_SCORPION_TAIL 92
#define HINT_PID_ANTIDOTE 49
#define HINT_PID_BROTHERHOOD_DISK 164

// Theresa goes away after a few days.
#define HINT_SCRIPT_THERESA 378
#define HINT_SCRIPT_JARVIS 440

// Closed shafts of elevators in Vault 15.
#define HINT_SHAFT_1 13904
#define HINT_SHAFT_2 22702

// skilldex.lst
enum {
    HINT_PICTURE_LOCK = 37,
    HINT_PICTURE_REPAIR = 41,
    HINT_PICTURE_SPEECH = 42,
    HINT_PICTURE_OUTDOORS = 45,
    HINT_PICTURE_EXPLORER = 113,
    HINT_PICTURE_SCOUT = 117,
};

typedef struct Hint {
    // Index of messages, do not change.
    int id;
    int picture;
    bool (*isNeeded)();
} Hint;

static int var(int index)
{
    return game_get_global_var(index);
}

static bool has(int pid)
{
    return inven_pid_quantity_carried(obj_dude, pid) > 0;
}

static bool at(int map)
{
    return map_get_index_number() == map;
}

static bool at(int map, int elevation)
{
    return at(map) && map_elevation == elevation;
}

static bool in_shady()
{
    return at(MAP_SHADYE) || at(MAP_SHADYW);
}

static bool in_junktown()
{
    return at(MAP_JUNKENT) || at(MAP_JUNKCSNO) || at(MAP_JUNKKILL);
}

static bool in_hub()
{
    return at(MAP_HUBENT) || at(MAP_HUBDWNTN) || at(MAP_HUBHEIGT) || at(MAP_HUBOLDTN) || at(MAP_HUBWATER);
}

static bool in_necropolis()
{
    return at(MAP_HALLDED) || at(MAP_HOTEL) || at(MAP_WATRSHD);
}

static bool in_brotherhood()
{
    return at(MAP_BROHDENT) || at(MAP_BROHD12) || at(MAP_BROHD34);
}

static bool is_shaft_closed(int tile, int elevation)
{
    for (Object* object = obj_find_first_at(elevation); object != NULL; object = obj_find_next_at()) {
        if (object->tile == tile && object->pid == PROTO_ID_ELEVATOR_SHAFT) {
            return true;
        }
    }
    return false;
}

// Somebody alive on this map who has the script, a line of scripts.lst.
static Object* find_person(int line)
{
    for (Object* object = obj_find_first(); object != NULL; object = obj_find_next()) {
        Script* script;
        if (PID_TYPE(object->pid) == OBJ_TYPE_CRITTER
            && object->sid != -1
            && !critter_is_dead(object)
            && scr_ptr(object->sid, &script) == 0
            && script->scr_script_idx == line - 1) {
            return object;
        }
    }
    return NULL;
}

// No variable of the quest tells it, only his own script.
static bool is_jarvis_sick()
{
    Object* jarvis = find_person(HINT_SCRIPT_JARVIS);
    ProgramValue is_cured;
    return jarvis != NULL
        && scr_get_local_var(jarvis->sid, 5, is_cured) == 0
        && is_cured.integerValue == 0;
}

static bool is_looking_for_chip()
{
    return var(GVAR_FIND_WATER_CHIP) < 2 && !has(HINT_PID_WATER_CHIP) && var(GVAR_NECROP_WATER_CHIP_TAKEN) == 0;
}

static bool has_met_everybody()
{
    return var(GVAR_FIND_WATER_CHIP) == 2;
}

// The first one which fits is told.
static const Hint local_hints[] = {
    // Bombs.
    { 0, HINT_PICTURE_SCOUT, []() { return var(GVAR_COUNTDOWN_TO_DESTRUCTION) != 0 || var(GVAR_VATS_COUNTDOWN) != 0; } },

    // Vault 13.
    { 1, HINT_PICTURE_SPEECH, []() { return at(MAP_VAULT13) && has(HINT_PID_WATER_CHIP); } },
    { 2, HINT_PICTURE_SCOUT, []() { return at(MAP_VAULT13) && var(GVAR_WATER_THIEF) == 1; } },
    { 3, HINT_PICTURE_SPEECH, []() { return at(MAP_VAULT13) && var(GVAR_CALM_REBELS) < 2 && find_person(HINT_SCRIPT_THERESA) != NULL; } },
    { 4, HINT_PICTURE_EXPLORER, []() { return at(MAP_V13ENT) && var(GVAR_MARK_V15_1) == 0 && is_looking_for_chip(); } },

    // Vault 15.
    { 5, HINT_PICTURE_EXPLORER, []() { return at(MAP_VAULTENT); } },
    { 6, HINT_PICTURE_EXPLORER, []() { return at(MAP_VAULTBUR, 0) && is_shaft_closed(HINT_SHAFT_1, 0) && !has(PROTO_ID_ROPE); } },
    { 7, HINT_PICTURE_EXPLORER, []() { return at(MAP_VAULTBUR, 0) && is_shaft_closed(HINT_SHAFT_1, 0); } },
    { 8, HINT_PICTURE_EXPLORER, []() { return at(MAP_VAULTBUR, 1) && is_shaft_closed(HINT_SHAFT_2, 1) && !has(PROTO_ID_ROPE); } },
    { 7, HINT_PICTURE_EXPLORER, []() { return at(MAP_VAULTBUR, 1) && is_shaft_closed(HINT_SHAFT_2, 1); } },
    { 9, HINT_PICTURE_EXPLORER, []() { return at(MAP_VAULTBUR) && map_elevation < 2; } },
    { 10, HINT_PICTURE_EXPLORER, []() { return at(MAP_VAULTBUR, 2); } },

    // Shady Sands and raiders. Tandi follows the player when her status is 5.
    { 51, HINT_PICTURE_SPEECH, []() { return var(GVAR_TANDI_STATUS) == 5; } },
    { 11, HINT_PICTURE_SPEECH, []() { return at(MAP_RAIDERS) && var(GVAR_RESCUE_TANDI) == 1; } },
    { 12, HINT_PICTURE_OUTDOORS, []() { return in_shady() && var(GVAR_RESCUE_TANDI) == 1; } },
    { 52, HINT_PICTURE_OUTDOORS, []() { return at(MAP_CAVES) && var(GVAR_RADSCORPION_SEED) == 1; } },
    { 13, HINT_PICTURE_OUTDOORS, []() { return in_shady() && var(GVAR_RADSCORPION_SEED) == 1; } },
    { 15, HINT_PICTURE_EXPLORER, []() { return in_shady() && is_looking_for_chip() && var(GVAR_MARK_V15_1) != 0 && var(GVAR_MARK_V15_3) == 0 && !has(PROTO_ID_ROPE); } },
    { 14, HINT_PICTURE_SPEECH, []() { return in_shady() && (has(HINT_PID_SCORPION_TAIL) || has(HINT_PID_ANTIDOTE)) && is_jarvis_sick(); } },
    { 15, HINT_PICTURE_EXPLORER, []() { return in_shady() && is_looking_for_chip() && var(GVAR_MARK_V15_3) == 0 && !has(PROTO_ID_ROPE); } },
    { 16, HINT_PICTURE_SPEECH, []() { return in_shady() && var(GVAR_IAN_STATUS) == 0; } },

    // Junktown. Tycho uses the variable of somebody who is not in the game.
    { 17, HINT_PICTURE_SPEECH, []() { return in_junktown() && var(GVAR_CAPTURE_GIZMO) == 1; } },
    { 18, HINT_PICTURE_SPEECH, []() { return in_junktown() && var(GVAR_HIRED_BY_GIZMO) == 1 && var(GVAR_KILLIAN_DEAD) == 0 && var(GVAR_GIZMO_DEAD) == 0; } },
    { 19, HINT_PICTURE_SPEECH, []() { return in_junktown() && var(GVAR_SAVE_SINTHIA) == 1; } },
    { 20, HINT_PICTURE_SPEECH, []() { return in_junktown() && var(GVAR_BUST_SKULZ) == 1; } },
    { 21, HINT_PICTURE_SPEECH, []() { return in_junktown() && var(GVAR_HERNANDEZ_STATUS) == 0; } },

    // Hub.
    { 22, HINT_PICTURE_SCOUT, []() { return at(MAP_DETHCLAW); } },
    { 23, HINT_PICTURE_SPEECH, []() { return in_hub() && var(GVAR_MISSING_CARAVAN) == 1; } },
    { 24, HINT_PICTURE_LOCK, []() { return in_hub() && var(GVAR_FIND_LOST_INITIATE) == 1; } },
    { 25, HINT_PICTURE_SPEECH, []() { return in_hub() && var(GVAR_DECKER_STATUS) == 0 && (var(GVAR_KILL_MERCHANT) == 1 || var(GVAR_KILL_JAIN) == 1); } },
    { 26, HINT_PICTURE_SPEECH, []() { return in_hub() && is_looking_for_chip() && var(GVAR_NECROPOLIS) == 0; } },

    // Necropolis.
    { 27, HINT_PICTURE_EXPLORER, []() { return at(MAP_VAULTNEC) && is_looking_for_chip(); } },
    { 28, HINT_PICTURE_REPAIR, []() { return at(MAP_WATRSHD) && var(GVAR_NECROP_WATER_PUMP_FIXED) != 2 && !is_looking_for_chip(); } },
    { 29, HINT_PICTURE_EXPLORER, []() { return in_necropolis() && is_looking_for_chip(); } },

    // Brotherhood and Glow.
    { 30, HINT_PICTURE_EXPLORER, []() { return at(MAP_GLOWENT); } },
    { 31, HINT_PICTURE_EXPLORER, []() { return at(MAP_GLOW1) && var(GVAR_BECOME_AN_INITIATE) == 1 && !has(HINT_PID_BROTHERHOOD_DISK); } },
    { 32, HINT_PICTURE_LOCK, []() { return at(MAP_GLOW1) || at(MAP_GLOW2); } },
    { 33, HINT_PICTURE_OUTDOORS, []() { return in_brotherhood() && var(GVAR_BECOME_AN_INITIATE) == 1; } },
    { 34, HINT_PICTURE_SPEECH, []() { return at(MAP_BROHDENT) && var(GVAR_BECOME_AN_INITIATE) == 0; } },

    // Boneyard.
    { 35, HINT_PICTURE_SPEECH, []() { return at(MAP_LAADYTUM) || at(MAP_LABLADES); } },
    { 36, HINT_PICTURE_SPEECH, []() { return at(MAP_LAFOLLWR); } },

    // Cathedral and the military base.
    { 37, HINT_PICTURE_SPEECH, []() { return (at(MAP_CHILDRN1) || at(MAP_CHILDRN2)) && var(GVAR_MASTER_BLOWN) == 0; } },
    { 38, HINT_PICTURE_SPEECH, []() { return at(MAP_MSTRLR12) || at(MAP_MSTRLR34); } },
    { 39, HINT_PICTURE_LOCK, []() { return at(MAP_MBENT) && var(GVAR_VATS_BLOWN) == 0; } },
    { 40, HINT_PICTURE_EXPLORER, []() { return at(MAP_MBSTRG12) || at(MAP_MBVATS12); } },
};

static const Hint main_hints[] = {
    { 41, HINT_PICTURE_EXPLORER, []() { return has(HINT_PID_WATER_CHIP); } },
    { 42, HINT_PICTURE_EXPLORER, []() { return is_looking_for_chip() && var(GVAR_MARK_V15_1) == 0; } },
    { 43, HINT_PICTURE_EXPLORER, []() { return is_looking_for_chip() && var(GVAR_MARK_V15_4) == 0; } },
    { 44, HINT_PICTURE_SPEECH, []() { return is_looking_for_chip() && var(GVAR_THE_HUB) == 0; } },
    { 45, HINT_PICTURE_EXPLORER, []() { return is_looking_for_chip() && var(GVAR_THE_HUB) == 1; } },
    { 26, HINT_PICTURE_SPEECH, []() { return is_looking_for_chip() && var(GVAR_NECROPOLIS) == 0; } },
    { 46, HINT_PICTURE_EXPLORER, []() { return is_looking_for_chip(); } },
    { 47, HINT_PICTURE_EXPLORER, []() { return var(GVAR_VATS_BLOWN) != 0 && var(GVAR_MASTER_BLOWN) != 0; } },
    { 48, HINT_PICTURE_OUTDOORS, []() { return has_met_everybody() && var(GVAR_VATS_BLOWN) == 0; } },
    { 49, HINT_PICTURE_OUTDOORS, []() { return has_met_everybody() && var(GVAR_MASTER_BLOWN) == 0; } },
    { 50, HINT_PICTURE_SPEECH, []() { return true; } },
};

template <int count>
static const Hint* find_hint(const Hint (&hints)[count])
{
    for (const Hint& hint : hints) {
        if (hint.isNeeded()) {
            return &hint;
        }
    }
    return NULL;
}

// Shows a clue and, when it is asked for, the solution. Returns `true` if the
// player wants to know more.
static bool tell(const Hint* hint, bool has_more)
{
    char title[64];
    char text[512];
    int message = HINT_MESSAGE + HINT_MESSAGES_COUNT * hint->id;
    if (guide_get_text(message, title, sizeof(title)) == NULL
        || guide_get_text(message + 1, text, sizeof(text)) == NULL) {
        return has_more;
    }

    // How long the water lasts is a part of every decision.
    char days[128];
    if (!has_more
        && var(GVAR_FIND_WATER_CHIP) < 2
        && guide_get_text(HINT_MESSAGE_WATER_DAYS, days, sizeof(days)) != NULL) {
        size_t length = strlen(text);
        snprintf(text + length, sizeof(text) - length, days, var(GVAR_VAULT_WATER));
    }

    if (!guide_show_card(title, text, hint->picture, GUIDE_MESSAGE_BUTTON_HOW)) {
        return false;
    }

    if (guide_get_text(message + 2, text, sizeof(text)) == NULL) {
        return has_more;
    }

    return guide_show_card(title, text, hint->picture, has_more ? GUIDE_MESSAGE_BUTTON_QUEST : -1);
}

void hints_ask()
{
    if (guide_tell_urgent()) {
        return;
    }

    const Hint* local = find_hint(local_hints);
    const Hint* quest = find_hint(main_hints);
    if (local != NULL) {
        if (!tell(local, quest != NULL && quest->id != local->id)) {
            return;
        }
    }

    if (quest != NULL && (local == NULL || quest->id != local->id)) {
        tell(quest, false);
    }
}

void hints_ask_on_map(int win)
{
    const Hint* quest = find_hint(main_hints);
    if (quest != NULL) {
        guide_begin_map(win);
        tell(quest, false);
        guide_end_map();
    }
}

#ifdef FALLOUT_SELFTEST
int hints_count()
{
    return sizeof(local_hints) / sizeof(local_hints[0]) + sizeof(main_hints) / sizeof(main_hints[0]);
}

int hints_message(int index)
{
    int count = sizeof(local_hints) / sizeof(local_hints[0]);
    return HINT_MESSAGE + HINT_MESSAGES_COUNT * (index < count ? local_hints[index].id : main_hints[index - count].id);
}

int hints_find_local()
{
    const Hint* hint = find_hint(local_hints);
    return hint != NULL ? hint->id : -1;
}

int hints_find_main()
{
    const Hint* hint = find_hint(main_hints);
    return hint != NULL ? hint->id : -1;
}
#endif

} // namespace fallout
