#pragma once
#include "../core/csv_table.h"
#include "../core/fit.h"
#include "../core/geometry.h"
#include "file.h"
#include <cstdint>
#include <string>
#include <vector>
using namespace std;

const float EXPORT_SCALE = 0.001f;  // model units are millimetres, exported files are metres

// glTF 2.0 binary: header, JSON chunk, BIN chunk. one node, mesh and material per part
struct GlbWriter {
    static void pad (string& bytes, char filler) {
        while (bytes.size() % 4 != 0) bytes += filler;
    }

    // little-endian
    static void appendU32 (string& bytes, uint32_t value) {
        for (int shift = 0; shift < 32; shift += 8) bytes += (char)(value >> shift);
    }

    static string list (float a, float b, float c) {
        return "[" + Float_Text(a) + "," + Float_Text(b) + "," + Float_Text(c) + "]";
    }

    // JSON string body
    static string escape (const string& text) {
        string escaped;
        for (char c : text) {
            if (c == '"' || c == '\\') escaped += '\\';
            escaped += (unsigned char)c < 0x20 ? ' ' : c;
        }
        return escaped;
    }

    static string view (size_t offset, size_t length, int target) {
        return "{\"buffer\":0,\"byteOffset\":" + to_string(offset) + ",\"byteLength\":" + to_string(length) + ",\"target\":" + to_string(target) + "}";
    }

    static bool write (const string& path, const vector<Placed_Part>& parts) {
        string bin, nodes, meshes, materials, accessors, views, scene;

        for (size_t i = 0; i < parts.size(); i++) {
            const Gun_Part& part = *parts[i].part;
            Position at = parts[i].at;
            MeshData mesh = Geometry::build(part);
            size_t vertices = mesh.positions.size() / 3;
            string comma = i > 0 ? "," : "";

            ////// binary buffer: positions, normals, indices, each 4-byte aligned
            vector<float> scaled;
            float low[3]  = {0, 0, 0};
            float high[3] = {0, 0, 0};
            for (size_t k = 0; k < mesh.positions.size(); k++) {
                float value = mesh.positions[k] * EXPORT_SCALE;
                scaled.push_back(value);
                if (k < 3 || value < low[k % 3])  low[k % 3]  = value;
                if (k < 3 || value > high[k % 3]) high[k % 3] = value;
            }

            size_t position_offset = bin.size();
            bin.append((const char*)scaled.data(), scaled.size() * sizeof(float));
            size_t normal_offset = bin.size();
            bin.append((const char*)mesh.normals.data(), mesh.normals.size() * sizeof(float));
            size_t index_offset = bin.size();
            bin.append((const char*)mesh.indices.data(), mesh.indices.size() * sizeof(unsigned short));
            size_t index_length = bin.size() - index_offset;
            pad(bin, '\0');

            ////// JSON, three views and three accessors per part
            string first = to_string(i * 3);
            views += comma + view(position_offset, normal_offset - position_offset, 34962)
                   + "," + view(normal_offset, index_offset - normal_offset, 34962)
                   + "," + view(index_offset, index_length, 34963);

            accessors += comma + "{\"bufferView\":" + first + ",\"componentType\":5126,\"count\":" + to_string(vertices)
                       + ",\"type\":\"VEC3\",\"min\":" + list(low[0], low[1], low[2]) + ",\"max\":" + list(high[0], high[1], high[2]) + "}"
                       + ",{\"bufferView\":" + to_string(i * 3 + 1) + ",\"componentType\":5126,\"count\":" + to_string(vertices) + ",\"type\":\"VEC3\"}"
                       + ",{\"bufferView\":" + to_string(i * 3 + 2) + ",\"componentType\":5123,\"count\":" + to_string(mesh.indices.size()) + ",\"type\":\"SCALAR\"}";

            string type_name = PART_TYPE_NAMES[part.type];
            string name = escape(type_name + " " + part.name);
            meshes += comma + "{\"name\":\"" + name + "\",\"primitives\":[{\"attributes\":{\"POSITION\":" + first
                    + ",\"NORMAL\":" + to_string(i * 3 + 1) + "},\"indices\":" + to_string(i * 3 + 2)
                    + ",\"material\":" + to_string(i) + ",\"mode\":4}]}";

            materials += comma + "{\"name\":\"mat_" + type_name + "\",\"pbrMetallicRoughness\":{\"baseColorFactor\":["
                       + Float_Text(part.color.r / 255.0f) + "," + Float_Text(part.color.g / 255.0f) + ","
                       + Float_Text(part.color.b / 255.0f) + "," + Float_Text(part.color.a / 255.0f)
                       + "],\"metallicFactor\":0.2,\"roughnessFactor\":0.7}"
                       + (part.color.a < 255 ? ",\"alphaMode\":\"BLEND\"}" : "}");

            nodes += comma + "{\"name\":\"" + name + "\",\"mesh\":" + to_string(i) + ",\"translation\":"
                   + list(at.x * EXPORT_SCALE, at.y * EXPORT_SCALE, at.z * EXPORT_SCALE) + "}";
            scene += comma + to_string(i);
        }

        string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"Gunsmith\"},\"scene\":0,\"scenes\":[{\"nodes\":[" + scene + "]}]"
                    + ",\"nodes\":[" + nodes + "],\"meshes\":[" + meshes + "],\"materials\":[" + materials + "]"
                    + ",\"accessors\":[" + accessors + "],\"bufferViews\":[" + views + "]"
                    + ",\"buffers\":[{\"byteLength\":" + to_string(bin.size()) + "}]}";
        pad(json, ' ');

        string glb;
        appendU32(glb, 0x46546C67);     // "glTF"
        appendU32(glb, 2);
        appendU32(glb, (uint32_t)(12 + 8 + json.size() + 8 + bin.size()));
        appendU32(glb, (uint32_t)json.size());
        appendU32(glb, 0x4E4F534A);     // "JSON"
        glb += json;
        appendU32(glb, (uint32_t)bin.size());
        appendU32(glb, 0x004E4942);     // "BIN\0"
        glb += bin;
        return Write_File(path, glb);
    }
};
