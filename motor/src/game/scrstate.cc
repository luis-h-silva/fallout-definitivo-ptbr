#include "game/scrstate.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <unordered_map>

#include "game/inventry.h"
#include "game/light.h"
#include "game/map.h"
#include "game/object.h"
#include "game/scripts.h"
#include "int/export.h"
#include "int/intrpret.h"
#include "plib/gnw/debug.h"

namespace fallout {

// PT-BR: in the original game a saved game does not hold the variables of the
// scripts. After loading every script started again and "entered the map" again, as
// if the player had just arrived: peaceful mutants attacked, people went back to
// other rooms, merchants had their money back, the same guard appeared twice. Here
// the variables go to the end of SAVE.DAT, where the original game and older versions
// do not look, and loading goes on from the same point.

static const int kStateMagic = 0x50544252;
static const int kStateVersion = 1;
static const int kMaxValues = 4096;

enum {
    VALUE_NOTHING,
    VALUE_INT,
    VALUE_FLOAT,
    VALUE_STATIC_STRING,
    VALUE_TEXT,
    VALUE_OBJECT,
};

struct ObjectKey {
    int id;
    int pid;
    int tile;
    int elevation;
    int ordinal;

    bool operator<(const ObjectKey& other) const
    {
        return std::tie(id, pid, tile, elevation, ordinal) < std::tie(other.id, other.pid, other.tile, other.elevation, other.ordinal);
    }
};

struct SavedValue {
    int kind = VALUE_NOTHING;
    int number = 0;
    std::string text;
    ObjectKey object = {};
};

struct SavedProgram {
    int sid;
    int scriptIndex;
    std::vector<SavedValue> values;
};

struct SavedExport {
    std::string name;
    SavedValue value;
};

// Variables of the map (and of the scripts in the map) which keep an object:
// the force fields of the Military Base are found this way. The map file has
// only numbers.
struct SavedMapObject {
    int isLocal;
    int var;
    SavedValue value;
};

struct SavedState {
    int light = 0;
    std::vector<SavedProgram> programs;
    std::vector<SavedExport> exports;
    std::vector<SavedMapObject> mapObjects;
};

static SavedState state;
static bool isResuming = false;

// Everything which exists now. Scripts can keep a pointer to something which is
// already gone, it can only be compared.
static void find_objects(std::vector<Object*>& objects)
{
    for (Object* obj = obj_find_first(); obj != NULL; obj = obj_find_next()) {
        objects.push_back(obj);
    }
    for (size_t index = 0; index < objects.size(); index++) {
        Inventory* inventory = &(objects[index]->data.inventory);
        int type = PID_TYPE(objects[index]->pid);
        if (type != OBJ_TYPE_ITEM && type != OBJ_TYPE_CRITTER) continue;
        for (int item = 0; item < inventory->length; item++) {
            objects.push_back(inventory->items[item].item);
        }
    }
}

// What somebody carries gets the floor of its owner when a game is loaded.
static void normalize_key(ObjectKey& key)
{
    if (key.tile == -1) {
        key.elevation = 0;
    }
}

static std::unordered_map<Object*, ObjectKey> object_keys()
{
    std::vector<Object*> objects;
    find_objects(objects);

    std::unordered_map<Object*, ObjectKey> keys;
    std::map<ObjectKey, int> counts;
    for (Object* obj : objects) {
        // The player has another number in each game.
        ObjectKey key = { obj == obj_dude ? 0 : obj->id, obj->pid, obj == obj_dude ? 0 : obj->tile, obj == obj_dude ? 0 : obj->elevation, 0 };
        normalize_key(key);
        key.ordinal = counts[key]++;
        keys[obj] = key;
    }
    return keys;
}

static SavedValue save_value(Program* program, const ProgramValue& value, const std::unordered_map<Object*, ObjectKey>& keys)
{
    SavedValue saved;
    switch (value.opcode) {
    case VALUE_TYPE_INT:
        saved.kind = VALUE_INT;
        saved.number = value.integerValue;
        break;
    case VALUE_TYPE_FLOAT:
        saved.kind = VALUE_FLOAT;
        saved.number = value.integerValue;
        break;
    case VALUE_TYPE_PTR:
        // Nobody: the number zero, which is how a script asks for it.
        saved.kind = VALUE_INT;
        if (value.pointerValue != NULL) {
            auto it = keys.find(static_cast<Object*>(value.pointerValue));
            if (it != keys.end()) {
                saved.kind = VALUE_OBJECT;
                saved.object = it->second;
            }
        }
        break;
    case VALUE_TYPE_STRING:
        saved.kind = VALUE_STATIC_STRING;
        saved.number = value.integerValue;
        break;
    case VALUE_TYPE_DYNAMIC_STRING:
        if (program != NULL && program->dynamicStrings != NULL) {
            saved.kind = VALUE_TEXT;
            saved.text = interpretGetString(program, value.opcode, value.integerValue);
        }
        break;
    }
    return saved;
}


static bool is_at_rest(Program* program)
{
    return program->basePointer >= 0
        && program->basePointer <= (int)program->stackValues->size()
        && (program->flags & 0x0124) == 0;
}

static SavedState take_state()
{
    SavedState taken;
    std::unordered_map<Object*, ObjectKey> keys = object_keys();
    taken.light = light_get_ambient();

    for (Script* script : scr_get_all()) {
        Program* program = script->program;
        if (program == NULL || (script->scr_flags & SCRIPT_FLAG_0x01) == 0 || !is_at_rest(program)) continue;

        SavedProgram saved = { script->scr_id, script->scr_script_idx };
        for (size_t index = program->basePointer; index < program->stackValues->size(); index++) {
            saved.values.push_back(save_value(program, program->stackValues->at(index), keys));
        }
        taken.programs.push_back(saved);
    }

    for (const ExportedValue& exported : exportGetAllVariables()) {
        SavedExport saved = { exported.name };
        if (exported.isText) {
            saved.value.kind = VALUE_TEXT;
            saved.value.text = exported.text;
        } else {
            saved.value = save_value(NULL, exported.value, keys);
        }
        taken.exports.push_back(saved);
    }

    for (int isLocal = 0; isLocal < 2; isLocal++) {
        int count = isLocal ? num_map_local_vars : num_map_global_vars;
        for (int var = 0; var < count; var++) {
            ProgramValue value;
            int rc = isLocal ? map_get_local_var(var, value) : map_get_global_var(var, value);
            if (rc == -1 || value.opcode != VALUE_TYPE_PTR) continue;

            SavedMapObject saved = { isLocal, var, save_value(NULL, value, keys) };
            if (saved.value.kind == VALUE_OBJECT) taken.mapObjects.push_back(saved);
        }
    }
    return taken;
}

static void write_int(std::string& out, int value)
{
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back((char)((unsigned int)value >> shift));
}

static void write_text(std::string& out, const std::string& text)
{
    write_int(out, (int)text.size());
    out += text;
}

static void write_value(std::string& out, const SavedValue& value)
{
    write_int(out, value.kind);
    write_int(out, value.number);
    if (value.kind == VALUE_TEXT) write_text(out, value.text);
    if (value.kind == VALUE_OBJECT) {
        write_int(out, value.object.id);
        write_int(out, value.object.pid);
        write_int(out, value.object.tile);
        write_int(out, value.object.elevation);
        write_int(out, value.object.ordinal);
    }
}

struct Reader {
    const std::string& data;
    size_t position = 0;
    bool isBroken = false;

    int number()
    {
        if (position + 4 > data.size()) {
            isBroken = true;
            return 0;
        }
        unsigned int value = 0;
        for (int index = 0; index < 4; index++) value = (value << 8) | (unsigned char)data[position++];
        return (int)value;
    }

    int count()
    {
        int value = number();
        if (value < 0 || value > (int)(data.size() - position)) isBroken = true;
        return isBroken ? 0 : value;
    }

    std::string text()
    {
        int length = count();
        std::string value = data.substr(position, length);
        position += length;
        return value;
    }

    SavedValue value()
    {
        SavedValue value;
        value.kind = number();
        value.number = number();
        if (value.kind == VALUE_TEXT) value.text = text();
        if (value.kind == VALUE_OBJECT) {
            value.object.id = number();
            value.object.pid = number();
            value.object.tile = number();
            value.object.elevation = number();
            value.object.ordinal = number();
        }
        return value;
    }
};

// The last thing in SAVE.DAT, with its own size and mark at the very end.
int script_state_save(DB_FILE* stream)
{
    SavedState taken = take_state();

    std::string out;
    write_int(out, kStateVersion);
    write_int(out, taken.light);
    write_int(out, (int)taken.programs.size());
    for (const SavedProgram& program : taken.programs) {
        write_int(out, program.sid);
        write_int(out, program.scriptIndex);
        write_int(out, (int)program.values.size());
        for (const SavedValue& value : program.values) write_value(out, value);
    }
    write_int(out, (int)taken.exports.size());
    for (const SavedExport& exported : taken.exports) {
        write_text(out, exported.name);
        write_value(out, exported.value);
    }
    write_int(out, (int)taken.mapObjects.size());
    for (const SavedMapObject& object : taken.mapObjects) {
        write_int(out, object.isLocal);
        write_int(out, object.var);
        write_value(out, object.value);
    }
    write_int(out, (int)out.size());
    write_int(out, kStateMagic);

    return db_fwrite(out.data(), 1, out.size(), stream) == out.size() ? 0 : -1;
}

// Called before the map is loaded. Without the mark it is a game saved by another
// version, and it loads as it always did.
void script_state_prepare(DB_FILE* stream)
{
    script_state_cancel();

#ifdef FALLOUT_SELFTEST
    // To see what the original game forgets.
    if (getenv("SELFTEST_OLDLOAD") != NULL) return;
#endif

    long position = db_ftell(stream);
    long length = db_filelength(stream);
    std::string data;
    if (length > position + 8 && db_fseek(stream, length - 8, SEEK_SET) == 0) {
        std::string tail(8, '\0');
        if (db_fread(&(tail[0]), 1, 8, stream) == 8) {
            Reader reader = { tail };
            int size = reader.number();
            if (reader.number() == kStateMagic && size > 0 && size <= length - position - 8
                && db_fseek(stream, length - 8 - size, SEEK_SET) == 0) {
                data.resize(size);
                if (db_fread(&(data[0]), 1, size, stream) != (size_t)size) data.clear();
            }
        }
    }
    db_fseek(stream, position, SEEK_SET);
    if (data.empty()) return;

    Reader reader = { data };
    if (reader.number() != kStateVersion) return;

    SavedState read;
    read.light = reader.number();
    int programs = reader.count();
    for (int index = 0; index < programs && !reader.isBroken; index++) {
        SavedProgram program;
        program.sid = reader.number();
        program.scriptIndex = reader.number();
        int values = reader.count();
        for (int value = 0; value < values && !reader.isBroken; value++) program.values.push_back(reader.value());
        if (values <= kMaxValues) read.programs.push_back(program);
    }
    int exports = reader.count();
    for (int index = 0; index < exports && !reader.isBroken; index++) {
        SavedExport exported;
        exported.name = reader.text();
        exported.value = reader.value();
        read.exports.push_back(exported);
    }
    int mapObjects = reader.count();
    for (int index = 0; index < mapObjects && !reader.isBroken; index++) {
        SavedMapObject object;
        object.isLocal = reader.number();
        object.var = reader.number();
        object.value = reader.value();
        read.mapObjects.push_back(object);
    }
    if (reader.isBroken) {
        debug_printf("\nLOADSAVE: the state of the scripts cannot be read, they start again.\n");
        return;
    }

    state = read;
    isResuming = true;
}

bool script_state_is_resuming()
{
    return isResuming;
}

void script_state_cancel()
{
    isResuming = false;
    state = SavedState();
}

static const SavedProgram* find_program(int sid, int scriptIndex)
{
    for (const SavedProgram& program : state.programs) {
        // The script of the map gets a new number in each game.
        if (program.scriptIndex == scriptIndex
            && (program.sid == sid || (SID_TYPE(sid) == SCRIPT_TYPE_SYSTEM && SID_TYPE(program.sid) == SCRIPT_TYPE_SYSTEM))) {
            return &program;
        }
    }
    return NULL;
}

bool script_state_has(int sid, int scriptIndex)
{
    return isResuming && find_program(sid, scriptIndex) != NULL;
}

static ProgramValue load_value(Program* program, const SavedValue& saved, const std::map<ObjectKey, Object*>& objects)
{
    ProgramValue value;
    value.opcode = VALUE_TYPE_INT;
    value.integerValue = 0;
    switch (saved.kind) {
    case VALUE_INT:
        value.integerValue = saved.number;
        break;
    case VALUE_FLOAT:
        value.opcode = VALUE_TYPE_FLOAT;
        value.integerValue = saved.number;
        break;
    case VALUE_STATIC_STRING:
        value.opcode = VALUE_TYPE_STRING;
        value.integerValue = saved.number;
        break;
    case VALUE_TEXT:
        if (program != NULL) {
            value.opcode = VALUE_TYPE_DYNAMIC_STRING;
            value.integerValue = interpretAddString(program, const_cast<char*>(saved.text.c_str()));
        }
        break;
    case VALUE_OBJECT:
        ObjectKey key = saved.object;
        normalize_key(key);
        auto it = objects.find(key);
        if (it != objects.end()) {
            value.opcode = VALUE_TYPE_PTR;
            value.pointerValue = it->second;
        } else {
#ifdef FALLOUT_SELFTEST
            fprintf(stderr, "SELFTEST FAIL: saved object %x is not here, id %d tile %d %d ordinal %d\n", saved.object.pid, saved.object.id, saved.object.tile, saved.object.elevation, saved.object.ordinal);
#endif
            debug_printf("\nLOADSAVE: object %x of a script is not here, id %d tile %d %d ordinal %d\n", saved.object.pid, saved.object.id, saved.object.tile, saved.object.elevation, saved.object.ordinal);
        }
        break;
    }
    return value;
}

// Called when everything is loaded.
void script_state_resume()
{
    if (!isResuming) return;

    std::map<ObjectKey, Object*> objects;
    for (auto& it : object_keys()) objects[it.second] = it.first;

    for (Script* script : scr_get_all()) {
        // Scripts of companions are loaded only when they are used.
        if (find_program(script->scr_id, script->scr_script_idx) != NULL && (script->scr_flags & SCRIPT_FLAG_0x01) == 0) {
            exec_script_proc(script->scr_id, SCRIPT_PROC_START);
        }
    }

    for (Script* script : scr_get_all()) {
        const SavedProgram* saved = find_program(script->scr_id, script->scr_script_idx);
        Program* program = script->program;
        if (saved == NULL || program == NULL || !is_at_rest(program)) continue;
        if (program->stackValues->size() - program->basePointer != saved->values.size()) {
            debug_printf("\nLOADSAVE: script %s has %d variables, the saved game has %d.\n", program->name, (int)program->stackValues->size() - program->basePointer, (int)saved->values.size());
            continue;
        }
        for (size_t index = 0; index < saved->values.size(); index++) {
            program->stackValues->at(program->basePointer + index) = load_value(program, saved->values[index], objects);
        }
    }

    for (const SavedExport& saved : state.exports) {
        if (saved.value.kind == VALUE_TEXT) {
            exportStoreText(saved.name.c_str(), saved.value.text.c_str());
        } else {
            ProgramValue value = load_value(NULL, saved.value, objects);
            exportStoreVariable(NULL, saved.name.c_str(), value);
        }
    }

    for (const SavedMapObject& saved : state.mapObjects) {
        ProgramValue value = load_value(NULL, saved.value, objects);
        if (value.opcode != VALUE_TYPE_PTR) continue;
        if (saved.isLocal) {
            map_set_local_var(saved.var, value);
        } else {
            map_set_global_var(saved.var, value);
        }
    }

    light_set_ambient(state.light, false);
    script_state_cancel();
}

static std::string describe(const SavedValue& value)
{
    switch (value.kind) {
    case VALUE_OBJECT:
        return "obj " + std::to_string(value.object.pid) + "@" + std::to_string(value.object.tile);
    case VALUE_TEXT:
        return value.text;
    }
    return std::to_string(value.kind) + ":" + std::to_string(value.number);
}

// For the robot: one line for each thing the scripts know.
void script_state_describe(std::vector<std::string>& lines)
{
    SavedState taken = take_state();
    lines.push_back("light " + std::to_string(taken.light));
    for (const SavedProgram& program : taken.programs) {
        char name[16] = "";
        scr_list_str(program.scriptIndex, name, sizeof(name));
        for (size_t index = 0; index < program.values.size(); index++) {
            int sid = SID_TYPE(program.sid) == SCRIPT_TYPE_SYSTEM ? 0 : program.sid;
            lines.push_back(std::string("script ") + name + " " + std::to_string(sid) + " g" + std::to_string(index) + " = " + describe(program.values[index]));
        }
    }
    for (const SavedExport& exported : taken.exports) {
        lines.push_back("export " + exported.name + " = " + describe(exported.value));
    }
    for (const SavedMapObject& object : taken.mapObjects) {
        lines.push_back((object.isLocal ? "lvar object " : "mvar object ") + std::to_string(object.var) + " = " + describe(object.value));
    }
    std::sort(lines.begin(), lines.end());
}

} // namespace fallout
