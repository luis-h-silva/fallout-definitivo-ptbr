#include "game/scrfix.h"

#include <stddef.h>
#include <string.h>

#include "platform_compat.h"
#include "plib/gnw/debug.h"

namespace fallout {

// Instructions used in the tables.
enum {
    OP_NOOP = 0x8000,
    OP_JUMP = 0x8004,
    OP_FETCH_GLOBAL = 0x8012,
    OP_IF = 0x802F,
    OP_FETCH = 0x8032,
    OP_EQUAL = 0x8033,
    OP_NOT_EQUAL = 0x8034,
    OP_LESS_EQUAL = 0x8035,
    OP_GREATER_EQUAL = 0x8036,
    OP_LESS = 0x8037,
    OP_GREATER = 0x8038,
    OP_ADD = 0x8039,
    OP_SUB = 0x803A,
    OP_MUL = 0x803B,
    OP_AND = 0x803E,
    OP_OR = 0x803F,
    OP_DISPLAY_MSG = 0x80B8,
    OP_SELF_OBJ = 0x80BC,
    OP_MOVE_TO_TILE = 0x80CE,
    OP_TILE_DISTANCE = 0x80D2,
    OP_OBJ_BEING_USED_WITH = 0x80C0,
    OP_LOCAL_VAR = 0x80C1,
    OP_SET_LOCAL_VAR = 0x80C2,
    OP_SET_MAP_VAR = 0x80C4,
    OP_GLOBAL_VAR = 0x80C5,
    OP_SET_GLOBAL_VAR = 0x80C6,
    OP_MESSAGE_STR = 0x8105,
    OP_GIQ_OPTION = 0x8121,
    // Followed by the number which goes to the stack.
    OP_PUSH_NUMBER = 0xC001,
};

// The tables below carry only positions and values, not a single piece of the
// game's own files: the scripts are still the ones from the player's copy. An
// entry is applied only to the exact file it was written for (same size, same
// instructions in that place), so a script changed by another mod is left
// alone.

typedef enum ScriptFixType {
    // Number pushed to the stack.
    FIX_NUMBER,
    // The instruction itself.
    FIX_OPCODE,
    // Reading of a temporary variable, which gives place to an instruction.
    FIX_VARIABLE,
} ScriptFixType;

// One number or one instruction of a script that has to change.
typedef struct ScriptFix {
    const char* name;
    int size;
    // Position of the instruction.
    int offset;
    ScriptFixType type;
    unsigned int before;
    unsigned int after;
} ScriptFix;

static const ScriptFix script_fixes[] = {
    // Guard at the moat of the Gun Runners attacked the enemies of the Blades
    // (ENEMY_BLADES) and ignored the enemies of the Gun Runners. Every other
    // script of the place uses 617.
    { "MOATGRD", 5020, 1872, FIX_NUMBER, 253, 617 },

    // Razor accused the player of killing the Gun Runners for having talked to
    // Zimmerman without accepting the job ("status is not 0" instead of "job
    // is done").
    { "RAZOR", 11686, 4058, FIX_NUMBER, 0, 9001 },
    { "RAZOR", 11686, 4064, FIX_OPCODE, OP_EQUAL, OP_LESS },

    // Maxson, "I'll do it for 1000 caps" after "I'm not sure": who bargained
    // well got nothing and who bargained badly got 500 caps. The same answer
    // one step before goes to the right place, so use it.
    { "MAXSON", 10810, 5278, FIX_NUMBER, 18, 10 },

    // Maxson, what the player has to tell about the mutants: the answer about
    // their leader asked for a visit to the Master's Lair (79), which no
    // script of the game marks. The Cathedral (600) is marked.
    { "MAXSON", 10810, 7170, FIX_NUMBER, 79, 600 },
    { "MAXSON", 10810, 7178, FIX_NUMBER, 2, 1 },
    { "MAXSON", 10810, 7270, FIX_NUMBER, 79, 600 },
    { "MAXSON", 10810, 7278, FIX_NUMBER, 2, 1 },

    // High Elder: "they have invaded Necropolis" asked for a value (2) which
    // Necropolis never has. Use the mark of the invasion itself.
    { "HIGHELD", 8096, 4326, FIX_NUMBER, 72, 13 },
    { "HIGHELD", 8096, 4334, FIX_NUMBER, 2, 1 },

    // Mutant technician at the Military Base asked for a variable of the dead
    // Master (53) which nobody sets. 18 is the one in use.
    { "CHOCTECH", 5774, 2198, FIX_NUMBER, 53, 18 },

    // Children of the Cathedral, "will you accept our price?": "yes" ended the
    // conversation without healing and made them refuse to talk from then on,
    // "no" did nothing. The two answers were swapped.
    { "CHILDMEM", 7282, 4282, FIX_NUMBER, 15, 13 },
    { "CHILDMEM", 7282, 4314, FIX_NUMBER, 4, 15 },

    // Doctor Morbid: "nothing, just making small talk" paid for an
    // examination.
    { "MORBID", 15872, 10660, FIX_NUMBER, 14, 33 },

    // Beth: this answer about the Water Merchants led to what she had just
    // said, over and over.
    { "HBETH", 20016, 12620, FIX_NUMBER, 63, 62 },

    // Beth's gossip. Decker's death was never there (his status goes to 1, not
    // 2), and each piece of news marked the first one as told (5) instead of
    // itself, so that she repeated the same one and never got to the others.
    { "HBETH", 20016, 6754, FIX_NUMBER, 2, 1 },
    { "HBETH", 20016, 6846, FIX_NUMBER, 2, 1 },
    { "HBETH", 20016, 7172, FIX_NUMBER, 2, 1 },
    { "HBETH", 20016, 7264, FIX_NUMBER, 2, 1 },
    { "HBETH", 20016, 7690, FIX_NUMBER, 2, 1 },
    { "HBETH", 20016, 7724, FIX_NUMBER, 2, 1 },
    { "HBETH", 20016, 19780, FIX_NUMBER, 2, 1 },
    { "HBETH", 20016, 19814, FIX_NUMBER, 2, 1 },
    { "HBETH", 20016, 6858, FIX_NUMBER, 5, 6 },
    { "HBETH", 20016, 6936, FIX_NUMBER, 5, 7 },
    { "HBETH", 20016, 7014, FIX_NUMBER, 5, 8 },
    { "HBETH", 20016, 7092, FIX_NUMBER, 5, 9 },
    { "HBETH", 20016, 7276, FIX_NUMBER, 5, 6 },
    { "HBETH", 20016, 7354, FIX_NUMBER, 5, 7 },
    { "HBETH", 20016, 7432, FIX_NUMBER, 5, 8 },
    { "HBETH", 20016, 7510, FIX_NUMBER, 5, 9 },

    // Calder, sole survivor of the Cathedral: "you've got radiation sickness"
    // made him offer a flower, as if nothing had happened.
    { "CALDER", 12206, 3870, FIX_NUMBER, 10, 53 },

    // Robot control computer: the player who knows how to talk said "Hnng"
    // instead of "Who or what are you?".
    { "ROBCTRL", 6712, 5370, FIX_NUMBER, 162, 104 },

    // The Deathclaw of the Hub. Its death went to a variable which nobody
    // reads, and everybody who talks about it, the list of quests included,
    // looks at another one (KILL_DEATHCLAW).
    { "DETHCLAW", 492, 440, FIX_NUMBER, 44, 100 },
    { "DETHCLAW", 492, 446, FIX_NUMBER, 1, 2 },
    { "GENCOP", 5696, 2970, FIX_NUMBER, 44, 100 },

    // Loxley, "anything interesting go on around here?": he told about the
    // missing caravans only to who had killed the Master before the Vats. The
    // matter is over when the Deathclaw is dead (226 is 5).
    { "LOXLEY", 17896, 10898, FIX_NUMBER, 51, 226 },
    { "LOXLEY", 17896, 10906, FIX_NUMBER, 1, 5 },
    { "LOXLEY", 17896, 10912, FIX_OPCODE, OP_EQUAL, OP_NOT_EQUAL },

    // Patrick the Celt: asking for a nearby settlement went back to his work,
    // the Hub was the only town of his directions which did not go to the map,
    // and the fate of each town was the one of Necropolis.
    { "PATRICK", 5492, 4182, FIX_NUMBER, 12, 13 },
    { "PATRICK", 5492, 3682, FIX_NUMBER, 71, 73 },
    { "PATRICK", 5492, 4422, FIX_NUMBER, 13, 12 },
    { "PATRICK", 5492, 4468, FIX_NUMBER, 26, 604 },
    { "PATRICK", 5492, 4476, FIX_NUMBER, 27, 1 },
    { "PATRICK", 5492, 4578, FIX_NUMBER, 13, 15 },
    { "PATRICK", 5492, 4764, FIX_NUMBER, 13, 14 },

    // Water guard of Vault 13: between 6:20 and 6:30 he was told to walk, from
    // a place out of the map, and then stayed there for the whole day. At 6:30
    // he goes straight to his post.
    { "WTRGRD", 7120, 2504, FIX_NUMBER, 620, 2400 },

    // Mutants at the gate of the Military Base: after letting the player in
    // they walk to 32319, but waited to get to another place (31517) to be
    // taken out of the map.
    { "VFENCEMT", 5924, 2380, FIX_NUMBER, 31517, 32319 },
    { "VGATEMUT", 5984, 2440, FIX_NUMBER, 31517, 32319 },
    { "VPLOTMUT", 6058, 2444, FIX_NUMBER, 31517, 32319 },

    // Critical failure on the lock of Set's door and of the doors in the Glow:
    // the script took out of the inventory the kind of item in use (a number)
    // instead of the item.
    { "SETDOOR", 5088, 3342, FIX_VARIABLE, 0, OP_OBJ_BEING_USED_WITH },
    { "SETDOOR", 5088, 3352, FIX_VARIABLE, 0, OP_OBJ_BEING_USED_WITH },
    { "GLOBLDOR", 10286, 2338, FIX_VARIABLE, 0, OP_OBJ_BEING_USED_WITH },
    { "GLOBLDOR", 10286, 2348, FIX_VARIABLE, 0, OP_OBJ_BEING_USED_WITH },
    { "GLORDDOR", 10286, 2338, FIX_VARIABLE, 0, OP_OBJ_BEING_USED_WITH },
    { "GLORDDOR", 10286, 2348, FIX_VARIABLE, 0, OP_OBJ_BEING_USED_WITH },
    { "GLOYLDOR", 10170, 2338, FIX_VARIABLE, 0, OP_OBJ_BEING_USED_WITH },
    { "GLOYLDOR", 10170, 2348, FIX_VARIABLE, 0, OP_OBJ_BEING_USED_WITH },

    // Doors blasted by the bomb in the Glow: their description asked for two
    // different actions at the same time.
    { "GLO1WEAP", 424, 292, FIX_OPCODE, OP_AND, OP_OR },

    // Jain said one of the answers of the player instead of her own line.
    { "JAIN", 9388, 6436, FIX_NUMBER, 161, 160 },

    // Vats control computer: "search logs" answered "invalid command" above
    // the list of logs.
    { "VCONCOMP", 8344, 4888, FIX_NUMBER, 127, 128 },

    // Gabriel thanked the player for the end of the Regulators in every later
    // conversation, even with the Regulators still there. The ordinary
    // greeting is the next one.
    { "GABRIEL", 8302, 6448, FIX_NUMBER, 184, 186 },
    { "GABRIEL", 8302, 6470, FIX_NUMBER, 185, 187 },

    // Three people looked at the points of reaction (0 to 100) as if they were
    // the level (1 to 3), which is in the next variable, so that they never
    // noticed a player they did not like.
    { "ARADESH", 18606, 12016, FIX_NUMBER, 0, 1 },
    { "JENNIFER", 13148, 2852, FIX_NUMBER, 0, 1 },
    { "TAYLOR", 6254, 4274, FIX_NUMBER, 0, 1 },
};

// One instruction of the new code: `value` counts only for `OP_PUSH_NUMBER`.
typedef struct ScriptCode {
    unsigned int opcode;
    unsigned int value;
} ScriptCode;

// New instructions for a script. They go to the end of the script in memory,
// the place at `offset` jumps there and the new code jumps back to `resume`.
typedef struct ScriptInsert {
    const char* name;
    int size;
    // Position of a `push number` instruction and its number.
    int offset;
    unsigned int before;
    // Bytes (whole instructions, 8 or more) from `offset` on to run after the
    // new code, or 0 if the new code replaces them.
    int moved;
    int resume;
    const ScriptCode* code;
    int count;
} ScriptInsert;

// Cleo, asked about Loxley by who is looking for the missing caravans: the
// answer about the caravans was an unfinished line of the script, and she said
// "Error" instead.
static const ScriptCode cleo_caravans[] = {
    { OP_PUSH_NUMBER, 4 },
    { OP_PUSH_NUMBER, 560 },
    { OP_PUSH_NUMBER, 163 },
    { OP_PUSH_NUMBER, 22 },
    { OP_PUSH_NUMBER, 50 },
    { OP_GIQ_OPTION, 0 },
};

// The Master starts talking to whoever comes near, and did it again and again
// after "I will let you go for now", until it ended in a fight. Now he does it
// only once (local variable 4: the two have already talked).
static const ScriptCode master_lets_go[] = {
    { OP_PUSH_NUMBER, 4232 },
    { OP_PUSH_NUMBER, 4 },
    { OP_LOCAL_VAR, 0 },
    { OP_PUSH_NUMBER, 0 },
    { OP_EQUAL, 0 },
    { OP_IF, 0 },
};

// Quests in the list of the Pip-Boy which could be done but never appeared
// there, because no script marked them.
//
// Given: 0 becomes 1, anything else stays as it is.
#define QUEST_GIVEN(quest)           \
    {                                \
        { OP_PUSH_NUMBER, quest },   \
        { OP_PUSH_NUMBER, quest },   \
        { OP_GLOBAL_VAR, 0 },        \
        { OP_PUSH_NUMBER, quest },   \
        { OP_GLOBAL_VAR, 0 },        \
        { OP_PUSH_NUMBER, 0 },       \
        { OP_EQUAL, 0 },             \
        { OP_ADD, 0 },               \
        { OP_SET_GLOBAL_VAR, 0 },    \
    }

#define QUEST_IS(quest, value)       \
    {                                \
        { OP_PUSH_NUMBER, quest },   \
        { OP_PUSH_NUMBER, value },   \
        { OP_SET_GLOBAL_VAR, 0 },    \
    }

// "Kill Killian": given by Gizmo in two places. Killian's own script already
// marks it as done. With Gizmo dead or in jail there is nobody left to ask for
// it, and it leaves the list.
static const ScriptCode gizmo_hires[] = QUEST_IS(105, 1);
static const ScriptCode gizmo_dies[] = {
    { OP_PUSH_NUMBER, 105 },
    { OP_PUSH_NUMBER, 105 },
    { OP_GLOBAL_VAR, 0 },
    { OP_PUSH_NUMBER, 105 },
    { OP_GLOBAL_VAR, 0 },
    { OP_PUSH_NUMBER, 1 },
    { OP_NOT_EQUAL, 0 },
    { OP_MUL, 0 },
    { OP_SET_GLOBAL_VAR, 0 },
};

// "Cure Jarvis of Radscorpion Poison".
static const ScriptCode jarvis_is_sick[] = QUEST_GIVEN(239);
static const ScriptCode jarvis_is_cured[] = QUEST_IS(239, 2);

// "Destroy Deathclaw": Harold and Beth tell where it lives.
static const ScriptCode deathclaw_is_known[] = QUEST_GIVEN(100);

// Two people who never remembered the player: MacRae went on as "a strong man
// with a bushy beard" after saying his name, and Zack introduced himself every
// time.
static const ScriptCode they_have_met[] = {
    { OP_PUSH_NUMBER, 4 },
    { OP_PUSH_NUMBER, 1 },
    { OP_SET_LOCAL_VAR, 0 },
};

// Cleo can talk about Jasmine with who knows her (map variable 2), but nobody
// said so.
static const ScriptCode jasmine_is_known[] = {
    { OP_PUSH_NUMBER, 2 },
    { OP_PUSH_NUMBER, 1 },
    { OP_SET_MAP_VAR, 0 },
};

// Water Merchants: who asked how much the water for the Vault costs and could
// not pay heard only about that price from then on, and had no way to ask for a
// job in their caravans.
static const ScriptCode merchant_has_a_job[] = {
    { OP_PUSH_NUMBER, 4 },
    { OP_PUSH_NUMBER, 598 },
    { OP_PUSH_NUMBER, 103 },
    { OP_PUSH_NUMBER, 11 },
    { OP_PUSH_NUMBER, 50 },
    { OP_GIQ_OPTION, 0 },
};

// "You notice there is a trap on this door" in the Glow: the scripts print the
// number of the message instead of the message.
#define MESSAGE(list, number)          \
    {                                  \
        { OP_PUSH_NUMBER, list },      \
        { OP_PUSH_NUMBER, number },    \
        { OP_MESSAGE_STR, 0 },         \
        { OP_DISPLAY_MSG, 0 },         \
    }

static const ScriptCode glow_trap[] = MESSAGE(306, 204);
static const ScriptCode glow_red_trap[] = MESSAGE(305, 204);
static const ScriptCode glow_yellow_trap[] = MESSAGE(832, 204);

// Experience given without a word: saving Irwin's farm, beating ZAX at chess
// and changing its security.
#define EXPERIENCE(points)             \
    {                                  \
        { OP_PUSH_NUMBER, 766 },       \
        { OP_PUSH_NUMBER, 103 },       \
        { OP_MESSAGE_STR, 0 },         \
        { OP_PUSH_NUMBER, points },    \
        { OP_ADD, 0 },                 \
        { OP_PUSH_NUMBER, 766 },       \
        { OP_PUSH_NUMBER, 104 },       \
        { OP_MESSAGE_STR, 0 },         \
        { OP_ADD, 0 },                 \
        { OP_DISPLAY_MSG, 0 },         \
    }

static const ScriptCode experience_100[] = EXPERIENCE(100);
static const ScriptCode experience_500[] = EXPERIENCE(500);
static const ScriptCode experience_700[] = EXPERIENCE(700);

// Set's door said "the door is already unlocked" right after finding, or
// setting off, the trap of the locked door.
static const ScriptCode nothing[] = {
    { OP_NOOP, 0 },
};

#define CODE(list) list, sizeof(list) / sizeof(list[0])

static const ScriptInsert script_inserts[] = {
    { "CLEO", 8446, 5632, 560, 0, 5652, CODE(cleo_caravans) },
    { "MASTER", 12468, 4208, 4232, 8, 4216, CODE(master_lets_go) },
    { "MSTMERCH", 7906, 6010, 0, 8, 6018, CODE(merchant_has_a_job) },
    { "GLOBLDOR", 10286, 2062, 204, 0, 2070, CODE(glow_trap) },
    { "GLORDDOR", 10286, 2062, 204, 0, 2070, CODE(glow_red_trap) },
    { "GLOYLDOR", 10170, 2062, 204, 0, 2070, CODE(glow_yellow_trap) },
    { "SETDOOR", 5088, 2918, 911, 0, 2934, CODE(nothing) },
    { "IRWIN", 5386, 3612, 500, 8, 3620, CODE(experience_500) },
    { "ZAX", 14184, 5040, 700, 8, 5048, CODE(experience_700) },
    { "ZAX", 14184, 10666, 100, 8, 10674, CODE(experience_100) },
    { "ZAX", 14184, 10810, 100, 8, 10818, CODE(experience_100) },
    { "GIZMO", 13084, 6368, 44, 12, 6380, CODE(gizmo_hires) },
    { "GIZMO", 13084, 9912, 6, 12, 9924, CODE(gizmo_hires) },
    { "GIZMO", 13084, 4170, 38, 14, 4184, CODE(gizmo_dies) },
    { "JUNKCAS", 6502, 3106, 104, 14, 3120, CODE(gizmo_dies) },
    { "LARS", 9778, 4564, 104, 14, 4578, CODE(gizmo_dies) },
    { "KILLIAN", 22916, 14394, 104, 14, 14408, CODE(gizmo_dies) },
    { "JARVIS", 3838, 2874, 440, 12, 2886, CODE(jarvis_is_sick) },
    { "JARVIS", 3838, 2366, 400, 8, 2374, CODE(jarvis_is_cured) },
    { "HAROLD", 13314, 10972, 45, 12, 10984, CODE(deathclaw_is_known) },
    { "HBETH", 20016, 12858, 617, 12, 12870, CODE(deathclaw_is_known) },
    { "MACRAE", 6256, 3110, 918, 12, 3122, CODE(they_have_met) },
    { "ZACK", 5528, 2624, 377, 12, 2636, CODE(they_have_met) },
    { "JASMINE", 6170, 3316, 592, 12, 3328, CODE(jasmine_is_known) },
};

static unsigned int fix_get(const unsigned char* data, int bytes)
{
    unsigned int value = 0;
    for (int index = 0; index < bytes; index++) {
        value = (value << 8) | data[index];
    }
    return value;
}

static void fix_put(unsigned char* data, int bytes, unsigned int value)
{
    for (int index = bytes - 1; index >= 0; index--) {
        data[index] = value & 0xFF;
        value >>= 8;
    }
}

// Compares file name in `path` (without folder and extension) with `name`.
static bool fix_name_matches(const char* path, const char* name)
{
    const char* start = path;
    for (const char* ch = path; *ch != '\0'; ch++) {
        if (*ch == '\\' || *ch == '/') {
            start = ch + 1;
        }
    }

    size_t length = strlen(name);
    return compat_strnicmp(start, name, length) == 0
        && (start[length] == '.' || start[length] == '\0');
}

static bool fix_is_number(const unsigned char* data, int size, int offset, unsigned int value)
{
    return offset + 6 <= size
        && fix_get(data + offset, 2) == OP_PUSH_NUMBER
        && fix_get(data + offset + 2, 4) == value;
}

// Writes one instruction and returns position of the next one.
static int fix_write(unsigned char* data, int offset, unsigned int opcode, unsigned int value)
{
    fix_put(data + offset, 2, opcode);
    offset += 2;

    if (opcode == OP_PUSH_NUMBER) {
        fix_put(data + offset, 4, value);
        offset += 4;
    }

    return offset;
}

// Going to bed.
//
// Some thirty people share the same procedure for the night: at the time of
// going to bed they should walk to it, and if the player is away they are just
// put there. But the walk is "go to yourself" in place of "go to the bed":
//
//     if (tile_num(self_obj) != bed) animate_move_obj_to_tile(self_obj, self_obj, 0);
//
// and the ten minutes they have for it start one minute late ("more than 0
// minutes ago"), so that in the very first minute they were taken to be away
// and vanished before the eyes of the player. In the morning as well.
//
// The procedure is the same everywhere, so look for it instead of listing it.
// The right place is the variable which has just been compared.
static int fix_walk_to_bed(unsigned char* data, int size, int end)
{
    // self_obj, self_obj, push 0, animate_move_obj_to_tile, push target, jump
    const int length = 20;
    bool isFound = false;

    for (int offset = 24; offset + length <= size; offset += 2) {
        unsigned char* walk = data + offset;
        if (fix_get(walk, 2) != OP_SELF_OBJ
            || fix_get(walk + 2, 2) != OP_SELF_OBJ
            || !fix_is_number(data, size, offset + 4, 0)
            || fix_get(walk + 10, 2) != OP_MOVE_TO_TILE
            || fix_get(walk + 12, 2) != OP_PUSH_NUMBER
            || fix_get(walk + 18, 2) != OP_JUMP) {
            continue;
        }

        int variable;
        if (fix_get(walk - 12, 2) == OP_PUSH_NUMBER
            && fix_get(walk - 6, 2) == OP_FETCH_GLOBAL
            && fix_get(walk - 4, 2) == OP_NOT_EQUAL) {
            // tile_num(self_obj) != bed
            variable = fix_get(walk - 10, 4);
        } else if (fix_get(walk - 20, 2) == OP_PUSH_NUMBER
            && fix_get(walk - 14, 2) == OP_FETCH_GLOBAL
            && fix_get(walk - 12, 2) == OP_TILE_DISTANCE
            && fix_get(walk - 4, 2) == OP_GREATER) {
            // tile_distance(tile_num(self_obj), place) > 3
            variable = fix_get(walk - 18, 4);
        } else {
            continue;
        }

        if (end + 26 > size + SCRIPT_FIX_ROOM) {
            break;
        }

        int start = end;
        end = fix_write(data, end, OP_SELF_OBJ, 0);
        end = fix_write(data, end, OP_PUSH_NUMBER, variable);
        end = fix_write(data, end, OP_FETCH_GLOBAL, 0);
        end = fix_write(data, end, OP_PUSH_NUMBER, 0);
        end = fix_write(data, end, OP_MOVE_TO_TILE, 0);
        end = fix_write(data, end, OP_PUSH_NUMBER, fix_get(walk + 14, 4));
        end = fix_write(data, end, OP_JUMP, 0);

        int position = fix_write(data, offset, OP_PUSH_NUMBER, start);
        fix_write(data, position, OP_JUMP, 0);
        isFound = true;
    }

    // game_time_hour - bedtime > 0
    for (int offset = 0; isFound && offset + 12 <= size; offset += 2) {
        if (fix_get(data + offset, 2) == OP_FETCH_GLOBAL
            && fix_get(data + offset + 2, 2) == OP_SUB
            && fix_is_number(data, size, offset + 4, 0)
            && fix_get(data + offset + 10, 2) == OP_GREATER) {
            fix_put(data + offset + 10, 2, OP_GREATER_EQUAL);
        }
    }

    return end;
}

void script_fix(const char* path, unsigned char* data, int size)
{
    for (size_t index = 0; index < sizeof(script_fixes) / sizeof(script_fixes[0]); index++) {
        const ScriptFix* fix = &(script_fixes[index]);
        if (fix->size != size || !fix_name_matches(path, fix->name)) {
            continue;
        }

        if (fix->type == FIX_NUMBER && fix_is_number(data, size, fix->offset, fix->before)) {
            fix_put(data + fix->offset + 2, 4, fix->after);
        } else if (fix->type == FIX_OPCODE
            && fix->offset + 2 <= size
            && fix_get(data + fix->offset, 2) == fix->before) {
            fix_put(data + fix->offset, 2, fix->after);
        } else if (fix->type == FIX_VARIABLE
            && fix_is_number(data, size, fix->offset, fix->before)
            && fix->offset + 8 <= size
            && fix_get(data + fix->offset + 6, 2) == OP_FETCH) {
            fix_put(data + fix->offset, 2, fix->after);
            fix_put(data + fix->offset + 2, 2, OP_NOOP);
            fix_put(data + fix->offset + 4, 2, OP_NOOP);
            fix_put(data + fix->offset + 6, 2, OP_NOOP);
        } else {
            debug_printf("\nscript_fix: %s is not the expected one at %d", fix->name, fix->offset);
        }
    }

    int end = fix_walk_to_bed(data, size, size + (size & 1));
    for (size_t index = 0; index < sizeof(script_inserts) / sizeof(script_inserts[0]); index++) {
        const ScriptInsert* insert = &(script_inserts[index]);
        if (insert->size != size || !fix_name_matches(path, insert->name)) {
            continue;
        }

        if (!fix_is_number(data, size, insert->offset, insert->before)
            || end + (insert->count + 2) * 6 + insert->moved > size + SCRIPT_FIX_ROOM) {
            debug_printf("\nscript_fix: %s is not the expected one at %d", insert->name, insert->offset);
            continue;
        }

        int start = end;
        for (int instruction = 0; instruction < insert->count; instruction++) {
            end = fix_write(data, end, insert->code[instruction].opcode, insert->code[instruction].value);
        }

        memcpy(data + end, data + insert->offset, insert->moved);
        end += insert->moved;

        end = fix_write(data, end, OP_PUSH_NUMBER, insert->resume);
        end = fix_write(data, end, OP_JUMP, 0);

        int position = fix_write(data, insert->offset, OP_PUSH_NUMBER, start);
        fix_write(data, position, OP_JUMP, 0);
    }
}

} // namespace fallout
