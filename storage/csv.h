#pragma once
#include "../core/csv_table.h"
#include "../core/log.h"
#include "file.h"
#include <string>
#include <vector>
using namespace std;

// plain CSV, comma delimiter, header row, RFC 4180 quoting
struct CsvStore {
    static string quote (const string& field) {
        if (field.find_first_of(",\"\r\n") == string::npos) return field;
        string quoted = "\"";
        for (char c : field) {
            if (c == '"') quoted += '"';    // embedded quote is doubled
            quoted += c;
        }
        return quoted + "\"";
    }

    static string line (const vector<string>& fields) {
        string text;
        for (size_t i = 0; i < fields.size(); i++) {
            if (i > 0) text += ',';
            text += quote(fields[i]);
        }
        return text + "\n";
    }

    // every record of the text, blank lines dropped
    static vector<vector<string>> parse (const string& text) {
        vector<vector<string>> records;
        vector<string> record;
        string field;
        bool quoted = false;
        bool started = false;   // the current line holds something

        string ended = text + "\n";     // the last line may lack its newline
        for (size_t i = 0; i < ended.size(); i++) {
            char c = ended[i];
            if (quoted && i + 1 == ended.size()) quoted = false;    // unterminated quote, close it at the end of the file
            if (quoted) {
                if (c == '"' && ended[i + 1] == '"') {
                    field += '"';
                    i++;
                }
                else if (c == '"') quoted = false;
                else field += c;
            }
            else if (c == '"') {
                quoted = true;
                started = true;
            }
            else if (c == ',') {
                record.push_back(field);
                field.clear();
                started = true;
            }
            else if (c == '\n') {
                if (started || !field.empty()) {
                    record.push_back(field);
                    records.push_back(record);
                }
                record.clear();
                field.clear();
                started = false;
            }
            else if (c != '\r') field += c;
        }
        return records;
    }

    static bool valid (const string& value, ColumnType type) {
        int whole;
        float number;
        Part_Color color;
        if (type == COL_INT)   return Parse_Int(value, whole);
        if (type == COL_FLOAT) return Parse_Float(value, number);
        if (type == COL_TYPE)  return Find_Name(PART_TYPE_NAMES, PART_TYPE_COUNT, value) >= 0;
        if (type == COL_LINK)  return Find_Name(LINK_NAMES, LINK_COUNT, value) >= 0;
        if (type == COL_HEX8)  return Parse_Hex(value, color);
        return true;
    }

    // a missing or empty file is an empty table, a bad row is skipped and logged
    static CsvTable read (const string& path, const Schema& schema, Log& log) {
        CsvTable table;
        string text;
        if (!Read_File(path, text)) return table;
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);  // UTF-8 byte order mark

        vector<vector<string>> records = parse(text);
        if (records.empty()) return table;

        vector<string> header;
        for (const Column& column : schema) header.push_back(column.name);
        if (records[0] != header) {
            log.error(path + ": header does not match the schema, file ignored");
            return table;
        }

        for (size_t r = 1; r < records.size(); r++) {
            const vector<string>& row = records[r];
            string where = path + " row " + to_string(r + 1) + ": ";
            if (row.size() != schema.size()) {
                log.warn(where + "expected " + to_string(schema.size()) + " columns, found " + to_string(row.size()) + ", row skipped");
                continue;
            }

            size_t bad = 0;
            while (bad < row.size() && valid(row[bad], schema[bad].type)) bad++;
            if (bad < row.size()) {
                log.warn(where + "invalid " + schema[bad].name + " \"" + row[bad] + "\", row skipped");
                continue;
            }
            table.rows.push_back(row);
        }
        return table;
    }

    static bool write (const string& path, const Schema& schema, const CsvTable& table) {
        vector<string> header;
        for (const Column& column : schema) header.push_back(column.name);

        string text = line(header);
        for (const vector<string>& row : table.rows) text += line(row);
        return Write_File(path, text);
    }
};
