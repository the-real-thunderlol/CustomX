#pragma once
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
using namespace std;

bool Read_File (const string& path, string& bytes) {
    ifstream in(path, ios::binary);
    if (!in.is_open()) return false;
    bytes.assign(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
    return true;
}

// the whole file or nothing: missing folders are made, bytes go to a temporary file, then it is renamed over the target
bool Write_File (const string& path, const string& bytes) {
    error_code failed;
    filesystem::path target(path);
    if (target.has_parent_path()) filesystem::create_directories(target.parent_path(), failed);

    string temporary = path + ".tmp";
    ofstream out(temporary, ios::binary);
    if (!out.is_open()) return false;
    out.write(bytes.data(), (streamsize)bytes.size());
    out.close();

    if (!out.fail()) filesystem::rename(temporary, target, failed);
    if (out.fail() || failed) {
        filesystem::remove(temporary, failed);
        return false;
    }
    return true;
}
