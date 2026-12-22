// console harness: runs every test the SRS tags Harness, no window needed.
// one PASS or FAIL line per test, exit code 1 when any test fails
#include "core/workbench.h"
#include <chrono>
#include <cmath>
#include <memory>

const float SLACK = 0.01f;          // for comparing fitted sizes, in mm
const double LIMIT_MS = 50;         // NFR-01
bool test_ok = true;

#define CHECK(condition) check((condition), #condition, __LINE__)
void check (bool ok, const char* what, int line) {
    if (ok) return;
    test_ok = false;
    cout << "    line " << line << ": " << what << endl;
}

////// helpers

filesystem::path root () {
    return filesystem::temp_directory_path() / "customx_tests";
}

// an empty data folder, so the saved guns of the real app are never touched
string freshFolder (const char* name) {
    filesystem::path folder = root() / name;
    filesystem::remove_all(folder);
    filesystem::create_directories(folder);
    return folder.string();
}

// opening the same folder again is what a restart does. on the heap, the history is too big for the Windows stack
unique_ptr<Workbench> openBench (const string& folder) {
    return make_unique<Workbench>(folder, folder + "/test.log", false);
}

void generate (Workbench& bench, string seed) {
    bench.generate(seed);
}

bool generatePart (Workbench& bench, PartType type, string seed) {
    return bench.generatePart(type, seed);
}

bool contains (const string& text, const string& piece) {
    return text.find(piece) != string::npos;
}

bool near (float a, float b) {
    return fabsf(a - b) <= SLACK;
}

bool sameGun (const Gun_Snapshot& a, const Gun_Snapshot& b) {
    for (int i = 0; i < PART_TYPE_COUNT; i++) {
        if (a.present[i] != b.present[i]) return false;
        if (a.present[i] && !Same_Record(a.parts[i], b.parts[i])) return false;
    }
    return true;
}

template <typename Work>
double milliseconds (Work work) {
    auto start = chrono::steady_clock::now();
    work();
    return chrono::duration<double, milli>(chrono::steady_clock::now() - start).count();
}

// parts of every type in turn, IDs 1 to count, straight into the catalogue
void fillCatalogue (Workbench& bench, int count) {
    const char* names[5] = {"stock", "Grip pad", "grip", "Barrel", "BARREL"};
    for (int i = 0; i < count; i++) {
        Gun_Part part = bench.types.defaultPart((PartType)(i % PART_TYPE_COUNT));
        part.part_id = i + 1;
        part.name = names[i * 7 % 5];
        bench.catalogue.insert(part);
    }
}

// SRS Appendix C.2, rules F1 to F8 on a fitted gun
bool followsFitRules (WeaponTree& tree) {
    Gun_Part* p[PART_TYPE_COUNT];
    for (int i = 0; i < PART_TYPE_COUNT; i++) p[i] = tree.find((PartType)i);
    Gun_Part *receiver = p[RECEIVER], *handguard = p[HANDGUARD], *barrel = p[BARREL], *muzzle = p[MUZZLE];
    bool ok = receiver != NULL && barrel != NULL;
    if (!ok) return false;

    for (Gun_Part* part : {p[STOCK], handguard}) {                                      // F1, F2
        if (part != NULL) ok = ok && near(part->fit_height, receiver->fit_height) && near(part->fit_width, receiver->fit_width);
    }
    float most_height = handguard != NULL ? handguard->fit_height - 8 : receiver->fit_height;   // F3
    float most_width  = handguard != NULL ? handguard->fit_width  - 8 : receiver->fit_width;
    ok = ok && near(barrel->fit_height, fminf(barrel->height, most_height)) && near(barrel->fit_width, fminf(barrel->width, most_width));
    if (muzzle != NULL) {                                                               // F4
        ok = ok && near(muzzle->fit_height, fmaxf(muzzle->height, barrel->fit_height + 4))
                && near(muzzle->fit_width,  fmaxf(muzzle->width,  barrel->fit_width  + 4));
    }
    float rolled = p[MAGAZINE]->length + p[TRIGGER]->length + p[GRIP]->length;          // F5
    float scale = fminf(1, (receiver->fit_length - 10) / rolled);
    for (PartType type : {MAGAZINE, TRIGGER, GRIP}) ok = ok && near(p[type]->fit_length, p[type]->length * scale);
    if (p[OPTIC] != NULL)    ok = ok && near(p[OPTIC]->fit_length, fminf(p[OPTIC]->length, receiver->fit_length));             // F6
    if (p[FOREGRIP] != NULL) ok = ok && near(p[FOREGRIP]->fit_length, fminf(p[FOREGRIP]->length, handguard->fit_length / 4)); // F7
    for (PartType type : {OPTIC, MAGAZINE, TRIGGER, GRIP, FOREGRIP}) {                  // F8
        float host_width = type == FOREGRIP && handguard != NULL ? handguard->fit_width : receiver->fit_width;
        if (p[type] != NULL) ok = ok && near(p[type]->fit_width, fminf(p[type]->width, host_width));
    }
    return ok;
}

// F9, a part pushed outside its range must have been reported
bool rangesReported (WeaponTree& tree, const PartTypeTable& types, int warnings) {
    int outside = 0;
    tree.preorder([&](Gun_Part* part) {
        const DimensionRange& range = types.ranges[part->type];
        if (Outside(part->fit_length, range.min_length, range.max_length) || Outside(part->fit_height, range.min_height, range.max_height)
            || Outside(part->fit_width, range.min_width, range.max_width)) outside++;
    });
    return outside == warnings;
}

bool overlaps (const vector<Placed_Part>& placed) {
    for (size_t i = 0; i < placed.size(); i++) {
        for (size_t j = i + 1; j < placed.size(); j++) {
            if (Layout::intersect(Layout::bounds(placed[i]), Layout::bounds(placed[j]))) return true;
        }
    }
    return false;
}

// clear distance between two boxes along the axis that separates them most, negative when they overlap
float separation (const Bounds& a, const Bounds& b) {
    float x = fmaxf(a.min.x - b.max.x, b.min.x - a.max.x);
    float y = fmaxf(a.min.y - b.max.y, b.min.y - a.max.y);
    float z = fmaxf(a.min.z - b.max.z, b.min.z - a.max.z);
    return fmaxf(x, fmaxf(y, z));
}

////// generation

void tenSlots () {
    auto bench = openBench(freshFolder("tc05"));
    generate(*bench, "tc05");
    CHECK(bench->tree.count() == 10);
    CHECK(bench->tree.hasRequiredParts(bench->types.required));
    int seen[PART_TYPE_COUNT] = {};
    bench->tree.preorder([&](Gun_Part* part) { seen[part->type]++; });
    for (int times : seen) CHECK(times == 1);
}

void sameSeed () {
    auto a = openBench(freshFolder("tc06a")), b = openBench(freshFolder("tc06b"));
    generate(*a, "alpha");
    generate(*b, "alpha");
    CHECK(sameGun(a->tree.snapshot(), b->tree.snapshot()));
    generate(*b, "beta");
    Gun_Snapshot first = a->tree.snapshot(), other = b->tree.snapshot();
    bool differs = false;
    for (int i = 0; i < PART_TYPE_COUNT; i++) {
        differs = differs || first.parts[i].length != other.parts[i].length || first.parts[i].height != other.parts[i].height
                          || first.parts[i].width != other.parts[i].width;
    }
    CHECK(differs);
}

void singlePart () {
    auto bench = openBench(freshFolder("tc07"));
    generate(*bench, "tc07");
    Gun_Snapshot before = bench->tree.snapshot();
    CHECK(generatePart(*bench, OPTIC, "x"));
    Gun_Snapshot after = bench->tree.snapshot();
    for (int i = 0; i < PART_TYPE_COUNT; i++) CHECK(Same_Record(before.parts[i], after.parts[i]) == (i != OPTIC));
    CHECK(followsFitRules(bench->tree));
}

////// editing and rules

void buildFromSaved () {
    auto bench = openBench(freshFolder("tc08"));
    generate(*bench, "tc08");
    Gun_Snapshot saved = bench->tree.snapshot();
    for (int i = 0; i < PART_TYPE_COUNT; i++) CHECK(bench->savePart((PartType)i));
    bench->clearAll();
    for (int id = 1; id <= PART_TYPE_COUNT; id++) CHECK(bench->equip(id));
    CHECK(sameGun(bench->tree.snapshot(), saved));
    CHECK(followsFitRules(bench->tree));
    for (int id = 1; id <= PART_TYPE_COUNT; id++) CHECK(Same_Record(*bench->catalogue.search(id), saved.parts[id - 1]));
}

void blockedEquip () {
    string folder = freshFolder("tc09");
    auto bench = openBench(folder);
    generate(*bench, "tc09");
    CHECK(bench->savePart(FOREGRIP));
    bench->clearAll();

    auto refused = [&](const char* missing) {
        int edits = bench->history.undoStack.top, warnings = bench->log.warns;
        Gun_Snapshot before = bench->tree.snapshot();
        CHECK(!bench->equip(1));
        CHECK(contains(bench->status, missing));
        CHECK(bench->history.undoStack.top == edits);
        CHECK(bench->log.warns == warnings + 1);
        CHECK(sameGun(bench->tree.snapshot(), before));
    };
    refused("Handguard");

    CsvTable rules;
    rules.rows.push_back({"Foregrip", "Stock", "Bottom0", "Foregrip requires Stock"});
    CHECK(CsvStore::write(folder + "/rules.csv", RULES_SCHEMA, rules));
    bench = openBench(folder);
    CHECK(generatePart(*bench, HANDGUARD, "tc09"));
    refused("Stock");
}

void equipSwapRemove () {
    auto bench = openBench(freshFolder("tc10"));
    CHECK(generatePart(*bench, HANDGUARD, "a"));
    CHECK(bench->tree.find(BARREL)->Part_Back == bench->tree.find(HANDGUARD));
    CHECK(generatePart(*bench, FOREGRIP, "a"));
    CHECK(generatePart(*bench, FOREGRIP, "b"));
    CHECK(bench->tree.find(FOREGRIP)->seed == "b");
    CHECK(bench->strip(HANDGUARD));
    CHECK(bench->tree.find(FOREGRIP) == NULL);
    CHECK(bench->tree.find(BARREL)->Part_Back == bench->tree.receiver);
    CHECK(!bench->strip(BARREL));
    CHECK(bench->tree.find(BARREL) != NULL);
    CHECK(bench->history.undoStack.top == 4);
}

void clearAndUndo () {
    auto bench = openBench(freshFolder("tc28"));
    generate(*bench, "tc28");
    Gun_Snapshot before = bench->tree.snapshot();
    bench->clearAll();
    CHECK(bench->tree.count() == 5);
    for (PartType type : {RECEIVER, BARREL, MAGAZINE, TRIGGER, GRIP}) {
        Gun_Part* part = bench->tree.find(type);
        CHECK(part != NULL && Same_Record(*part, bench->types.defaultPart(type)));
    }
    CHECK(bench->undo());
    CHECK(sameGun(bench->tree.snapshot(), before));
}

////// lists

void filterBySlot () {
    auto bench = openBench(freshFolder("tc11"));
    generate(*bench, "tc11");
    for (PartType type : {OPTIC, STOCK, OPTIC, FOREGRIP, STOCK, OPTIC}) CHECK(bench->savePart(type));
    for (int i = 0; i < PART_TYPE_COUNT; i++) {
        vector<Gun_Part*> found = bench->listParts(i, SORT_ID, "");
        size_t expected = i == OPTIC ? 3 : i == STOCK ? 2 : i == FOREGRIP ? 1 : 0;
        CHECK(found.size() == expected);
        for (size_t k = 0; k < found.size(); k++) {
            CHECK(found[k]->type == i);
            CHECK(k == 0 || found[k - 1]->part_id < found[k]->part_id);
        }
    }
}

void sortAndSearch () {
    auto bench = openBench(freshFolder("tc13"));
    fillCatalogue(*bench, 50);
    vector<Gun_Part*> by_id = bench->listParts(-1, SORT_ID, ""), by_name = bench->listParts(-1, SORT_NAME, ""), by_type = bench->listParts(-1, SORT_TYPE, "");
    CHECK(by_id.size() == 50 && by_name.size() == 50 && by_type.size() == 50);
    for (size_t i = 1; i < 50; i++) {       // equal keys must stay in ID order, that is what stable means
        int name = Compare_No_Case(by_name[i - 1]->name, by_name[i]->name), type = by_type[i - 1]->type - by_type[i]->type;
        CHECK(by_id[i - 1]->part_id < by_id[i]->part_id);
        CHECK(name < 0 || (name == 0 && by_name[i - 1]->part_id < by_name[i]->part_id));
        CHECK(type < 0 || (type == 0 && by_type[i - 1]->part_id < by_type[i]->part_id));
    }
    vector<Gun_Part*> found = bench->listParts(-1, SORT_ID, "gRiP");
    CHECK(found.size() == 20);              // "Grip pad" and "grip", ten of each
    for (Gun_Part* part : found) CHECK(part->name == "Grip pad" || part->name == "grip");
}

////// fitting

void fitAndNoOverlap () {
    PartTypeTable types;
    for (int i = 0; i < 1000 && test_ok; i++) {
        string seed = "tc12-" + to_string(i);
        WeaponTree tree;
        Log log;
        log.echo = false;
        Rng rng(seed);
        Generator::generateWeapon(tree, rng, types, seed);
        FitPass::run(tree, types, log);
        CHECK(followsFitRules(tree));
        CHECK(rangesReported(tree, types, log.warns));
        CHECK(!overlaps(Layout::placeAll(tree, 0)));

        Free_Tree(tree.remove(HANDGUARD));      // F3 has a second case, the barrel straight on the receiver
        FitPass::run(tree, types, log);
        CHECK(followsFitRules(tree));
        CHECK(!overlaps(Layout::placeAll(tree, 0)));
        tree.clear();
        if (!test_ok) cout << "    seed " << seed << endl;
    }

    // rolled parts rarely reach the limits, so one gun of oversized parts makes every rule do its work
    WeaponTree tree;
    Log log;
    log.echo = false;
    for (int i = 0; i < PART_TYPE_COUNT; i++) {
        Gun_Part part = types.defaultPart((PartType)i);
        if (i != RECEIVER && i != MUZZLE) {
            part.length *= 5;
            part.height *= 5;
            part.width  *= 5;
        }
        CHECK(tree.add(part));
    }
    FitPass::run(tree, types, log);
    CHECK(followsFitRules(tree));
    CHECK(!overlaps(Layout::placeAll(tree, 0)));
    Free_Tree(tree.remove(HANDGUARD));
    FitPass::run(tree, types, log);
    CHECK(followsFitRules(tree));
    tree.clear();
}

void explodeAndBack () {
    auto bench = openBench(freshFolder("tc16"));
    generate(*bench, "tc16");
    int edits = bench->history.undoStack.top;
    vector<Placed_Part> before = Layout::placeAll(bench->tree, 0);

    bench->toggleExplode();
    CHECK(bench->exploded);
    vector<Placed_Part> apart = Layout::placeAll(bench->tree, EXPLODE_GAP);
    for (size_t i = 0; i < apart.size(); i++) {
        for (size_t j = i + 1; j < apart.size(); j++) CHECK(separation(Layout::bounds(apart[i]), Layout::bounds(apart[j])) > 0);
        Gun_Part* part = apart[i].part;
        if (part->type == RECEIVER) continue;
        Gun_Part* mount = Link_Ref(part, Opposite(MOUNTS[part->type].link));
        for (const Placed_Part& other : apart) {
            if (other.part == mount) CHECK(separation(Layout::bounds(apart[i]), Layout::bounds(other)) >= EXPLODE_GAP - SLACK);
        }
    }

    bench->toggleExplode();
    CHECK(!bench->exploded);
    vector<Placed_Part> after = Layout::placeAll(bench->tree, 0);
    CHECK(after.size() == before.size());
    for (size_t i = 0; i < after.size(); i++) CHECK(after[i].at.x == before[i].at.x && after[i].at.y == before[i].at.y && after[i].at.z == before[i].at.z);
    CHECK(bench->history.undoStack.top == edits);
}

////// undo and redo

void undoSequence () {
    auto bench = openBench(freshFolder("tc17"));
    Gun_Snapshot state[4];
    state[0] = bench->tree.snapshot();
    CHECK(generatePart(*bench, STOCK, "a"));
    state[1] = bench->tree.snapshot();
    CHECK(generatePart(*bench, OPTIC, "b"));
    state[2] = bench->tree.snapshot();
    CHECK(bench->recolor(STOCK, {255, 0, 0, 255}));
    state[3] = bench->tree.snapshot();

    for (int i = 2; i >= 0; i--) {
        CHECK(bench->undo());
        CHECK(sameGun(bench->tree.snapshot(), state[i]));
    }
    for (int i = 1; i <= 2; i++) {
        CHECK(bench->redo());
        CHECK(sameGun(bench->tree.snapshot(), state[i]));
    }
    CHECK(bench->history.redoStack.top == 1);
    CHECK(bench->recolor(OPTIC, {0, 255, 0, 255}));
    CHECK(bench->history.redoStack.isEmpty());
    CHECK(!bench->redo());
}

void fiftyStepLimit () {
    auto bench = openBench(freshFolder("tc18"));
    Gun_Snapshot after_first;
    for (int i = 1; i <= 51; i++) {
        CHECK(bench->recolor(RECEIVER, {(unsigned char)i, 0, 0, 255}));
        if (i == 1) after_first = bench->tree.snapshot();
    }
    CHECK(contains(bench->status, "limit"));        // the user is told the oldest edit went
    for (int i = 0; i < 50; i++) CHECK(bench->undo());
    CHECK(!bench->undo());
    CHECK(contains(bench->status, "Nothing to undo"));
    CHECK(sameGun(bench->tree.snapshot(), after_first));
}

////// files

void saveAndReload () {
    const string name = "Long, heavy \"bull\" barrel";
    string folder = freshFolder("tc19"), text;
    auto bench = openBench(folder);
    generate(*bench, "tc19");
    bench->tree.find(BARREL)->name = name;
    CHECK(bench->savePart(BARREL));
    CHECK(bench->saveGun("My gun"));
    Gun_Snapshot saved = bench->tree.snapshot();

    bench = openBench(folder);
    CHECK(bench->catalogue.size == 10);
    CHECK(bench->catalogue.search(1) != NULL && bench->catalogue.search(1)->name == name);
    CHECK(bench->guns.size == 1 && bench->guns.head->name == "My gun");
    CHECK(bench->loadGun(1));
    CHECK(sameGun(bench->tree.snapshot(), saved));

    CHECK(Read_File(folder + "/parts.csv", text));
    CHECK(text.compare(0, 51, "part_id,type,name,length,height,width,color,seed,cr") == 0);
    CHECK(contains(text, "\"Long, heavy \"\"bull\"\" barrel\""));
}

void brokenCsv () {
    string folder = freshFolder("tc27");
    const string parts = "part_id,type,name,length,height,width,color,seed,created\n"
                         "1,Receiver,A,160,40,30,4A4A4AFF,s,t\n"
                         "2,Barrel,B,90,10,10,4A4A4AFF,s,t\n"
                         "3,Magazine,C,45,60,22,4A4A4AFF,s,t\n"
                         "4,Trigger,short row\n"
                         "5,Grip,E,not a number,50,26,4A4A4AFF,s,t\n";
    CHECK(Write_File(folder + "/parts.csv", parts));
    auto bench = openBench(folder);                             // no guns.csv
    CHECK(bench->catalogue.size == 3);
    CHECK(bench->log.warns == 2);
    CHECK(bench->log.errors == 0);
    CHECK(bench->guns.size == 0);

    CHECK(Write_File(folder + "/guns.csv", "gun_id,name,seed,created\n1,Gun,s,t\n"));     // a gun that uses the bad row
    CHECK(Write_File(folder + "/gun_parts.csv", "gun_id,slot,part_id\n1,Receiver,1\n1,Barrel,2\n1,Magazine,3\n1,Grip,5\n"));
    bench = openBench(folder);
    int warnings = bench->log.warns;
    CHECK(bench->loadGun(1));
    CHECK(bench->tree.find(BARREL)->name == "B");
    CHECK(Same_Record(*bench->tree.find(GRIP), bench->types.defaultPart(GRIP)));
    CHECK(bench->log.warns > warnings);

    CHECK(Write_File(folder + "/parts.csv", ""));               // empty file
    CHECK(openBench(folder)->catalogue.size == 0);
}

////// data structures

// height of a subtree, -1 when a node is out of balance or remembers the wrong height
int checkedHeight (AvlNode* node) {
    if (node == NULL) return 0;
    int left = checkedHeight(node->left), right = checkedHeight(node->right);
    int height = 1 + (left > right ? left : right);
    return left < 0 || right < 0 || abs(left - right) > 1 || node->height != height ? -1 : height;
}

void avlBalance () {
    AttachmentAVL tree;
    auto insert = [&](int id) {
        Gun_Part part;
        part.part_id = id;
        tree.insert(part);
        CHECK(checkedHeight(tree.root) > 0);
    };
    for (int i = 0; i < 1000; i++) insert(i < 500 ? i + 1 : 501 + (i * 37) % 500);     // in order, then scattered
    CHECK(tree.size == 1000);
    CHECK(checkedHeight(tree.root) <= 14);          // 1.44 log2(1000)

    for (int id = 3; id <= 1000; id += 3) {
        CHECK(tree.remove(id));
        CHECK(checkedHeight(tree.root) > 0);
    }
    CHECK(!tree.remove(3));
    CHECK(tree.size == 667);
    int last = 0, count = 0;
    tree.inorder([&](Gun_Part& part) {
        CHECK(part.part_id > last && part.part_id % 3 != 0);
        last = part.part_id;
        count++;
    });
    CHECK(count == 667);
    CHECK(tree.search(3) == NULL && tree.search(4) != NULL && tree.maxId() == 1000);
    tree.clear();
}

void linkedList () {
    LoadoutList list;
    GunNode record;
    for (int id = 1; id <= 5; id++) {
        record.gun_id = id;
        list.append(record);
    }
    auto holds = [&](vector<int> ids) {             // walks both ways, and Next and Previous wrap around
        GunNode *forward = list.head, *backward = list.tail;
        for (size_t i = 0; i < ids.size(); i++) {
            CHECK(forward->gun_id == ids[i] && backward->gun_id == ids[ids.size() - 1 - i]);
            forward = list.next(forward);
            backward = list.prev(backward);
        }
        CHECK(forward == list.head && backward == list.tail && list.size == (int)ids.size());
    };
    holds({1, 2, 3, 4, 5});
    CHECK(list.remove(3));
    holds({1, 2, 4, 5});
    CHECK(list.remove(1));
    holds({2, 4, 5});
    CHECK(list.remove(5));
    holds({2, 4});
    CHECK(!list.remove(99));
    list.clear();
    CHECK(list.head == NULL && list.tail == NULL && list.size == 0);
}

// a deleted part's ID must not go to a new part while a saved gun still uses it
void deletedPartId () {
    string folder = freshFolder("tc36");
    auto bench = openBench(folder);
    generate(*bench, "old");
    CHECK(bench->saveGun("A"));
    int id = bench->catalogue.maxId();
    PartType type = bench->catalogue.search(id)->type;
    CHECK(bench->deletePart(id));

    bench = openBench(folder);
    CHECK(generatePart(*bench, type, "new"));
    CHECK(bench->savePart(type));
    CHECK(bench->tree.find(type)->part_id != id);
    int warnings = bench->log.warns;
    CHECK(bench->loadGun(1));
    Gun_Part* part = bench->tree.find(type);        // the default when the slot is required, else empty
    CHECK(bench->types.required[type] ? part != NULL && Same_Record(*part, bench->types.defaultPart(type)) : part == NULL);
    CHECK(bench->log.warns > warnings);
}

////// speed and memory

void speed () {
    auto bench = openBench(freshFolder("tc29"));
    generate(*bench, "tc29");
    fillCatalogue(*bench, 1000);
    CHECK(milliseconds([&] { FitPass::run(bench->tree, bench->types, bench->log); }) < LIMIT_MS);
    CHECK(milliseconds([&] { bench->listParts(OPTIC, SORT_ID, ""); }) < LIMIT_MS);
    CHECK(milliseconds([&] { bench->listParts(-1, SORT_NAME, ""); }) < LIMIT_MS);
    CHECK(milliseconds([&] { bench->listParts(-1, SORT_TYPE, ""); }) < LIMIT_MS);
}

// runs last, every node the tests above made must be gone too
void noLeaks () {
    {
        auto bench = openBench(freshFolder("tc31"));
        generate(*bench, "tc31");
        CHECK(bench->saveGun("A"));
        CHECK(bench->strip(HANDGUARD));
        CHECK(bench->undo());
        CHECK(bench->deletePart(1));
        CHECK(bench->loadGun(1));
        CHECK(bench->exportGlb(root().string() + "/tc31/gun.glb"));
        CHECK(bench->deleteGun(1));
        CHECK(LIVE_NODES > 0);
    }
    CHECK(LIVE_NODES == 0);
}

/////////////////////////////////////////////////////////////

struct Test {
    const char* id;
    const char* title;
    void (*run) ();
};
const Test TESTS[] = {
    {"TC-05", "Ten slots populated",              tenSlots},
    {"TC-06", "Deterministic seed",               sameSeed},
    {"TC-07", "Single-part generation",           singlePart},
    {"TC-08", "Assemble from catalogue",          buildFromSaved},
    {"TC-09", "Blocked equip and rule override",  blockedEquip},
    {"TC-10", "Equip, swap, remove",              equipSwapRemove},
    {"TC-11", "Filter per slot",                  filterBySlot},
    {"TC-12", "Fit and no overlap, 1000 seeds",   fitAndNoOverlap},
    {"TC-13", "Sort and search",                  sortAndSearch},
    {"TC-16", "Explode toggle",                   explodeAndBack},
    {"TC-17", "Undo and redo sequence",           undoSequence},
    {"TC-18", "50-step cap",                      fiftyStepLimit},
    {"TC-19", "CSV round trip and quoting",       saveAndReload},
    {"TC-27", "Malformed and empty CSV",          brokenCsv},
    {"TC-28", "Clear All",                        clearAndUndo},
    {"TC-29", "Timing, 1000 parts",               speed},
    {"TC-34", "AVL balance",                      avlBalance},
    {"TC-35", "Linked list",                      linkedList},
    {"TC-36", "Deleted part ID is not reused",    deletedPartId},
    {"TC-31", "Resource cleanup",                 noLeaks},     // last on purpose
};

int main () {
    int failed = 0, total = sizeof(TESTS) / sizeof(TESTS[0]);
    for (const Test& test : TESTS) {
        test_ok = true;
        test.run();
        cout << (test_ok ? "PASS " : "FAIL ") << test.id << " " << test.title << endl;
        if (!test_ok) failed++;
    }
    error_code ignored;
    filesystem::remove_all(root(), ignored);
    cout << total - failed << " of " << total << " passed" << endl;
    return failed == 0 ? 0 : 1;
}
