// Automated soak test for "Fallout: Versao Definitiva PT-BR".
//
// Loads every map, talks to every NPC picking random answers, starts combat,
// presses random interface keys and saves/loads the game, with the clock sped
// up. Meant to be used with address and undefined behaviour sanitizers.
//
// SELFTEST=<seed> SELFTEST_MAPS=<first>-<last> SELFTEST_TALK=<n>

#include "selftest.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <map>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "game/modcfg.h"
#include "game/anim.h"
#include "game/combat.h"
#include "game/critter.h"
#include "game/game.h"
#include "game/gdialog.h"
#include "game/gmouse.h"
#include "game/intface.h"
#include "game/inventry.h"
#include "game/item.h"
#include "game/loadsave.h"
#include "game/map.h"
#include "game/object.h"
#include "game/proto.h"
#include "game/scripts.h"
#include "game/stat.h"
#include "game/tile.h"
#include "game/worldmap.h"
#include "plib/gnw/input.h"
#include "plib/gnw/kb.h"
#include "plib/gnw/mouse.h"
#include "plib/gnw/svga.h"

#if defined(__SANITIZE_ADDRESS__) || defined(__clang__)
extern "C" void __sanitizer_print_stack_trace();
#else
static void __sanitizer_print_stack_trace() { }
#endif

namespace fallout {

struct Heap;

enum Phase { PHASE_IDLE, PHASE_UI, PHASE_DIALOG, PHASE_COMBAT };

static std::mt19937 rng;
static Phase phase = PHASE_IDLE;
static std::atomic<long> heartbeat { 0 };
static char where[256] = "start";
static long inputs = 0;
static long phaseInputs = 0;
static std::set<std::pair<int, int>> linesSeen;
static std::map<std::pair<int, int>, std::string> linesMissing;

static int rnd(int n) { return (int)(rng() % n); }

static long nowMs()
{
    return (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

unsigned int selftest_ticks()
{
    static const char* env = getenv("SELFTEST");
    return env != NULL ? SDL_GetTicks() * 40 : SDL_GetTicks();
}

void selftest_message(int list, int num, bool found)
{
    if (found) {
        linesSeen.insert({ list, num });
    } else if (linesMissing.find({ list, num }) == linesMissing.end()) {
        linesMissing[{ list, num }] = where;
    }
}

// Moves the mouse while files are being read. Returns `true` when the old
// behaviour has to be repeated, to check that this test finds the old crash.
bool selftest_shake_mouse()
{
    static const bool enabled = getenv("SELFTEST") != NULL;
    static const bool old = getenv("SELFTEST_OLD_REFRESH") != NULL;
    if (enabled && rnd(3) == 0) {
        mouse_simulate_input(rnd(201) - 100, rnd(201) - 100, 0);
    }
    return enabled && old;
}

int selftest_input(int keyCode)
{
    static const char* env = getenv("SELFTEST");
    if (env == NULL) {
        return keyCode;
    }

    heartbeat = nowMs();
    inputs++;
    phaseInputs++;

    // Player must survive to see as much as possible.
    if (obj_dude != NULL && phase != PHASE_IDLE) {
        obj_dude->data.critter.hp = stat_level(obj_dude, STAT_MAXIMUM_HIT_POINTS);
        obj_dude->data.critter.combat.results &= ~(DAM_DEAD | DAM_KNOCKED_OUT | DAM_LOSE_TURN);
        obj_dude->data.critter.radiation = 0;
        obj_dude->data.critter.poison = 0;
    }

    if (phase == PHASE_IDLE) {
        return keyCode;
    }

    // Half of the time the cursor rests on the last rows of the map, where the
    // action menu does not fit under it.
    static const bool edge = getenv("SELFTEST_EDGE") != NULL;
    if (edge && rnd(2) == 0) {
        if (rnd(6) == 0) {
            mouse_set_position(rnd(screenGetWidth()), screenGetHeight() - INTERFACE_BAR_HEIGHT - 1 - rnd(3));
        } else if (rnd(6) == 0) {
            mouse_simulate_input(0, 0, 1 + rnd(2));
        }
    } else if (rnd(4) == 0) {
        mouse_simulate_input(rnd(401) - 200, rnd(401) - 200, rnd(6) == 0 ? 1 + rnd(2) : 0);
    }

    if (rnd(3) != 0) {
        return keyCode;
    }

    static long combatInputs = 0;
    Phase effectivePhase = phase;
    if (isInCombat() && !dialog_active()) {
        effectivePhase = PHASE_COMBAT;
        combatInputs++;
    } else {
        combatInputs = 0;
        if (dialog_active()) effectivePhase = PHASE_DIALOG;
        if (effectivePhase == PHASE_COMBAT) effectivePhase = PHASE_UI;
    }

    switch (effectivePhase) {
    case PHASE_DIALOG: {
        // Long conversations are closed eventually.
        if (phaseInputs > 1500) return rnd(2) ? KEY_ESCAPE : KEY_0;
        int r = rnd(100);
        if (r < 80) return KEY_1 + rnd(5);
        if (r < 84) return KEY_0;
        if (r < 88) return KEY_ESCAPE;
        if (r < 90) return KEY_LOWERCASE_R;
        if (r < 93) return KEY_LOWERCASE_B;
        if (r < 96) return KEY_LOWERCASE_T;
        if (r < 98) return KEY_LOWERCASE_M;
        return KEY_RETURN;
    }
    case PHASE_COMBAT: {
        if (combatInputs > 250) {
            // Everybody makes peace, otherwise fight never ends.
            for (Object* obj = rnd(8) == 0 ? obj_find_first_at(map_elevation) : NULL; obj != NULL; obj = obj_find_next_at()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER) {
                    if (obj != obj_dude && (obj->data.critter.combat.whoHitMe == obj_dude || (obj->data.critter.combat.maneuver & CRITTER_MANEUVER_ENGAGING) != 0)) {
                        obj->data.critter.hp = 0;
                        obj->data.critter.combat.results |= DAM_DEAD;
                    }
                    obj->data.critter.combat.team = obj_dude->data.critter.combat.team;
                    obj->data.critter.combat.whoHitMe = NULL;
                    obj->data.critter.combat.maneuver = 0;
                }
            }
            return rnd(3) == 0 ? KEY_ESCAPE : (rnd(2) ? KEY_RETURN : KEY_SPACE);
        }
        static const int keys[] = { KEY_SPACE, KEY_SPACE, KEY_SPACE, KEY_RETURN, KEY_LOWERCASE_N, KEY_LOWERCASE_B, KEY_LOWERCASE_M, KEY_ESCAPE, KEY_LOWERCASE_I, KEY_1 };
        return keys[rnd(sizeof(keys) / sizeof(keys[0]))];
    }
    case PHASE_UI: {
        static const int keys[] = { KEY_ESCAPE, KEY_ESCAPE, KEY_ESCAPE, KEY_ESCAPE, KEY_RETURN, KEY_LOWERCASE_I, KEY_LOWERCASE_C, KEY_LOWERCASE_P, KEY_LOWERCASE_S, KEY_TAB, KEY_LOWERCASE_B, KEY_LOWERCASE_N, KEY_LOWERCASE_M, KEY_HOME, KEY_ARROW_UP, KEY_ARROW_DOWN, KEY_ARROW_LEFT, KEY_ARROW_RIGHT, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_F1, KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_LOWERCASE_D, KEY_LOWERCASE_A };
        return keys[rnd(sizeof(keys) / sizeof(keys[0]))];
    }
    default:
        return keyCode;
    }
}

static void watchdog()
{
    heartbeat = nowMs();
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        if (nowMs() - heartbeat > 120000) {
            fprintf(stderr, "SELFTEST HANG at %s\n", where);
            fflush(stderr);
            abort();
        }
    }
}

static void setPhase(Phase p)
{
    phase = p;
    phaseInputs = 0;
}

static void frames(int count)
{
    long start = nowMs();
    for (int i = 0; i < count && nowMs() - start < 6000; i++) {
        int keyCode = get_input();
        game_handle_input(keyCode, false);
        // World map needs a real player, everything else is fair game.
        scripts_check_state();
        renderPresent();
        game_user_wants_to_quit = 0;
        extern void heap_selftest(struct Heap * heap, const char* where);
        heap_selftest(NULL, where);
    }
}

static void boost(bool smart)
{
    for (int stat = 0; stat < 7; stat++) {
        stat_set_base(obj_dude, stat, smart ? 8 + rnd(3) : 1 + rnd(5));
    }
    critter_adjust_hits(obj_dude, 999);
}

struct Npc {
    int id;
    int pid;
    int elevation;
};

static Object* findNpc(const Npc& npc)
{
    for (Object* obj = obj_find_first_at(npc.elevation); obj != NULL; obj = obj_find_next_at()) {
        if (obj->id == npc.id && obj->pid == npc.pid) return obj;
    }
    return NULL;
}

static void talk(const Npc& npc, int map)
{
    Object* obj = findNpc(npc);
    if (obj == NULL || critter_is_dead(obj) || obj->sid == -1 || isInCombat()) return;

    snprintf(where, sizeof(where), "map %d elev %d talk to %s sid %x", map, npc.elevation, object_name(obj), obj->sid);

    if (obj->elevation != map_elevation) map_set_elevation(obj->elevation);
    obj_move_to_tile(obj_dude, tile_num_in_direction(obj->tile, rnd(6), 1), obj->elevation, NULL);

    boost(rnd(4) != 0);
    setPhase(PHASE_DIALOG);
    scripts_request_dialog(obj);
    scripts_check_state();
    frames(3);
}

void selftest_scene(const char* name)
{
    for (int stat = 0; stat < 7; stat++) {
        stat_set_base(obj_dude, stat, 9);
    }
    critter_adjust_hits(obj_dude, 999);

    if (strncmp(name, "@go", 3) == 0) {
        // Stands next to the n-th container/item with something inside.
        int n = atoi(name + 3);
        for (Object* obj = obj_find_first_at(map_elevation); obj != NULL; obj = obj_find_next_at()) {
            bool good = PID_TYPE(obj->pid) == OBJ_TYPE_ITEM || (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && critter_is_dead(obj));
            if (good && obj != obj_dude) {
                fprintf(stderr, "ITEM %d pid %x inv %d flags %x tile %d %s\n", n, obj->pid, obj->data.inventory.length, obj->flags, obj->tile, object_name(obj));
                if (n-- == 0) {
                    obj_move_to_tile(obj_dude, tile_num_in_direction(obj->tile, 2, 2), obj->elevation, NULL);
                    tile_set_center(obj->tile, TILE_SET_CENTER_REFRESH_WINDOW);
                }
            }
        }
        return;
    }

    if (strcmp(name, "@world") == 0) {
        scripts_request_worldmap();
        return;
    }

    if (strcmp(name, "@exit") == 0) {
        MapTransition transition = { MAP_JUNKENT, 0, 20100, 0 };
        map_leave_map(&transition);
        return;
    }

    if (strcmp(name, "@town") == 0) {
        scripts_request_townmap();
        return;
    }

    for (int elevation = 0; elevation < ELEVATION_COUNT && name[0] != '\0'; elevation++) {
        for (Object* obj = obj_find_first_at(elevation); obj != NULL; obj = obj_find_next_at()) {
            if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude) {
                fprintf(stderr, "SCENE npc %s\n", object_name(obj));
                if (strstr(object_name(obj), name) != NULL) {
                    if (elevation != map_elevation) map_set_elevation(elevation);
                    obj_move_to_tile(obj_dude, tile_num_in_direction(obj->tile, 2, 2), elevation, NULL);
                    tile_set_center(obj->tile, TILE_SET_CENTER_REFRESH_WINDOW);
                    scripts_request_dialog(obj);
                    return;
                }
            }
        }
    }
}

static int callbacks = 0;

// Reads something else, like the mouse cursor does.
static void readCallback()
{
    callbacks++;
    DB_FILE* stream = db_fopen("color.pal", "rb");
    if (stream != NULL) {
        char data[512];
        db_fread(data, 1, sizeof(data), stream);
        db_fclose(stream);
    }
}

// All sounds should be the same when they are loaded together with a map.
static void selftest_sounds()
{
    int files = 0;
    int bad = 0;
    int failed = 0;
    char** list;
    int length = db_get_file_list("sound\\sfx\\*.acm", &list, NULL, 0);
    for (int index = 0; index < length; index++) {
        char path[260];
        snprintf(path, sizeof(path), "sound\\sfx\\%s", list[index]);
        dir_entry de;
        if (db_dir_entry(path, &de) != 0) continue;
        std::vector<unsigned char> first(de.length);
        // Exact size, so the sanitizer sees everything.
        unsigned char* second = (unsigned char*)malloc(de.length);
        int rc1 = db_read_to_buf(path, first.data());
        if (getenv("VERBOSE") != NULL) fprintf(stderr, "SOUND %s %d rc %d\n", path, de.length, rc1);
        db_register_callback(readCallback, 8192);
        int rc2 = db_read_to_buf(path, second);
        db_register_callback(NULL, 0);
        files++;
        if (rc1 != 0 || rc2 != 0) failed++;
        else if (memcmp(first.data(), second, de.length) != 0) bad++;
        free(second);
    }
    db_free_file_list(&list, NULL);

    // The same for files which are read piece by piece.
    static const char* const others[] = { "maps\\*.map", "art\\intrface\\*.frm", "scripts\\*.int", "text\\english\\game\\*.msg" };
    for (const char* spec : others) {
        char** names;
        int total = db_get_file_list(spec, &names, NULL, 0);
        std::string folder = std::string(spec).substr(0, strrchr(spec, '\\') - spec + 1);
        for (int index = 0; index < total; index++) {
            std::string path = folder + names[index];
            std::vector<unsigned char> data[2];
            for (int pass = 0; pass < 2; pass++) {
                DB_FILE* stream = db_fopen(path.c_str(), "rb");
                if (stream == NULL) break;
                int size = db_filelength(stream);
                if (pass == 1) db_register_callback(readCallback, 8192);
                int step = 1;
                while ((int)data[pass].size() < size) {
                    // Different sizes of elements and of requests.
                    int element = 1 + step % 4;
                    int count = 1 + (step * 37) % 9000;
                    step++;
                    std::vector<unsigned char> piece(element * count);
                    size_t got = db_fread(piece.data(), element, count, stream);
                    if (got == 0) {
                        int rest = size - (int)data[pass].size();
                        got = db_fread(piece.data(), 1, std::min(rest, element), stream);
                        element = 1;
                        if (got == 0) break;
                    }
                    data[pass].insert(data[pass].end(), piece.begin(), piece.begin() + got * element);
                }
                db_register_callback(NULL, 0);
                db_fclose(stream);
                if ((int)data[pass].size() != size) { failed++; if (failed < 8) fprintf(stderr, "SOUNDS short %s %d of %d\n", path.c_str(), (int)data[pass].size(), size); }
            }
            files++;
            if (data[0] != data[1]) bad++;
        }
        db_free_file_list(&names, NULL);
    }
    fprintf(stderr, "SOUNDS %d files, %d different, %d failed, %d callbacks\n", files, bad, failed, callbacks);
}

int selftest_main()
{
    if (getenv("SELFTEST_SOUNDS") != NULL) {
        selftest_sounds();
        return 0;
    }

    int seed = atoi(getenv("SELFTEST"));
    rng.seed(seed);
    srand(seed);

    int first = 0;
    int last = MAP_COUNT - 1;
    if (getenv("SELFTEST_MAPS") != NULL) sscanf(getenv("SELFTEST_MAPS"), "%d-%d", &first, &last);
    int talks = getenv("SELFTEST_TALK") != NULL ? atoi(getenv("SELFTEST_TALK")) : 3;

    std::thread(watchdog).detach();
    atexit([]() {
        fprintf(stderr, "SELFTEST EXIT at %s\n", where);
        __sanitizer_print_stack_trace();
        fflush(stderr);
    });
    gModSettings.autosave = false;
    scr_enable();

    int conversations = 0;
    int saves = 0;
    for (int map = first; map <= last; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1) continue;
        long start = nowMs();
        snprintf(where, sizeof(where), "map %d %s load", map, name);
        setPhase(PHASE_IDLE);
        game_user_wants_to_quit = 0;

        if (map_load_idx(map) == -1) {
            fprintf(stderr, "SELFTEST FAIL map_load %d %s\n", map, name);
            continue;
        }
        boost(true);

        snprintf(where, sizeof(where), "map %d %s interface", map, name);
        setPhase(PHASE_UI);
        frames(120);

        std::vector<Npc> npcs;
        for (int elevation = 0; elevation < ELEVATION_COUNT; elevation++) {
            for (Object* obj = obj_find_first_at(elevation); obj != NULL; obj = obj_find_next_at()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && obj->sid != -1) {
                    npcs.push_back({ obj->id, obj->pid, elevation });
                }
            }
        }

        for (const Npc& npc : npcs) {
            for (int i = 0; i < talks; i++) {
                talk(npc, map);
                conversations++;
            }
        }

        snprintf(where, sizeof(where), "map %d %s combat", map, name);
        if (!isInCombat()) {
            Object* target = NULL;
            for (const Npc& npc : npcs) {
                Object* obj = findNpc(npc);
                if (obj != NULL && !critter_is_dead(obj) && (target == NULL || rnd(3) == 0)) target = obj;
            }
            if (target != NULL) {
                if (target->elevation != map_elevation) map_set_elevation(target->elevation);
                obj_move_to_tile(obj_dude, tile_num_in_direction(target->tile, rnd(6), 2), target->elevation, NULL);
                STRUCT_664980 attack;
                memset(&attack, 0, sizeof(attack));
                attack.attacker = target;
                attack.defender = obj_dude;
                attack.minDamage = 0;
                attack.maxDamage = 500;
                setPhase(PHASE_COMBAT);
                scripts_request_combat(&attack);
                scripts_check_state();
                frames(20);
            }
        }

        snprintf(where, sizeof(where), "map %d %s save/load", map, name);
        setPhase(PHASE_IDLE);
        if (!isInCombat()) {
            if (AutoSaveGame() != 1) {
                fprintf(stderr, "SELFTEST FAIL save %d %s\n", map, name);
            } else if (selftest_load_autosave() == -1) {
                fprintf(stderr, "SELFTEST FAIL load %d %s\n", map, name);
            } else {
                saves++;
            }
            setPhase(PHASE_UI);
            frames(40);
        }

        fprintf(stderr, "SELFTEST ok map %d %s npcs %d t %.1fs lines %d\n", map, name, (int)npcs.size(), (nowMs() - start) / 1000.0, (int)linesSeen.size());
        fflush(stderr);
    }

    for (auto& it : linesMissing) {
        fprintf(stderr, "SELFTEST MISSING list %d num %d (%s)\n", it.first.first, it.first.second, it.second.c_str());
    }
    fprintf(stderr, "SELFTEST DONE seed %d conversations %d saves %d inputs %ld lines %d missing %d\n", seed, conversations, saves, inputs, (int)linesSeen.size(), (int)linesMissing.size());
    fflush(stderr);
    _Exit(0);
}

} // namespace fallout
