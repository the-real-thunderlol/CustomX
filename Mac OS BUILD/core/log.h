#pragma once
#include <ctime>
#include <fstream>
#include <iostream>
#include <string>
using namespace std;

string Time_Text (const char* format) {
    time_t now = time(NULL);
    char text[32];
    strftime(text, sizeof(text), format, localtime(&now));
    return text;
}

// gunsmith.log, appended, one line per entry
struct Log {
    ofstream file;
    bool echo = true;   // also print to the console
    int warns = 0;
    int errors = 0;

    void open (const string& path, bool echo_to_console) {
        file.open(path, ios::app);
        echo = echo_to_console;
    }

    void write (const char* level, const string& message) {
        string line = Time_Text("%Y-%m-%d %H:%M:%S") + " " + level + " " + message;
        if (file.is_open()) file << line << endl;
        if (echo) cout << line << endl;
    }

    void info (const string& message) {
        write("INFO", message);
    }

    void warn (const string& message) {
        warns++;
        write("WARN", message);
    }

    void error (const string& message) {
        errors++;
        write("ERROR", message);
    }
};
