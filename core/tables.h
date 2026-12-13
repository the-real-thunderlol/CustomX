#pragma once
#include "gun.h"
#include "csv_table.h"
#include <cctype>
#include <string>
#include <vector>
using namespace std;

// generation range and default size of one part type, 1 unit = 1 mm
struct DimensionRange {
    float min_length, max_length;
    float min_height, max_height;
    float min_width,  max_width;
    float default_length, default_height, default_width;
};

const DimensionRange DEFAULT_RANGES[PART_TYPE_COUNT] = {
    {120, 210, 30, 52, 24, 38, 160, 40, 30},    // receiver
    { 60, 120,  8, 14,  8, 14,  90, 10, 10},    // barrel
    { 32,  58, 42, 78, 18, 28,  45, 60, 22},    // magazine
    {  4,   7, 12, 20,  6, 10,   5, 15,  8},    // trigger
    { 32,  58, 36, 64, 22, 32,  45, 50, 26},    // grip
    { 85, 155, 40, 70, 24, 38, 120, 55, 30},    // stock
    { 20,  40, 12, 24, 12, 24,  30, 18, 18},    // muzzle
    { 56, 104, 16, 30, 20, 34,  80, 22, 26},    // optic
    {100, 180, 22, 40, 24, 38, 140, 30, 30},    // handguard
    { 14,  26, 32, 58, 18, 28,  20, 45, 22},    // foregrip
};
const bool DEFAULT_REQUIRED[PART_TYPE_COUNT] = {true, true, true, true, true, false, false, false, false, false};

bool Outside (float value, float low, float high) {
    return value < low || value > high;
}

struct PartTypeTable {
    DimensionRange ranges[PART_TYPE_COUNT];
    bool required[PART_TYPE_COUNT];

    PartTypeTable () {
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            ranges[i] = DEFAULT_RANGES[i];
            required[i] = DEFAULT_REQUIRED[i];
        }
    }

    // rows of part_types.csv, types the file leaves out keep the compiled defaults
    void load (const CsvTable& table) {
        for (const vector<string>& row : table.rows) {
            int type = Find_Name(PART_TYPE_NAMES, PART_TYPE_COUNT, row[0]);
            int is_required = 0;
            Parse_Int(row[1], is_required);
            required[type] = is_required != 0;

            DimensionRange& range = ranges[type];
            Parse_Float(row[2], range.min_length);
            Parse_Float(row[3], range.max_length);
            Parse_Float(row[4], range.min_height);
            Parse_Float(row[5], range.max_height);
            Parse_Float(row[6], range.min_width);
            Parse_Float(row[7], range.max_width);
            Parse_Float(row[8], range.default_length);
            Parse_Float(row[9], range.default_height);
            Parse_Float(row[10], range.default_width);
        }
    }

    // the placeholder, also what Clear All puts back
    Gun_Part defaultPart (PartType type) const {
        Gun_Part part;
        part.type = type;
        part.name = string("Default ") + PART_TYPE_NAMES[type];
        part.name[8] = (char)tolower(part.name[8]);
        part.length = ranges[type].default_length;
        part.height = ranges[type].default_height;
        part.width  = ranges[type].default_width;
        return part;
    }

    bool inRange (const Gun_Part& part) const {
        const DimensionRange& range = ranges[part.type];
        return !Outside(part.length, range.min_length, range.max_length)
            && !Outside(part.height, range.min_height, range.max_height)
            && !Outside(part.width,  range.min_width,  range.max_width);
    }
};

/////////////////////////////////////////////////////////////

// equipping part needs the other part to be on the gun
struct Rule {
    PartType part;
    PartType needs;
    Link mount;
    string message;
};

struct RuleTable {
    vector<Rule> rules;

    // compiled defaults, every part needs the part it mounts on
    RuleTable () {
        for (int i = RECEIVER + 1; i < PART_TYPE_COUNT; i++) {
            Mount mount = MOUNTS[i];
            rules.push_back({(PartType)i, mount.host, mount.link, string(PART_TYPE_NAMES[i]) + " requires " + PART_TYPE_NAMES[mount.host]});
        }
    }

    // rows of rules.csv replace the compiled defaults
    void load (const CsvTable& table) {
        if (table.rows.empty()) return;
        rules.clear();
        for (const vector<string>& row : table.rows) {
            rules.push_back({(PartType)Find_Name(PART_TYPE_NAMES, PART_TYPE_COUNT, row[0]),
                             (PartType)Find_Name(PART_TYPE_NAMES, PART_TYPE_COUNT, row[1]),
                             (Link)Find_Name(LINK_NAMES, LINK_COUNT, row[2]), row[3]});
        }
    }

    bool canEquip (WeaponTree& tree, PartType type, string& reason) {
        for (const Rule& rule : rules) {
            if (rule.part == type && tree.find(rule.needs) == NULL) {
                reason = rule.message;
                return false;
            }
        }
        return true;
    }
};
