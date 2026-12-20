#pragma once
#include "raylib.h"
#include "raymath.h"
#include "theme.h"
#include "../core/fit.h"
#include "../core/geometry.h"
#include <cmath>
#include <vector>
using namespace std;

const float VIEW_SCALE    = 0.01f;  // model units to scene units, keeps the gun well inside raylib's clip planes
const float ORBIT_SPEED   = 0.008f; // radians per pixel
const float PITCH_LIMIT   = 1.5f;   // short of straight up or down, so the view never flips
const float ZOOM_NEAR     = 1.5f;
const float ZOOM_FAR      = 20.0f;
const float CAMERA_EASE   = 12;     // how fast the camera catches up with the mouse, per second
const float EXPLODE_EASE  = 7;      // how fast the parts fly apart and back
const float CLICK_SLOP    = 4;      // pixels the mouse may travel and still count as a click
const float CALLOUT_ROW   = 22;
const float CALLOUT_EDGE  = 8;      // labels stay this far inside the viewport
const float OPTIC_CLEAR   = 14;     // between the receiver's label and the optic
const float TRIGGER_DROP  = 12;     // extra room under the trigger's label neighbours
const int   SUPERSAMPLE   = 2;      // the viewport is rendered at twice its size and scaled down, for smooth edges
const float GRID_DROP     = -1.3f;  // the floor grid, below the longest magazine even when exploded
const int   GRID_LINES    = 14;
const float GRID_STEP     = 0.5f;
const Vector3 VIEW_CENTRE = {1.6f, 0.1f, 0};   // the middle of a full rifle

// studio lighting in the fragment shader, all in world space:
// a warm key from above the camera's left shoulder, a cool rim from behind, a faint bounce from below,
// Blinn-Phong highlights off both lights, a Fresnel edge, and less ambient on faces turned to the floor
const char* LIT_VERTEX =
    "#version 330\n"
    "in vec3 vertexPosition;\n"
    "in vec3 vertexNormal;\n"
    "in vec4 vertexColor;\n"
    "uniform mat4 mvp;\n"
    "uniform mat4 matModel;\n"
    "uniform mat4 matNormal;\n"
    "out vec3 fragPosition;\n"
    "out vec3 fragNormal;\n"
    "out vec4 fragColor;\n"
    "void main() {\n"
    "    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));\n"
    "    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));\n"
    "    fragColor = vertexColor;\n"
    "    gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
    "}\n";

const char* LIT_FRAGMENT =
    "#version 330\n"
    "in vec3 fragPosition;\n"
    "in vec3 fragNormal;\n"
    "in vec4 fragColor;\n"
    "uniform vec4 colDiffuse;\n"
    "uniform vec3 viewPos;\n"
    "uniform vec3 keyDir;\n"
    "uniform vec3 rimDir;\n"
    "out vec4 finalColor;\n"
    "void main() {\n"
    "    vec3 n = normalize(fragNormal);\n"
    "    vec3 v = normalize(viewPos - fragPosition);\n"
    "    vec3 base = fragColor.rgb * colDiffuse.rgb;\n"
    "    float up = 0.5 + 0.5 * n.y;\n"
    "    vec3 ambient = mix(vec3(0.13, 0.13, 0.14), vec3(0.36, 0.38, 0.42), up * up);\n"
    "    float key = max(dot(n, keyDir), 0.0);\n"
    "    float rim = max(dot(n, rimDir), 0.0);\n"
    "    float bounce = max(-n.y, 0.0);\n"
    "    vec3 diffuse = ambient + key * vec3(1.30, 1.16, 1.00) + rim * vec3(0.32, 0.42, 0.60) + bounce * vec3(0.12, 0.10, 0.09);\n"
    "    float keySpec = key > 0.0 ? pow(max(dot(n, normalize(keyDir + v)), 0.0), 56.0) : 0.0;\n"
    "    float rimSpec = rim > 0.0 ? pow(max(dot(n, normalize(rimDir + v)), 0.0), 20.0) : 0.0;\n"
    "    float fresnel = pow(1.0 - max(dot(n, v), 0.0), 3.0);\n"
    "    vec3 color = base * diffuse\n"
    "               + keySpec * vec3(0.60, 0.56, 0.50)\n"
    "               + rimSpec * vec3(0.16, 0.22, 0.30)\n"
    "               + fresnel * vec3(0.10, 0.13, 0.18);\n"
    "    finalColor = vec4(color, fragColor.a);\n"
    "}\n";

Color To_Color (Part_Color color) {
    return {color.r, color.g, color.b, color.a};
}

Part_Color To_Part_Color (Color color) {
    Part_Color part_color;
    part_color.r = color.r;
    part_color.g = color.g;
    part_color.b = color.b;
    part_color.a = color.a;
    return part_color;
}

Vector3 To_Scene (Position at) {
    return {at.x * VIEW_SCALE, at.y * VIEW_SCALE, at.z * VIEW_SCALE};
}

// one orbit camera on one gun, drawn into its own rectangle of the window
struct Viewport3D {
    Rectangle bounds = {0, 0, 0, 0};
    RenderTexture2D target = {};
    Material material = {};
    Camera3D camera = {};
    float yaw = 0, pitch = 0, distance = 0;             // where the camera is
    float goal_yaw = 0, goal_pitch = 0, goal_distance = 0;  // where the mouse has asked it to be
    Vector3 goal_target = VIEW_CENTRE;
    float gap = 0;                                      // how far the parts are apart right now, 0 = assembled
    Mesh meshes[PART_TYPE_COUNT] = {};
    bool uploaded[PART_TYPE_COUNT] = {};
    int built_revision = -1;                            // the gun revision the meshes were built from
    Vector2 pressed_at = {0, 0};
    bool orbiting = false;
    bool labels = true;                                 // the callouts, switched by the pill in the corner
    int view_loc = -1, key_loc = -1, rim_loc = -1;       // lighting uniforms, set every frame from the camera

    // a label pill, the point on the part it belongs to, and which way it was pushed off the part
    struct Callout {
        Rectangle rect;
        Vector2 anchor;
        float side;     // -1 above the part, +1 below it
        bool shown;     // false while the part is out of view
    };

    void open () {
        material = LoadMaterialDefault();
        material.shader = LoadShaderFromMemory(LIT_VERTEX, LIT_FRAGMENT);
        view_loc = GetShaderLocation(material.shader, "viewPos");
        key_loc  = GetShaderLocation(material.shader, "keyDir");
        rim_loc  = GetShaderLocation(material.shader, "rimDir");
        camera.up = {0, 1, 0};
        camera.fovy = 45;
        camera.projection = CAMERA_PERSPECTIVE;
        reset();
        yaw = goal_yaw;         // no glide on the very first frame
        pitch = goal_pitch;
        distance = goal_distance;
        camera.target = goal_target;
        aim();
    }

    void close () {
        unloadMeshes();
        UnloadMaterial(material);   // takes the shader with it
        UnloadRenderTexture(target);
    }

    // follows the window: a new render texture whenever the rectangle changes size
    void fit (Rectangle area) {
        bool resized = area.width != bounds.width || area.height != bounds.height;
        bounds = area;
        if (!resized || area.width < 1 || area.height < 1) return;

        UnloadRenderTexture(target);
        target = LoadRenderTexture((int)area.width * SUPERSAMPLE, (int)area.height * SUPERSAMPLE);
        SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
    }

    ////// camera, the mouse moves the goal and the camera glides after it

    void aim () {
        camera.position.x = camera.target.x + distance * cosf(pitch) * sinf(yaw);
        camera.position.y = camera.target.y + distance * sinf(pitch);
        camera.position.z = camera.target.z + distance * cosf(pitch) * cosf(yaw);
    }

    // side on, muzzle to the left
    void reset () {
        goal_target = VIEW_CENTRE;
        goal_yaw = 3.6f;
        goal_pitch = 0.3f;
        goal_distance = 6;
        yaw = goal_yaw + remainderf(yaw - goal_yaw, 2 * PI);    // glide back the short way round
    }

    void orbit (float dx, float dy) {
        goal_yaw -= dx * ORBIT_SPEED;
        goal_pitch = Clamp(goal_pitch + dy * ORBIT_SPEED, -PITCH_LIMIT, PITCH_LIMIT);
    }

    void zoom (float delta) {
        goal_distance = Clamp(goal_distance * (1 - delta * 0.1f), ZOOM_NEAR, ZOOM_FAR);
    }

    void pan (float dx, float dy) {
        Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
        Vector3 up = Vector3CrossProduct(right, forward);
        float step = distance * 0.0015f;
        goal_target = Vector3Add(goal_target, Vector3Add(Vector3Scale(right, -dx * step), Vector3Scale(up, dy * step)));
    }

    // one frame of gliding, frame rate independent
    void glide (bool exploded) {
        float seconds = GetFrameTime();
        float camera_blend = 1 - expf(-CAMERA_EASE * seconds);
        yaw      += (goal_yaw - yaw) * camera_blend;
        pitch    += (goal_pitch - pitch) * camera_blend;
        distance += (goal_distance - distance) * camera_blend;
        camera.target = Vector3Lerp(camera.target, goal_target, camera_blend);
        aim();

        float goal_gap = exploded ? EXPLODE_GAP : 0;
        gap += (goal_gap - gap) * (1 - expf(-EXPLODE_EASE * seconds));
        if (fabsf(goal_gap - gap) < 0.02f) gap = goal_gap;      // settle exactly on the layout
    }

    ////// the mesh uploader, core geometry to raylib meshes

    void unloadMeshes () {
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            if (uploaded[i]) UnloadMesh(meshes[i]);
            uploaded[i] = false;
        }
    }

    static Mesh upload (const Gun_Part& part) {
        MeshData data = Geometry::build(part);
        Mesh mesh = {};
        mesh.vertexCount = (int)data.positions.size() / 3;
        mesh.triangleCount = (int)data.indices.size() / 3;
        mesh.vertices = (float*)MemAlloc(data.positions.size() * sizeof(float));
        mesh.normals  = (float*)MemAlloc(data.normals.size() * sizeof(float));
        mesh.colors   = (unsigned char*)MemAlloc(mesh.vertexCount * 4);
        mesh.indices  = (unsigned short*)MemAlloc(data.indices.size() * sizeof(unsigned short));

        for (size_t i = 0; i < data.positions.size(); i++) {
            mesh.vertices[i] = data.positions[i] * VIEW_SCALE;
            mesh.normals[i] = data.normals[i];
        }
        for (size_t i = 0; i < data.indices.size(); i++) mesh.indices[i] = data.indices[i];
        for (int v = 0; v < mesh.vertexCount; v++) {
            mesh.colors[v * 4]     = part.color.r;
            mesh.colors[v * 4 + 1] = part.color.g;
            mesh.colors[v * 4 + 2] = part.color.b;
            mesh.colors[v * 4 + 3] = part.color.a;
        }
        UploadMesh(&mesh, false);
        return mesh;
    }

    void rebuild (WeaponTree& tree) {
        unloadMeshes();
        tree.preorder([&](Gun_Part* part) {
            meshes[part->type] = upload(*part);
            uploaded[part->type] = true;
        });
    }

    ////// picking and callouts

    static BoundingBox sceneBox (const Placed_Part& placed) {
        Bounds box = Layout::bounds(placed);
        return {To_Scene(box.min), To_Scene(box.max)};
    }

    Vector2 toScreen (Position at) {
        Vector2 p = GetWorldToScreenEx(To_Scene(at), camera, (int)bounds.width, (int)bounds.height);
        return {bounds.x + p.x, bounds.y + p.y};
    }

    // a part's label pill before the overlap pass: just above or below the part, tied to its centre.
    // the parts that hang underneath are labelled below them, the rest above
    Callout placeCallout (const Placed_Part& placed, const Theme& theme) {
        const Gun_Part& part = *placed.part;
        Position centre = placed.at, edge = placed.at;
        centre.x += part.fit_length / 2;
        centre.y += part.fit_height / 2;
        edge.x = centre.x;
        bool below = MOUNTS[part.type].link >= LINK_BOTTOM0 && MOUNTS[part.type].link < LINK_COUNT;
        if (!below) edge.y += part.fit_height;

        Callout callout;
        callout.anchor = toScreen(centre);
        callout.side = below ? 1.0f : -1.0f;
        Vector2 off = toScreen(edge);
        float width = theme.measureSmall(PART_TYPE_NAMES[part.type]) + 14, height = CALLOUT_ROW - 4;
        float y = below ? off.y + 12 : off.y - 12 - height;
        callout.rect = {off.x - width / 2, y, width, height};

        Vector3 to_part = Vector3Subtract(To_Scene(centre), camera.position);
        bool ahead = Vector3DotProduct(to_part, Vector3Subtract(camera.target, camera.position)) > 0;
        callout.shown = ahead && CheckCollisionPointRec(callout.anchor, bounds);
        return callout;
    }

    // the receiver's label moves towards the stock until it is clear of the optic, and points at the rear of the receiver
    void clearOptic (Callout& label, const Placed_Part& receiver, const Placed_Part& optic) {
        Bounds box = Layout::bounds(optic);
        float left = 1e9f, right = -1e9f;
        for (int n = 0; n < 8; n++) {
            float x = toScreen({n & 1 ? box.max.x : box.min.x, n & 2 ? box.max.y : box.min.y, n & 4 ? box.max.z : box.min.z}).x;
            left = fminf(left, x);
            right = fmaxf(right, x);
        }
        Position rear = receiver.at, front = receiver.at;
        rear.y = front.y = receiver.at.y + receiver.part->fit_height / 2;
        rear.x += receiver.part->fit_length * 0.12f;
        front.x += receiver.part->fit_length;
        label.anchor = toScreen(rear);

        float on_left = left - OPTIC_CLEAR - label.rect.width, on_right = right + OPTIC_CLEAR;
        bool go_right = toScreen(front).x <= label.anchor.x;
        if (go_right && on_right + label.rect.width > bounds.x + bounds.width - CALLOUT_EDGE) go_right = false;
        else if (!go_right && on_left < bounds.x + CALLOUT_EDGE) go_right = true;
        label.rect.x = go_right ? fmaxf(on_right, label.anchor.x - label.rect.width / 2)
                                : fminf(on_left, label.anchor.x - label.rect.width / 2);
    }

    // the trigger is tiny and sits between the magazine and the grip, so its label hangs a row below theirs,
    // and theirs step aside to let its leader through
    static void dropTrigger (Callout& trigger, Callout& other) {
        float line = trigger.anchor.x, room = 7;
        if (other.rect.x < line + room && other.rect.x + other.rect.width > line - room) {
            other.rect.x = other.anchor.x < line ? line - room - other.rect.width : line + room;
        }
        float reach = fminf(trigger.rect.x + trigger.rect.width, other.rect.x + other.rect.width) - fmaxf(trigger.rect.x, other.rect.x);
        if (reach > -TRIGGER_DROP) trigger.rect.y = fmaxf(trigger.rect.y, other.rect.y + other.rect.height + TRIGGER_DROP);
    }

    Rectangle labelToggle (const Theme& theme) const {
        return {bounds.x + 10, bounds.y + 10, ceilf(theme.measureSmall("Labels")) + 32, 22};
    }

    // inside the viewport and off the labels switch
    void keepInside (Rectangle& rect, const Theme& theme) const {
        rect.x = Clamp(rect.x, bounds.x + CALLOUT_EDGE, bounds.x + bounds.width - CALLOUT_EDGE - rect.width);
        rect.y = Clamp(rect.y, bounds.y + CALLOUT_EDGE, bounds.y + bounds.height - CALLOUT_EDGE - rect.height);
        Rectangle corner = labelToggle(theme);
        if (CheckCollisionRecs(rect, corner)) rect.y = corner.y + corner.height + 4;
    }

    // every label, then a few passes pushing overlapping ones apart, away from their parts
    vector<Callout> layoutCallouts (const vector<Placed_Part>& placed, const Theme& theme) {
        vector<Callout> callouts;
        int at[PART_TYPE_COUNT];
        for (int& index : at) index = -1;
        for (const Placed_Part& part : placed) {
            at[part.part->type] = (int)callouts.size();
            callouts.push_back(placeCallout(part, theme));
        }
        if (at[RECEIVER] >= 0 && at[OPTIC] >= 0) clearOptic(callouts[at[RECEIVER]], placed[at[RECEIVER]], placed[at[OPTIC]]);
        if (at[TRIGGER] >= 0 && at[MAGAZINE] >= 0) dropTrigger(callouts[at[TRIGGER]], callouts[at[MAGAZINE]]);
        if (at[TRIGGER] >= 0 && at[GRIP] >= 0)     dropTrigger(callouts[at[TRIGGER]], callouts[at[GRIP]]);

        const float pad = 3;
        for (int pass = 0; pass < 8; pass++) {
            bool moved = false;
            for (size_t i = 0; i < callouts.size(); i++) {
                for (size_t j = i + 1; j < callouts.size(); j++) {
                    if (!callouts[i].shown || !callouts[j].shown) continue;
                    Rectangle& a = callouts[i].rect;
                    Rectangle& b = callouts[j].rect;
                    float overlap_x = fminf(a.x + a.width, b.x + b.width) - fmaxf(a.x, b.x) + pad;
                    float overlap_y = fminf(a.y + a.height, b.y + b.height) - fmaxf(a.y, b.y) + pad;
                    if (overlap_x <= 0 || overlap_y <= 0) continue;
                    if (callouts[i].side == callouts[j].side) {
                        b.y += callouts[j].side * overlap_y;            // stack the later one further out
                        float shift = fminf(overlap_x, 6.0f) / 2;       // and ease them apart sideways a little
                        if (a.x <= b.x) { a.x -= shift; b.x += shift; } else { a.x += shift; b.x -= shift; }
                    }
                    else {
                        a.y += callouts[i].side * overlap_y / 2;
                        b.y += callouts[j].side * overlap_y / 2;
                    }
                    moved = true;
                }
            }
            if (!moved) break;
        }

        ////// labels pulled back in from an edge may land on each other, restack those towards the middle
        for (size_t i = 0; i < callouts.size(); i++) {
            Rectangle& rect = callouts[i].rect;
            keepInside(rect, theme);
            float inward = rect.y < bounds.y + bounds.height / 2 ? 1.0f : -1.0f;
            for (size_t tries = 0, j = 0; j < i && tries < 40; j++) {
                const Rectangle& other = callouts[j].rect;
                if (!callouts[j].shown || !CheckCollisionRecs(rect, other)) continue;
                rect.y = inward > 0 ? other.y + other.height + pad : other.y - rect.height - pad;
                tries++;
                j = (size_t)-1;     // a new place, check it against all of them again
            }
        }
        return callouts;
    }

    // the slot under the mouse, callouts first, then the nearest part the mouse ray hits. -1 for none
    int pick (WeaponTree& tree, Vector2 mouse, const Theme& theme) {
        vector<Placed_Part> placed = Layout::placeAll(tree, gap);
        vector<Callout> callouts = layoutCallouts(placed, theme);
        for (size_t i = 0; labels && i < placed.size(); i++) {
            if (callouts[i].shown && CheckCollisionPointRec(mouse, callouts[i].rect)) return placed[i].part->type;
        }

        Ray ray = GetScreenToWorldRayEx({mouse.x - bounds.x, mouse.y - bounds.y}, camera, (int)bounds.width, (int)bounds.height);
        int nearest = -1;
        float nearest_distance = 0;
        for (const Placed_Part& part : placed) {
            RayCollision hit = GetRayCollisionBox(ray, sceneBox(part));
            if (hit.hit && (nearest < 0 || hit.distance < nearest_distance)) {
                nearest = part.part->type;
                nearest_distance = hit.distance;
            }
        }
        return nearest;
    }

    // mouse over the viewport: left drag orbits, middle drag pans, wheel zooms. returns the slot that was clicked, -1 for none
    int update (WeaponTree& tree, bool exploded, const Theme& theme) {
        Vector2 mouse = GetMousePosition();
        Vector2 moved = GetMouseDelta();
        bool inside = CheckCollisionPointRec(mouse, bounds);

        if (inside) zoom(GetMouseWheelMove());
        if (inside && IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) pan(moved.x, moved.y);
        bool on_toggle = CheckCollisionPointRec(mouse, labelToggle(theme));
        if (on_toggle && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) labels = !labels;
        else if (inside && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            orbiting = true;
            pressed_at = mouse;
        }

        int clicked = -1;
        if (orbiting && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) orbit(moved.x, moved.y);
        else if (orbiting) {
            orbiting = false;
            if (Vector2Distance(mouse, pressed_at) <= CLICK_SLOP) clicked = pick(tree, mouse, theme);
        }
        glide(exploded);
        return clicked;
    }

    ////// drawing

    // fine grid, every fourth line a touch brighter, fading out with distance from the middle
    void drawFloor (const Theme& theme) {
        float reach = GRID_LINES * GRID_STEP;
        const int pieces = 12;
        auto line = [&](Vector3 from, Vector3 to, float strength) {
            for (int k = 0; k < pieces; k++) {
                Vector3 a = Vector3Lerp(from, to, (float)k / pieces), b = Vector3Lerp(from, to, (float)(k + 1) / pieces);
                Vector3 mid = Vector3Lerp(a, b, 0.5f);
                float d = sqrtf((mid.x - VIEW_CENTRE.x) * (mid.x - VIEW_CENTRE.x) + mid.z * mid.z) / reach;
                float fade = Clamp(1 - d, 0, 1);
                DrawLine3D(a, b, Fade(theme.grid, strength * fade * fade));
            }
        };
        for (int i = -GRID_LINES; i <= GRID_LINES; i++) {
            float along = i * GRID_STEP, strength = i % 4 == 0 ? 0.75f : 0.40f;
            line({VIEW_CENTRE.x + along, GRID_DROP, -reach}, {VIEW_CENTRE.x + along, GRID_DROP, reach}, strength);
            line({VIEW_CENTRE.x - reach, GRID_DROP, along}, {VIEW_CENTRE.x + reach, GRID_DROP, along}, strength);
        }
    }

    // dark studio sweep with a soft slate glow behind the gun
    void drawBackdrop (const Theme& theme) {
        int w = target.texture.width, h = target.texture.height;
        DrawRectangleGradientV(0, 0, w, h, theme.backdrop_top, theme.backdrop_bottom);
        Color glow = theme.backdrop_glow, clear = theme.backdrop_glow;
        clear.a = 0;
        DrawCircleGradient(w / 2, (int)(h * 0.45f), fmaxf((float)w, (float)h) * 0.62f, glow, clear);
    }

    // the selection: short accent brackets at the eight corners of the part's box, not a full cage
    static void drawCorners (BoundingBox box, Color color) {
        Vector3 size = Vector3Subtract(box.max, box.min);
        float arm[3] = {size.x * 0.22f, size.y * 0.22f, size.z * 0.22f};
        float thick = 0.006f;
        for (int n = 0; n < 8; n++) {
            Vector3 c = {n & 1 ? box.max.x : box.min.x, n & 2 ? box.max.y : box.min.y, n & 4 ? box.max.z : box.min.z};
            float sx = n & 1 ? -1.0f : 1.0f, sy = n & 2 ? -1.0f : 1.0f, sz = n & 4 ? -1.0f : 1.0f;
            DrawCube({c.x + sx * arm[0] / 2, c.y, c.z}, arm[0], thick, thick, color);
            DrawCube({c.x, c.y + sy * arm[1] / 2, c.z}, thick, arm[1], thick, color);
            DrawCube({c.x, c.y, c.z + sz * arm[2] / 2}, thick, thick, arm[2], color);
        }
    }

    // lights follow the camera, so the studio look holds from every angle
    void aimLights () {
        Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
        Vector3 up = Vector3CrossProduct(right, forward);
        Vector3 key = Vector3Normalize(Vector3Add(Vector3Add(Vector3Scale(forward, -0.55f), Vector3Scale(up, 0.80f)), Vector3Scale(right, -0.50f)));
        Vector3 rim = Vector3Normalize(Vector3Add(Vector3Add(Vector3Scale(forward, 0.85f), Vector3Scale(up, 0.35f)), Vector3Scale(right, 0.45f)));
        SetShaderValue(material.shader, view_loc, &camera.position, SHADER_UNIFORM_VEC3);
        SetShaderValue(material.shader, key_loc, &key, SHADER_UNIFORM_VEC3);
        SetShaderValue(material.shader, rim_loc, &rim, SHADER_UNIFORM_VEC3);
    }

    void draw (WeaponTree& tree, int selected, int revision, const Theme& theme) {
        if (revision != built_revision) {
            rebuild(tree);
            built_revision = revision;
        }
        vector<Placed_Part> placed = Layout::placeAll(tree, gap);
        aimLights();

        BeginTextureMode(target);
        ClearBackground(theme.backdrop_bottom);   // clears the depth buffer too
        drawBackdrop(theme);
        BeginMode3D(camera);
        drawFloor(theme);
        for (const Placed_Part& part : placed) {
            Vector3 at = To_Scene(part.at);
            DrawMesh(meshes[part.part->type], material, MatrixTranslate(at.x, at.y, at.z));
        }
        for (const Placed_Part& part : placed) {
            if (part.part->type == selected) drawCorners(sceneBox(part), theme.accent);
        }
        EndMode3D();
        EndTextureMode();
        DrawTexturePro(target.texture, {0, 0, (float)target.texture.width, -(float)target.texture.height}, bounds, {0, 0}, 0, WHITE);

        BeginScissorMode((int)bounds.x, (int)bounds.y, (int)bounds.width, (int)bounds.height);
        if (labels) drawCallouts(placed, selected, theme);
        drawLabelToggle(theme);
        EndScissorMode();
    }

    ////// callouts after the 3D pass: a leader from the pill to a dot on the part, then the pills over the leaders
    void drawCallouts (const vector<Placed_Part>& placed, int selected, const Theme& theme) {
        vector<Callout> callouts = layoutCallouts(placed, theme);
        for (size_t i = 0; i < placed.size(); i++) {
            const Callout& c = callouts[i];
            if (!c.shown) continue;
            bool chosen = placed[i].part->type == selected;
            Color line = chosen ? theme.accent : Fade(theme.muted, 0.7f);
            Vector2 foot = {c.rect.x + c.rect.width / 2, c.rect.y > c.anchor.y ? c.rect.y : c.rect.y + c.rect.height};
            DrawLineEx(foot, c.anchor, 1.0f, Fade(line, 0.8f));
            DrawCircleV(c.anchor, 2.5f, line);
        }
        for (size_t i = 0; i < placed.size(); i++) {
            const Callout& c = callouts[i];
            if (!c.shown) continue;
            bool chosen = placed[i].part->type == selected;
            DrawRectangleRounded(c.rect, 1.0f, 8, Fade(theme.panel, 0.90f));
            DrawRectangleRoundedLinesEx(c.rect, 1.0f, 8, 1.0f, chosen ? theme.accent : Fade(theme.border, 0.9f));
            theme.writeSmall(PART_TYPE_NAMES[placed[i].part->type], c.rect.x + 7, theme.middle(c.rect, true), chosen ? theme.accent : theme.text);
        }
    }

    void drawLabelToggle (const Theme& theme) const {
        Rectangle pill = labelToggle(theme);
        bool over = Theme::hot(pill);
        DrawRectangleRounded(pill, 1.0f, 8, Fade(over ? theme.control : theme.panel, 0.85f));
        DrawRectangleRoundedLinesEx(pill, 1.0f, 8, 1.0f, over ? theme.muted : theme.border);
        Vector2 dot = {pill.x + 13, pill.y + pill.height / 2};
        if (labels) DrawCircleV(dot, 3.5f, theme.accent);
        else        DrawRing(dot, 2.5f, 3.5f, 0, 360, 16, theme.muted);
        theme.writeSmall("Labels", pill.x + 22, theme.middle(pill, true), labels ? theme.text : theme.muted);
    }
};
