#pragma once
#include "gun.h"
#include <cmath>
#include <vector>
using namespace std;

// triangles of one part, local to its rear-bottom-centre, one normal per vertex
struct MeshData {
    vector<float> positions;
    vector<float> normals;
    vector<unsigned short> indices;
};

// a corner of a profile, in the two axes the profile lies in
struct Corner {
    float a;
    float b;
};

const float PI_2 = 6.2831853f;

struct Geometry {
    // axes[0] and axes[1] span the profile, axes[2] is the extrusion, as x y z indices
    static void addVertex (MeshData& mesh, const int axes[3], float a, float b, float c, float na, float nb, float nc) {
        float position[3];
        float normal[3];
        position[axes[0]] = a;  normal[axes[0]] = na;
        position[axes[1]] = b;  normal[axes[1]] = nb;
        position[axes[2]] = c;  normal[axes[2]] = nc;
        mesh.positions.insert(mesh.positions.end(), position, position + 3);
        mesh.normals.insert(mesh.normals.end(), normal, normal + 3);
    }

    static void addTriangle (MeshData& mesh, int a, int b, int c) {
        mesh.indices.push_back((unsigned short)a);
        mesh.indices.push_back((unsigned short)b);
        mesh.indices.push_back((unsigned short)c);
    }

    // a prism: convex profile, counter-clockwise seen from the far end, pushed from c0 to c1
    static void extrude (MeshData& mesh, const vector<Corner>& profile, const int axes[3], float c0, float c1) {
        int corners = (int)profile.size();

        ////// far cap, then near cap wound the other way
        for (int cap = 0; cap < 2; cap++) {
            int base = (int)mesh.positions.size() / 3;
            for (const Corner& corner : profile) {
                addVertex(mesh, axes, corner.a, corner.b, cap == 0 ? c1 : c0, 0, 0, cap == 0 ? 1.0f : -1.0f);
            }
            for (int i = 1; i < corners - 1; i++) {
                if (cap == 0) addTriangle(mesh, base, base + i, base + i + 1);
                else          addTriangle(mesh, base, base + i + 1, base + i);
            }
        }

        ////// one flat side per profile edge
        for (int i = 0; i < corners; i++) {
            Corner from = profile[i];
            Corner to   = profile[(i + 1) % corners];
            float da = to.a - from.a;
            float db = to.b - from.b;
            float edge = sqrtf(da * da + db * db);
            float na = db / edge;
            float nb = -da / edge;

            int base = (int)mesh.positions.size() / 3;
            addVertex(mesh, axes, from.a, from.b, c0, na, nb, 0);
            addVertex(mesh, axes, to.a,   to.b,   c0, na, nb, 0);
            addVertex(mesh, axes, to.a,   to.b,   c1, na, nb, 0);
            addVertex(mesh, axes, from.a, from.b, c1, na, nb, 0);
            addTriangle(mesh, base, base + 1, base + 2);
            addTriangle(mesh, base, base + 2, base + 3);
        }
    }

    // side view outline of a part, x forward and y up, inside its length by height box
    static vector<Corner> sideProfile (PartType type, float L, float H) {
        if (type == STOCK)    return {{0, 0}, {L, H * 0.35f}, {L, H}, {0, H}};                                      // deep at the butt
        if (type == GRIP)     return {{0, 0}, {L * 0.75f, 0}, {L, H}, {L * 0.25f, H}};                             // raked back
        if (type == MAGAZINE) return {{L * 0.2f, 0}, {L, 0}, {L * 0.8f, H}, {0, H}};                               // raked forward
        if (type == FOREGRIP) return {{L * 0.15f, 0}, {L * 0.85f, 0}, {L, H}, {0, H}};                             // tapered down
        if (type == OPTIC)    return {{0, 0}, {L, 0}, {L, H * 0.7f}, {L * 0.85f, H}, {L * 0.15f, H}, {0, H * 0.7f}}; // chamfered top
        return {{0, 0}, {L, 0}, {L, H}, {0, H}};                                                                    // receiver, handguard, trigger
    }

    // built from the fitted dimensions only, no model file is ever read
    static MeshData build (const Gun_Part& part) {
        MeshData mesh;
        float L = part.fit_length;
        float H = part.fit_height;
        float W = part.fit_width;

        if (part.type == BARREL || part.type == MUZZLE) {   // round stock along the bore
            int sides = part.type == BARREL ? 12 : 8;
            vector<Corner> ring;
            for (int i = 0; i < sides; i++) {
                float angle = PI_2 * i / sides;
                ring.push_back({H / 2 + H / 2 * cosf(angle), W / 2 * sinf(angle)});
            }
            const int bore_axes[3] = {1, 2, 0};
            extrude(mesh, ring, bore_axes, 0, L);
            return mesh;
        }

        const int side_axes[3] = {0, 1, 2};
        extrude(mesh, sideProfile(part.type, L, H), side_axes, -W / 2, W / 2);
        return mesh;
    }
};
