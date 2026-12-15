#pragma once
#include "gun.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
using namespace std;

// what a CSV column must hold to pass validation
enum ColumnType { COL_TEXT, COL_INT, COL_FLOAT, COL_TYPE, COL_LINK, COL_HEX8 };

struct Column {
    const char* name;
    ColumnType type;
};
typedef vector<Column> Schema;

// validated rows of one file, the header is the schema
struct CsvTable {
    vector<vector<string>> rows;
};

const Schema PARTS_SCHEMA = {
    {"part_id", COL_INT}, {"type", COL_TYPE}, {"name", COL_TEXT}, {"length", COL_FLOAT}, {"height", COL_FLOAT},
    {"width", COL_FLOAT}, {"color", COL_HEX8}, {"seed", COL_TEXT}, {"created", COL_TEXT},
};
const Schema GUNS_SCHEMA = {
    {"gun_id", COL_INT}, {"name", COL_TEXT}, {"seed", COL_TEXT}, {"created", COL_TEXT},
};
const Schema GUN_PARTS_SCHEMA = {
    {"gun_id", COL_INT}, {"slot", COL_TYPE}, {"part_id", COL_INT},
};
const Schema PART_TYPES_SCHEMA = {
    {"type", COL_TYPE}, {"required", COL_INT},
    {"min_length", COL_FLOAT}, {"max_length", COL_FLOAT}, {"min_height", COL_FLOAT}, {"max_height", COL_FLOAT},
    {"min_width", COL_FLOAT}, {"max_width", COL_FLOAT},
    {"default_length", COL_FLOAT}, {"default_height", COL_FLOAT}, {"default_width", COL_FLOAT},
};
const Schema RULES_SCHEMA = {
    {"part", COL_TYPE}, {"requires", COL_TYPE}, {"mount", COL_LINK}, {"message", COL_TEXT},
};

/////////////////////////////////////////////////////////////

bool Parse_Int (const string& text, int& value) {
    char* end = NULL;
    long parsed = strtol(text.c_str(), &end, 10);
    if (text.empty() || *end != '\0') return false;
    value = (int)parsed;
    return true;
}

bool Parse_Float (const string& text, float& value) {
    char* end = NULL;
    float parsed = strtof(text.c_str(), &end);
    if (text.empty() || *end != '\0') return false;
    value = parsed;
    return true;
}

// RRGGBBAA
bool Parse_Hex (const string& text, Part_Color& color) {
    char* end = NULL;
    unsigned long parsed = strtoul(text.c_str(), &end, 16);
    if (text.size() != 8 || *end != '\0') return false;
    color.r = (unsigned char)(parsed >> 24);
    color.g = (unsigned char)(parsed >> 16);
    color.b = (unsigned char)(parsed >> 8);
    color.a = (unsigned char)parsed;
    return true;
}

string Hex_Text (Part_Color color) {
    char text[16];
    snprintf(text, sizeof(text), "%02X%02X%02X%02X", color.r, color.g, color.b, color.a);
    return text;
}

// shortest text that reads back as the same float
string Float_Text (float value) {
    char text[32];
    snprintf(text, sizeof(text), "%.9g", value);
    return text;
}
