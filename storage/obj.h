#pragma once
#include "../core/csv_table.h"
#include "../core/fit.h"
#include "../core/geometry.h"
#include "file.h"
#include "glb.h"
#include <cctype>
#include <filesystem>
#include <string>
#include <vector>
using namespace std;

// Wavefront OBJ with its MTL beside it, one object and one material per part
struct ObjWriter {
    // OBJ names cannot hold spaces
    static string label (const string& text) {
        string clean;
        for (char c : text) clean += isalnum((unsigned char)c) ? c : '_';
        return clean;
    }

    static string triple (const char* keyword, float a, float b, float c) {
        return string(keyword) + " " + Float_Text(a) + " " + Float_Text(b) + " " + Float_Text(c) + "\n";
    }

    static bool write (const string& path, const vector<Placed_Part>& parts) {
        filesystem::path material_path = filesystem::path(path).replace_extension(".mtl");
        string obj = "# Gunsmith export\nmtllib " + material_path.filename().string() + "\n";
        string mtl;
        size_t first = 1;   // OBJ indices are 1-based and run on across objects

        for (const Placed_Part& placed : parts) {
            const Gun_Part& part = *placed.part;
            MeshData mesh = Geometry::build(part);
            string type_name = PART_TYPE_NAMES[part.type];

            obj += "o " + label(type_name + "_" + part.name) + "\nusemtl mat_" + type_name + "\n";
            for (size_t k = 0; k < mesh.positions.size(); k += 3) {
                obj += triple("v", (mesh.positions[k] + placed.at.x) * EXPORT_SCALE, (mesh.positions[k + 1] + placed.at.y) * EXPORT_SCALE,
                              (mesh.positions[k + 2] + placed.at.z) * EXPORT_SCALE);
            }
            for (size_t k = 0; k < mesh.normals.size(); k += 3) {
                obj += triple("vn", mesh.normals[k], mesh.normals[k + 1], mesh.normals[k + 2]);
            }
            for (size_t k = 0; k < mesh.indices.size(); k += 3) {
                obj += "f";
                for (size_t corner = 0; corner < 3; corner++) {
                    string index = to_string(first + mesh.indices[k + corner]);
                    obj += " " + index + "//" + index;
                }
                obj += "\n";
            }
            first += mesh.positions.size() / 3;

            mtl += "newmtl mat_" + type_name + "\n" + triple("Kd", part.color.r / 255.0f, part.color.g / 255.0f, part.color.b / 255.0f)
                 + "Ka 0 0 0\nKs 0.1 0.1 0.1\nNs 20\nd " + Float_Text(part.color.a / 255.0f) + "\n";
        }
        return Write_File(path, obj) && Write_File(material_path.string(), mtl);
    }
};
