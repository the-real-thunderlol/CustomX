#pragma once
#include "gun.h"
#include <cmath>
#include <cstdint>
#include <string>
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

// a point or direction in part space, x forward along the bore, y up, z sideways
struct Vec3 {
    float x;
    float y;
    float z;
};

// one cross section of a loft: a convex outline lying across an axis, at c along that axis
struct Section {
    vector<Corner> outline;
    float c;
};

const float PI_2 = 6.2831853f;

// every part is built from its fitted dimensions alone, no model file is ever read.
// each part is a set of small closed solids with flat, outward facing normals,
// all kept inside the length by height by width box the fit pass gave it
struct Geometry {
    ////// vector helpers

    static Vec3 add (Vec3 a, Vec3 b)       { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    static Vec3 sub (Vec3 a, Vec3 b)       { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    static Vec3 scale (Vec3 a, float s)    { return {a.x * s, a.y * s, a.z * s}; }
    static float dot (Vec3 a, Vec3 b)      { return a.x * b.x + a.y * b.y + a.z * b.z; }
    static float length (Vec3 a)           { return sqrtf(dot(a, a)); }

    static Vec3 normalize (Vec3 a) {
        float size = length(a);
        return size > 1e-12f ? scale(a, 1.0f / size) : Vec3{0, 0, 0};
    }

    static Vec3 centroid (const Vec3* points, int count) {
        Vec3 sum = {0, 0, 0};
        for (int i = 0; i < count; i++) sum = add(sum, points[i]);
        return scale(sum, 1.0f / count);
    }

    // a profile corner placed in part space: axis is the one the profile lies across
    // axis 0 (x): a is y, b is z.   axis 1 (y): a is x, b is z.   axis 2 (z): a is x, b is y
    static Vec3 place (int axis, float a, float b, float c) {
        if (axis == 0) return {c, a, b};
        if (axis == 1) return {a, c, b};
        return {a, b, c};
    }

    ////// faces

    static void addVertex (MeshData& mesh, Vec3 p, Vec3 n) {
        mesh.positions.push_back(p.x);  mesh.positions.push_back(p.y);  mesh.positions.push_back(p.z);
        mesh.normals.push_back(n.x);    mesh.normals.push_back(n.y);    mesh.normals.push_back(n.z);
    }

    // a flat convex polygon. outward is any direction on the outside of the face: the winding
    // and the normal are worked out from it, so callers never have to think about vertex order
    static void addFace (MeshData& mesh, const Vec3* points, int count, Vec3 outward) {
        Vec3 normal = {0, 0, 0};    // Newell's method, right handed with the vertex order
        for (int i = 0; i < count; i++) {
            Vec3 p = points[i];
            Vec3 q = points[(i + 1) % count];
            normal.x += (p.y - q.y) * (p.z + q.z);
            normal.y += (p.z - q.z) * (p.x + q.x);
            normal.z += (p.x - q.x) * (p.y + q.y);
        }
        if (length(normal) < 1e-9f) return;     // degenerate, nothing to see
        bool flip = dot(normal, outward) < 0;
        normal = normalize(flip ? scale(normal, -1) : normal);

        int base = (int)mesh.positions.size() / 3;
        for (int i = 0; i < count; i++) addVertex(mesh, points[flip ? count - 1 - i : i], normal);
        for (int i = 1; i < count - 1; i++) {
            mesh.indices.push_back((unsigned short)base);
            mesh.indices.push_back((unsigned short)(base + i));
            mesh.indices.push_back((unsigned short)(base + i + 1));
        }
    }

    static void addQuad (MeshData& mesh, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 outward) {
        Vec3 quad[4] = {a, b, c, d};
        addFace(mesh, quad, 4, outward);
    }

    ////// solids

    // a box on any three perpendicular unit axes, every edge chamfered by bevel
    static void addOrientedBox (MeshData& mesh, Vec3 centre, Vec3 u, Vec3 v, Vec3 w, float hu, float hv, float hw, float bevel = 0) {
        Vec3 e[3] = {u, v, w};
        float h[3] = {hu, hv, hw};
        float smallest = fminf(hu, fminf(hv, hw));
        bevel = fmaxf(0.0f, fminf(bevel, smallest * 0.45f));

        // the corner of face `face` nearest the box corner with signs s
        auto corner = [&](int face, const int s[3]) {
            Vec3 p = centre;
            for (int k = 0; k < 3; k++) {
                float reach = (k == face || bevel <= 0) ? h[k] : h[k] - bevel;
                p = add(p, scale(e[k], s[k] * reach));
            }
            return p;
        };

        ////// six faces, inset by the bevel
        const int loop[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
        for (int k = 0; k < 3; k++) {
            int i = (k + 1) % 3, j = (k + 2) % 3;
            for (int side = -1; side <= 1; side += 2) {
                Vec3 quad[4];
                for (int n = 0; n < 4; n++) {
                    int s[3];
                    s[k] = side;  s[i] = loop[n][0];  s[j] = loop[n][1];
                    quad[n] = corner(k, s);
                }
                addFace(mesh, quad, 4, scale(e[k], (float)side));
            }
        }
        if (bevel <= 0) return;

        ////// twelve edge strips, then eight corner triangles
        for (int k = 0; k < 3; k++) {
            int i = (k + 1) % 3, j = (k + 2) % 3;
            for (int si = -1; si <= 1; si += 2) {
                for (int sj = -1; sj <= 1; sj += 2) {
                    int back[3], front[3];
                    back[k] = -1;  back[i] = si;  back[j] = sj;
                    front[k] = 1;  front[i] = si; front[j] = sj;
                    addQuad(mesh, corner(i, back), corner(i, front), corner(j, front), corner(j, back),
                            add(scale(e[i], (float)si), scale(e[j], (float)sj)));
                }
            }
        }
        for (int n = 0; n < 8; n++) {
            int s[3] = {n & 1 ? 1 : -1, n & 2 ? 1 : -1, n & 4 ? 1 : -1};
            Vec3 tri[3] = {corner(0, s), corner(1, s), corner(2, s)};
            Vec3 outward = add(add(scale(e[0], (float)s[0]), scale(e[1], (float)s[1])), scale(e[2], (float)s[2]));
            addFace(mesh, tri, 3, outward);
        }
    }

    // an axis aligned box from its low corner to its high corner
    static void addBox (MeshData& mesh, Vec3 low, Vec3 high) {
        addBeveledBox(mesh, low, high, 0);
    }

    static void addBeveledBox (MeshData& mesh, Vec3 low, Vec3 high, float bevel) {
        Vec3 centre = scale(add(low, high), 0.5f);
        Vec3 half = scale(sub(high, low), 0.5f);
        if (half.x <= 0 || half.y <= 0 || half.z <= 0) return;
        addOrientedBox(mesh, centre, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, half.x, half.y, half.z, bevel);
    }

    // a solid through a run of convex sections across one axis, capped at both ends.
    // each stretch between two sections is convex, so its centre tells outside from inside
    static void addLoft (MeshData& mesh, int axis, const vector<Section>& sections) {
        int count = (int)sections.size();
        if (count < 2) return;
        int corners = (int)sections[0].outline.size();

        vector<vector<Vec3>> rings(count);
        for (int s = 0; s < count; s++) {
            for (const Corner& corner : sections[s].outline) rings[s].push_back(place(axis, corner.a, corner.b, sections[s].c));
        }

        for (int s = 0; s + 1 < count; s++) {
            const vector<Vec3>& near = rings[s];
            const vector<Vec3>& far = rings[s + 1];
            Vec3 middle = scale(add(centroid(near.data(), corners), centroid(far.data(), corners)), 0.5f);
            for (int i = 0; i < corners; i++) {
                int next = (i + 1) % corners;
                Vec3 quad[4] = {near[i], near[next], far[next], far[i]};
                addFace(mesh, quad, 4, sub(centroid(quad, 4), middle));
            }
            if (s == 0)         addFace(mesh, near.data(), corners, sub(centroid(near.data(), corners), middle));
            if (s == count - 2) addFace(mesh, far.data(), corners, sub(centroid(far.data(), corners), middle));
        }
    }

    // a convex outline grown inwards by inset, corners mitred so every edge moves the same distance
    static vector<Corner> offset (const vector<Corner>& outline, float inset) {
        int count = (int)outline.size();
        float area = 0;
        for (int i = 0; i < count; i++) {
            const Corner& p = outline[i];
            const Corner& q = outline[(i + 1) % count];
            area += p.a * q.b - q.a * p.b;
        }
        float turn = area >= 0 ? 1.0f : -1.0f;

        vector<Corner> result;
        for (int i = 0; i < count; i++) {
            const Corner& prev = outline[(i + count - 1) % count];
            const Corner& here = outline[i];
            const Corner& next = outline[(i + 1) % count];
            float da0 = here.a - prev.a, db0 = here.b - prev.b;
            float da1 = next.a - here.a, db1 = next.b - here.b;
            float l0 = sqrtf(da0 * da0 + db0 * db0), l1 = sqrtf(da1 * da1 + db1 * db1);
            if (l0 < 1e-9f || l1 < 1e-9f) { result.push_back(here); continue; }
            float na0 = -db0 / l0 * turn, nb0 = da0 / l0 * turn;   // inward normals of the two edges
            float na1 = -db1 / l1 * turn, nb1 = da1 / l1 * turn;
            float miter = fmaxf(1 + na0 * na1 + nb0 * nb1, 0.3f);
            result.push_back({here.a + (na0 + na1) * inset / miter, here.b + (nb0 + nb1) * inset / miter});
        }
        return result;
    }

    // a convex outline pushed from c0 to c1 across axis, the rim of both ends chamfered
    static void addProfile (MeshData& mesh, int axis, const vector<Corner>& outline, float c0, float c1, float chamfer = 0) {
        chamfer = fminf(chamfer, (c1 - c0) * 0.45f);
        if (chamfer <= 0) {
            addLoft(mesh, axis, {{outline, c0}, {outline, c1}});
            return;
        }
        vector<Corner> inset = offset(outline, chamfer);
        addLoft(mesh, axis, {{inset, c0}, {outline, c0 + chamfer}, {outline, c1 - chamfer}, {inset, c1}});
    }

    static vector<Corner> ellipse (float ca, float cb, float ra, float rb, int sides, float phase = 0) {
        vector<Corner> ring;
        for (int i = 0; i < sides; i++) {
            float angle = phase + PI_2 * i / sides;
            ring.push_back({ca + ra * cosf(angle), cb + rb * sinf(angle)});
        }
        return ring;
    }

    // a rectangle with its four corners cut off, an octagon when the cut is large
    static vector<Corner> chamferedRect (float ca, float cb, float ha, float hb, float cut) {
        cut = fminf(cut, fminf(ha, hb) * 0.95f);
        return {{ca - ha, cb - hb + cut}, {ca - ha + cut, cb - hb}, {ca + ha - cut, cb - hb}, {ca + ha, cb - hb + cut},
                {ca + ha, cb + hb - cut}, {ca + ha - cut, cb + hb}, {ca - ha + cut, cb + hb}, {ca - ha, cb + hb - cut}};
    }

    // a round or oval bar from c0 to c1, the radii may change along it for a taper
    static void addTube (MeshData& mesh, int axis, float ca, float cb, float ra0, float rb0, float ra1, float rb1, float c0, float c1, int sides, float phase = 0) {
        addLoft(mesh, axis, {{ellipse(ca, cb, ra0, rb0, sides, phase), c0}, {ellipse(ca, cb, ra1, rb1, sides, phase), c1}});
    }

    static void addCylinderX (MeshData& mesh, float y, float z, float ry, float rz, float x0, float x1, int sides, float phase = 0) {
        addTube(mesh, 0, y, z, ry, rz, ry, rz, x0, x1, sides, phase);
    }

    static void addCylinderY (MeshData& mesh, float x, float z, float rx, float rz, float y0, float y1, int sides, float phase = 0) {
        addTube(mesh, 1, x, z, rx, rz, rx, rz, y0, y1, sides, phase);
    }

    static void addCylinderZ (MeshData& mesh, float x, float y, float rx, float ry, float z0, float z1, int sides, float phase = 0) {
        addTube(mesh, 2, x, y, rx, ry, rx, ry, z0, z1, sides, phase);
    }

    // a bar of even thickness from p to q in a profile plane, pushed from c0 to c1
    static void addStrut (MeshData& mesh, int axis, Corner p, Corner q, float thick, float c0, float c1, float chamfer = 0) {
        float da = q.a - p.a, db = q.b - p.b;
        float size = sqrtf(da * da + db * db);
        if (size < 1e-6f) return;
        float na = -db / size * thick / 2, nb = da / size * thick / 2;
        addProfile(mesh, axis, {{p.a - na, p.b - nb}, {q.a - na, q.b - nb}, {q.a + na, q.b + nb}, {p.a + na, p.b + nb}}, c0, c1, chamfer);
    }

    // part of an oval ring from angle a0 to a1, angle 0 along a, pushed from c0 to c1
    static void addArc (MeshData& mesh, int axis, float ca, float cb, float ra_in, float rb_in, float ra_out, float rb_out,
                        float a0, float a1, int segments, float c0, float c1) {
        for (int i = 0; i < segments; i++) {
            float t0 = a0 + (a1 - a0) * i / segments, t1 = a0 + (a1 - a0) * (i + 1) / segments;
            vector<Corner> piece = {{ca + ra_in * cosf(t0), cb + rb_in * sinf(t0)}, {ca + ra_out * cosf(t0), cb + rb_out * sinf(t0)},
                                    {ca + ra_out * cosf(t1), cb + rb_out * sinf(t1)}, {ca + ra_in * cosf(t1), cb + rb_in * sinf(t1)}};
            addProfile(mesh, axis, piece, c0, c1);
        }
    }

    // a MIL-STD-1913 style rail along x standing on a face: dir 0 up, 1 down, 2 right (+z), 3 left (-z).
    // base is where the face is, mid the centre across it, height how far the teeth stand off it
    static void addRail (MeshData& mesh, int dir, float x0, float x1, float base, float mid, float height, float width) {
        float out = (dir == 1 || dir == 3) ? -1.0f : 1.0f;
        auto at = [&](float u, float v) { return dir < 2 ? Corner{base + out * u, mid + v} : Corner{mid + v, base + out * u}; };
        float h = height, w = width / 2, top = 0.45f * h;
        addProfile(mesh, 0, {at(0, -0.36f * w), at(0, 0.36f * w), at(0.25f * h, 0.5f * w), at(top, 0.42f * w), at(top, -0.42f * w), at(0.25f * h, -0.5f * w)}, x0, x1);

        float pitch = fmaxf(width * 0.48f, 1e-3f);
        int teeth = (int)((x1 - x0) / pitch);
        if (teeth < 1) teeth = 1;
        float start = x0 + ((x1 - x0) - teeth * pitch) / 2;
        Corner p = at(top - 0.01f * h, -0.42f * w), q = at(h, 0.42f * w);
        for (int i = 0; i < teeth; i++) {
            float x = start + i * pitch;
            addBeveledBox(mesh, {x + 0.22f * pitch, fminf(p.a, q.a), fminf(p.b, q.b)}, {x + 0.78f * pitch, fmaxf(p.a, q.a), fmaxf(p.b, q.b)}, fminf(0.06f * h, 0.04f * pitch));
        }
    }

    static void addPicatinnyRail (MeshData& mesh, float x0, float x1, float y0, float y1, float width) {
        addRail(mesh, 0, x0, x1, y0, 0, y1 - y0, width);
    }

    // a bar of the given thickness lying just inside the outline edge p to q, from s0 to s1 along it
    static void addPanel (MeshData& mesh, Corner centre, Corner p, Corner q, float s0, float s1, float thick, float x0, float x1) {
        float da = q.a - p.a, db = q.b - p.b, size = sqrtf(da * da + db * db);
        if (size < 1e-6f) return;
        float ua = da / size, ub = db / size, na = -ub, nb = ua;
        if (na * (centre.a - p.a) + nb * (centre.b - p.b) < 0) { na = -na; nb = -nb; }
        float e0 = s0 <= 0 ? 0.2f * thick : 0, e1 = s1 >= 1 ? 0.2f * thick : 0;
        Corner a = {p.a + da * s0 + na * thick / 2 - ua * e0, p.b + db * s0 + nb * thick / 2 - ub * e0};
        Corner b = {p.a + da * s1 + na * thick / 2 + ua * e1, p.b + db * s1 + nb * thick / 2 + ub * e1};
        addStrut(mesh, 0, a, b, thick, x0, x1);
    }

    static Section round (float ca, float cb, float r, float c, int sides = 20) {
        return {ellipse(ca, cb, r, r, sides), c};
    }

    ////////////////////////////////////////////////////////////// fixed parts

    // upper with chamfered shoulders over a lower cut away behind the grip, recessed ejection port,
    // brass deflector and forward assist on the right, sharp magwell flare, rail on top
    static void receiver (MeshData& m, float L, float H, float W) {
        float split = 0.38f * H, deck = 0.82f * H, bore = 0.50f * H, tube = 0.42f * H;
        float lw = 0.40f * W, uw = 0.44f * W;
        float bevel = 0.035f * fminf(H, W);

        ////// lower: underside slants up behind the grip, buffer tower, two step magwell flare
        addProfile(m, 2, {{0.34f * L, 0.05f * H}, {0.93f * L, 0.05f * H}, {0.93f * L, split}, {0.06f * L, split}, {0.06f * L, 0.21f * H}}, -lw, lw, bevel);
        addBeveledBox(m, {0.035f * L, 0.16f * H, -0.36f * W}, {0.07f * L, 0.66f * H, 0.36f * W}, bevel * 0.6f);
        addLoft(m, 1, {{chamferedRect(0.765f * L, 0, 0.190f * L, 0.47f * W, 0.01f * W), 0},
                       {chamferedRect(0.765f * L, 0, 0.190f * L, 0.47f * W, 0.01f * W), 0.045f * H},
                       {chamferedRect(0.765f * L, 0, 0.172f * L, 0.43f * W, 0.01f * W), 0.10f * H},
                       {chamferedRect(0.765f * L, 0, 0.172f * L, 0.43f * W, 0.01f * W), 0.16f * H}});

        // takedown and pivot pins, selector on the left, magazine release on the right
        float pin = fminf(0.035f * H, 0.012f * L), knob = fminf(0.06f * H, 0.02f * L);
        addCylinderZ(m, 0.12f * L, 0.30f * H, pin, pin, -lw - 0.025f * W, lw + 0.025f * W, 10);
        addCylinderZ(m, 0.89f * L, 0.30f * H, pin, pin, -lw - 0.025f * W, lw + 0.025f * W, 10);
        addCylinderZ(m, 0.30f * L, 0.26f * H, knob, knob, -lw - 0.04f * W, -lw + 0.01f * W, 12);
        addBox(m, {0.30f * L, 0.24f * H, -lw - 0.05f * W}, {0.37f * L, 0.28f * H, -lw - 0.03f * W});
        addBeveledBox(m, {0.56f * L, 0.27f * H, lw - 0.01f * W}, {0.60f * L, 0.34f * H, lw + 0.035f * W}, bevel * 0.3f);

        ////// upper: core, chamfered top shoulders, a right skin with the ejection port left open
        float skin = 0.05f * W, top = deck - 0.32f * (deck - split);
        addBox(m, {0.06f * L, split, -uw}, {0.95f * L, top, uw - skin});
        addProfile(m, 0, {{top, -uw}, {top, uw}, {deck, uw - 0.13f * W}, {deck, -uw + 0.13f * W}}, 0.06f * L, 0.95f * L);
        float pa = 0.46f * L, pb = 0.72f * L;
        float ya = split + 0.16f * (top - split), yb = top - 0.10f * (top - split);
        addBox(m, {0.06f * L, split, uw - skin}, {pa, top, uw});
        addBox(m, {pb, split, uw - skin}, {0.95f * L, top, uw});
        addBox(m, {pa, split, uw - skin}, {pb, ya, uw});
        addBox(m, {pa, yb, uw - skin}, {pb, top, uw});

        // raised frame round the port, dust cover hinge rod, brass deflector, forward assist
        float lip = 0.025f * H, proud = 0.018f * W;
        addBox(m, {pa - lip, yb, uw}, {pb + lip, yb + lip, uw + proud});
        addBox(m, {pa - lip, ya - lip, uw}, {pb + lip, ya, uw + proud});
        addBox(m, {pa - lip, ya, uw}, {pa, yb, uw + proud});
        addBox(m, {pb, ya, uw}, {pb + lip, yb, uw + proud});
        addCylinderX(m, ya - 2.2f * lip, uw, 0.6f * lip, 0.6f * lip, pa, pb, 8);
        addProfile(m, 2, {{pa - 0.11f * L, top}, {pa - 0.006f * L, top}, {pa - 0.006f * L, ya + 0.30f * (yb - ya)}}, uw - 0.01f * W, 0.495f * W, 0.012f * W);
        float fz = uw - 0.03f * W, fr = fminf(0.08f * H, (0.5f * W - fz) * 0.95f), fy = split + 0.60f * (top - split);
        addCylinderX(m, fy, fz, fr, fr, 0.23f * L, 0.34f * L, 14);
        addCylinderX(m, fy, fz, fr * 0.75f, fr * 0.75f, 0.19f * L, 0.23f * L, 14);

        // charging handle T at the back, a full barrel nut at the front to meet the handguard collar
        addBeveledBox(m, {0.00f * L, 0.70f * H, -0.34f * W}, {0.03f * L, 0.79f * H, 0.34f * W}, bevel * 0.4f);
        addBox(m, {0.03f * L, 0.71f * H, -0.10f * W}, {0.07f * L, 0.78f * H, 0.10f * W});
        float nut = fminf(0.32f * H, 0.44f * W);
        addCylinderX(m, bore, 0, nut, nut, 0.94f * L, L, 24);
        addCylinderX(m, bore, 0, nut * 1.04f, nut * 1.04f, 0.96f * L, 0.98f * L, 24);

        ////// castle nut on the buffer tube, rail along the top
        float castle = fminf(0.20f * H, 0.42f * W);
        addCylinderX(m, tube, 0, castle, castle, 0, 0.035f * L, 8, PI_2 / 16);
        addPicatinnyRail(m, 0.07f * L, L, deck, H, 0.70f * W);
    }

    // slim stepped barrel, square gas block with a sight ring and post, crisp taper to the thread
    static void barrel (MeshData& m, float L, float H, float W) {
        float cy = H / 2, ry = H / 2, rz = W / 2;
        auto section = [&](float k0, float k1, float x0, float x1) { addTube(m, 0, cy, 0, k0 * ry, k0 * rz, k1 * ry, k1 * rz, x0, x1, 20); };
        section(0.62f, 0.62f, 0.00f * L, 0.08f * L);
        section(0.62f, 0.50f, 0.08f * L, 0.12f * L);
        section(0.50f, 0.50f, 0.12f * L, 0.37f * L);
        section(0.66f, 0.66f, 0.37f * L, 0.40f * L);
        section(0.66f, 0.66f, 0.48f * L, 0.50f * L);
        section(0.46f, 0.46f, 0.50f * L, 0.86f * L);
        section(0.46f, 0.38f, 0.86f * L, 0.92f * L);
        section(0.38f, 0.38f, 0.92f * L, 0.95f * L);
        section(0.32f, 0.32f, 0.95f * L, L);

        addBeveledBox(m, {0.40f * L, 0.20f * H, -0.33f * W}, {0.48f * L, 0.74f * H, 0.33f * W}, 0.03f * fminf(H, W));
        addBeveledBox(m, {0.42f * L, 0.05f * H, -0.10f * W}, {0.46f * L, 0.21f * H, 0.10f * W}, 0.01f * L);
        float ro = fminf(0.12f * H, 0.45f * W), yr = H - ro;
        addLoft(m, 1, {{chamferedRect(0.44f * L, 0, 0.030f * L, 0.16f * W, 0.01f * W), 0.73f * H},
                       {chamferedRect(0.44f * L, 0, 0.018f * L, 0.10f * W, 0.01f * W), yr - 0.7f * ro}});
        addArc(m, 0, yr, 0, 0.62f * ro, 0.62f * ro, ro, ro, 0, PI_2, 12, 0.427f * L, 0.453f * L);
        addBox(m, {0.435f * L, yr - 0.8f * ro, -0.022f * W}, {0.445f * L, yr + 0.25f * ro, 0.022f * W});
    }

    // pistol grip at about 20 degrees from vertical, flush with the receiver along its whole top,
    // beaver tail, finger ridges front and back, ribbed side panels, flared base cap
    static void grip (MeshData& m, float L, float H, float W) {
        float bevel = 0.03f * fminf(H, W), base = 0.07f * H;
        float shift = fminf(0.364f * (H - base), 0.45f * L);             // tan 20 degrees, steeper if the box is short
        float depth = fminf(0.52f * L, 0.90f * L - shift);
        float front0 = 0.93f * L, rear0 = front0 - depth;
        auto rear  = [&](float t) { return rear0 - shift * t; };          // t 0 at the receiver, rakes back going down
        auto front = [&](float t) { return front0 - shift * t; };
        auto level = [&](float t) { return H - (H - base) * t; };

        vector<Section> body;
        for (int k = 0; k <= 5; k++) {
            float t = k / 5.0f, hb = 0.42f * W * (0.92f + 0.08f * sinf(PI_2 * 0.5f * t)), ha = depth / 2;
            body.push_back({chamferedRect((front(t) + rear(t)) / 2, 0, ha, hb, 0.30f * fminf(ha, hb)), level(t)});
        }
        addLoft(m, 1, body);

        float tail0 = fmaxf(0.01f * L, rear0 - 0.22f * L), tail1 = fmaxf(0.01f * L, rear0 - 0.16f * L);
        addProfile(m, 2, {{tail0, 0.90f * H}, {rear0 + 0.02f * L, 0.80f * H}, {rear0 + 0.20f * L, 0.80f * H}, {rear0 + 0.20f * L, H}, {tail1, H}}, -0.36f * W, 0.36f * W, bevel);

        const float steps[3][2] = {{0.16f, 0.34f}, {0.42f, 0.60f}, {0.68f, 0.86f}};
        for (const auto& s : steps) {      // finger ridges on the front strap
            float fa = front(s[0]), fb = front(s[1]), ya = level(s[0]), yb = level(s[1]);
            addProfile(m, 2, {{fb - 0.05f * L, yb}, {fb + 0.035f * L, yb}, {fa + 0.035f * L, ya}, {fa - 0.05f * L, ya}}, -0.32f * W, 0.32f * W, bevel * 0.6f);
        }
        for (int i = 0; i < 6; i++) {      // texture down the back strap
            float t0 = 0.30f + i * 0.10f, t1 = t0 + 0.05f;
            addProfile(m, 2, {{rear(t1) - 0.02f * L, level(t1)}, {rear(t1) + 0.04f * L, level(t1)}, {rear(t0) + 0.04f * L, level(t0)}, {rear(t0) - 0.02f * L, level(t0)}}, -0.26f * W, 0.26f * W);
        }
        for (int i = 0; i < 7; i++) {      // ribbed side panels
            float t0 = 0.14f + i * 0.105f, t1 = t0 + 0.05f;
            vector<Corner> rib = {{rear(t1) + 0.10f * L, level(t1)}, {front(t1) - 0.13f * L, level(t1)}, {front(t0) - 0.13f * L, level(t0)}, {rear(t0) + 0.10f * L, level(t0)}};
            addProfile(m, 2, rib, 0.40f * W, 0.48f * W);
            addProfile(m, 2, rib, -0.48f * W, -0.40f * W);
        }

        float bc = (front(1) + rear(1)) / 2, ha = fminf(depth / 2 + 0.03f * L, fminf(bc, L - bc));
        addLoft(m, 1, {{chamferedRect(bc, 0, ha * 0.92f, 0.40f * W, 0.06f * W), 0},
                       {chamferedRect(bc, 0, ha, 0.45f * W, 0.06f * W), 0.02f * H},
                       {chamferedRect(bc, 0, ha * 0.96f, 0.43f * W, 0.08f * W), base + 0.01f * H}});
    }

    // housing, a thick walled guard spanning the whole slot between magazine and grip, bold curved shoe
    static void trigger (MeshData& m, float L, float H, float W) {
        float bevel = 0.05f * fminf(L, W);
        float gw = 0.36f * W, t = 0.22f * L, tb = 0.14f * H, lift = 0.30f * H;
        addBeveledBox(m, {0.02f * L, 0.84f * H, -0.42f * W}, {0.98f * L, H, 0.42f * W}, bevel);
        addArc(m, 2, 0.5f * L, lift, 0.5f * L - t, lift - tb, 0.5f * L, lift, PI_2 / 2, PI_2, 12, -gw, gw);
        addBeveledBox(m, {L - t, lift - 0.01f * H, -gw}, {L, 0.86f * H, gw}, bevel * 0.5f);
        addBeveledBox(m, {0, lift - 0.01f * H, -gw}, {t, 0.86f * H, gw}, bevel * 0.5f);

        float half = 0.11f * L;     // shoe sweeps forward, concave face to the finger
        auto at = [&](float s) { return Corner{0.40f * L + 0.14f * L * s * s, 0.84f * H - 0.50f * H * s}; };
        for (int k = 0; k < 6; k++) {
            Corner p = at(k / 6.0f), q = at((k + 1) / 6.0f);
            addProfile(m, 2, {{q.a - half, q.b}, {q.a + half, q.b}, {p.a + half, p.b}, {p.a - half, p.b}}, -0.17f * W, 0.17f * W);
        }
        float pin = fminf(0.06f * L, 0.03f * H);
        addCylinderZ(m, 0.5f * L, 0.92f * H, pin, pin, -0.46f * W, 0.46f * W, 8);
    }

    ////////////////////////////////////////////////////////////// handguards

    // the shared rear: a thick collar the size of the receiver's barrel nut, so there is no neck
    static void handguardCollar (MeshData& m, float L, float H, float W) {
        float rc = fminf(0.32f * H, 0.44f * W);
        addCylinderX(m, 0.5f * H, 0, rc, rc, 0, 0.08f * L, 24);
        addCylinderX(m, 0.5f * H, 0, rc * 1.04f, rc * 1.04f, 0.015f * L, 0.035f * L, 24);
    }

    // 0: slim octagonal M-LOK shell, hollow, with open windows right through both flanks
    static void handguardSlotted (MeshData& m, float L, float H, float W) {
        float yc = 0.44f * H, hy = 0.38f * H, hz = 0.38f * W, cut = 0.34f * fminf(hy, hz);
        float th = 0.09f * fminf(H, W), x0 = 0.06f * L, x1 = 0.95f * L;
        vector<Corner> o = chamferedRect(yc, 0, hy, hz, cut);
        Corner centre = {yc, 0};
        addCylinderX(m, 0.5f * H, 0, 0.12f * H, 0.12f * H, 0.04f * L, 0.96f * L, 16);    // barrel glimpsed inside

        int slots = 6;
        float run = 0.80f * (x1 - x0), xs = x0 + 0.10f * (x1 - x0), pitch = run / slots, bar = 0.26f * pitch;
        for (int e = 0; e < 8; e++) {
            Corner p = o[e], q = o[(e + 1) % 8];
            if (e != 1 && e != 5) { addPanel(m, centre, p, q, 0, 1, th, x0, x1); continue; }
            addPanel(m, centre, p, q, 0, 0.22f, th, x0, x1);       // bands above and below the windows
            addPanel(m, centre, p, q, 0.78f, 1, th, x0, x1);
            addPanel(m, centre, p, q, 0.22f, 0.78f, th, x0, xs);    // solid ends, bars between windows
            addPanel(m, centre, p, q, 0.22f, 0.78f, th, xs + run, x1);
            for (int i = 1; i < slots; i++) addPanel(m, centre, p, q, 0.22f, 0.78f, th, xs + i * pitch - bar / 2, xs + i * pitch + bar / 2);
        }
        vector<Corner> cap = chamferedRect(yc, 0, hy * 0.94f, hz * 0.94f, cut);
        addLoft(m, 0, {{cap, x1}, {cap, 0.985f * L}, {chamferedRect(yc, 0, hy * 0.80f, hz * 0.80f, cut * 0.8f), L}});
        addPicatinnyRail(m, 0.03f * L, x1, yc + hy, H, 0.62f * W);
    }

    // 1: square quad rail, teeth on all four faces
    static void handguardQuad (MeshData& m, float L, float H, float W) {
        float yc = 0.50f * H, hy = 0.32f * H, hz = 0.33f * W;
        float x0 = 0.06f * L, x1 = 0.97f * L;
        addProfile(m, 0, chamferedRect(yc, 0, hy, hz, 0.14f * fminf(hy, hz)), x0, x1, 0.01f * fminf(H, W));
        addRail(m, 0, 0.03f * L, x1, yc + hy, 0, H - yc - hy, 0.62f * W);
        addRail(m, 1, 0.08f * L, 0.95f * L, yc - hy, 0, yc - hy, 0.62f * W);
        float side = fminf(0.62f * W, 1.6f * hy), stand = 0.495f * W - hz;
        addRail(m, 2, 0.08f * L, 0.95f * L, hz, yc, stand, side);
        addRail(m, 3, 0.08f * L, 0.95f * L, -hz, yc, stand, side);
    }

    // 2: rounded octagonal free float tube with bold cooling fins and deep channels between them
    static void handguardFinned (MeshData& m, float L, float H, float W) {
        float yc = 0.46f * H, ry = 0.36f * H, rz = 0.42f * W, x0 = 0.06f * L, x1 = 0.96f * L;
        auto tube = [&](float s, float a, float b) { addTube(m, 0, yc, 0, ry * s, rz * s, ry * s, rz * s, a, b, 16, PI_2 / 32); };
        tube(0.84f, x0, x1);
        int fins = 9;
        float pitch = (x1 - x0 - 0.08f * L) / fins;
        for (int i = 0; i < fins; i++) {
            float x = x0 + 0.04f * L + i * pitch;
            tube(1.0f, x + 0.25f * pitch, x + 0.75f * pitch);
        }
        tube(1.0f, x0, x0 + 0.04f * L);
        addTube(m, 0, yc, 0, ry, rz, ry * 0.80f, rz * 0.80f, x1, L, 16, PI_2 / 32);
        addBox(m, {x0, yc + 0.80f * ry, -0.14f * W}, {x1, yc + ry, 0.14f * W});      // rail riser
        addPicatinnyRail(m, 0.03f * L, x1, yc + ry, H, 0.62f * W);
    }

    ////////////////////////////////////////////////////////////// muzzles

    static void muzzleRing (MeshData& m, float H, float R, float k0, float k1, float x0, float x1, int sides = 20) {
        addTube(m, 0, H / 2, 0, k0 * R, k0 * R, k1 * R, k1 * R, x0, x1, sides);
    }

    // 0: A2 birdcage, collar with wrench flats, five deep slots over a closed bottom
    static void muzzleBirdcage (MeshData& m, float L, float H, float R) {
        muzzleRing(m, H, R, 0.80f, 0.80f, 0, 0.06f * L);
        vector<Corner> flats;
        for (const Corner& c : ellipse(H / 2, 0, 0.80f * R, 0.80f * R, 24)) flats.push_back({c.a, fmaxf(-0.56f * R, fminf(c.b, 0.56f * R))});
        addProfile(m, 0, flats, 0.06f * L, 0.20f * L);
        muzzleRing(m, H, R, 0.80f, 0.80f, 0.20f * L, 0.25f * L);
        muzzleRing(m, H, R, 0.94f, 0.94f, 0.25f * L, 0.36f * L);
        muzzleRing(m, H, R, 0.58f, 0.58f, 0.25f * L, 0.92f * L, 16);
        muzzleRing(m, H, R, 0.94f, 0.94f, 0.90f * L, 0.97f * L);
        muzzleRing(m, H, R, 0.94f, 0.84f, 0.97f * L, L);
        const float DEG = PI_2 / 360, tines[5][2] = {{13, 47}, {73, 107}, {133, 227}, {253, 287}, {313, 347}};
        for (const auto& t : tines) addArc(m, 0, H / 2, 0, 0.56f * R, 0.56f * R, 0.94f * R, 0.94f * R, t[0] * DEG, t[1] * DEG, t[1] - t[0] > 60 ? 6 : 2, 0.36f * L, 0.90f * L);
    }

    // 1: suppressor, the full box: stepped mount, can with rib rings, recessed front bore
    static void muzzleSuppressor (MeshData& m, float L, float H, float R) {
        muzzleRing(m, H, R, 0.66f, 0.66f, 0, 0.08f * L, 16);
        muzzleRing(m, H, R, 0.80f, 0.80f, 0.08f * L, 0.14f * L, 6);
        muzzleRing(m, H, R, 0.80f, 0.95f, 0.14f * L, 0.20f * L, 24);
        muzzleRing(m, H, R, 0.95f, 0.95f, 0.20f * L, 0.93f * L, 24);
        for (int i = 0; i < 5; i++) muzzleRing(m, H, R, 0.99f, 0.99f, (0.26f + i * 0.15f) * L, (0.285f + i * 0.15f) * L, 24);
        muzzleRing(m, H, R, 0.95f, 0.88f, 0.93f * L, 0.96f * L, 24);
        addArc(m, 0, H / 2, 0, 0.30f * R, 0.30f * R, 0.88f * R, 0.88f * R, 0, PI_2, 16, 0.96f * L, L);
    }

    // 2: flat sided two chamber brake, open to both sides, the bore tube showing through
    static void muzzleBrake (MeshData& m, float L, float H, float R) {
        float cy = H / 2;
        vector<Corner> flat = chamferedRect(cy, 0, 0.92f * R, 0.66f * R, 0.28f * R);
        muzzleRing(m, H, R, 0.62f, 0.62f, 0, 0.08f * L, 16);
        muzzleRing(m, H, R, 0.84f, 0.84f, 0.08f * L, 0.18f * L, 6);
        muzzleRing(m, H, R, 0.30f, 0.30f, 0.18f * L, 0.98f * L, 12);
        addProfile(m, 0, flat, 0.18f * L, 0.36f * L, 0.04f * R);
        addProfile(m, 0, flat, 0.56f * L, 0.64f * L);
        addProfile(m, 0, flat, 0.84f * L, L, 0.06f * R);
        for (float y : {cy + 0.62f * R, cy - 0.92f * R}) addBox(m, {0.36f * L, y, -0.38f * R}, {0.84f * L, y + 0.30f * R, 0.38f * R});
    }

    ////////////////////////////////////////////////////////////// stocks

    // buffer tube from x0 forward, with the stepped castle nut collar against the receiver
    static void bufferTube (MeshData& m, float L, float H, float W, float x0) {
        float ty = 0.42f * H, tr = fminf(0.13f * H, 0.34f * W);
        addCylinderX(m, ty, 0, tr, tr, x0, 0.95f * L, 20);
        addCylinderX(m, ty, 0, tr * 1.16f, tr * 1.16f, 0.90f * L, 0.95f * L, 20);
        addCylinderX(m, ty, 0, tr * 1.42f, tr * 1.42f, 0.95f * L, 0.98f * L, 8, PI_2 / 16);
        addCylinderX(m, ty, 0, tr * 1.26f, tr * 1.26f, 0.98f * L, L, 20);
        for (int i = 0; i < 4; i++) addCylinderX(m, ty, 0, tr * 1.05f, tr * 1.05f, (0.66f + i * 0.055f) * L, (0.672f + i * 0.055f) * L, 20);
    }

    // butt pad from y0 to y1, curved rearwards, alternating rubber ribs and grooves
    static void buttPad (MeshData& m, float L, float H, float W, float x1, float y0, float y1, float hz, int bands) {
        float step = (y1 - y0) / bands, mid = (y0 + y1) / 2, reach = (y1 - y0) / 2;
        float bevel = 0.015f * fminf(H, W);
        for (int i = 0; i < bands; i++) {
            float ya = y0 + i * step, yb = ya + step;
            float g = i % 2 ? 0.012f * L : 0;
            auto back = [&](float y) { float u = (y - mid) / reach; return 0.016f * L * u * u + g; };
            addProfile(m, 2, {{back(ya), ya}, {x1, ya}, {x1, yb}, {back(yb), yb}}, -hz, hz, g > 0 ? 0 : bevel);
        }
    }

    // 0: skeleton: sleeve, angled cheek rail and lower strut with an open window between
    static void stockSkeleton (MeshData& m, float L, float H, float W) {
        float ty = 0.42f * H, tr = fminf(0.13f * H, 0.34f * W), sh = 1.40f * tr, bevel = 0.03f * fminf(H, W);
        float sx0 = 0.30f * L, sx1 = 0.62f * L, bx0 = 0.045f * L, bx1 = 0.12f * L;
        bufferTube(m, L, H, W, 0.34f * L);
        addBeveledBox(m, {sx0, ty - sh, -0.32f * W}, {sx1, ty + sh, 0.32f * W}, 0.25f * sh);
        addBeveledBox(m, {0.50f * L, ty - sh - 0.07f * H, -0.10f * W}, {0.60f * L, ty - sh + 0.01f * H, 0.10f * W}, bevel * 0.5f);
        addBeveledBox(m, {bx0, 0.05f * H, -0.34f * W}, {bx1, 0.93f * H, 0.34f * W}, bevel);
        addStrut(m, 2, {sx0 + 0.06f * L, ty + sh - 0.05f * H}, {bx0 + 0.03f * L, 0.875f * H}, 0.10f * H, -0.28f * W, 0.28f * W, bevel);
        addStrut(m, 2, {sx0 + 0.06f * L, ty - sh + 0.04f * H}, {bx0 + 0.03f * L, 0.10f * H}, 0.09f * H, -0.26f * W, 0.26f * W, bevel);
        addCylinderZ(m, 0.085f * L, 0.50f * H, 0.05f * H, 0.05f * H, -0.38f * W, 0.38f * W, 12);
        buttPad(m, L, H, W, bx0 + 0.005f * L, 0.03f * H, 0.95f * H, 0.33f * W, 13);
    }

    // 1: carbine stock: solid angled body, a slim triangular window, friction lock lever underneath
    static void stockCarbine (MeshData& m, float L, float H, float W) {
        float ty = 0.42f * H, tr = fminf(0.13f * H, 0.34f * W), sh = 1.35f * tr, bevel = 0.03f * fminf(H, W);
        bufferTube(m, L, H, W, 0.34f * L);
        addBeveledBox(m, {0.30f * L, ty - sh, -0.34f * W}, {0.66f * L, ty + sh, 0.34f * W}, 0.25f * sh);
        addProfile(m, 2, {{0.05f * L, 0.58f * H}, {0.34f * L, ty + 0.25f * tr}, {0.34f * L, ty + sh}, {0.05f * L, 0.84f * H}}, -0.36f * W, 0.36f * W, bevel);
        addProfile(m, 2, {{0.05f * L, 0.04f * H}, {0.34f * L, ty - sh}, {0.34f * L, ty - 0.25f * tr}, {0.05f * L, 0.44f * H}}, -0.36f * W, 0.36f * W, bevel);
        addBeveledBox(m, {0.045f * L, 0.03f * H, -0.38f * W}, {0.12f * L, 0.86f * H, 0.38f * W}, bevel);
        addBeveledBox(m, {0.40f * L, ty - sh - 0.06f * H, -0.12f * W}, {0.62f * L, ty - sh + 0.01f * H, 0.12f * W}, bevel * 0.5f);
        addCylinderZ(m, 0.60f * L, ty - sh - 0.025f * H, 0.025f * H, 0.025f * H, -0.16f * W, 0.16f * W, 10);
        buttPad(m, L, H, W, 0.05f * L, 0.03f * H, 0.86f * H, 0.36f * W, 11);
    }

    // 2: PDW: a block on the receiver, two thin rods back to a yoke and a compact pad
    static void stockPdw (MeshData& m, float L, float H, float W) {
        float ty = 0.42f * H, tr = fminf(0.13f * H, 0.34f * W), rod = fminf(0.045f * H, 0.07f * W), bevel = 0.03f * fminf(H, W);
        addBeveledBox(m, {0.86f * L, ty - 1.6f * tr, -0.40f * W}, {L, ty + 1.6f * tr, 0.40f * W}, bevel);
        addCylinderZ(m, 0.92f * L, ty, 0.25f * tr, 0.25f * tr, 0.38f * W, 0.47f * W, 12);       // release button
        for (float z : {-0.28f * W, 0.28f * W}) addCylinderX(m, ty, z, rod, rod, 0.07f * L, 0.88f * L, 12);
        addBeveledBox(m, {0.05f * L, ty - 0.10f * H, -0.36f * W}, {0.11f * L, ty + 0.10f * H, 0.36f * W}, bevel);
        buttPad(m, L, H, W, 0.055f * L, ty - 0.26f * H, ty + 0.30f * H, 0.34f * W, 7);
    }

    ////////////////////////////////////////////////////////////// optics

    // 0: low power variable scope: two slim rings with daylight under the tube, flared bells, turrets
    static void opticScope (MeshData& m, float L, float H, float W) {
        float cy = 0.64f * H, Rb = fminf(H - cy, 0.47f * W) * 0.99f, Rt = 0.55f * Rb, bevel = 0.03f * fminf(H, W);
        float nut = fminf(0.06f * H, 0.03f * L);
        for (float xc : {0.32f * L, 0.64f * L}) {
            addBeveledBox(m, {xc - 0.05f * L, 0, -0.40f * W}, {xc + 0.05f * L, 0.12f * H, 0.40f * W}, bevel);
            addCylinderZ(m, xc, 0.06f * H, nut, nut, 0.40f * W, 0.47f * W, 6);
            addBeveledBox(m, {xc - 0.022f * L, 0.10f * H, -0.14f * W}, {xc + 0.022f * L, cy - 0.8f * Rt, 0.14f * W}, bevel * 0.5f);
            addCylinderX(m, cy, 0, 1.28f * Rt, 1.28f * Rt, xc - 0.03f * L, xc + 0.03f * L, 20);
        }
        addLoft(m, 0, {round(cy, 0, 0.84f * Rb, 0), round(cy, 0, 0.97f * Rb, 0.02f * L), round(cy, 0, 0.97f * Rb, 0.15f * L),
                       round(cy, 0, 0.90f * Rb, 0.17f * L), round(cy, 0, Rt, 0.26f * L)});
        addCylinderX(m, cy, 0, Rt, Rt, 0.26f * L, 0.72f * L, 20);
        addLoft(m, 0, {round(cy, 0, Rt, 0.72f * L), round(cy, 0, 0.98f * Rb, 0.80f * L), round(cy, 0, Rb, 0.84f * L),
                       round(cy, 0, Rb, 0.97f * L), round(cy, 0, 0.90f * Rb, L)});

        addBeveledBox(m, {0.44f * L, cy - 1.10f * Rt, -1.10f * Rt}, {0.56f * L, cy + 1.10f * Rt, 1.10f * Rt}, 0.2f * Rt);
        float knob = fminf(0.055f * L, 0.62f * Rt), topY = cy + fminf(H - cy, Rb) * 0.999f, stem = cy + 0.55f * (topY - cy);
        addCylinderY(m, 0.5f * L, 0, 0.85f * knob, 0.85f * knob, cy, stem, 20);
        addCylinderY(m, 0.5f * L, 0, 1.20f * knob, 1.20f * knob, stem, topY, 20);
        float side = fminf(0.5f * W, cy + Rb) * 0.999f, neck = 0.55f * side;
        addCylinderZ(m, 0.5f * L, cy, 0.85f * knob, 0.85f * knob, 0, neck, 20);
        addCylinderZ(m, 0.5f * L, cy, 1.20f * knob, 1.20f * knob, neck, side, 20);
        addCylinderZ(m, 0.5f * L, cy, 0.80f * knob, 0.80f * knob, -0.85f * side, 0, 20);
    }

    // 1: holographic sight: battery housing, hood walls round a big open window, rear buttons
    static void opticHolo (MeshData& m, float L, float H, float W) {
        float bevel = 0.03f * fminf(H, W), wall = 0.10f * W, roof = 0.10f * H;
        addBeveledBox(m, {0.20f * L, 0, -0.40f * W}, {0.80f * L, 0.10f * H, 0.40f * W}, bevel);
        addCylinderZ(m, 0.5f * L, 0.05f * H, fminf(0.05f * H, 0.04f * L), fminf(0.05f * H, 0.04f * L), 0.40f * W, 0.47f * W, 6);
        addBeveledBox(m, {0.06f * L, 0.08f * H, -0.44f * W}, {0.94f * L, 0.42f * H, 0.44f * W}, 2 * bevel);
        for (int side = -1; side <= 1; side += 2) {
            float z0 = side * 0.44f * W, z1 = side * (0.44f * W - wall);
            addBeveledBox(m, {0.30f * L, 0.40f * H, fminf(z0, z1)}, {0.94f * L, H - 0.02f * H, fmaxf(z0, z1)}, bevel);
        }
        addBeveledBox(m, {0.30f * L, H - roof, -0.44f * W}, {0.94f * L, H, 0.44f * W}, bevel);
        for (float x : {0.30f * L, 0.86f * L}) {        // thick window frames, front and back
            addBox(m, {x, H - 1.6f * roof, -0.44f * W}, {x + 0.08f * L, H - roof, 0.44f * W});
            addBox(m, {x, 0.40f * H, -0.44f * W}, {x + 0.08f * L, 0.48f * H, 0.44f * W});
        }
        for (float z : {-0.20f * W, 0.06f * W}) addBeveledBox(m, {0.02f * L, 0.18f * H, z}, {0.06f * L, 0.30f * H, z + 0.14f * W}, bevel * 0.5f);
    }

    // 2: compact red dot on a tall riser with an open window through it
    static void opticRedDot (MeshData& m, float L, float H, float W) {
        float bevel = 0.03f * fminf(H, W), cy = 0.72f * H, R = fminf(0.22f * H, 0.40f * W);
        addBeveledBox(m, {0.18f * L, 0, -0.40f * W}, {0.82f * L, 0.10f * H, 0.40f * W}, bevel);
        addCylinderZ(m, 0.5f * L, 0.05f * H, fminf(0.05f * H, 0.04f * L), fminf(0.05f * H, 0.04f * L), 0.40f * W, 0.47f * W, 6);
        for (float x : {0.20f * L, 0.68f * L}) addBeveledBox(m, {x, 0.08f * H, -0.30f * W}, {x + 0.12f * L, 0.46f * H, 0.30f * W}, bevel);
        addBeveledBox(m, {0.20f * L, 0.42f * H, -0.30f * W}, {0.80f * L, 0.50f * H, 0.30f * W}, bevel);
        addBeveledBox(m, {0.34f * L, 0.48f * H, -0.24f * W}, {0.66f * L, cy, 0.24f * W}, bevel);
        addLoft(m, 0, {round(cy, 0, 0.92f * R, 0.26f * L), round(cy, 0, R, 0.30f * L), round(cy, 0, R, 0.72f * L),
                       round(cy, 0, 1.08f * R, 0.80f * L), round(cy, 0, 1.08f * R, 0.84f * L), round(cy, 0, R, 0.86f * L)});
        float knob = 0.35f * R;
        addCylinderY(m, 0.5f * L, 0, knob, knob, cy, fminf(H, cy + 1.25f * R), 16);
        addCylinderZ(m, 0.5f * L, cy, knob, knob, 0, fminf(0.5f * W, 1.45f * R), 16);
    }

    ////////////////////////////////////////////////////////////// foregrips

    static void foregripClamp (MeshData& m, float L, float H, float W) {
        addBeveledBox(m, {0.04f * L, 0.86f * H, -0.34f * W}, {0.96f * L, H, 0.34f * W}, 0.03f * fminf(L, W));
        addBox(m, {0.12f * L, 0.90f * H, 0.34f * W}, {0.88f * L, H, 0.40f * W});
        addBox(m, {0.12f * L, 0.90f * H, -0.40f * W}, {0.88f * L, H, -0.34f * W});
        float screw = fminf(0.16f * L, 0.035f * H);
        addCylinderZ(m, 0.5f * L, 0.94f * H, screw, screw, 0.40f * W, 0.44f * W, 6);
    }

    // 0: slim vertical grip, narrow stem tapering down and raked forward, chamfered base
    static void foregripVertical (MeshData& m, float L, float H, float W) {
        foregripClamp(m, L, H, W);
        float top = 0.78f * H, bottom = 0.10f * H, rx = 0.24f * L, rz = 0.26f * W;
        vector<Section> column;
        auto ring = [&](float y, float s, float sz) {
            float t = fmaxf(0.0f, fminf((top - y) / (top - bottom), 1.0f));
            column.push_back({ellipse(0.48f * L + 0.08f * L * t, 0, rx * s, rz * sz, 14, PI_2 / 28), y});
        };
        auto taper = [&](float y) { return 1.0f - 0.10f * (top - y) / (top - bottom); };
        ring(0.865f * H, 1.55f, 1.20f);
        ring(top, 1, 1);
        for (int i = 1; i <= 3; i++) {
            float y = top - (top - bottom) * i / 4, s = taper(y);
            ring(y + 0.03f * H, s, s);
            ring(y, s * 0.94f, s * 0.94f);
            ring(y - 0.03f * H, s, s);
        }
        ring(bottom, taper(bottom), taper(bottom));
        ring(0.06f * H, 1.30f, 1.30f);
        ring(0.025f * H, 1.30f, 1.30f);
        ring(0, 1.16f, 1.16f);
        addLoft(m, 1, column);
    }

    // 1: angled foregrip: a long wedge hugging the rail, ridges along its sloped underside
    static void foregripAngled (MeshData& m, float L, float H, float W) {
        float bevel = 0.04f * fminf(L, W);
        addBeveledBox(m, {0.02f * L, 0.86f * H, -0.36f * W}, {0.98f * L, H, 0.36f * W}, bevel);
        Corner c = {0.82f * L, 0.42f * H}, d = {0.30f * L, 0.54f * H};
        addProfile(m, 2, {{0.02f * L, 0.87f * H}, {0.98f * L, 0.87f * H}, c, d}, -0.34f * W, 0.34f * W, 0.06f * W);
        for (int i = 0; i < 3; i++) {
            float s = 0.25f + 0.25f * i;
            Corner p = {c.a + (d.a - c.a) * s, c.b + (d.b - c.b) * s};
            addStrut(m, 2, {p.a - 0.04f * L, p.b + 0.03f * H}, {p.a + 0.03f * L, p.b - 0.01f * H}, 0.03f * H, -0.30f * W, 0.30f * W);
        }
    }

    // 2: stubby grip, wide and short, deep aggressive ribs, flared cap
    static void foregripStubby (MeshData& m, float L, float H, float W) {
        foregripClamp(m, L, H, W);
        float rx = 0.36f * L, rz = 0.38f * W;
        vector<Section> column;
        auto ring = [&](float y, float s) { column.push_back({ellipse(0.5f * L, 0, rx * s, rz * s, 14, PI_2 / 28), y}); };
        ring(0.865f * H, 1.10f);
        float top = 0.82f * H, step = (top - 0.42f * H) / 5;
        for (int i = 0; i < 5; i++) {
            float y = top - i * step;
            ring(y, 1.0f);
            ring(y - 0.30f * step, 1.0f);
            ring(y - 0.50f * step, 0.80f);
            ring(y - 0.70f * step, 0.80f);
        }
        ring(0.42f * H, 1.0f);
        ring(0.38f * H, 1.12f);
        ring(0.345f * H, 1.12f);
        ring(0.33f * H, 1.0f);
        addLoft(m, 1, column);
    }

    ////////////////////////////////////////////////////////////// magazines

    // feed tower and lips on top of a magazine whose body top is centred at cx
    static void magazineTop (MeshData& m, float L, float H, float W, float cx, float depth, float yTop) {
        addBeveledBox(m, {cx - depth / 2 + 0.03f * L, yTop - 0.02f * H, -0.34f * W}, {cx + depth / 2 - 0.03f * L, 0.97f * H, 0.34f * W}, 0.01f * H);
        addBeveledBox(m, {cx - depth / 2 + 0.06f * L, 0.94f * H, -0.30f * W}, {cx + 0.10f * L, H, -0.12f * W}, 0.006f * H);
        addBeveledBox(m, {cx - depth / 2 + 0.06f * L, 0.94f * H, 0.12f * W}, {cx + 0.10f * L, H, 0.30f * W}, 0.006f * H);
    }

    // thin flared floor plate standing on y0
    static void floorPlate (MeshData& m, float L, float H, float W, float cx, float depth, float hw, float cut, float y0) {
        addLoft(m, 1, {{chamferedRect(cx, 0, depth / 2 + 0.035f * L, 0.44f * W, 0.02f * W), y0},
                       {chamferedRect(cx, 0, depth / 2 + 0.050f * L, 0.46f * W, 0.02f * W), y0 + 0.012f * H},
                       {chamferedRect(cx, 0, depth / 2 + 0.050f * L, 0.46f * W, 0.02f * W), y0 + 0.040f * H},
                       {chamferedRect(cx, 0, depth / 2 + 0.005f * L, hw + 0.01f * W, cut), y0 + 0.058f * H}});
    }

    // 0: curved 30 round STANAG, ribs following the curve, catch lip, thin floor plate
    static void magazineCurved (MeshData& m, float L, float H, float W) {
        float hw = 0.38f * W, depth = 0.60f * L, yTop = 0.88f * H, yBot = 0.05f * H, cut = 0.14f * fminf(depth / 2, hw);
        auto centre = [&](float t) { return 0.36f * L + 0.24f * L * t * t; };
        auto level  = [&](float t) { return yTop - (yTop - yBot) * t; };
        vector<Section> body;
        for (int k = 0; k <= 8; k++) body.push_back({chamferedRect(centre(k / 8.0f), 0, depth / 2, hw, cut), level(k / 8.0f)});
        addLoft(m, 1, body);
        for (int k = 0; k < 8; k++) {
            float t0 = k / 8.0f, t1 = (k + 1) / 8.0f, r0 = centre(t0) - depth / 2, r1 = centre(t1) - depth / 2;
            for (float f : {0.22f, 0.64f}) {
                vector<Corner> slab = {{r1 + f * depth, level(t1)}, {r1 + (f + 0.10f) * depth, level(t1)}, {r0 + (f + 0.10f) * depth, level(t0)}, {r0 + f * depth, level(t0)}};
                addProfile(m, 2, slab, hw - 0.01f * W, hw + 0.07f * W);
                addProfile(m, 2, slab, -hw - 0.07f * W, -hw + 0.01f * W);
            }
        }
        float rc = centre(0.12f) - depth / 2;
        addBeveledBox(m, {rc + 0.38f * depth, level(0.16f), -hw - 0.07f * W}, {rc + 0.56f * depth, level(0.08f), -hw + 0.01f * W}, 0.02f * W);
        magazineTop(m, L, H, W, centre(0), depth, yTop);
        floorPlate(m, L, H, W, centre(1), depth, hw, cut, 0);
    }

    // 1: short straight 20 rounder, crisp side ribs, catch lip, floor plate
    static void magazineShort (MeshData& m, float L, float H, float W) {
        float hw = 0.38f * W, depth = 0.58f * L, cx = 0.40f * L, yTop = 0.88f * H, yBot = 0.40f * H, cut = 0.14f * fminf(depth / 2, hw);
        addProfile(m, 1, chamferedRect(cx, 0, depth / 2, hw, cut), yBot, yTop);
        for (float f : {0.20f, 0.45f, 0.70f}) {
            float x = cx - depth / 2 + f * depth;
            addBox(m, {x, yBot + 0.03f * H, hw - 0.01f * W}, {x + 0.09f * depth, yTop - 0.04f * H, hw + 0.07f * W});
            addBox(m, {x, yBot + 0.03f * H, -hw - 0.07f * W}, {x + 0.09f * depth, yTop - 0.04f * H, -hw + 0.01f * W});
        }
        addBeveledBox(m, {cx - 0.12f * depth, 0.74f * H, -hw - 0.07f * W}, {cx + 0.06f * depth, 0.80f * H, -hw + 0.01f * W}, 0.02f * W);
        magazineTop(m, L, H, W, cx, depth, yTop);
        floorPlate(m, L, H, W, cx, depth, hw, cut, yBot - 0.058f * H);
    }

    // 2: drum: one big drum on its side, centred under a slim feed tower that sinks into its top,
    // stepped covers with a raised outer ring and centre hub on both faces, winding key on the right
    static void magazineDrum (MeshData& m, float L, float H, float W) {
        float cx = 0.5f * L, Rd = fminf(0.48f * L, 0.34f * H), cyd = Rd + 0.005f * H;
        float depth = fminf(0.46f * L, 1.2f * Rd), yTop = 0.88f * H;
        addCylinderZ(m, cx, cyd, Rd, Rd, -0.40f * W, 0.40f * W, 32);
        for (int side = -1; side <= 1; side += 2) {
            auto span = [&](float a, float b, float& lo, float& hi) { lo = fminf(side * a, side * b); hi = fmaxf(side * a, side * b); };
            float lo, hi;
            span(0.40f * W, 0.46f * W, lo, hi);
            addCylinderZ(m, cx, cyd, 0.90f * Rd, 0.90f * Rd, lo, hi, 32);                                       // stepped cover
            span(0.455f * W, 0.48f * W, lo, hi);
            addArc(m, 2, cx, cyd, 0.72f * Rd, 0.72f * Rd, 0.80f * Rd, 0.80f * Rd, 0, PI_2, 28, lo, hi);           // outer ring
            span(0.455f * W, 0.495f * W, lo, hi);
            addArc(m, 2, cx, cyd, 0.20f * Rd, 0.20f * Rd, 0.34f * Rd, 0.34f * Rd, 0, PI_2, 20, lo, hi);           // centre hub
            addCylinderZ(m, cx, cyd, 0.12f * Rd, 0.12f * Rd, lo, hi, 12);
        }
        addBox(m, {cx - 0.40f * Rd, cyd - 0.06f * Rd, 0.485f * W}, {cx + 0.40f * Rd, cyd + 0.06f * Rd, 0.50f * W});   // winding key
        addProfile(m, 1, chamferedRect(cx, 0, depth / 2, 0.34f * W, 0.03f * W), cyd + 0.55f * Rd, yTop, 0.01f * H);
        magazineTop(m, L, H, W, cx, depth, yTop);
    }

    ////////////////////////////////////////////////////////////// entry point

    // 0, 1 or 2, the same for the same part every time: from the seed, or the saved record without one
    static int variant (const Gun_Part& part) {
        string key = part.seed.empty()
            ? to_string(part.part_id) + ":" + to_string((int)part.length) + "x" + to_string((int)part.height) + "x" + to_string((int)part.width)
            : part.seed;
        key += string(":") + PART_TYPE_NAMES[part.type];
        uint64_t hash = 0xCBF29CE484222325ULL;      // FNV-1a 64, as the generator uses
        for (unsigned char c : key) { hash ^= c; hash *= 0x100000001B3ULL; }
        return (int)(hash % 3);
    }

    // every part, before the final clamp into its box
    static void compose (MeshData& m, PartType type, int v, float L, float H, float W) {
        float R = fminf(H, W) / 2;
        switch (type) {
            case RECEIVER: receiver(m, L, H, W); break;
            case BARREL:   barrel(m, L, H, W); break;
            case GRIP:     grip(m, L, H, W); break;
            case TRIGGER:  trigger(m, L, H, W); break;
            case HANDGUARD:
                handguardCollar(m, L, H, W);
                if (v == 0) handguardSlotted(m, L, H, W); else if (v == 1) handguardQuad(m, L, H, W); else handguardFinned(m, L, H, W);
                break;
            case MUZZLE:   if (v == 0) muzzleBirdcage(m, L, H, R); else if (v == 1) muzzleSuppressor(m, L, H, R); else muzzleBrake(m, L, H, R); break;
            case STOCK:    if (v == 0) stockSkeleton(m, L, H, W); else if (v == 1) stockCarbine(m, L, H, W); else stockPdw(m, L, H, W); break;
            case OPTIC:    if (v == 0) opticScope(m, L, H, W); else if (v == 1) opticHolo(m, L, H, W); else opticRedDot(m, L, H, W); break;
            case FOREGRIP: if (v == 0) foregripVertical(m, L, H, W); else if (v == 1) foregripAngled(m, L, H, W); else foregripStubby(m, L, H, W); break;
            case MAGAZINE: if (v == 0) magazineCurved(m, L, H, W); else if (v == 1) magazineShort(m, L, H, W); else magazineDrum(m, L, H, W); break;
            default: break;
        }
    }

    // built from the fitted dimensions only, no model file is ever read
    static MeshData build (const Gun_Part& part) {
        MeshData mesh;
        float L = part.fit_length, H = part.fit_height, W = part.fit_width;
        compose(mesh, part.type, variant(part), L, H, W);

        ////// a guarantee, not a shaping tool: nothing leaves the fitted box
        for (size_t i = 0; i < mesh.positions.size(); i += 3) {
            mesh.positions[i]     = fminf(fmaxf(mesh.positions[i], 0.0f), L);
            mesh.positions[i + 1] = fminf(fmaxf(mesh.positions[i + 1], 0.0f), H);
            mesh.positions[i + 2] = fminf(fmaxf(mesh.positions[i + 2], -W / 2), W / 2);
        }
        return mesh;
    }
};
