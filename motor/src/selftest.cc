// Automated soak test for "Fallout: Versao Definitiva PT-BR".
//
// Loads every map, talks to every NPC picking random answers, starts combat,
// presses random interface keys and saves/loads the game, with the clock sped
// up. Meant to be used with address and undefined behaviour sanitizers.
//
// SELFTEST=<seed> SELFTEST_MAPS=<first>-<last> SELFTEST_TALK=<n>

#include "selftest.h"

#include "platform_compat.h"

#ifndef _WIN32
#include <pthread.h>
#endif
#include <signal.h>
#if defined(__GLIBC__) || defined(__linux__)
#include <malloc.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <map>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <unordered_set>
#include <vector>

#include "game/guide.h"
#include "game/hints.h"
#include "game/modcfg.h"
#include "game/actions.h"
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
#include "game/elevator.h"
#include "game/object.h"
#include "game/party.h"
#include "game/proto.h"
#include "game/queue.h"
#include "game/scripts.h"
#include "game/scrstate.h"
#include "game/stat.h"
#include "game/textobj.h"
#include "game/tile.h"
#include "game/worldmap.h"
#include "game/skill.h"
#include "game/protinst.h"
#include "game/pipboy.h"
#include "game/palette.h"
#include "game/gmovie.h"
#include "game/endgame.h"
#include "plib/color/color.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/input.h"
#include "plib/gnw/kb.h"
#include "plib/gnw/mouse.h"
#include "plib/gnw/svga.h"
#include "plib/gnw/text.h"
#include "plib/gnw/textmap.h"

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
// See `textMapGetPile`.
static int worstPile = 0;
// See `intface_get_texts_count`.
static const int maxPanelTexts = 3;
static int worstPanelTexts = 0;
static long phaseInputs = 0;
static std::set<std::pair<int, int>> linesSeen;
static std::map<std::pair<int, int>, std::string> linesMissing;

static int rnd(int n) { return (int)(rng() % n); }

static long nowMs()
{
    return (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// SELFTEST_SCREENS makes some screens faster, like credits.
static int clockSpeed = 1;

unsigned int selftest_ticks()
{
    static const char* env = getenv("SELFTEST");
    if (env != NULL) {
        return SDL_GetTicks() * 40;
    }

    static unsigned int previous = SDL_GetTicks();
    static unsigned int time = previous;
    unsigned int now = SDL_GetTicks();
    time += (now - previous) * clockSpeed;
    previous = now;
    return time;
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
    static const bool still = getenv("SELFTEST_STILL") != NULL;
    if (enabled && !still && rnd(3) == 0) {
        mouse_simulate_input(rnd(201) - 100, rnd(201) - 100, 0);
    }
    return enabled && old;
}

static int recentKeys[24];
static int recentKeysPosition = 0;

// Index in the palette, see `SELFTEST_LETTERS`.
#define LETTERS_COLOR 185

bool selftest_letters()
{
    static const bool enabled = getenv("SELFTEST_LETTERS") != NULL;
    return enabled;
}

void selftest_free_color(unsigned char* data, size_t size)
{
    if (selftest_letters()) {
        std::replace(data, data + size, (unsigned char)LETTERS_COLOR, (unsigned char)(LETTERS_COLOR + 1));
    }
}

void selftest_mark_letters(unsigned char* buf, int pitch, int width, int height, const unsigned char* before)
{
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            if (buf[pitch * y + x] != before[width * y + x]) {
                buf[pitch * y + x] = LETTERS_COLOR;
            }
        }
    }
}

// Every place is reported and saved only once. Letters around the mouse cursor
// do not count, they are too close to it to be drawn again.
void selftest_check_letters(const unsigned char* screen, int pitch, const SDL_Rect& area, const SDL_Color* colors)
{
    static std::map<std::string, int> places;
    static int pictures = 0;

    if (strcmp(where, "start") == 0) {
        // Pictures from the start of the game have this color too.
        return;
    }

    int mouseX;
    int mouseY;
    mouse_get_position(&mouseX, &mouseY);

    struct Place {
        SDL_Rect box;
        int pixels;
    };
    std::vector<Place> found;
    for (int y = area.y; y < area.y + area.h; y++) {
        const unsigned char* row = screen + pitch * y;
        const unsigned char* end = row + area.x + area.w;
        for (const unsigned char* pixel = row + area.x; (pixel = (const unsigned char*)memchr(pixel, LETTERS_COLOR, end - pixel)) != NULL; pixel++) {
            SDL_Rect box = { (int)(pixel - row), y, 1, 1 };
            if (abs(box.x - mouseX) < 32 && abs(box.y - mouseY) < 32) {
                continue;
            }
            size_t index = 0;
            while (index < found.size()) {
                SDL_Rect wide = found[index].box;
                wide.x -= 24;
                wide.w += 48;
                wide.y -= 6;
                wide.h += 12;
                if (SDL_HasIntersection(&wide, &box)) break;
                index++;
            }
            if (index == found.size()) {
                found.push_back({ box, 0 });
            }
            SDL_UnionRect(&(found[index].box), &box, &(found[index].box));
            found[index].pixels++;
        }
    }

    bool isSaved = false;
    for (size_t index = 0; index < found.size(); index++) {
        const SDL_Rect& box = found[index].box;
        // Edges of digits, they are almost black.
        if (found[index].pixels < 9) {
            continue;
        }
        char key[80];
        snprintf(key, sizeof(key), "%dx%d at %d,%d", box.w / 16, box.h / 8, box.x / 16, box.y / 8);
        if (++places[key] != 1) {
            continue;
        }

        fprintf(stderr, "LETTERS %d: %d pixels in %dx%d at %d,%d, screen %d, mouse %d,%d, %s\n", pictures, found[index].pixels, box.w, box.h, box.x, box.y, area.w, mouseX, mouseY, where);
        if (found[index].pixels >= 9) {
            textMapDump((const unsigned char*)gSdlSurface->pixels, gSdlSurface->pitch, gSdlSurface->w, gSdlSurface->h, box.x, box.y, box.x + box.w, box.y + box.h);
        }
        isSaved = true;
    }

    if (isSaved && pictures < 400) {
        char path[64];
        snprintf(path, sizeof(path), "letras-%03d.bmp", pictures++);
        SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, area.w, area.h, 24, SDL_PIXELFORMAT_BGR24);
        for (int y = 0; y < area.h; y++) {
            unsigned char* row = (unsigned char*)surface->pixels + surface->pitch * y;
            for (int x = 0; x < area.w; x++) {
                unsigned char color = screen[pitch * (area.y + y) + area.x + x];
                row[x * 3] = color == LETTERS_COLOR ? 255 : colors[color].b;
                row[x * 3 + 1] = color == LETTERS_COLOR ? 0 : colors[color].g;
                row[x * 3 + 2] = color == LETTERS_COLOR ? 255 : colors[color].r;
            }
        }
        SDL_SaveBMP(surface, path);
        SDL_FreeSurface(surface);
    }
}

static int shots = 0;
static int shotsStuck = 0;

// Shoots at the closest enemy as the player does, and measures how long the
// game ignores it when there is no reason for that.
static int selftest_shoot()
{
    static unsigned int since = 0;
    static Object* previous = NULL;
    static bool isReported = false;
    static int turnInputs = 0;

    if ((combat_state & COMBAT_STATE_0x02) == 0) {
        since = 0;
        turnInputs = 0;
        return -1;
    }
    // The player can't do anything while somebody is shooting.
    if (game_ui_is_disabled()) {
        since = 0;
        return -1;
    }
    if (++turnInputs > 3000) {
        fprintf(stderr, "SHOOT turn does not end at %s, ap %d\n", where, obj_dude->data.critter.combat.ap);
        turnInputs = 0;
        return KEY_SPACE;
    }

    int hitMode;
    bool aiming;
    if (intface_get_attack(&hitMode, &aiming) == -1 || aiming) {
        intface_toggle_item_state();
        return -1;
    }

    Object* weapon = item_hit_with(obj_dude, hitMode);
    if (weapon != NULL && item_w_max_ammo(weapon) > 0) {
        item_w_set_curr_ammo(weapon, item_w_max_ammo(weapon));
    }

    Object* target = NULL;
    for (Object* obj = obj_find_first_at(map_elevation); obj != NULL; obj = obj_find_next_at()) {
        if (PID_TYPE(obj->pid) != OBJ_TYPE_CRITTER || obj == obj_dude || critter_is_dead(obj) || (obj->flags & OBJECT_HIDDEN) != 0) continue;
        if (obj->data.critter.combat.team == obj_dude->data.critter.combat.team) continue;
        if (combat_check_bad_shot(obj_dude, obj, hitMode, aiming) != COMBAT_BAD_SHOT_OK) continue;
        if (target == NULL || obj_dist(obj_dude, obj) < obj_dist(obj_dude, target)) target = obj;
    }
    if (target == NULL) {
        since = 0;
        return KEY_SPACE;
    }

    if (target != previous) {
        previous = target;
        since = 0;
    }
    if (since == 0) {
        since = get_time();
        isReported = false;
    }

    int before = obj_dude->data.critter.combat.ap;
    mouse_simulate_input(0, 0, 0);
    combat_attack_this(target);
    if (obj_dude->data.critter.combat.ap != before) {
        shots++;
        since = 0;
        return -1;
    }

    if (elapsed_time(since) > 10000 && !isReported) {
        isReported = true;
        shotsStuck++;
        fprintf(stderr, "SHOOT stuck at %s: %s tile %d fid %x frame %d, dude tile %d fid %x frame %d, ap %d, busy %d %d\n",
            where, object_name(target), target->tile, target->fid, target->frame, obj_dude->tile, obj_dude->fid, obj_dude->frame, before, anim_busy(obj_dude), anim_busy(target));
    }
    return -1;
}

static int handErrors = 0;

// The weapon from the interface bar has to be in the hand of the character too,
// otherwise attacks are ignored without any message.
static void selftest_check_hand()
{
    static unsigned int since = 0;
    static bool isReported = false;

    if (obj_dude == NULL || critter_is_dead(obj_dude)) return;

    int expected = 0;
    Object* item = intface_is_item_right_hand() ? inven_right_hand(obj_dude) : inven_left_hand(obj_dude);
    if (item != NULL && item_get_type(item) == ITEM_TYPE_WEAPON) {
        expected = item_w_anim_code(item);
    }

    int actual = (obj_dude->fid & 0xF000) >> 12;

    // The last changes, to find the reason.
    static std::string history[16];
    static int historyPosition = 0;
    static int last[4] = { -1, -1, -1, -1 };
    int current[4] = { actual, expected, FID_ANIM_TYPE(obj_dude->fid), intface_is_item_right_hand() };
    if (memcmp(last, current, sizeof(last)) != 0) {
        memcpy(last, current, sizeof(last));
        char line[160];
        snprintf(line, sizeof(line), "t%u body %d panel %d anim %d hand %d busy %d combat %d key %d", get_time(), actual, expected, current[2], current[3], anim_busy(obj_dude), isInCombat(), recentKeys[(recentKeysPosition + 23) % 24]);
        history[historyPosition] = line;
        historyPosition = (historyPosition + 1) % 16;
    }

    if (actual == expected || anim_busy(obj_dude)) {
        since = 0;
        isReported = false;
        return;
    }

    if (since == 0) since = get_time();
    if (!isReported && elapsed_time(since) > 8000) {
        isReported = true;
        handErrors++;
        fprintf(stderr, "HAND at %s: weapon %d, character has %d, fid %x, results %x, combat %d, keys", where, expected, actual, obj_dude->fid, obj_dude->data.critter.combat.results, isInCombat());
        for (int index = 0; index < 24; index++) fprintf(stderr, " %d", recentKeys[(recentKeysPosition + index) % 24]);
        fprintf(stderr, "\n");
        for (int index = 0; index < 16; index++) fprintf(stderr, "HAND   %s\n", history[(historyPosition + index) % 16].c_str());
    }
}

static int badAttacks = 0;

void selftest_attack(Object* attacker, Object* defender)
{
    if (defender == NULL || (attacker != defender && attacker->elevation == defender->elevation)) {
        return;
    }
    badAttacks++;
    fprintf(stderr, "SELFTEST FAIL attack of %s (floor %d) on %s (floor %d), %s\n", object_name(attacker), attacker->elevation, object_name(defender), defender->elevation, where);
}

static int badTexts = 0;

// Places of the current screen: a text which starts inside of one of them should
// not go out. Left, top, right, bottom.
struct TextPanel {
    int area[4];
};
static std::vector<TextPanel> textPanels;
static std::string pictureName;

void selftest_text(const unsigned char* buf, int pitch, const char* string, int length, int width, int height, const TextMapLayout& layout)
{
    static std::set<std::string> reported;
    if (layout.words.empty() && width <= length) {
        return;
    }

    std::string problem;
    // The last letter has an empty column.
    if (width - 1 > length) {
        problem = "CUT to " + std::to_string(length) + " of " + std::to_string(width);
    }

    for (int win = 1; win < 50 && problem.empty(); win++) {
        const unsigned char* start = win_get_buf(win);
        if (start != NULL && buf >= start && buf < start + win_width(win) * win_height(win)) {
            int column = (int)((buf - start) % win_width(win));
            int row = (int)((buf - start) / win_width(win));
            if (pitch == win_width(win) && column + std::min(width - 1, length) > win_width(win)) {
                problem = "OUT, column " + std::to_string(column) + " width " + std::to_string(width) + " window " + std::to_string(win_width(win));
            } else if (row + layout.bottom > win_height(win)) {
                problem = "OUT, row " + std::to_string(row) + " window " + std::to_string(win_height(win));
            }
            if (!layout.words.empty()) {
                int left = column + layout.words.front().left;
                int right = column + layout.words.back().left + layout.words.back().width;
                int top = row + layout.top;
                int bottom = row + layout.bottom;
                for (size_t index = 0; index < textPanels.size() && problem.empty(); index++) {
                    const int* area = textPanels[index].area;
                    if (left >= area[0] && left < area[2] && top >= area[1] && top < area[3] && (right > area[2] || bottom > area[3])) {
                        problem = "PANEL, right " + std::to_string(right) + " of " + std::to_string(area[2]) + ", bottom " + std::to_string(bottom) + " of " + std::to_string(area[3]);
                    }
                }
            }
            break;
        }
    }

    if (problem.empty()) {
        std::string old = textMapFindOverlap(buf, pitch, layout);
        if (!old.empty()) problem = "OVER \"" + old + "\"";
    }

    if (!problem.empty() && reported.insert(problem + string).second) {
        badTexts++;
        fprintf(stderr, "SELFTEST TEXT \"%s\" %s font %d, %s\n", string, problem.c_str(), layout.font, where);
    }
}

static bool party_input();
static bool isWindow = false;
static int window_input();

static int selftest_choose_input(int keyCode)
{
    static const char* env = getenv("SELFTEST");
    if (env == NULL) {
        return keyCode;
    }

    heartbeat = nowMs();
    inputs++;
    // The game gets slower and slower when HD texts are piled up.
    if (inputs % 500 == 0) {
        int pile = textMapGetPile();
        if (pile > worstPile) {
            if (worstPile <= 50 && pile > 50) fprintf(stderr, "SELFTEST FAIL texts piled up, %s\n", where);
            worstPile = pile;
        }
    }
    // Names of old attacks stay under the new one when the button is cleaned in
    // a wrong way.
    int panelTexts = intface_get_texts_count();
    if (panelTexts > worstPanelTexts) {
        worstPanelTexts = panelTexts;
        if (panelTexts > maxPanelTexts) fprintf(stderr, "SELFTEST FAIL %d texts on the item button, %s\n", panelTexts, where);
    }
    phaseInputs++;
    if (isWindow) return window_input();

    // Player must survive to see as much as possible.
    if (obj_dude != NULL && phase != PHASE_IDLE) {
        obj_dude->data.critter.hp = stat_level(obj_dude, STAT_MAXIMUM_HIT_POINTS);
        obj_dude->data.critter.combat.results &= ~(DAM_DEAD | DAM_KNOCKED_OUT | DAM_LOSE_TURN);
        obj_dude->data.critter.radiation = 0;
        obj_dude->data.critter.poison = 0;
        // Death removes the script of the character, a player loads a save then.
        if (obj_dude->sid == -1) {
            scr_set_dude_script();
        }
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

    anim_selftest_check();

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

    if (world_win != -1) {
        // Clicks on the map and buttons of towns, then leaves it.
        static long worldInputs = 0;
        if (++worldInputs % 1500 == 0) {
            game_user_wants_to_quit = 2;
            return KEY_ESCAPE;
        }
        if (rnd(12) == 0) {
            mouse_set_position((screenGetWidth() - 640) / 2 + 22 + rnd(450), (screenGetHeight() - 480) / 2 + 21 + rnd(442));
            mouse_simulate_input(0, 0, 1);
        }
        return rnd(60) == 0 ? 500 + rnd(16) : -1;
    }

    static const bool isShooting = getenv("SELFTEST_SHOOT") != NULL;
    if (isShooting && effectivePhase == PHASE_COMBAT && combatInputs < 2500) {
        return selftest_shoot();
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
        if (party_input()) return KEY_F7;
        extern void battle_input();
        battle_input();
        if (combatInputs > 250) {
            // Everybody makes peace, otherwise fight never ends.
            for (Object* obj = rnd(8) == 0 ? obj_find_first_at(map_elevation) : NULL; obj != NULL; obj = obj_find_next_at()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER) {
                    if (obj != obj_dude && !isPartyMember(obj) && (obj->data.critter.combat.whoHitMe == obj_dude || (obj->data.critter.combat.maneuver & CRITTER_MANEUVER_ENGAGING) != 0)) {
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

// SELFTEST_SCREENS=1 - opens all screens one by one, takes pictures of them and
// checks the speed. The main menu should always look the same. With `SCENE` these
// are screens of the game, without it - of the main menu.
struct ScreenStep {
    const char* name;
    int key;
    // Real time in ms.
    int wait;
    int speed;
};

static const ScreenStep menuSteps[] = {
    { "menu", -1, 3000, 1 },
    { "creditos", 'c', 6000, 1 },
    { "creditos-fim", -1, 45000, 12 },
    { "menu", 'z', 3000, 1 },
    { "selecao", 'n', 3000, 1 },
    { "selecao-2", KEY_ARROW_RIGHT, 2500, 1 },
    { "selecao-3", KEY_ARROW_RIGHT, 2500, 1 },
    { "ficha-modificar", 'm', 3000, 1 },
    { "ficha-nome", 'n', 2000, 1 },
    { "ficha", KEY_ESCAPE, 1500, 1 },
    { "ficha-idade", 'a', 2000, 1 },
    { "ficha-idade-mais", KEY_ARROW_RIGHT, 1500, 1 },
    { "ficha", KEY_ESCAPE, 1500, 1 },
    { "ficha-sexo", 's', 2000, 1 },
    { "ficha", KEY_ESCAPE, 1500, 1 },
    { "ficha-opcoes", 'o', 2000, 1 },
    { "ficha", KEY_ESCAPE, 1500, 1 },
    { "selecao", KEY_ESCAPE, 3000, 1 },
    { "ficha-nova", 'c', 3000, 1 },
    { "ficha-nova-aviso", 'd', 2000, 1 },
    { "ficha-nova", KEY_ESCAPE, 1500, 1 },
    { "selecao", KEY_ESCAPE, 3000, 1 },
    { "menu", 'b', 3000, 1 },
    { "carregar", 'l', 3000, 1 },
    { "carregar-2", KEY_ARROW_DOWN, 1500, 1 },
    { "menu", KEY_ESCAPE, 3000, 1 },
    { "ajustes", 'o', 2500, 1 },
    { "ajustes-2", KEY_ARROW_DOWN, 1000, 1 },
    { "ajustes-3", KEY_ARROW_DOWN, 1000, 1 },
    { "ajustes-4", KEY_ARROW_DOWN, 1000, 1 },
    { "menu", KEY_ESCAPE, 3000, 1 },
};

static const ScreenStep gameSteps[] = {
    { "jogo", -1, 3000, 1 },
    { "ajuda", KEY_F1, 3000, 1 },
    { "jogo", KEY_ESCAPE, 2000, 1 },
    { "opcoes", 'o', 2000, 1 },
    { "preferencias", 'p', 2500, 1 },
    { "opcoes", KEY_ESCAPE, 1500, 1 },
    { "guia", 'g', 2500, 1 },
    { "guia-2", KEY_ARROW_DOWN, 1500, 1 },
    { "guia-3", KEY_ARROW_DOWN, 1500, 1 },
    { "guia-4", KEY_ARROW_DOWN, 1500, 1 },
    { "guia-5", KEY_ARROW_DOWN, 1500, 1 },
    { "guia-6", KEY_ARROW_DOWN, 1500, 1 },
    { "guia-teclas", KEY_F1, 2500, 1 },
    { "guia-6", KEY_ESCAPE, 2000, 1 },
    { "opcoes", KEY_ESCAPE, 1500, 1 },
    { "jogo", KEY_ESCAPE, 1500, 1 },
    { "pipboy", 'p', 3000, 1 },
    { "jogo", KEY_ESCAPE, 1500, 1 },
    { "ficha", 'c', 3000, 1 },
    { "jogo", KEY_ESCAPE, 1500, 1 },
    { "inventario", 'i', 2500, 1 },
    { "jogo", KEY_ESCAPE, 1500, 1 },
    { "pericias", 's', 2000, 1 },
    { "jogo", KEY_ESCAPE, 1500, 1 },
    { "mapa", KEY_TAB, 2000, 1 },
    { "jogo", KEY_ESCAPE, 1500, 1 },
    { "salvar", KEY_F4, 3000, 1 },
    { "salvar-descricao", KEY_RETURN, 2000, 1 },
    { "salvar", KEY_ESCAPE, 1500, 1 },
    { "jogo", KEY_ESCAPE, 2000, 1 },
    { "carregar", KEY_F5, 3000, 1 },
    { "jogo", KEY_ESCAPE, 2000, 1 },
    { "sair", KEY_F10, 2000, 1 },
};

static size_t screenStep = 0;
static long screenStart = 0;
static int screenFrames = 0;
static bool screenNeedsPicture = false;

static const ScreenStep* screenSteps(size_t* countPtr)
{
    if (getenv("SELFTEST_SCREENS") == NULL) {
        return NULL;
    }
    bool isGame = getenv("SCENE") != NULL;
    *countPtr = isGame ? sizeof(gameSteps) / sizeof(*gameSteps) : sizeof(menuSteps) / sizeof(*menuSteps);
    return isGame ? gameSteps : menuSteps;
}

// SELFTEST_PICTURES=1 - keeps what is on the screen at this moment, 20 times.
void selftest_picture(const char* name)
{
    static int count = 0;
    if (getenv("SELFTEST_PICTURES") == NULL || count >= 20) return;
    pictureName = std::string(name) + "-" + std::to_string(count++);
}

// The picture is on the screen in `renderer`, but it was not shown yet.
void selftest_frame(SDL_Renderer* renderer)
{
    static std::map<std::string, SDL_Surface*> pictures;

    if (!pictureName.empty()) {
        int width;
        int height;
        SDL_GetRendererOutputSize(renderer, &width, &height);
        SDL_Surface* picture = SDL_CreateRGBSurfaceWithFormat(0, width, height, 24, SDL_PIXELFORMAT_BGR24);
        SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_BGR24, picture->pixels, picture->pitch);
        SDL_SaveBMP(picture, (pictureName + ".bmp").c_str());
        SDL_FreeSurface(picture);
        pictureName.clear();
        return;
    }

    // The first moments are used for loading and fading.
    if (screenStart != 0 && nowMs() - screenStart > 800) {
        screenFrames++;
    }
    if (!screenNeedsPicture) {
        return;
    }
    screenNeedsPicture = false;

    size_t count = 0;
    const ScreenStep* step = &(screenSteps(&count)[screenStep]);
    int width;
    int height;
    SDL_GetRendererOutputSize(renderer, &width, &height);
    SDL_Surface* picture = SDL_CreateRGBSurfaceWithFormat(0, width, height, 24, SDL_PIXELFORMAT_BGR24);
    SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_BGR24, picture->pixels, picture->pitch);

    char path[80];
    snprintf(path, sizeof(path), "tela-%02d-%s.bmp", (int)screenStep, step->name);
    SDL_SaveBMP(picture, path);

    double seconds = (nowMs() - screenStart - 800) / 1000.0;
    fprintf(stderr, "SCREEN %02d %s: %.0f fps", (int)screenStep, step->name, screenFrames / seconds);
    if (step->speed != 1) {
        fprintf(stderr, " with fast clock");
    }
    if (strcmp(step->name, "menu") == 0) {
        SDL_Surface* first = pictures[step->name];
        if (first == NULL) {
            pictures[step->name] = picture;
            picture = NULL;
        } else {
            int changed = 0;
            for (int y = 0; y < height; y++) {
                const unsigned char* a = (const unsigned char*)first->pixels + first->pitch * y;
                const unsigned char* b = (const unsigned char*)picture->pixels + picture->pitch * y;
                for (int x = 0; x < width; x++) {
                    changed += memcmp(a + x * 3, b + x * 3, 3) != 0 ? 1 : 0;
                }
            }
            fprintf(stderr, ", %d pixels are different%s", changed, changed * 500 > width * height ? " WRONG" : "");
        }
    }
    fprintf(stderr, "\n");
    if (picture != NULL) {
        SDL_FreeSurface(picture);
    }
}

static int screensInput(int keyCode)
{
    size_t count = 0;
    const ScreenStep* steps = screenSteps(&count);
    if (screenStart == 0) {
        screenStart = nowMs();
        snprintf(where, sizeof(where), "%s", steps[0].name);
        return -1;
    }

    static bool isPictureAsked = false;
    if (nowMs() - screenStart < steps[screenStep].wait || screenNeedsPicture) {
        return -1;
    }
    if (!isPictureAsked) {
        isPictureAsked = true;
        screenNeedsPicture = true;
        return -1;
    }

    isPictureAsked = false;
    if (++screenStep == count) {
        fprintf(stderr, "SCREENS DONE\n");
        fflush(stderr);
        _Exit(0);
    }
    clockSpeed = steps[screenStep].speed;
    snprintf(where, sizeof(where), "%s", steps[screenStep].name);
    screenStart = nowMs();
    screenFrames = 0;
    return steps[screenStep].key;
}

int selftest_input(int keyCode)
{
    static const bool isScreens = getenv("SELFTEST_SCREENS") != NULL;
    if (isScreens) {
        return screensInput(keyCode);
    }

    static const bool isArmed = getenv("SELFTEST_ARMED") != NULL;
    keyCode = selftest_choose_input(keyCode);
    if (isArmed && phase != PHASE_IDLE) {
        if (keyCode != -1) {
            recentKeys[recentKeysPosition] = keyCode;
            recentKeysPosition = (recentKeysPosition + 1) % 24;
        }
        selftest_check_hand();
    }
    return keyCode;
}

#ifndef _WIN32
static pthread_t gameThread;
#endif

static void watchdog()
{
    heartbeat = nowMs();
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        if (nowMs() - heartbeat > 120000) {
            fprintf(stderr, "SELFTEST HANG at %s\n", where);
            fflush(stderr);
#ifndef _WIN32
            // The report shows where the game is, not this thread.
            pthread_kill(gameThread, SIGABRT);
            std::this_thread::sleep_for(std::chrono::seconds(20));
#endif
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
    // SELFTEST_IN=4 - conversations of somebody who is not very smart.
    if (getenv("SELFTEST_IN") != NULL) stat_set_base(obj_dude, STAT_INTELLIGENCE, atoi(getenv("SELFTEST_IN")));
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

void text_object_test_move(int index, int x, int y);

// Two people talk at once, the third one is behind the edge of the screen.
static void speeches()
{
    static char texts[3][64] = { "N\xE3o gosto do seu tipo.", "V\xE1 embora daqui, agora!", "N\xE3o se esque\xE7""a do m\xE9""dico" };
    static const int colors[3] = { 31744, 992, 32328 };
    int middle = screenGetWidth() / 2;
    int places[3][2] = { { middle - 80, 150 }, { middle - 60, 154 }, { screenGetWidth() - 60, 200 } };
    int count = 0;
    text_object_set_base_delay(60.0);
    for (Object* obj = obj_find_first_at(map_elevation); obj != NULL && count < 3; obj = obj_find_next_at()) {
        // They do not say anything on their own.
        if (PID_TYPE(obj->pid) == OBJ_TYPE_SCENERY) {
            Rect rect;
            text_object_create(obj, texts[count], 101, colorTable[colors[count]], colorTable[0], &rect);
            text_object_test_move(count, places[count][0], places[count][1]);
            count++;
        }
    }
    tile_refresh_display();
}

void selftest_scene(const char* name)
{
    if (strcmp(name, "@speech") == 0) {
        speeches();
        return;
    }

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

// Something else happens while the character picks up an item with a weapon in
// the hand.
static void selftest_interrupt()
{
    int lost = 0;
    int total = 0;
    setPhase(PHASE_IDLE);
    map_load_idx(getenv("SELFTEST_MAP") != NULL ? atoi(getenv("SELFTEST_MAP")) : MAP_VAULT13);
    Object* pistol;
    obj_pid_new(&pistol, 8);
    obj_disconnect(pistol, NULL);
    item_add_force(obj_dude, pistol, 1);
    inven_wield(obj_dude, pistol, intface_is_item_right_hand() ? 1 : 0);
    intface_update_items(true);
    int fid = obj_dude->fid;
    fprintf(stderr, "INTERRUPT start fid %x\n", fid);

    Object* container = NULL;
    for (Object* obj = obj_find_first_at(map_elevation); obj != NULL; obj = obj_find_next_at()) {
        if (PID_TYPE(obj->pid) == OBJ_TYPE_ITEM && item_get_type(obj) == ITEM_TYPE_CONTAINER) {
            container = obj;
            fprintf(stderr, "INTERRUPT container %s pid %x tile %d\n", object_name(obj), obj->pid, obj->tile);
        }
    }
    if (container == NULL) return;

    for (int kind = 0; kind < 3; kind++) {
        for (int wait = 0; wait < 120; wait++) {
            obj_move_to_tile(obj_dude, tile_num_in_direction(container->tile, 2, 1), map_elevation, NULL);
            if (kind == 2) action_use_an_object(obj_dude, container);
            else action_get_an_object(obj_dude, container);
            int seen = 0;
            for (int index = 0; index < wait; index++) {
                get_input();
                SDL_Delay(1);
                if (wait == 119 && obj_dude->fid != seen) {
                    seen = obj_dude->fid;
                    fprintf(stderr, "INTERRUPT step %d fid %x\n", index, seen);
                }
            }
            if (kind == 1) register_clear(obj_dude);
            else anim_stop();
            for (int index = 0; index < 400 && anim_busy(obj_dude); index++) {
                get_input();
                SDL_Delay(1);
            }
            total++;
            if (((obj_dude->fid ^ fid) & 0xF000) != 0) {
                lost++;
                if (lost < 5) fprintf(stderr, "INTERRUPT lost weapon: kind %d wait %d fid %x\n", kind, wait, obj_dude->fid);
                obj_change_fid(obj_dude, fid, NULL);
            }
        }
        fprintf(stderr, "INTERRUPT kind %d: lost %d of %d\n", kind, lost, total);
    }
}

// Fights with a pistol on every map.
static void selftest_fight(int first, int last, int fights)
{
    for (int map = first; map <= last; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1) continue;
        int before = shots;
        for (int fight = 0; fight < fights; fight++) {
            setPhase(PHASE_IDLE);
            if (map_load_idx(map) == -1) break;
            boost(true);
            stat_set_base(obj_dude, STAT_AGILITY, 4 + rnd(7));
            for (int hand = 0; hand < 2; hand++) {
                Object* pistol;
                if (obj_pid_new(&pistol, 8) == 0) {
                    obj_disconnect(pistol, NULL);
                    item_add_force(obj_dude, pistol, 1);
                    inven_wield(obj_dude, pistol, hand);
                }
            }
            intface_update_items(true);

            std::vector<Object*> list;
            for (int elevation = 0; elevation < ELEVATION_COUNT; elevation++) {
                for (Object* obj = obj_find_first_at(elevation); obj != NULL; obj = obj_find_next_at()) {
                    if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && !critter_is_dead(obj)) list.push_back(obj);
                }
            }
            if (list.empty()) break;

            Object* target = list[rnd((int)list.size())];
            snprintf(where, sizeof(where), "map %d %s fight %d with %s at %d", map, name, fight, object_name(target), target->tile);
            if (target->elevation != map_elevation) map_set_elevation(target->elevation);
            obj_move_to_tile(obj_dude, tile_num_in_direction(target->tile, rnd(6), 1 + rnd(5)), target->elevation, NULL);
            tile_set_center(obj_dude->tile, TILE_SET_CENTER_REFRESH_WINDOW);

            STRUCT_664980 attack;
            memset(&attack, 0, sizeof(attack));
            attack.attacker = target;
            attack.defender = obj_dude;
            attack.maxDamage = 500;
            setPhase(PHASE_COMBAT);
            scripts_request_combat(&attack);
            scripts_check_state();
            frames(20);
        }
        fprintf(stderr, "SHOOT map %d %s shots %d stuck %d\n", map, name, shots - before, shotsStuck);
    }
    fprintf(stderr, "SHOOT DONE shots %d stuck %d\n", shots, shotsStuck);
}

static bool isBattle = false;
static int battleRemoved = 0;

static void battle_remove(Object* obj)
{
    battleRemoved++;
    combat_delete_critter(obj);
    register_clear(obj);
    if (rnd(2) == 0) {
        obj_erase_object(obj, NULL);
    } else {
        obj_turn_off(obj, NULL);
        obj_move_to_tile(obj, obj->tile, (map_elevation + 1) % ELEVATION_COUNT, NULL);
    }
}

// A script can take away its own critter when its turn begins.
void selftest_turn(Object* critter)
{
    if (isBattle && critter != obj_dude && rnd(60) == 0) {
        battle_remove(critter);
    }
}

// Takes somebody out of the fight, as scripts do.
static void battle_remove()
{
    std::vector<Object*> list;
    for (Object* obj = obj_find_first_at(map_elevation); obj != NULL; obj = obj_find_next_at()) {
        if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && !anim_busy(obj)) list.push_back(obj);
    }
    if (list.empty()) return;

    battle_remove(list[rnd((int)list.size())]);
}

// Items of the map: on the floor, in containers and in bodies. The ones who are
// alive are not counted, they come and go.
static int battle_items(std::map<int, int>* pids)
{
    int count = 0;
    for (int elevation = 0; elevation < ELEVATION_COUNT; elevation++) {
        for (Object* obj = obj_find_first_at(elevation); obj != NULL; obj = obj_find_next_at()) {
            if (PID_TYPE(obj->pid) == OBJ_TYPE_ITEM) {
                count++;
                (*pids)[obj->pid]++;
            }
            if (PID_TYPE(obj->pid) != OBJ_TYPE_CRITTER || (obj != obj_dude && critter_is_dead(obj))) {
                Inventory* inventory = &(obj->data.inventory);
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER || PID_TYPE(obj->pid) == OBJ_TYPE_ITEM) {
                    for (int index = 0; index < inventory->length; index++) {
                        int quantity = inventory->items[index].item->pid == PROTO_ID_MONEY ? 1 : inventory->items[index].quantity;
                        count += quantity;
                        (*pids)[inventory->items[index].item->pid] += quantity;
                    }
                }
            }
        }
    }
    return count;
}

// Everybody with all kinds of weapons against each other, and the player in the
// middle of it. Somebody leaves the fight from time to time. Bodies get old after
// that and what they carried has to be still there.
static int battleShots = 0;

static void selftest_battles(int first, int last, int fights)
{
    static const int weapons[] = { 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 16, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 45, 79, 94, 115, 116, 118, 120, 122, 143, 159, 160, 161, 162, 233, 234, 235, 236, 241, 242 };
    isBattle = true;
    int total = 0;
    int dead = 0;
    int lost = 0;
    for (int map = first; map <= last; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1) continue;
        for (int fight = 0; fight < fights; fight++) {
            snprintf(where, sizeof(where), "map %d %s before battle %d", map, name, fight);
            setPhase(PHASE_COMBAT);
            if (map_load_idx(map) == -1) break;
            boost(true);

            // The player gets up without a fight too.
            obj_dude->data.critter.combat.results |= DAM_KNOCKED_DOWN;
            frames(60);
            if (!isInCombat() && (obj_dude->data.critter.combat.results & DAM_KNOCKED_DOWN) != 0) {
                bool isBusy = anim_busy(obj_dude) != 0;
                bool isDisabled = game_ui_is_disabled();
                frames(300);
                // Windows opened by the robot can take all that time.
                setPhase(PHASE_IDLE);
                frames(30);
                setPhase(PHASE_COMBAT);
                bool isDown = (obj_dude->data.critter.combat.results & DAM_KNOCKED_DOWN) != 0;
                fprintf(stderr, "%s: the player gets up late, busy %d, no interface %d, hidden %d, still down %d, %s\n", isDown && !isInCombat() ? "SELFTEST FAIL" : "BATTLE", isBusy, isDisabled, (obj_dude->flags & OBJECT_HIDDEN) != 0, isDown, where);
            }

            std::vector<Object*> list;
            for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && !critter_is_dead(obj)) list.push_back(obj);
            }
            if (list.empty()) break;

            Object* first_one = list[rnd((int)list.size())];
            if (first_one->elevation != map_elevation) map_set_elevation(first_one->elevation);
            obj_move_to_tile(obj_dude, tile_num_in_direction(first_one->tile, rnd(6), 1 + rnd(5)), first_one->elevation, NULL);
            tile_set_center(obj_dude->tile, TILE_SET_CENTER_REFRESH_WINDOW);

            list.push_back(obj_dude);
            for (Object* obj : list) {
                if (obj->elevation != map_elevation || (obj != obj_dude && rnd(3) == 0)) continue;
                Object* weapon;
                if (critter_body_type(obj) == BODY_TYPE_BIPED && obj_pid_new(&weapon, weapons[rnd(sizeof(weapons) / sizeof(weapons[0]))]) == 0) {
                    obj_disconnect(weapon, NULL);
                    if (item_w_max_ammo(weapon) > 0) item_w_set_curr_ammo(weapon, 1 + rnd(item_w_max_ammo(weapon)));
                    item_add_force(obj, weapon, 1 + rnd(3));
                    // The player holds one of them, as the inventory window does.
                    if (obj == obj_dude) {
                        Inventory* inventory = &(obj->data.inventory);
                        for (int index = 0; index < inventory->length; index++) {
                            if (inventory->items[index].item == weapon) inventory->items[index].quantity = 1;
                        }
                    }
                    inven_wield(obj, weapon, obj == obj_dude ? intface_is_item_right_hand() : 1);
                }
                if (obj != obj_dude) {
                    if (rnd(3) == 0) obj->data.critter.hp = 1 + rnd(20);
                    obj->data.critter.combat.team = rnd(4);
                    if (rnd(2) == 0) obj_attempt_placement(obj, obj_dude->tile, map_elevation, 1 + rnd(4));
                }
            }
            intface_update_items(true);
            frames(5);

            // Somebody could have been taken away since then.
            list.clear();
            for (Object* obj = obj_find_first_at(map_elevation); obj != NULL; obj = obj_find_next_at()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && !critter_is_dead(obj)) list.push_back(obj);
            }
            if (list.empty()) continue;
            first_one = list[rnd((int)list.size())];
            Object* second_one = rnd(2) == 0 ? obj_dude : list[rnd((int)list.size())];
            snprintf(where, sizeof(where), "map %d %s battle %d: %s and %s", map, name, fight, object_name(first_one), object_name(second_one));

            heartbeat = nowMs();
            battleShots += combat_selftest_shots();
            heartbeat = nowMs();

            STRUCT_664980 attack;
            memset(&attack, 0, sizeof(attack));
            attack.attacker = first_one;
            attack.defender = second_one == first_one ? obj_dude : second_one;
            attack.maxDamage = 30000;
            attack.field_1C = 1;
            setPhase(PHASE_COMBAT);
            scripts_request_combat(&attack);
            scripts_check_state();
            frames(120);
            scripts_selftest_check();
            total++;

            if (game_ui_is_disabled()) {
                fprintf(stderr, "SELFTEST FAIL: the interface is off after %s\n", where);
                game_ui_enable();
            }
            if (isInCombat()) continue;

            int bodies = 0;
            for (Object* obj = obj_find_first_at(map_elevation); obj != NULL; obj = obj_find_next_at()) {
                if (PID_TYPE(obj->pid) != OBJ_TYPE_CRITTER) continue;
                if (critter_is_dead(obj)) {
                    bodies++;
                } else if ((obj->data.critter.combat.results & (DAM_KNOCKED_OUT | DAM_KNOCKED_DOWN)) == DAM_KNOCKED_DOWN) {
                    fprintf(stderr, "SELFTEST FAIL: %s (%x) is still on the floor after %s\n", object_name(obj), obj->pid, where);
                }
            }
            dead += bodies;

            if (rnd(2) == 0) {
                boost(true);
                std::map<int, int> before;
                std::map<int, int> later;
                int items = battle_items(&before);
                map_load_idx(map == 0 ? 1 : 0);
                inc_game_time_in_seconds(86400 * (7 + rnd(20)));
                queue_process();
                map_load_idx(map);
                int after = battle_items(&later);
                if (after < items) {
                    lost++;
                    fprintf(stderr, "BATTLE items %d, %d after some days, %d bodies: %s\n", items, after, bodies, where);
                    for (auto& item : before) {
                        if (later[item.first] < item.second) {
                            fprintf(stderr, "BATTLE   %d x %d, %d left: %s\n", item.first, item.second, later[item.first], proto_name(item.first));
                        }
                    }
                }
            }
        }
        fprintf(stderr, "BATTLE map %d %s fights %d bodies %d removed %d\n", map, name, total, dead, battleRemoved);
    }
    fprintf(stderr, "BATTLE DONE fights %d bodies %d removed %d lost %d shots %d\n", total, dead, battleRemoved, lost, battleShots);
}

// Stands next to every critter, moves the mouse over it and checks that it can
// be chosen as a target.
static void selftest_aim(int first, int last)
{
    int critters = 0;
    int points = 0;
    int bad = 0;
    int blocked = 0;
    int outside = 0;
    for (int map = first; map <= last; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1 || map_load_idx(map) == -1) continue;
        int mapCritters = 0;
        int mapBad = 0;
        for (int elevation = 0; elevation < ELEVATION_COUNT; elevation++) {
            std::vector<Object*> list;
            for (Object* obj = obj_find_first_at(elevation); obj != NULL; obj = obj_find_next_at()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && !critter_is_dead(obj) && (obj->flags & OBJECT_HIDDEN) == 0) list.push_back(obj);
            }
            if (list.empty()) continue;
            if (elevation != map_elevation) map_set_elevation(elevation);

            for (Object* obj : list) {
                for (int rotation = 0; rotation < 6; rotation += 1) {
                    int tile = tile_num_in_direction(obj->tile, rotation, 1 + rotation % 3);
                    if (obj_blocking_at(NULL, tile, elevation) != NULL) continue;
                    obj_move_to_tile(obj_dude, tile, elevation, NULL);
                    tile_set_center(tile, TILE_SET_CENTER_REFRESH_WINDOW);

                    Rect rect;
                    obj_bound(obj, &rect);
                    int checked = 0;
                    int missed = 0;
                    int missedX = 0;
                    int missedY = 0;
                    for (int y = rect.uly; y <= rect.lry; y += 5) {
                        for (int x = rect.ulx; x <= rect.lrx; x += 5) {
                            if (x < 0 || y < 0 || x >= screenGetWidth() || y >= screenGetHeight() - INTERFACE_BAR_HEIGHT) continue;
                            if ((obj_intersects_with(obj, x, y) & 0x01) == 0) continue;
                            mouse_set_position(x, y);
                            checked++;
                            if (object_under_mouse(OBJ_TYPE_CRITTER, false, elevation) == NULL) {
                                missed++;
                                missedX = x;
                                missedY = y;
                            }
                        }
                    }
                    points += checked;
                    if (checked == 0) {
                        outside++;
                        if (outside < 20) fprintf(stderr, "AIM outside %s elev %d %s tile %d from %d rect %d,%d %d,%d\n", name, elevation, object_name(obj), obj->tile, tile, rect.ulx, rect.uly, rect.lrx, rect.lry);
                    }
                    if (missed != 0) {
                        bad++;
                        mapBad++;
                        if (bad < 60) fprintf(stderr, "AIM missed %s elev %d %s tile %d from %d center %d: %d of %d, last at %d,%d\n", name, elevation, object_name(obj), obj->tile, tile, tile_center_tile, missed, checked, missedX, missedY);
                    }
                    if (combat_is_shot_blocked(obj_dude, obj_dude->tile, obj->tile, obj, NULL)) blocked++;
                }
                critters++;
                mapCritters++;
            }
        }
        fprintf(stderr, "AIM map %d %s critters %d bad %d\n", map, name, mapCritters, mapBad);
    }
    fprintf(stderr, "AIM DONE critters %d points %d bad %d outside %d blocked %d\n", critters, points, bad, outside, blocked);
}

void battle_input()
{
    if (isBattle && rnd(150) == 0 && !game_ui_is_disabled()) {
        battle_remove();
    }
}

// Companions: the four of them go through every map, with fights, saving and
// loading, also in the middle of a fight.
static bool isParty = false;
static int partySaves = 0;
static int partyBodies = 0;
static std::vector<int> partyPids;

static std::map<int, int> party_items(Object* critter)
{
    std::map<int, int> items;
    Inventory* inventory = &(critter->data.inventory);
    for (int index = 0; index < inventory->length; index++) {
        items[inventory->items[index].item->pid] += inventory->items[index].quantity;
    }
    return items;
}

static void party_check(const char* when, bool isArrival)
{
    for (int pid : partyPids) {
        Object* member = partyMemberFindObjFromPid(pid);
        if (member == NULL) continue;

        int count = 0;
        for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
            count += obj->pid == pid ? 1 : 0;
        }

        std::string problem;
        Script* script;
        if (count != 1) problem = std::to_string(count) + " of them";
        else if (scr_ptr(member->sid, &script) == -1) problem = "no script";
        else if (critter_is_dead(member)) problem = "dead and in the party";
        else if (member->tile == -1) problem = "nowhere";
        else if (isArrival && member->elevation != obj_dude->elevation) problem = "on another floor";
        else if (isArrival && tile_dist(member->tile, obj_dude->tile) > 12) problem = "far, " + std::to_string(tile_dist(member->tile, obj_dude->tile));
        else if (isArrival && obj_blocking_at(member, member->tile, member->elevation) != NULL) problem = "inside of something";
        if (!problem.empty()) {
            fprintf(stderr, "SELFTEST FAIL: %s %s, %s, %s\n", proto_name(pid), problem.c_str(), when, where);
        }
    }
}

// Bodies of companions, and what is in them.
static std::map<int, int> party_bodies()
{
    std::map<int, int> items;
    for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
        if (std::find(partyPids.begin(), partyPids.end(), obj->pid) != partyPids.end() && critter_is_dead(obj)) {
            items[-obj->pid]++;
            for (auto& it : party_items(obj)) items[it.first] += it.second;
        }
    }
    return items;
}

// Everything a saved game has to bring back.
static std::vector<std::string> state_now()
{
    std::vector<std::string> lines;
    script_state_describe(lines);
    for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
        int type = PID_TYPE(obj->pid);
        if (type != OBJ_TYPE_CRITTER && type != OBJ_TYPE_ITEM && type != OBJ_TYPE_SCENERY) continue;
        std::string line = "object " + std::to_string(obj == obj_dude ? 0 : obj->id) + " " + std::to_string(obj->pid);
        if (type == OBJ_TYPE_CRITTER) {
            CritterCombatData& combat = obj->data.critter.combat;
            line += " hp " + std::to_string(obj->data.critter.hp) + " team " + std::to_string(combat.team) + " ai " + std::to_string(combat.aiPacket) + " results " + std::to_string(combat.results);
        }
        line += " at " + std::to_string(obj->tile) + " " + std::to_string(obj->elevation) + " hidden " + std::to_string(obj->flags & OBJECT_HIDDEN);
        if (type != OBJ_TYPE_SCENERY) {
            std::map<int, int> items;
            Inventory* inventory = &(obj->data.inventory);
            for (int index = 0; index < inventory->length; index++) items[inventory->items[index].item->pid] += inventory->items[index].quantity;
            for (auto& it : items) line += " " + std::to_string(it.second) + "x" + std::to_string(it.first);
        }
        lines.push_back(line);
    }
    for (int var = 0; var < num_game_global_vars; var++) lines.push_back("gvar " + std::to_string(var) + " = " + std::to_string(game_get_global_var(var)));
    for (int var = 0; var < num_map_global_vars; var++) lines.push_back("mvar " + std::to_string(var) + " = " + std::to_string(map_global_vars[var]));
    for (Script* script : scr_get_all()) {
        for (int var = 0; var < script->scr_num_local_vars && script->scr_local_var_offset >= 0; var++) {
            lines.push_back("lvar " + std::to_string(SID_TYPE(script->scr_id) == SCRIPT_TYPE_SYSTEM ? 0 : script->scr_id) + " " + std::to_string(var) + " = " + std::to_string(map_local_vars[script->scr_local_var_offset + var]));
        }
    }
    std::sort(lines.begin(), lines.end());
    return lines;
}

static int stateChanges = 0;

static void state_compare(const std::vector<std::string>& before, const std::vector<std::string>& after)
{
    std::vector<std::string> lost;
    std::vector<std::string> found;
    std::set_difference(before.begin(), before.end(), after.begin(), after.end(), std::back_inserter(lost));
    std::set_difference(after.begin(), after.end(), before.begin(), before.end(), std::back_inserter(found));
    for (const std::string& line : lost) fprintf(stderr, "STATE - %s, %s\n", line.c_str(), where);
    for (const std::string& line : found) fprintf(stderr, "STATE + %s, %s\n", line.c_str(), where);
    stateChanges += (int)std::max(lost.size(), found.size());
}

static void party_save_and_load(const char* when, bool isLoading)
{
    std::map<int, std::map<int, int>> items;
    std::map<int, int> hits;
    int count = getPartyMemberCount();
    for (int pid : partyPids) {
        Object* member = partyMemberFindObjFromPid(pid);
        if (member != NULL) {
            items[pid] = party_items(member);
            hits[pid] = member->data.critter.hp;
        }
    }

    std::map<int, int> bodies = party_bodies();
    if (AutoSaveGame() != 1) {
        fprintf(stderr, "SELFTEST FAIL: save, %s, %s\n", when, where);
        return;
    }
    if (!isLoading) return;

    if (selftest_load_autosave() == -1) {
        fprintf(stderr, "SELFTEST FAIL: load, %s, %s\n", when, where);
        return;
    }

    partySaves++;
    partyBodies += bodies.empty() ? 0 : 1;
    if (party_bodies() != bodies) {
        fprintf(stderr, "SELFTEST FAIL: the body of a companion changed after loading, %s, %s\n", when, where);
    }
    if (getPartyMemberCount() != count) {
        fprintf(stderr, "SELFTEST FAIL: %d companions before loading and %d after, %s, %s\n", count, getPartyMemberCount(), when, where);
    }
    for (auto& it : items) {
        Object* member = partyMemberFindObjFromPid(it.first);
        if (member == NULL) continue;
        if (party_items(member) != it.second) {
            fprintf(stderr, "SELFTEST FAIL: %s has other items after loading, %s, %s\n", proto_name(it.first), when, where);
        }
        if (member->data.critter.hp != hits[it.first]) {
            fprintf(stderr, "SELFTEST FAIL: %s has %d hit points after loading, had %d, %s, %s\n", proto_name(it.first), member->data.critter.hp, hits[it.first], when, where);
        }
    }
    party_check(when, false);
}

// The player loads with a key, and so does the robot: other places which read the
// keys, like the change of weapons, cannot load a game.
static bool party_input()
{
    return isParty && isInCombat() && !game_ui_is_disabled() && rnd(80) == 0;
}

bool selftest_quick_load()
{
    if (!isParty) return false;
    party_save_and_load("in the fight", rnd(2) == 0);
    // Removed scripts could take away the request to go on with the fight.
    if (rnd(4) == 0) scripts_clear_state();
    return true;
}

static void party_recruit()
{
    static const char* names[] = { "Ian", "Tycho", "Katja", "Dogmeat" };
    for (int map = 0; map < MAP_COUNT && getPartyMemberCount() < 5; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1 || map_load_idx(map) == -1) continue;
        std::vector<Object*> found;
        for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
            if (PID_TYPE(obj->pid) != OBJ_TYPE_CRITTER || critter_is_dead(obj) || isPartyMember(obj)) continue;
            for (const char* wanted : names) {
                if (strcmp(proto_name(obj->pid), wanted) == 0) found.push_back(obj);
            }
        }
        for (Object* obj : found) {
            int rc = partyMemberAdd(obj);
            if (isPartyMember(obj)) {
                partyPids.push_back(obj->pid);
                obj_attempt_placement(obj, obj_dude->tile, obj_dude->elevation, 1);
                fprintf(stderr, "PARTY %s (%x) from map %d, rc %d, now %d\n", proto_name(obj->pid), obj->pid, map, rc, getPartyMemberCount());
            }
        }
    }
}

// The fight of a save goes on in the next frame, and the player cannot leave the
// map before that.
static void party_finish_fight()
{
    for (int index = 0; index < 50 && isInCombat(); index++) {
        frames(2);
    }
    if (isInCombat()) {
        fprintf(stderr, "SELFTEST FAIL: the fight does not end, %s\n", where);
        combat_selftest_state(where);
    }
}

static void selftest_party(int first, int last)
{
    partyPids.clear();
    party_recruit();
    isParty = true;
    for (int map = first; map <= last; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1) continue;
        if (getPartyMemberCount() < 3) {
            partyPids.clear();
            party_recruit();
        }

        snprintf(where, sizeof(where), "map %d %s", map, name);
        setPhase(PHASE_IDLE);
        if (map_load_idx(map) == -1) continue;
        boost(true);
        for (int pid : partyPids) {
            Object* member = partyMemberFindObjFromPid(pid);
            if (member != NULL) critter_adjust_hits(member, 999);
        }
        // Nobody starts there in the game, the way in is the elevator. The tour of the
        // arrivals has the real places.
        if (map != MAP_MSTRLR34) party_check("arriving", true);
        // Without keys a fight which starts by itself never ends.
        setPhase(PHASE_COMBAT);
        frames(20);
        party_finish_fight();
        if (!isInCombat()) party_save_and_load("walking", true);

        for (int fight = 0; fight < 3; fight++) {
            std::vector<Object*> list;
            for (Object* obj = obj_find_first_at(map_elevation); obj != NULL; obj = obj_find_next_at()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && !isPartyMember(obj) && !critter_is_dead(obj)) list.push_back(obj);
            }
            if (list.empty()) break;
            Object* enemy = list[rnd((int)list.size())];
            obj_attempt_placement(obj_dude, enemy->tile, enemy->elevation, 3);
            snprintf(where, sizeof(where), "map %d %s fight %d with %s", map, name, fight, object_name(enemy));
            enemy->data.critter.combat.team = 3;
            // Sometimes one of them is about to die.
            Object* weak = rnd(3) == 0 && !partyPids.empty() ? partyMemberFindObjFromPid(partyPids[rnd((int)partyPids.size())]) : NULL;
            if (weak != NULL) {
                weak->data.critter.hp = 1;
                obj_attempt_placement(weak, enemy->tile, enemy->elevation, 1);
            }
            STRUCT_664980 attack;
            memset(&attack, 0, sizeof(attack));
            attack.attacker = enemy;
            attack.defender = obj_dude;
            attack.maxDamage = 30000;
            setPhase(PHASE_COMBAT);
            scripts_request_combat(&attack);
            scripts_check_state();
            frames(60);
            party_finish_fight();
            party_check("after the fight", false);
            if (!isInCombat() && !party_bodies().empty()) party_save_and_load("after a death", true);
            if (map_get_index_number() != map) break;
        }
        fprintf(stderr, "PARTY ok map %d %s members %d saves %d, %d with a body\n", map, name, getPartyMemberCount() - 1, partySaves, partyBodies);
    }
}

// Every place where the game leaves the player: exits of the maps and elevators.
// Nobody can arrive inside of something.
struct Arrival {
    int map;
    int tile;
    int elevation;
    int rotation;
    std::string from;
};

static void selftest_arrivals()
{
    std::map<std::string, Arrival> arrivals;
    partyPids.clear();
    party_recruit();

    for (int map = 0; map < MAP_COUNT; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1 || map_load_idx(map) == -1) continue;
        for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
            if (obj->pid < 0x5000010 || obj->pid > 0x5000017 || obj->data.misc.map <= 0) continue;
            Arrival exit = { obj->data.misc.map, obj->data.misc.tile, obj->data.misc.elevation, obj->data.misc.rotation, name };
            arrivals[std::to_string(exit.map) + " " + std::to_string(exit.tile) + " " + std::to_string(exit.elevation)] = exit;
        }
    }
    for (int elevator = 0; elevator < ELEVATOR_COUNT; elevator++) {
        for (int level = 0; level < 4; level++) {
            Arrival exit = { 0, 0, 0, 0, "elevator " + std::to_string(elevator) };
            if (elevator_selftest_exit(elevator, level, &(exit.map), &(exit.elevation), &(exit.tile))) {
                arrivals[std::to_string(exit.map) + " " + std::to_string(exit.tile) + " " + std::to_string(exit.elevation)] = exit;
            }
        }
    }

    for (auto& it : arrivals) {
        Arrival& arrival = it.second;
        // These open the world map.
        if (arrival.map <= 0) continue;
        heartbeat = nowMs();
        char name[32] = "";
        map_get_name_idx(name, arrival.map);
        snprintf(where, sizeof(where), "map %d %s tile %d floor %d, from %s", arrival.map, name, arrival.tile, arrival.elevation, arrival.from.c_str());
        if (getPartyMemberCount() < 3) {
            partyPids.clear();
            party_recruit();
        }

        MapTransition transition = { arrival.map, arrival.elevation, arrival.tile, arrival.rotation };
        map_leave_map(&transition);
        map_check_state();
        fprintf(stderr, "ARRIVAL %s, player at %d floor %d\n", where, obj_dude->tile, obj_dude->elevation);
        if (map_get_index_number() != arrival.map) {
            fprintf(stderr, "SELFTEST FAIL: other map, %s\n", where);
            continue;
        }
        Object* wall = obj_blocking_at(obj_dude, obj_dude->tile, obj_dude->elevation);
        if (wall != NULL) {
            fprintf(stderr, "SELFTEST FAIL: the player is inside of %x %s, %s\n", wall->pid, object_name(wall), where);
        }
        int ways = 0;
        for (int rotation = 0; rotation < 6; rotation++) {
            ways += obj_blocking_at(obj_dude, tile_num_in_direction(obj_dude->tile, rotation, 1), obj_dude->elevation) == NULL ? 1 : 0;
        }
        if (ways == 0) fprintf(stderr, "SELFTEST FAIL: the player cannot leave the tile, %s\n", where);
        party_check("arriving", true);
    }
    fprintf(stderr, "ARRIVALS %d\n", (int)arrivals.size());
}

// Windows with items: inventory, containers, bodies, stealing and barter. Things
// are dragged to random places. Nothing can appear or go away, and the armor class
// has to follow the armor.
static int windowInputs = 0;
static bool isOwnInventory = false;
static int windowCount = 0;
static int windowMoved = 0;
static std::map<int, int> windowMine;
static std::map<int, int> windowItems;
static int windowArmor[1 + 2 * 7];

static void window_count(Object* obj, int quantity, std::map<int, int>* items)
{
    int type = item_get_type(obj);
    if (type == ITEM_TYPE_AMMO) {
        (*items)[obj->pid] += (quantity - 1) * item_w_max_ammo(obj) + item_w_curr_ammo(obj);
    } else {
        (*items)[obj->pid] += quantity;
        if (type == ITEM_TYPE_WEAPON && item_w_max_ammo(obj) > 0 && item_w_curr_ammo(obj) > 0) {
            (*items)[item_w_ammo_pid(obj)] += quantity * item_w_curr_ammo(obj);
        }
    }
}

static void window_count_inventory(Object* owner, std::map<int, int>* items)
{
    Inventory* inventory = &(owner->data.inventory);
    for (int index = 0; index < inventory->length; index++) {
        Object* item = inventory->items[index].item;
        window_count(item, inventory->items[index].quantity, items);
        if (item_get_type(item) == ITEM_TYPE_CONTAINER) window_count_inventory(item, items);
    }
}

static std::map<int, int> window_world()
{
    std::map<int, int> items;
    for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
        int type = PID_TYPE(obj->pid);
        if (type == OBJ_TYPE_ITEM) window_count(obj, 1, &items);
        if (type == OBJ_TYPE_CRITTER || (type == OBJ_TYPE_ITEM && item_get_type(obj) == ITEM_TYPE_CONTAINER)) window_count_inventory(obj, &items);
    }
    for (auto it = items.begin(); it != items.end();) it = it->second == 0 ? items.erase(it) : std::next(it);
    return items;
}

// What is left of the armor class and resistances without the armor.
static void window_armor(int* values)
{
    Object* armor = inven_worn(obj_dude);
    values[0] = stat_get_bonus(obj_dude, STAT_ARMOR_CLASS) - (armor != NULL ? item_ar_ac(armor) : 0);
    for (int type = 0; type < 7; type++) {
        values[1 + type] = stat_get_bonus(obj_dude, STAT_DAMAGE_RESISTANCE + type) - (armor != NULL ? item_ar_dr(armor, type) : 0);
        values[8 + type] = stat_get_bonus(obj_dude, STAT_DAMAGE_THRESHOLD + type) - (armor != NULL ? item_ar_dt(armor, type) : 0);
    }
}

void selftest_window(bool isOpening, const char* name)
{
    if (getenv("SELFTEST") == NULL) return;
    if (isOpening) {
        isWindow = true;
        windowInputs = 0;
        isOwnInventory = strcmp(name, "inventory") == 0;
        windowItems = window_world();
        windowMine.clear();
        window_count_inventory(obj_dude, &windowMine);
        window_armor(windowArmor);
        return;
    }

    isWindow = false;
    windowCount++;
    std::map<int, int> mine;
    window_count_inventory(obj_dude, &mine);
    windowMoved += mine != windowMine ? 1 : 0;
    std::map<int, int> items = window_world();
    for (auto& it : windowItems) {
        if (items[it.first] != it.second) {
            fprintf(stderr, "SELFTEST FAIL: %s, %d of %s (%d) before and %d after, %s\n", name, it.second, proto_name(it.first), it.first, items[it.first], where);
        }
    }
    for (auto& it : items) {
        if (it.second != 0 && windowItems.find(it.first) == windowItems.end()) {
            fprintf(stderr, "SELFTEST FAIL: %s, %d of %s (%d) came from nowhere, %s\n", name, it.second, proto_name(it.first), it.first, where);
        }
    }

    int armor[1 + 2 * 7];
    window_armor(armor);
    if (memcmp(armor, windowArmor, sizeof(armor)) != 0) {
        fprintf(stderr, "SELFTEST FAIL: %s, armor class without armor was %d and is %d, %s\n", name, windowArmor[0], armor[0], where);
    }

    static const int flags[] = { OBJECT_IN_LEFT_HAND, OBJECT_IN_RIGHT_HAND, OBJECT_WORN };
    for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
        if (PID_TYPE(obj->pid) != OBJ_TYPE_CRITTER) continue;
        for (int flag : flags) {
            int count = 0;
            Inventory* inventory = &(obj->data.inventory);
            for (int index = 0; index < inventory->length; index++) {
                if ((inventory->items[index].item->flags & flag) != 0) {
                    // Others hold the whole stack, such as their grenades.
                    count += obj == obj_dude ? inventory->items[index].quantity : 1;
                }
            }
            if (count > 1) fprintf(stderr, "SELFTEST FAIL: %s, %s has %d things in the same place (%x), %s\n", name, object_name(obj), count, flag, where);
        }
    }
}

bool selftest_quick_move()
{
    return isWindow && rnd(4) == 0;
}

int inventory_selftest_rows();

static int window_choose_input()
{
    windowInputs++;
    int chance = rnd(100);
    if (windowInputs > 150 && chance < 30) return KEY_ESCAPE;
    if (windowInputs > 400) return rnd(2) == 0 ? KEY_ESCAPE : KEY_RETURN;
    if (chance < 55) {
        static const int first[] = { 1000, 1000, 2000, 2000, 2300, 2400 };
        int key = first[rnd(6)] + rnd(inventory_selftest_rows());
        if (isOwnInventory && rnd(4) == 0) key = 1006 + rnd(3);
        mouse_set_position(screenGetWidth() / 2 - 320 + rnd(640), screenGetHeight() / 2 - 240 + rnd(480));
        mouse_simulate_input(0, 0, MOUSE_STATE_LEFT_BUTTON_DOWN);
        return key;
    }
    static const int keys[] = { KEY_ARROW_UP, KEY_ARROW_DOWN, KEY_CTRL_ARROW_UP, KEY_CTRL_ARROW_DOWN, KEY_RETURN, KEY_RETURN, KEY_1, KEY_2, KEY_9, KEY_UPPERCASE_A, KEY_LOWERCASE_M, 2500, 2501, KEY_PAGE_UP, KEY_PAGE_DOWN, KEY_PAGE_DOWN, KEY_CTRL_PAGE_UP, KEY_CTRL_PAGE_DOWN, KEY_CTRL_PAGE_DOWN };
    if (chance < 90) return keys[rnd((int)(sizeof(keys) / sizeof(keys[0])))];
    return -1;
}

int inventory_selftest_worn(Object** items);

// Finds the action after which something is missing.
static void window_check_input(int next, int x, int y)
{
    static std::string recent[4];
    static bool isReported = false;
    if (windowInputs == 1) isReported = false;
    if (!isReported && isOwnInventory) {
        std::map<int, int> items = window_world();
        Object* worn[3];
        int count = inventory_selftest_worn(worn);
        for (int index = 0; index < count; index++) {
            window_count(worn[index], 1, &items);
            if (item_get_type(worn[index]) == ITEM_TYPE_CONTAINER) window_count_inventory(worn[index], &items);
        }
        for (auto& it : windowItems) {
            if (items[it.first] != it.second) {
                fprintf(stderr, "WINDOW %s: %d, was %d, after %s / %s / %s / %s, %s\n", proto_name(it.first), items[it.first], it.second, recent[0].c_str(), recent[1].c_str(), recent[2].c_str(), recent[3].c_str(), where);
                isReported = true;
            }
        }
    }
    for (int index = 0; index < 3; index++) recent[index] = recent[index + 1];
    recent[3] = std::to_string(next) + " at " + std::to_string(x) + " " + std::to_string(y);
}

static int window_input()
{
    int key = window_choose_input();
    int x;
    int y;
    mouse_get_position(&x, &y);
    window_check_input(key, x - screenGetWidth() / 2 + 320, y - screenGetHeight() / 2 + 240);
    return key;
}

static void window_gift(Object* owner, int kinds)
{
    int max = proto_max_id(OBJ_TYPE_ITEM);
    for (int index = 0; index < kinds; index++) {
        Object* item;
        int pid = index == 0 ? PROTO_ID_MONEY : 1 + rnd(max - 1);
        if (obj_pid_new(&item, pid) != 0) continue;
        // Furniture has no picture for the inventory and is never there.
        if (item_inv_fid(item) == -1) {
            obj_erase_object(item, NULL);
            continue;
        }
        obj_disconnect(item, NULL);
        int type = item_get_type(item);
        if ((type == ITEM_TYPE_AMMO || type == ITEM_TYPE_WEAPON) && item_w_max_ammo(item) > 0) {
            item_w_set_curr_ammo(item, 1 + rnd(item_w_max_ammo(item)));
        }
        int quantity = pid == PROTO_ID_MONEY ? 1 + rnd(900) : 1 + rnd(type == ITEM_TYPE_CONTAINER ? 1 : 6);
        if (item_add_force(owner, item, quantity) != 0) {
            obj_erase_object(item, NULL);
            continue;
        }
        if (type == ITEM_TYPE_CONTAINER && kinds > 2) window_gift(item, 2);
    }
}

static void window_empty(Object* owner)
{
    Inventory* inventory = &(owner->data.inventory);
    while (inventory->length > 0) {
        Object* item = inventory->items[0].item;
        if (item_remove_mult(owner, item, inventory->items[0].quantity) != 0) break;
        obj_erase_object(item, NULL);
    }
}

// The player carries one of each item of the game, saves and loads.
static void selftest_carry_everything()
{
    snprintf(where, sizeof(where), "one of each item");
    setPhase(PHASE_IDLE);
    if (map_load_idx(MAP_SHADYW) == -1) return;
    window_empty(obj_dude);
    int scripts = 0;
    for (int pid = 1; pid < proto_max_id(OBJ_TYPE_ITEM); pid++) {
        Object* item;
        if (obj_pid_new(&item, pid) != 0) continue;
        if (item_inv_fid(item) == -1) {
            obj_erase_object(item, NULL);
            continue;
        }
        obj_disconnect(item, NULL);
        if (item_add_force(obj_dude, item, 1) != 0) {
            obj_erase_object(item, NULL);
            continue;
        }
        scripts += item->sid != -1 ? 1 : 0;
    }

    int count = obj_dude->data.inventory.length;
    std::vector<std::string> before = state_now();
    int result = AutoSaveGame() == 1 ? selftest_load_autosave() : -2;
    fprintf(stderr, "%s everything: %d items, %d with a script, result %d\n", result == -1 || result == -2 ? "SELFTEST FAIL:" : "CARRY", count, scripts, result);
    if (result != -1 && result != -2) state_compare(before, state_now());
    fprintf(stderr, "STATE changes %d\n", stateChanges);
    window_empty(obj_dude);
}

static void selftest_windows(int first, int last)
{
    for (int map = first; map <= last; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1) continue;
        snprintf(where, sizeof(where), "map %d %s", map, name);
        setPhase(PHASE_IDLE);
        if (map_load_idx(map) == -1) continue;
        boost(true);
        for (int index = 0; index < 24; index++) {
            heartbeat = nowMs();
            std::vector<Object*> targets;
            for (Object* obj = obj_find_first_at(map_elevation); obj != NULL; obj = obj_find_next_at()) {
                if (obj == obj_dude) continue;
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER) targets.push_back(obj);
                if (PID_TYPE(obj->pid) == OBJ_TYPE_ITEM && item_get_type(obj) == ITEM_TYPE_CONTAINER) targets.push_back(obj);
            }

            if (index % 8 == 0) {
                // The armor leaves its bonus behind when it is not taken off.
                Object* armor = inven_worn(obj_dude);
                if (armor != NULL) adjust_ac(obj_dude, armor, NULL);
                window_empty(obj_dude);
                window_gift(obj_dude, 8);
            }

            int kind = targets.empty() ? 0 : rnd(4);
            Object* target = kind == 0 ? NULL : targets[rnd((int)targets.size())];
            if (target != NULL && rnd(3) == 0) window_gift(target, 4);
            if (kind == 0) {
                selftest_window(true, "inventory");
                handle_inventory();
                selftest_window(false, "inventory");
            } else if (PID_TYPE(target->pid) == OBJ_TYPE_CRITTER && !critter_is_dead(target)) {
                selftest_window(true, "stealing");
                inven_steal_container(obj_dude, target);
                selftest_window(false, "stealing");
            } else {
                // Only an open container shows what is inside.
                if (PID_TYPE(target->pid) == OBJ_TYPE_ITEM) obj_set_frame(target, 1, NULL);
                selftest_window(true, "container");
                loot_container(obj_dude, target);
                selftest_window(false, "container");
            }
        }
        fprintf(stderr, "WINDOWS ok map %d %s, %d, moved %d\n", map, name, windowCount, windowMoved);
    }
}

// SELFTEST_TOUR=maps|items|world|endings - everything besides conversations and
// combat: looks at every object of every map, uses it, tries skills on it, uses
// every item, travels, plays movies and endings.
static void tourObject(int map, const Npc& place, int type)
{
    static const int scenerySkills[] = { SKILL_LOCKPICK, SKILL_TRAPS, SKILL_SCIENCE, SKILL_REPAIR };
    static const int critterSkills[] = { SKILL_FIRST_AID, SKILL_DOCTOR, SKILL_STEAL };
    int actions = type == OBJ_TYPE_SCENERY ? 5 : type == OBJ_TYPE_CRITTER ? 3 : 1;
    for (int action = 0; action < actions; action++) {
        Object* obj = findNpc(place);
        if (obj == NULL) {
            return;
        }

        snprintf(where, sizeof(where), "map %d elev %d object %s pid %x tile %d sid %x action %d", map, place.elevation, object_name(obj), obj->pid, obj->tile, obj->sid, action);
        if (obj->elevation != map_elevation) map_set_elevation(obj->elevation);
        obj_move_to_tile(obj_dude, tile_num_in_direction(obj->tile, rnd(6), 1), obj->elevation, NULL);
        boost(rnd(4) != 0);
        setPhase(PHASE_UI);

        if (action == 0) {
            obj_look_at(obj_dude, obj);
            obj_examine(obj_dude, obj);
        }
        if (type == OBJ_TYPE_SCENERY) {
            if (action == 4) {
                obj_use(obj_dude, obj);
            } else {
                obj_use_skill_on(obj_dude, obj, scenerySkills[action]);
            }
        } else if (type == OBJ_TYPE_CRITTER) {
            obj_use_skill_on(obj_dude, obj, critterSkills[action]);
        } else if (item_get_type(obj) == ITEM_TYPE_CONTAINER) {
            obj_use_container(obj_dude, obj);
        } else {
            obj_pickup(obj_dude, obj);
        }
        frames(2);
        map_check_state();
        if (map_get_index_number() != map) {
            // Stairs and exits.
            setPhase(PHASE_IDLE);
            map_load_idx(map);
        }
    }
}

// Something is drawn, `SELFTEST_PICTURES` has beginnings of names to save.
static void showTexts(const char* name)
{
    win_refresh_all(&scr_size);
    heartbeat = nowMs();

    static const char* wanted = getenv("SELFTEST_PICTURES");
    std::string list = wanted != NULL ? std::string(",") + wanted : "";
    for (size_t start = 0; (start = list.find(',', start)) != std::string::npos; start++) {
        std::string prefix = list.substr(start + 1, list.find(',', start + 1) - start - 1);
        if (!prefix.empty() && strncmp(name, prefix.c_str(), prefix.size()) == 0) {
            pictureName = name;
            for (int frame = 0; frame < 20 && !pictureName.empty(); frame++) {
                renderPresent();
                SDL_Delay(15);
            }
            return;
        }
    }
}

static void showTextsFrom(const char* name)
{
    // The next texts are from the next screen.
    showTexts(name);
    snprintf(where, sizeof(where), "after %s", name);
}

static void selftest_texts()
{
    extern void editor_selftest(void (*show)(const char* name));
    extern void pipboy_selftest(void (*show)(const char* name));
    extern void inventory_selftest(void (*show)(const char* name));
    extern void loadsave_selftest(void (*show)(const char* name));

    setPhase(PHASE_IDLE);
    map_load_idx(MAP_V13ENT);
    for (int stat = 0; stat < 7; stat++) {
        stat_set_base(obj_dude, stat, 10);
    }
    stat_pc_add_experience(200000);
    critter_adjust_hits(obj_dude, 999);

    snprintf(where, sizeof(where), "ficha");
    textPanels = { { { 98, 38, 160, 256 } }, { { 188, 36, 316, 154 } }, { { 188, 172, 316, 314 } }, { { 372, 22, 612, 226 } }, { { 25, 276, 156, 314 } }, { { 26, 358, 315, 471 } }, { { 343, 268, 629, 441 } } };
    editor_selftest(showTextsFrom);

    snprintf(where, sizeof(where), "pipboy");
    textPanels = { { { 246, 40, 612, 462 } } };
    pipboy_selftest(showTextsFrom);

    snprintf(where, sizeof(where), "inventario");
    textPanels = { { { 290, 40, 447, 242 } } };
    inventory_selftest(showTextsFrom);

    snprintf(where, sizeof(where), "carregar");
    textPanels = { { { 47, 45, 294, 448 } }, { { 390, 246, 574, 312 } } };
    loadsave_selftest(showTextsFrom);
    textPanels.clear();
}

// Places where the scripts put the player, from a file with "MAP TILE ELEVATION
// SCRIPT" in each line: has to be free and not a closed hole.
static void selftest_spots()
{
    FILE* stream = fopen("/tmp/spots.txt", "r");
    if (stream == NULL) return;

    char name[32], script[32];
    int tile, elevation, count = 0;
    int current = -1;
    while (fscanf(stream, "%31s %d %d %31s", name, &tile, &elevation, script) == 4) {
        int map = map_match_map_name(name);
        if (map != current) {
            setPhase(PHASE_IDLE);
            if (map == -1 || map_load_idx(map) == -1) continue;
            current = map;
        }
        heartbeat = nowMs();
        count++;

        Object* blocking = obj_blocking_at(obj_dude, tile, elevation);
        std::vector<int> area = { tile };
        std::unordered_set<int> seen = { tile };
        for (size_t index = 0; index < area.size() && area.size() < 400; index++) {
            for (int rotation = 0; rotation < 6; rotation++) {
                int next = tile_num_in_direction(area[index], rotation, 1);
                if (next == area[index] || seen.count(next) != 0) continue;
                seen.insert(next);
                Object* wall = obj_blocking_at(obj_dude, next, elevation);
                if (wall == NULL || PID_TYPE(wall->pid) == OBJ_TYPE_CRITTER || obj_is_a_portal(wall)) area.push_back(next);
            }
        }
        // Doors and people get out of the way.
        bool isBad = (blocking != NULL && PID_TYPE(blocking->pid) == OBJ_TYPE_WALL) || area.size() < 30;
        fprintf(stderr, "%s %s tile %d elev %d from %s: %s, area %d\n", isBad ? "SELFTEST FAIL: spot" : "SPOT", name, tile, elevation, script, blocking != NULL ? object_name(blocking) : "free", (int)area.size());
    }
    fclose(stream);
    fprintf(stderr, "SPOTS %d\n", count);
}

static ProgramValue& zero_value()
{
    static ProgramValue value;
    value.opcode = VALUE_TYPE_INT;
    return value;
}

static Object* find_by_script(const char* name)
{
    for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
        Script* script;
        if (obj->sid == -1 || scr_ptr(obj->sid, &script) == -1) continue;
        char scriptName[32] = "";
        scr_list_str(script->scr_script_idx, scriptName, sizeof(scriptName));
        size_t length = strlen(name);
        if (compat_strnicmp(scriptName, name, length) == 0 && (scriptName[length] == '.' || scriptName[length] == '\0')) return obj;
    }
    return NULL;
}

static void fix_check(const char* name, bool isGood)
{
    fprintf(stderr, "%s %s\n", isGood ? "FIX ok" : "SELFTEST FAIL: fix", name);
}

// Some of the corrections of `scrfix.cc` at work.
static void selftest_fixes()
{
    setPhase(PHASE_IDLE);

    // Curing Jarvis is a quest of the Pip-Boy.
    Object* item;
    Object* target = NULL;
    for (int map = 0; map < 66 && target == NULL; map++) {
        heartbeat = nowMs();
        if (map_load_idx(map) != -1) target = find_by_script("JARVIS");
    }
    if (target != NULL && obj_pid_new(&item, 49) != -1) {
        obj_disconnect(item, NULL);
        item_add_force(obj_dude, item, 1);
        obj_use_item_on(obj_dude, target, item);
        fix_check("Jarvis", game_get_global_var(GVAR_CURE_JARVIS) == 2);
    }

    // The death of the Deathclaw.
    target = NULL;
    char lair[16] = "DETHCLAW.MAP";
    if (map_load(lair) != -1) target = find_by_script("DETHCLAW");
    if (target != NULL) {
        exec_script_proc(target->sid, SCRIPT_PROC_DESTROY);
        fix_check("Deathclaw", game_get_global_var(GVAR_KILL_DEATHCLAW) == 2);
    } else {
        fix_check("Deathclaw is not there", false);
    }

    // The ropes of Vault 15: one click goes down.
    static const struct {
        int tile;
        int elevation;
    } shafts[] = { { 13904, 0 }, { 22702, 1 } };
    char vault[16] = "VAULTBUR.MAP";
    bool isThere = map_load(vault) != -1;
    for (auto& shaft : shafts) {
        auto find = [&shaft]() -> Object* {
            for (Object* obj = obj_find_first_at(shaft.elevation); obj != NULL; obj = obj_find_next_at()) {
                if (obj->tile == shaft.tile && obj->sid != -1 && PID_TYPE(obj->pid) == OBJ_TYPE_SCENERY) return obj;
            }
            return NULL;
        };
        map_set_elevation(shaft.elevation);
        obj_attempt_placement(obj_dude, tile_num_in_direction(shaft.tile, 2, 1), shaft.elevation, 1);
        if (!isThere || find() == NULL || obj_pid_new(&item, 127) == -1) {
            fix_check("the shaft is not there", false);
            continue;
        }
        obj_disconnect(item, NULL);
        item_add_force(obj_dude, item, 1);
        obj_use_item_on(obj_dude, find(), item);
        obj_use(obj_dude, find());
        fix_check("rope in the elevator shaft", obj_dude->elevation == shaft.elevation + 1);
    }

    // Locks with critical failures: the script has to survive all of them.
    static const struct {
        const char* script;
        int pid;
    } doors[] = { { "SETDOOR", 84 }, { "GLOBLDOR", 77 }, { "GLORDDOR", 77 }, { "GLOYLDOR", 77 } };
    boost(false);
    // There is no critical failure on the first day of the game.
    set_game_time(5 * GAME_TIME_TICKS_PER_DAY);
    for (int map = 0; map < 66; map++) {
        heartbeat = nowMs();
        if (map_load_idx(map) == -1) continue;
        for (auto& door : doors) {
            target = find_by_script(door.script);
            if (target == NULL) continue;
            int broken = 0;
            for (int attempt = 0; attempt < 400; attempt++) {
                heartbeat = nowMs();
                critter_adjust_hits(obj_dude, 999);
                while (inven_pid_quantity_carried(obj_dude, door.pid) < 3) {
                    if (obj_pid_new(&item, door.pid) == -1) break;
                    obj_disconnect(item, NULL);
                    item_add_force(obj_dude, item, 1);
                }
                int before = inven_pid_quantity_carried(obj_dude, door.pid);
                item = inven_pid_is_carried_ptr(obj_dude, door.pid);
                if (item != NULL) obj_use_item_on(obj_dude, target, item);
                if (inven_pid_quantity_carried(obj_dude, door.pid) < before) broken++;
                Script* script;
                if (scr_ptr(target->sid, &script) == -1) break;
                // The lock of Set's door comes after its trap.
                zero_value().integerValue = strcmp(door.script, "SETDOOR") == 0 ? 1 : 0;
                map_set_local_var(script->scr_local_var_offset + 0, zero_value());
                zero_value().integerValue = 0;
                for (int var = 1; var < 4 && var < script->scr_num_local_vars; var++) map_set_local_var(script->scr_local_var_offset + var, zero_value());
                obj_lock(target);
            }
            Script* script;
            bool isAlive = scr_ptr(target->sid, &script) != -1 && script->program != NULL && (script->program->flags & PROGRAM_FLAG_0x04) == 0 && broken > 0;
            fprintf(stderr, "FIX %s map %d: %d broken tools\n", door.script, map, broken);
            fix_check(door.script, isAlive);
        }
    }
}

// People going to bed: who should walk at night.
static void selftest_beds(int first, int last)
{
    static const int hours[] = { 1858, 1958, 2058, 2158 };
    for (int map = first; map <= last; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1) continue;
        setPhase(PHASE_IDLE);
        if (map_load_idx(map) == -1) continue;
        fprintf(stderr, "BEDS %d %s\n", map, name);
        for (int hour : hours) {
            int now = 600 * (hour / 100 * 60 + hour % 100);
            int day = game_time() / GAME_TIME_TICKS_PER_DAY + 1;
            set_game_time(day * GAME_TIME_TICKS_PER_DAY + now);
            std::map<Object*, int> before;
            std::map<Object*, int> steps;
            std::map<Object*, int> jumps;
            for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && obj->sid != -1) before[obj] = obj->tile;
            }
            for (int frame = 0; frame < 900; frame++) {
                heartbeat = nowMs();
                frames(1);
                inc_game_time(8);
                std::unordered_set<Object*> alive;
                for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) alive.insert(obj);
                for (auto& it : before) {
                    if (alive.count(it.first) == 0 || it.first->tile == it.second) continue;
                    if (tile_dist(it.first->tile, it.second) <= 1) steps[it.first]++; else jumps[it.first]++;
                    it.second = it.first->tile;
                }
            }
            for (auto& it : before) {
                int walked = steps.count(it.first) ? steps[it.first] : 0;
                int jumped = jumps.count(it.first) ? jumps[it.first] : 0;
                if (walked > 3 || jumped > 0) fprintf(stderr, "BED %s %d %s walked %d jumped %d\n", name, hour, object_name(it.first), walked, jumped);
            }
        }
    }
}

// The main story, done with the actions of a player: the same objects, people,
// waiting and trips. Nothing of it is set by hand.
static int storyErrors = 0;

static void story_check(const char* what, bool isGood)
{
    if (!isGood) storyErrors++;
    fprintf(stderr, "%s: %s, %s\n", isGood ? "STORY ok" : "SELFTEST FAIL: story", what, where);
}

// Goes on like the main loop, returns why the game ended or 0.
static int story_frames(int count, int ticks)
{
    for (int index = 0; index < count; index++) {
        heartbeat = nowMs();
        int keyCode = get_input();
        // Somebody can begin a conversation or a fight.
        setPhase(PHASE_COMBAT);
        game_handle_input(keyCode, false);
        scripts_check_state();
        setPhase(PHASE_IDLE);
        map_check_state();
        renderPresent();
        if (ticks != 0) inc_game_time(ticks);
        if (game_user_wants_to_quit != 0) {
            int reason = game_user_wants_to_quit;
            game_user_wants_to_quit = 0;
            return reason;
        }
    }
    return 0;
}

static Object* story_go(const char* map, const char* script)
{
    snprintf(where, sizeof(where), "%s in %s", script != NULL ? script : "nobody", map);
    setPhase(PHASE_IDLE);
    game_user_wants_to_quit = 0;
    map_load_idx(map_match_map_name(map));
    boost(true);
    if (script == NULL) return NULL;

    Object* target = find_by_script(script);
    story_check("is there", target != NULL);
    if (target == NULL) return NULL;

    if (target->elevation != map_elevation) map_set_elevation(target->elevation);
    obj_attempt_placement(obj_dude, tile_num_in_direction(target->tile, 2, 1), target->elevation, 1);
    story_frames(30, 0);
    return find_by_script(script);
}

static void story_use(const char* script, int pid)
{
    Object* target = find_by_script(script);
    Object* item;
    if (target == NULL || obj_pid_new(&item, pid) == -1) return;
    obj_disconnect(item, NULL);
    item_add_force(obj_dude, item, 1);
    obj_use_item_on(obj_dude, target, item);
}

static void story_talk(const char* script)
{
    Object* target = find_by_script(script);
    if (target == NULL) return;
    boost(true);
    setPhase(PHASE_DIALOG);
    scripts_request_dialog(target);
    scripts_check_state();
    setPhase(PHASE_IDLE);
}

static void story_save()
{
    setPhase(PHASE_IDLE);
    std::vector<std::string> before = state_now();
    bool isGood = AutoSaveGame() == 1 && selftest_load_autosave() != -1;
    story_check("saved and loaded", isGood);
    if (isGood) state_compare(before, state_now());
}

static int story_travel()
{
    setPhase(PHASE_UI);
    game_user_wants_to_quit = 0;
    WorldMapContext context;
    memset(&context, 0, sizeof(context));
    world_map(context);
    KillWorldWin();
    setPhase(PHASE_IDLE);
    int reason = game_user_wants_to_quit;
    game_user_wants_to_quit = 0;
    return reason;
}

static void story_chip()
{
    char start[] = "V13ENT.MAP";
    map_load(start);
    story_frames(30, 0);

    story_go("VAULTNEC.MAP", "NH2OCOMP");
    for (int attempt = 0; attempt < 200 && inven_pid_quantity_carried(obj_dude, 55) == 0; attempt++) {
        Object* target = find_by_script("NH2OCOMP");
        if (target == NULL) break;
        obj_use(obj_dude, target);
        story_frames(2, 0);
    }
    story_check("the water chip was taken", inven_pid_quantity_carried(obj_dude, 55) == 1 && game_get_global_var(GVAR_NECROP_WATER_CHIP_TAKEN) == 1);
    story_save();
    story_check("the water chip is still there", inven_pid_quantity_carried(obj_dude, 55) == 1);

    story_go("VAULT13.MAP", "OVER");
    int exps = stat_pc_get(PC_STAT_EXPERIENCE);
    for (int attempt = 0; attempt < 30 && inven_pid_quantity_carried(obj_dude, 55) != 0; attempt++) {
        story_talk("OVER");
        story_frames(5, 0);
    }
    // Who leaves in the middle of the conversation keeps the chip, as in the
    // original. The quest is done anyway.
    story_check("the quest is done", game_get_global_var(GVAR_FIND_WATER_CHIP) == 2);
    story_check("experience for the chip", stat_pc_get(PC_STAT_EXPERIENCE) >= exps + 7500);
    story_save();
}

static void story_vats(bool isWaiting)
{
    story_go("MBVATS12.MAP", "VCONCOMP");
    story_use("VCONCOMP", 221);
    for (int attempt = 0; attempt < 400 && game_get_global_var(GVAR_VATS_COUNTDOWN) == 0; attempt++) {
        // An alarm is another way out of the conversation.
        story_talk("VCONCOMP");
        story_frames(2, 0);
    }
    story_check("the countdown of the base began", game_get_global_var(GVAR_VATS_COUNTDOWN) != 0);
    if (isWaiting) {
        int reason = story_frames(2000, 20);
        story_check("the base explodes with the player inside", reason == 2);
        return;
    }
    game_set_global_var(GVAR_VATS_COUNTDOWN, game_time() / 10);
    story_frames(30, 10);
    story_save();
    story_check("the countdown goes on after loading", game_get_global_var(GVAR_VATS_COUNTDOWN) != 0);
    story_go("MBENT.MAP", NULL);
    story_check("time to leave the base", story_frames(60, 10) == 0);
}

static void story_cathedral(bool isWaiting)
{
    story_go("MSTRLR34.MAP", "MVCOMP");
    story_use("MVCOMP", 105);
    story_check("the countdown of the Cathedral began", game_get_global_var(GVAR_COUNTDOWN_TO_DESTRUCTION) != 0);
    if (isWaiting) {
        int reason = story_frames(2000, 20);
        story_check("the Cathedral explodes with the player inside", reason == 2);
        return;
    }
    story_frames(30, 10);
    story_save();
    story_check("the countdown goes on after loading", game_get_global_var(GVAR_COUNTDOWN_TO_DESTRUCTION) != 0);
    story_go("CHILDRN1.MAP", NULL);
    story_check("time to leave the Cathedral", story_frames(60, 10) == 0);
}

static void selftest_story(int first)
{
    bool isCathedralFirst = first % 2 == 1;
    fprintf(stderr, "STORY %s first\n", isCathedralFirst ? "Cathedral" : "base");

    story_chip();

    int exps = stat_pc_get(PC_STAT_EXPERIENCE);
    if (isCathedralFirst) story_cathedral(false); else story_vats(false);
    int reason = story_travel();
    snprintf(where, sizeof(where), "after the first explosion, map %d, reason %d", map_get_index_number(), reason);
    story_check("countdowns are over", game_get_global_var(GVAR_VATS_COUNTDOWN) == 0 && game_get_global_var(GVAR_COUNTDOWN_TO_DESTRUCTION) == 0);
    story_check("only one of them is gone", game_get_global_var(GVAR_VATS_BLOWN) + game_get_global_var(GVAR_MASTER_BLOWN) == 1);
    story_check("experience for the explosion", stat_pc_get(PC_STAT_EXPERIENCE) >= exps + 10000);
    story_go("V13ENT.MAP", NULL);
    story_check("the story goes on", story_frames(200, 1) == 0);
    story_save();

    if (isCathedralFirst) story_vats(false); else story_cathedral(false);
    reason = story_travel();
    snprintf(where, sizeof(where), "after the second explosion, map %d, reason %d", map_get_index_number(), reason);
    story_check("both are gone", game_get_global_var(GVAR_VATS_BLOWN) != 0 && game_get_global_var(GVAR_MASTER_BLOWN) != 0);
    story_check("the player is at home", map_get_index_number() == map_match_map_name("V13ENT.MAP"));
    reason = reason != 0 ? reason : story_frames(3000, 1);
    story_check("the end of the game", reason == 2);

    // Endings with the player inside.
    for (int kind = 0; kind < 2; kind++) {
        game_reset();
        scr_enable();
        char start[] = "V13ENT.MAP";
        map_load(start);
        if (kind == 0) story_vats(true); else story_cathedral(true);
    }

    // There is no water anymore, at home and on a trip.
    for (int kind = 0; kind < 2; kind++) {
        game_reset();
        scr_enable();
        story_go("JUNKENT.MAP", NULL);
        story_check("150 days", game_get_global_var(GVAR_VAULT_WATER) == 150);
        int day = 0;
        for (; day < 160 && game_get_global_var(GVAR_VAULT_WATER) > (kind == 0 ? 0 : 1); day++) {
            reason = story_frames(4, GAME_TIME_TICKS_PER_DAY / 4);
            if (reason != 0) break;
        }
        fprintf(stderr, "STORY %d days, reason %d, water %d\n", day, reason, game_get_global_var(GVAR_VAULT_WATER));
        if (kind == 0) {
            story_check("the water is over", reason == 2 && day >= 148);
        } else {
            game_set_global_var(GVAR_VAULT_WATER, 0);
            story_check("the water is over on a trip", story_travel() == 1);
        }
    }
    fprintf(stderr, "STORY errors %d\n", storyErrors);
}

// A long session: the same things again and again must not take more memory.
static void selftest_memory(int first, int last)
{
#if defined(__GLIBC__)
    for (int round = 0; round < 8; round++) {
        for (int map = first; map <= last; map++) {
            heartbeat = nowMs();
            snprintf(where, sizeof(where), "map %d round %d", map, round);
            setPhase(PHASE_IDLE);
            if (map_load_idx(map) == -1) continue;
            boost(true);
            std::vector<Npc> people;
            for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
                if (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER && obj != obj_dude && obj->sid != -1) people.push_back({ obj->id, obj->pid, obj->elevation });
            }
            for (int count = 0; count < 3 && !people.empty(); count++) talk(people[rnd((int)people.size())], map);
            setPhase(PHASE_UI);
            frames(40);
            setPhase(PHASE_IDLE);
            if (!isInCombat() && AutoSaveGame() == 1) selftest_load_autosave();
        }
        game_reset();
        scr_enable();
        char start[] = "V13ENT.MAP";
        map_load(start);
        struct mallinfo2 info = mallinfo2();
        fprintf(stderr, "MEMORY round %d: %ld KB in use\n", round, (long)((info.uordblks + info.hblkhd) / 1024));
    }
#endif
}

static void selftest_tip(int message, bool is_expected, const char* what)
{
    bool is_found = guide_find_tip(message) == message;
    fprintf(stderr, "%s: tip %d, %s\n", is_found == is_expected ? "TIP ok" : "SELFTEST FAIL: tip", message, what);
}

// Tips for what happens to the player.
static void selftest_tips()
{
    heartbeat = nowMs();
    setPhase(PHASE_IDLE);
    if (map_load_idx(MAP_VAULTBUR) == -1) return;
    boost(true);

    selftest_tip(902, false, "nobody has touched the shaft");
    for (Object* obj = obj_find_first_at(0); obj != NULL; obj = obj_find_next_at()) {
        if (obj->pid == PROTO_ID_ELEVATOR_SHAFT) {
            obj_use(obj_dude, obj);
            break;
        }
    }
    selftest_tip(902, true, "the shaft without a rope");

    if (map_load_idx(MAP_JUNKKILL) == -1) return;
    boost(true);
    selftest_tip(900, false, "nothing is locked");
    for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
        if (PID_TYPE(obj->pid) == OBJ_TYPE_SCENERY && obj_is_a_portal(obj) && obj_lock(obj) == 0) {
            obj_use_door(obj_dude, obj, 0);
            break;
        }
    }
    selftest_tip(900, true, "a locked door");

    int rads = critter_get_rads(obj_dude);
    critter_adjust_rads(obj_dude, -rads);
    selftest_tip(906, false, "no radiation");
    critter_adjust_rads(obj_dude, 50);
    selftest_tip(906, true, "radiation");
    critter_adjust_rads(obj_dude, -50);

    int results = obj_dude->data.critter.combat.results;
    obj_dude->data.critter.combat.results &= ~(DAM_CRIP | DAM_BLIND);
    selftest_tip(908, false, "nothing is broken");
    obj_dude->data.critter.combat.results |= DAM_CRIP_LEG_LEFT;
    selftest_tip(908, true, "a broken leg");
    obj_dude->data.critter.combat.results = results;

    Object* item;
    if (obj_pid_new(&item, PROTO_ID_POWER_ARMOR) == 0) {
        obj_disconnect(item, NULL);
        item_add_force(obj_dude, item, 20);
        selftest_tip(912, true, "too many things");
        item_remove_mult(obj_dude, item, 20);
        obj_erase_object(item, NULL);
    }
}

// Every hint has its texts, they fit in the card, and every map has something to
// tell.
static void selftest_hints(int first, int last)
{
    for (int index = 0; index < hints_count(); index++) {
        for (int part = 0; part < 3; part++) {
            char text[512];
            if (guide_get_text(hints_message(index) + part, text, sizeof(text)) == NULL || strlen(text) > 260) {
                fprintf(stderr, "SELFTEST FAIL: hint %d has no text or it is too long\n", hints_message(index) + part);
            }
        }
    }

    for (int map = first; map <= last; map++) {
        heartbeat = nowMs();
        setPhase(PHASE_IDLE);
        if (map_load_idx(map) == -1) continue;
        boost(true);
        fprintf(stderr, "HINT map %d %s: here %d, quest %d\n", map, map_get_short_name(map), hints_find_local(), hints_find_main());
        if (hints_find_main() == -1) fprintf(stderr, "SELFTEST FAIL: nothing to tell on map %d\n", map);
        setPhase(PHASE_COMBAT);
        frames(5);
        hints_ask();
    }

    selftest_tips();
}

static void selftest_tour(const char* kind, int first, int last)
{
    if (strcmp(kind, "hints") == 0) {
        selftest_hints(first, last);
        return;
    }

    if (strcmp(kind, "memory") == 0) {
        selftest_memory(first, last);
        return;
    }

    // Widths of letters, for tools which work with texts.
    if (strcmp(kind, "widths") == 0) {
        for (int font = 101; font <= 104; font++) {
            text_font(font);
            for (int ch = 32; ch < 256; ch++) {
                char text[2] = { (char)ch, '\0' };
                fprintf(stderr, "WIDTH %d %d %d\n", font, ch, text_width(text));
            }
        }
        return;
    }

    // Loads the automatic save which is already in the folder.
    if (strcmp(kind, "carry") == 0) {
        selftest_carry_everything();
        return;
    }

    if (strcmp(kind, "load") == 0) {
        fprintf(stderr, "LOAD %d\n", selftest_load_autosave());
        return;
    }

    // SELFTEST_FIND - number of the item, shows where it is.
    if (strcmp(kind, "find") == 0) {
        int pid = atoi(getenv("SELFTEST_FIND"));
        for (int map = first; map <= last; map++) {
            map_load_idx(map);
            for (int elevation = 0; elevation < ELEVATION_COUNT; elevation++) {
                for (Object* obj = obj_find_first_at(elevation); obj != NULL; obj = obj_find_next_at()) {
                    int count = obj == obj_dude ? 0 : inven_pid_quantity_carried(obj, pid);
                    if (obj->pid == pid || count > 0) {
                        fprintf(stderr, "SELFTEST FOUND map %d %s elev %d tile %d in \"%s\" x%d\n", map, map_get_short_name(map), elevation, obj->tile, object_name(obj), count);
                    }
                }
            }
        }
        return;
    }

    if (strcmp(kind, "spots") == 0) {
        selftest_spots();
        return;
    }

    if (strcmp(kind, "story") == 0) {
        selftest_story(first);
        return;
    }

    if (strcmp(kind, "fixes") == 0) {
        selftest_fixes();
        return;
    }

    if (strcmp(kind, "beds") == 0) {
        selftest_beds(first, last);
        return;
    }

    if (strcmp(kind, "arrivals") == 0) {
        selftest_arrivals();
        return;
    }

    if (strcmp(kind, "windows") == 0) {
        selftest_windows(first, last);
        return;
    }

    if (strcmp(kind, "party") == 0) {
        selftest_party(first, last);
        return;
    }

    if (strcmp(kind, "battles") == 0) {
        selftest_battles(first, last, 6);
        return;
    }

    // Stands on every floor and waits for scripts.
    if (strcmp(kind, "floors") == 0) {
        for (int map = first; map <= last; map++) {
            setPhase(PHASE_IDLE);
            map_load_idx(map);
            for (int elevation = 0; elevation < ELEVATION_COUNT; elevation++) {
                std::vector<int> tiles;
                for (Object* obj = obj_find_first_at(elevation); obj != NULL; obj = obj_find_next_at()) {
                    if (obj != obj_dude && obj->tile != -1 && (PID_TYPE(obj->pid) == OBJ_TYPE_CRITTER || PID_TYPE(obj->pid) == OBJ_TYPE_ITEM || PID_TYPE(obj->pid) == OBJ_TYPE_SCENERY)) {
                        tiles.push_back(obj->tile);
                    }
                }
                int fights = 0;
                for (int place = 0; place < 8 && !tiles.empty(); place++) {
                    snprintf(where, sizeof(where), "map %d floor %d place %d", map, elevation, place);
                    if (map_get_index_number() != map) {
                        setPhase(PHASE_IDLE);
                        map_load_idx(map);
                    }
                    if (map_elevation != elevation) map_set_elevation(elevation);
                    obj_move_to_tile(obj_dude, tile_num_in_direction(tiles[rnd((int)tiles.size())], rnd(6), 1), elevation, NULL);
                    boost(true);
                    setPhase(PHASE_UI);
                    frames(250);
                    fights += isInCombat() ? 1 : 0;
                }
                if (!tiles.empty()) fprintf(stderr, "SELFTEST ok map %d floor %d objects %d\n", map, elevation, (int)tiles.size());
            }
        }
        return;
    }

    if (strcmp(kind, "texts") == 0) {
        selftest_texts();
        return;
    }

    if (strcmp(kind, "maps") == 0) {
        for (int map = first; map <= last; map++) {
            char name[32] = "";
            if (map_get_name_idx(name, map) == -1) continue;
            long start = nowMs();
            snprintf(where, sizeof(where), "map %d %s load", map, name);
            setPhase(PHASE_IDLE);
            if (map_load_idx(map) == -1) {
                fprintf(stderr, "SELFTEST FAIL map_load %d %s\n", map, name);
                continue;
            }

            std::vector<std::pair<Npc, int>> places;
            std::set<std::pair<int, int>> kinds;
            for (int elevation = 0; elevation < ELEVATION_COUNT; elevation++) {
                for (Object* obj = obj_find_first_at(elevation); obj != NULL; obj = obj_find_next_at()) {
                    int type = PID_TYPE(obj->pid);
                    if (obj == obj_dude || (type != OBJ_TYPE_ITEM && type != OBJ_TYPE_SCENERY && type != OBJ_TYPE_CRITTER)) continue;
                    // A few of the same kind are enough.
                    if (obj->sid == -1 && !kinds.insert({ obj->pid, elevation }).second) continue;
                    places.push_back({ { obj->id, obj->pid, elevation }, type });
                }
            }
            for (auto& it : places) {
                tourObject(map, it.first, it.second);
            }

            snprintf(where, sizeof(where), "map %d %s level up and pipboy", map, name);
            for (int index = 0; index < 8; index++) {
                game_set_global_var(rnd(num_game_global_vars), rnd(3));
            }
            setPhase(PHASE_UI);
            stat_pc_add_experience(2000);
            frames(60);
            pipboy(rnd(2));
            frames(10);
            fprintf(stderr, "SELFTEST ok map %d %s objects %d t %.1fs lines %d pile %d\n", map, name, (int)places.size(), (nowMs() - start) / 1000.0, (int)linesSeen.size(), worstPile);
            fflush(stderr);
        }
    } else if (strcmp(kind, "items") == 0) {
        map_load_idx(0);
        int count = 0;
        int max = proto_max_id(OBJ_TYPE_ITEM);
        for (int pid = 1; pid < max; pid++) {
            Object* item;
            if (obj_pid_new(&item, pid) != 0) {
                fprintf(stderr, "SELFTEST NOITEM %d\n", pid);
                continue;
            }
            count++;
            snprintf(where, sizeof(where), "item %d %s", pid, object_name(item));
            fprintf(stderr, "SELFTEST item %d \"%s\" \"%s\"\n", pid, object_name(item), object_description(item));
            obj_disconnect(item, NULL);
            setPhase(PHASE_UI);
            obj_look_at(obj_dude, item);
            obj_examine(obj_dude, item);
            item_add_force(obj_dude, item, 1);
            int type = item_get_type(item);
            if (type == ITEM_TYPE_WEAPON || type == ITEM_TYPE_ARMOR) {
                inven_wield(obj_dude, item, rnd(2));
                intface_update_items(true);
                frames(30);
            } else {
                protinst_use_item(obj_dude, item);
                frames(6);
            }
        }
        frames(400);
        fprintf(stderr, "SELFTEST ok items %d\n", count);
    } else if (strcmp(kind, "world") == 0) {
        int trips = 0;
        extern void worldmap_selftest_fill();
        for (int index = 0; index < 150; index++) {
            if (index % 2 == 0) worldmap_selftest_fill();
            setPhase(PHASE_IDLE);
            map_load_idx(rnd(MAP_COUNT));
            snprintf(where, sizeof(where), "world map trip %d", index);
            setPhase(PHASE_UI);
            game_user_wants_to_quit = 0;
            WorldMapContext context;
            context.state = 0;
            context.town = 0;
            context.section = 0;
            world_map(context);
            game_user_wants_to_quit = 0;
            snprintf(where, sizeof(where), "world map trip %d arrived to map %d", index, map_get_index_number());
            fprintf(stderr, "SELFTEST trip %d map %d\n", index, map_get_index_number());
            frames(60);
            trips++;
        }
        fprintf(stderr, "SELFTEST ok trips %d\n", trips);
    } else if (strcmp(kind, "endings") == 0) {
        for (int movie = 0; movie < MOVIE_COUNT; movie++) {
            snprintf(where, sizeof(where), "movie %d", movie);
            setPhase(PHASE_UI);
            int rc = gmovie_play(movie, GAME_MOVIE_FADE_IN | GAME_MOVIE_FADE_OUT);
            fprintf(stderr, "SELFTEST movie %d rc %d\n", movie, rc);
        }
        loadColorTable("color.pal");
        palette_set_to(cmap);
        for (int index = 0; index < 60; index++) {
            for (int var = 0; var < num_game_global_vars; var++) {
                game_set_global_var(var, rnd(4) == 0 ? 2 : rnd(2));
            }
            snprintf(where, sizeof(where), "ending %d", index);
            setPhase(PHASE_UI);
            game_user_wants_to_quit = 0;
            endgame_slideshow();
        }
        fprintf(stderr, "SELFTEST ok endings\n");
    }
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
    if (getenv("SELFTEST_MAPS") != NULL
        && (sscanf(getenv("SELFTEST_MAPS"), "%d-%d", &first, &last) != 2 || first < 0 || first > last || last >= MAP_COUNT)) {
        // Without this check it would finish at once, as if everything was fine.
        fprintf(stderr, "SELFTEST FAIL maps \"%s\", should be like 0-%d\n", getenv("SELFTEST_MAPS"), MAP_COUNT - 1);
        fflush(stderr);
        _Exit(2);
    }
    int talks = getenv("SELFTEST_TALK") != NULL ? atoi(getenv("SELFTEST_TALK")) : 3;

    if (getenv("SELFTEST_AIM") != NULL) {
        gModSettings.autosave = false;
        scr_enable();
        selftest_aim(first, last);
        _Exit(0);
    }

#ifndef _WIN32
    gameThread = pthread_self();
#endif
    std::thread(watchdog).detach();
    if (getenv("SELFTEST_TOUR") != NULL) {
        gModSettings.autosave = false;
        scr_enable();
        selftest_tour(getenv("SELFTEST_TOUR"), first, last);
        for (auto& it : linesMissing) {
            fprintf(stderr, "SELFTEST MISSING list %d num %d (%s)\n", it.first.first, it.first.second, it.second.c_str());
        }
        fprintf(stderr, "SELFTEST DONE tour %s seed %d inputs %ld lines %d missing %d\n", getenv("SELFTEST_TOUR"), seed, inputs, (int)linesSeen.size(), (int)linesMissing.size());
        fflush(stderr);
        _Exit(badAttacks == 0 && worstPile <= 50 && worstPanelTexts <= maxPanelTexts ? 0 : 1);
    }
    if (getenv("SELFTEST_INTERRUPT") != NULL) {
        gModSettings.autosave = false;
        scr_enable();
        selftest_interrupt();
        _Exit(0);
    }
    if (getenv("SELFTEST_SHOOT") != NULL) {
        gModSettings.autosave = false;
        scr_enable();
        selftest_fight(first, last, atoi(getenv("SELFTEST_SHOOT")));
        _Exit(0);
    }
    atexit([]() {
        fprintf(stderr, "SELFTEST EXIT at %s\n", where);
        __sanitizer_print_stack_trace();
        fflush(stderr);
    });
    gModSettings.autosave = false;
    scr_enable();

    int conversations = 0;
    int saves = 0;
    int tested = 0;
    int failures = 0;
    for (int map = first; map <= last; map++) {
        char name[32] = "";
        if (map_get_name_idx(name, map) == -1) continue;
        long start = nowMs();
        snprintf(where, sizeof(where), "map %d %s load", map, name);
        setPhase(PHASE_IDLE);
        game_user_wants_to_quit = 0;

        if (map_load_idx(map) == -1) {
            fprintf(stderr, "SELFTEST FAIL map_load %d %s\n", map, name);
            failures++;
            continue;
        }
        boost(true);

        if (getenv("SELFTEST_ARMED") != NULL) {
            static const int pids[] = { 8, 4, 9, 7 };
            for (int index = 0; index < 4; index++) {
                Object* weapon;
                if (obj_pid_new(&weapon, pids[index]) == 0) {
                    obj_disconnect(weapon, NULL);
                    item_add_force(obj_dude, weapon, 1);
                    if (index < 2) inven_wield(obj_dude, weapon, index);
                }
            }
            intface_update_items(true);
        }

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
            std::vector<std::string> before = state_now();
            if (AutoSaveGame() != 1) {
                fprintf(stderr, "SELFTEST FAIL save %d %s\n", map, name);
                failures++;
            } else if (selftest_load_autosave() == -1) {
                fprintf(stderr, "SELFTEST FAIL load %d %s\n", map, name);
                failures++;
            } else {
                saves++;
                state_compare(before, state_now());
            }
            setPhase(PHASE_UI);
            frames(40);
        }

        tested++;
        fprintf(stderr, "SELFTEST ok map %d %s npcs %d t %.1fs lines %d pile %d\n", map, name, (int)npcs.size(), (nowMs() - start) / 1000.0, (int)linesSeen.size(), worstPile);
        fflush(stderr);
    }

    for (auto& it : linesMissing) {
        fprintf(stderr, "SELFTEST MISSING list %d num %d (%s)\n", it.first.first, it.first.second, it.second.c_str());
    }
    fprintf(stderr, "STATE changes %d\n", stateChanges);
    fprintf(stderr, "HAND errors %d\n", handErrors);
    fprintf(stderr, "SELFTEST DONE seed %d maps %d failures %d conversations %d saves %d inputs %ld lines %d missing %d\n", seed, tested, failures, conversations, saves, inputs, (int)linesSeen.size(), (int)linesMissing.size());
    fflush(stderr);
    _Exit(tested > 0 && failures == 0 && handErrors == 0 && worstPile <= 50 && worstPanelTexts <= maxPanelTexts ? 0 : 1);
}

} // namespace fallout
