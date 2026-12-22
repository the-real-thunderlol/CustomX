#pragma once
#include "gun.h"
#include "log.h"
#include "tables.h"
#include "rng.h"
#include "generator.h"
#include "fit.h"
#include "avl.h"
#include "history.h"
#include "loadout.h"
#include "sort.h"
#include "../storage/csv.h"
#include "../storage/glb.h"
#include "../storage/obj.h"
#include <filesystem>
#include <string>
#include <vector>
using namespace std;

const int WHOLE_GUN = -1;   // export target, instead of a slot

// everything the screens and the harness may do to a gun, no window needed
struct Workbench {
    WeaponTree tree;
    AttachmentAVL catalogue;
    HistoryStacks history;
    LoadoutList guns;
    PartTypeTable types;
    RuleTable rules;
    Log log;
    bool exploded = false;
    string status;          // the status line, why the last action was refused or what it did
    bool refused = false;   // the status line holds a refusal or a failure
    string seed;            // seed of the last full generation
    string data_dir;
    int revision = 0;       // goes up on every change to the gun, viewports rebuild their meshes on it

    Workbench (const string& dataDir = "data", const string& logPath = "gunsmith.log", bool echo = true) {
        data_dir = dataDir;
        log.open(logPath, echo);
        load();
        buildBase();
        FitPass::run(tree, types, log);
    }

    ~Workbench () {
        tree.clear();
        catalogue.clear();
        guns.clear();
    }

    ////// feedback, every refusal and failure reaches the status line and the log

    bool ok (const string& message) {
        status = message;
        refused = false;
        return true;
    }

    bool refuse (const string& message) {
        status = message;
        refused = true;
        log.warn(message);
        return false;
    }

    bool fail (const string& message) {
        status = message;
        refused = true;
        log.error(message);
        return false;
    }

    ////// editing

    // the five required parts at their default size
    void buildBase () {
        tree.clear();
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            if (types.required[i]) tree.add(types.defaultPart((PartType)i));
        }
    }

    // closes every edit: fit, then one command on the undo stack
    bool commit (CommandKind kind, PartType slot, const Gun_Snapshot& before, const string& message) {
        FitPass::run(tree, types, log);
        revision++;

        EditCommand command;
        command.kind = kind;
        command.slot = slot;
        command.before = before;
        command.after = tree.snapshot();
        command.oldPart = command.before.parts[slot];
        command.newPart = command.after.parts[slot];
        command.oldColor = command.oldPart.color;
        command.newColor = command.newPart.color;

        if (history.record(command)) return ok(message);
        log.warn("Undo limit of " + to_string(HISTORY_LIMIT) + " steps reached, oldest edit discarded");
        return ok(message + " (undo limit of " + to_string(HISTORY_LIMIT) + " steps reached, oldest edit discarded)");
    }

    // an empty seed becomes a random one, handed back through the argument
    void generate (string& seedText) {
        if (seedText.empty()) seedText = Random_Seed();
        Gun_Snapshot before = tree.snapshot();
        Rng rng(seedText);
        Generator::generateWeapon(tree, rng, types, seedText);
        seed = seedText;
        commit(CMD_GENERATE, RECEIVER, before, "Generated weapon from seed " + seedText);
    }

    // puts a part in its slot, a swap when the slot is taken
    bool place (const Gun_Part& part, const string& message) {
        string slot_name = PART_TYPE_NAMES[part.type];
        string reason;
        if (!rules.canEquip(tree, part.type, reason)) return refuse("Cannot equip " + slot_name + ": " + reason);

        Gun_Snapshot before = tree.snapshot();
        if (!tree.add(part)) return refuse("Cannot equip " + slot_name + ": requires " + PART_TYPE_NAMES[MOUNTS[part.type].host]);
        return commit(before.present[part.type] ? CMD_SWAP : CMD_EQUIP, part.type, before, message);
    }

    bool generatePart (PartType type, string& seedText) {
        if (seedText.empty()) seedText = Random_Seed();
        string slot_name = PART_TYPE_NAMES[type];
        Rng rng(seedText + ":" + slot_name);    // each type rolls its own numbers from one seed
        Gun_Part part = Generator::rollPart(type, rng, types);
        part.name = slot_name + " " + seedText;
        part.seed = seedText;
        return place(part, "Generated " + part.name);
    }

    bool equip (int partId) {
        Gun_Part* saved = catalogue.search(partId);
        if (saved == NULL) return refuse("Cannot equip part #" + to_string(partId) + ": not in the catalogue");
        return place(*saved, "Equipped " + saved->name);
    }

    bool strip (PartType type) {
        string slot_name = PART_TYPE_NAMES[type];
        if (types.required[type]) return refuse("Cannot remove " + slot_name + ": it is a required part");
        if (tree.find(type) == NULL) return refuse("Cannot remove " + slot_name + ": the slot is empty");

        Gun_Snapshot before = tree.snapshot();
        Free_Tree(tree.remove(type));       // whatever hangs on it goes with it
        return commit(CMD_REMOVE, type, before, "Removed " + slot_name);
    }

    bool recolor (PartType type, Part_Color color) {
        Gun_Part* part = tree.find(type);
        if (part == NULL) return refuse(string("Cannot recolor ") + PART_TYPE_NAMES[type] + ": the slot is empty");
        if (Same_Color(part->color, color)) return true;

        Gun_Snapshot before = tree.snapshot();
        part->color = color;
        return commit(CMD_RECOLOR, type, before, string("Recolored ") + PART_TYPE_NAMES[type]);
    }

    void clearAll () {
        Gun_Snapshot before = tree.snapshot();
        buildBase();
        commit(CMD_CLEAR, RECEIVER, before, "Cleared to the base configuration");
    }

    bool undo () {
        if (!history.undo(tree)) return refuse("Nothing to undo");
        FitPass::run(tree, types, log);
        revision++;
        return ok("Undo");
    }

    bool redo () {
        if (!history.redo(tree)) return refuse("Nothing to redo");
        FitPass::run(tree, types, log);
        revision++;
        return ok("Redo");
    }

    // view state only, nothing goes on the undo stack
    void toggleExplode () {
        exploded = !exploded;
    }

    ////// saving and loading

    string file (const char* name) {
        return data_dir + "/" + name;
    }

    bool writeParts () {
        CsvTable table;
        catalogue.inorder([&](Gun_Part& part) {
            table.rows.push_back({to_string(part.part_id), PART_TYPE_NAMES[part.type], part.name, Float_Text(part.length),
                                  Float_Text(part.height), Float_Text(part.width), Hex_Text(part.color), part.seed, part.created});
        });
        if (CsvStore::write(file("parts.csv"), PARTS_SCHEMA, table)) return true;
        return fail("Could not write " + file("parts.csv"));
    }

    bool writeGuns () {
        CsvTable gun_table;
        CsvTable slot_table;
        for (GunNode* gun = guns.head; gun != NULL; gun = gun->next) {
            gun_table.rows.push_back({to_string(gun->gun_id), gun->name, gun->seed, gun->created});
            for (int i = 0; i < PART_TYPE_COUNT; i++) {
                if (gun->partIds[i] != 0) slot_table.rows.push_back({to_string(gun->gun_id), PART_TYPE_NAMES[i], to_string(gun->partIds[i])});
            }
        }
        if (CsvStore::write(file("guns.csv"), GUNS_SCHEMA, gun_table)
            && CsvStore::write(file("gun_parts.csv"), GUN_PARTS_SCHEMA, slot_table)) return true;
        return fail("Could not write " + file("guns.csv") + " and " + file("gun_parts.csv"));
    }

    // above every ID in the catalogue and every ID a saved gun still refers to,
    // so a deleted part's ID is never handed to a different part
    int nextPartId () {
        int highest = catalogue.maxId();
        for (GunNode* gun = guns.head; gun != NULL; gun = gun->next) {
            for (int id : gun->partIds) {
                if (id > highest) highest = id;
            }
        }
        return highest + 1;
    }

    // a new catalogue record for a part on the gun, under a new ID
    void storePart (Gun_Part* part) {
        part->part_id = nextPartId();
        part->created = Time_Text("%Y-%m-%dT%H:%M:%S");
        Gun_Part record = *part;
        Clear_Links(record);
        catalogue.insert(record);
    }

    bool savePart (PartType type) {
        Gun_Part* part = tree.find(type);
        if (part == NULL) return refuse(string("Cannot save ") + PART_TYPE_NAMES[type] + ": the slot is empty");
        storePart(part);
        if (!writeParts()) return false;
        return ok("Saved part #" + to_string(part->part_id) + " " + part->name);
    }

    bool saveGun (const string& name) {
        if (name.empty()) return refuse("Cannot save gun: enter a gun name");

        GunNode record;
        record.gun_id = guns.maxId() + 1;
        record.name = name;
        record.seed = seed;
        record.created = Time_Text("%Y-%m-%dT%H:%M:%S");
        tree.preorder([&](Gun_Part* part) {         // parts never saved, or edited since, are saved first
            Gun_Part* saved = catalogue.search(part->part_id);
            if (saved == NULL || !Same_Record(*saved, *part)) storePart(part);
            record.partIds[part->type] = part->part_id;
        });
        guns.append(record);

        if (!writeParts() || !writeGuns()) return false;
        return ok("Saved gun #" + to_string(record.gun_id) + " " + name);
    }

    // rebuilds a saved gun by catalogue lookup of every slot
    void buildGun (const GunNode& gun, WeaponTree& out) {
        out.clear();
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            Gun_Part* saved = catalogue.search(gun.partIds[i]);
            if (saved != NULL && saved->type == i && out.add(*saved)) continue;

            if (gun.partIds[i] != 0) {
                log.warn("Gun " + gun.name + ": part #" + to_string(gun.partIds[i]) + " for slot " + PART_TYPE_NAMES[i] + " is unavailable");
            }
            if (types.required[i]) out.add(types.defaultPart((PartType)i));    // placeholder, optional slots stay empty
        }
        FitPass::run(out, types, log);
    }

    bool loadGun (int gunId) {
        GunNode* gun = guns.find(gunId);
        if (gun == NULL) return refuse("Cannot load gun #" + to_string(gunId) + ": not saved");

        Gun_Snapshot before = tree.snapshot();
        buildGun(*gun, tree);
        seed = gun->seed;
        return commit(CMD_LOAD, RECEIVER, before, "Loaded gun " + gun->name);
    }

    bool deletePart (int partId) {
        if (!catalogue.remove(partId)) return refuse("Cannot delete part #" + to_string(partId) + ": not in the catalogue");
        if (!writeParts()) return false;
        return ok("Deleted part #" + to_string(partId));
    }

    bool deleteGun (int gunId) {
        if (!guns.remove(gunId)) return refuse("Cannot delete gun #" + to_string(gunId) + ": not saved");
        if (!writeGuns()) return false;
        return ok("Deleted gun #" + to_string(gunId));
    }

    ////// lists for the drawer and the library

    // type -1 lists every type, in ascending ID before any other sort
    vector<Gun_Part*> listParts (int type, SortKey key, const string& search) {
        vector<Gun_Part*> found;
        catalogue.inorder([&](Gun_Part& part) {
            if ((type < 0 || part.type == type) && Contains_No_Case(part.name, search)) found.push_back(&part);
        });
        if (key == SORT_NAME) insertionSort(found.data(), (int)found.size(), [](Gun_Part* a, Gun_Part* b) { return Compare_No_Case(a->name, b->name) < 0; });
        if (key == SORT_TYPE) insertionSort(found.data(), (int)found.size(), [](Gun_Part* a, Gun_Part* b) { return a->type < b->type; });
        return found;
    }

    vector<GunNode*> listGuns (SortKey key, const string& search) {
        vector<GunNode*> found;
        for (GunNode* gun = guns.head; gun != NULL; gun = gun->next) {
            if (Contains_No_Case(gun->name, search)) found.push_back(gun);
        }
        if (key == SORT_NAME) insertionSort(found.data(), (int)found.size(), [](GunNode* a, GunNode* b) { return Compare_No_Case(a->name, b->name) < 0; });
        if (key == SORT_ID)   insertionSort(found.data(), (int)found.size(), [](GunNode* a, GunNode* b) { return a->gun_id < b->gun_id; });
        return found;
    }

    ////// export

    typedef bool (*ModelWriter)(const string& path, const vector<Placed_Part>& parts);

    // the assembled gun, or one part at the origin
    bool exportModel (const string& path, int slot, ModelWriter write) {
        vector<Placed_Part> parts = Layout::placeAll(tree, 0);
        if (slot != WHOLE_GUN) {
            Gun_Part* part = tree.find((PartType)slot);
            if (part == NULL) return refuse(string("Cannot export ") + PART_TYPE_NAMES[slot] + ": the slot is empty");
            parts = {{part, Position()}};
        }
        if (path.empty()) return refuse("Cannot export: enter an export path");
        if (!write(path, parts)) return fail("Export failed: cannot write " + path);

        log.info("Exported " + to_string(parts.size()) + " part(s) to " + path);
        return ok("Exported " + path);
    }

    bool exportGlb (const string& path, int slot = WHOLE_GUN) {
        return exportModel(path, slot, GlbWriter::write);
    }

    // beside the GLB, same base name
    bool exportObj (const string& path, int slot = WHOLE_GUN) {
        return exportModel(path.empty() ? path : filesystem::path(path).replace_extension(".obj").string(), slot, ObjWriter::write);
    }

    ////// startup

    void load () {
        if (!filesystem::exists(file("part_types.csv"))) log.info("part_types.csv not found, using compiled dimension ranges");
        if (!filesystem::exists(file("rules.csv")))      log.info("rules.csv not found, using compiled rules");
        types.load(CsvStore::read(file("part_types.csv"), PART_TYPES_SCHEMA, log));
        rules.load(CsvStore::read(file("rules.csv"), RULES_SCHEMA, log));

        for (const vector<string>& row : CsvStore::read(file("parts.csv"), PARTS_SCHEMA, log).rows) {
            Gun_Part part;
            Parse_Int(row[0], part.part_id);
            part.type = (PartType)Find_Name(PART_TYPE_NAMES, PART_TYPE_COUNT, row[1]);
            part.name = row[2];
            Parse_Float(row[3], part.length);
            Parse_Float(row[4], part.height);
            Parse_Float(row[5], part.width);
            Parse_Hex(row[6], part.color);
            part.seed = row[7];
            part.created = row[8];

            if (part.part_id <= 0 || part.name.empty() || catalogue.search(part.part_id) != NULL) {
                log.warn("parts.csv: part #" + row[0] + " has a bad or repeated ID or no name, row skipped");
                continue;
            }
            if (!types.inRange(part)) {             // keep the record, swap in the placeholder size
                log.warn("parts.csv: part #" + row[0] + " is outside the " + row[1] + " range, default dimensions used");
                Gun_Part placeholder = types.defaultPart(part.type);
                part.length = placeholder.length;
                part.height = placeholder.height;
                part.width  = placeholder.width;
            }
            catalogue.insert(part);
        }

        for (const vector<string>& row : CsvStore::read(file("guns.csv"), GUNS_SCHEMA, log).rows) {
            GunNode gun;
            Parse_Int(row[0], gun.gun_id);
            gun.name = row[1];
            gun.seed = row[2];
            gun.created = row[3];
            if (gun.gun_id <= 0 || gun.name.empty() || guns.find(gun.gun_id) != NULL) {
                log.warn("guns.csv: gun #" + row[0] + " has a bad or repeated ID or no name, row skipped");
                continue;
            }
            guns.append(gun);
        }

        for (const vector<string>& row : CsvStore::read(file("gun_parts.csv"), GUN_PARTS_SCHEMA, log).rows) {
            int gun_id = 0;
            Parse_Int(row[0], gun_id);
            GunNode* gun = guns.find(gun_id);
            if (gun == NULL) {
                log.warn("gun_parts.csv: gun #" + row[0] + " is not in guns.csv, row skipped");
                continue;
            }
            Parse_Int(row[2], gun->partIds[Find_Name(PART_TYPE_NAMES, PART_TYPE_COUNT, row[1])]);
        }
    }
};
