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
const int   SUPERSAMPLE   = 2;      // the viewport is rendered at twice its size and scaled down, for smooth edges
const float GRID_DROP     = -1.3f;  // the floor grid, below the longest magazine even when exploded
const int   GRID_LINES    = 14;
const float GRID_STEP     = 0.5f;
const Vector3 VIEW_CENTRE = {1.6f, 0.1f, 0};   // the middle of a full rifle

// lit in the fragment shader: a warm key light, a weak fill from the other side, sky and floor ambient
const char* LIT_VERTEX =
    "#version 330\n"
    "in vec3 vertexPosition;\n"
    "in vec3 vertexNormal;\n"
    "in vec4 vertexColor;\n"
    "uniform mat4 mvp;\n"
    "uniform mat4 matNormal;\n"
    "out vec3 fragNormal;\n"
    "out vec4 fragColor;\n"
    "void main() {\n"
    "    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));\n"
    "    fragColor = vertexColor;\n"
    "    gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
    "}\n";

const char* LIT_FRAGMENT =
    "#version 330\n"
    "in vec3 fragNormal;\n"
    "in vec4 fragColor;\n"
    "uniform vec4 colDiffuse;\n"
    "out vec4 finalColor;\n"
    "void main() {\n"
    "    vec3 normal = normalize(fragNormal);\n"
    "    vec3 ambient = mix(vec3(0.30, 0.28, 0.27), vec3(0.62, 0.66, 0.74), 0.5 + 0.5 * normal.y);\n"
    "    float key = max(dot(normal, normalize(vec3(0.39, 0.78, -0.49))), 0.0);\n"
    "    float fill = max(dot(normal, normalize(vec3(-0.55, 0.15, 0.60))), 0.0);\n"
    "    vec3 light = ambient + key * vec3(1.15, 1.08, 0.98) + fill * vec3(0.20, 0.24, 0.30);\n"
    "    finalColor = vec4(fragColor.rgb * colDiffuse.rgb * light, fragColor.a);\n"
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

    void open () {
        material = LoadMaterialDefault();
        material.shader = LoadShaderFromMemory(LIT_VERTEX, LIT_FRAGMENT);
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

    // the label of a part: on the receiver, below the parts that hang underneath, above the rest
    Rectangle calloutRect (const Placed_Part& placed, const Theme& theme) {
        const Gun_Part& part = *placed.part;
        Link link = MOUNTS[part.type].link;
        Position anchor = placed.at;
        anchor.x += part.fit_length / 2;
        float drop = 0;

        if (part.type == RECEIVER) {
            anchor.y += part.fit_height / 2;
            drop = -CALLOUT_ROW / 2;
        }
        else if (link >= LINK_BOTTOM0) {
            drop = 6 + (link - LINK_BOTTOM0) * CALLOUT_ROW;     // neighbours underneath get a row each
        }
        else {
            anchor.y += part.fit_height;
            drop = part.type == MUZZLE ? -2 * CALLOUT_ROW - 4 : -CALLOUT_ROW - 4;   // the muzzle clears the barrel label
        }

        Vector2 on_screen = GetWorldToScreenEx(To_Scene(anchor), camera, (int)bounds.width, (int)bounds.height);
        float width = theme.measure(PART_TYPE_NAMES[part.type]) + 12;
        return {bounds.x + on_screen.x - width / 2, bounds.y + on_screen.y + drop, width, CALLOUT_ROW - 2};
    }

    // the slot under the mouse, callouts first, then the nearest part the mouse ray hits. -1 for none
    int pick (WeaponTree& tree, Vector2 mouse, const Theme& theme) {
        vector<Placed_Part> placed = Layout::placeAll(tree, gap);
        for (const Placed_Part& part : placed) {
            if (CheckCollisionPointRec(mouse, calloutRect(part, theme))) return part.part->type;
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
        if (inside && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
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

    void drawFloor (const Theme& theme) {
        float reach = GRID_LINES * GRID_STEP;
        for (int i = -GRID_LINES; i <= GRID_LINES; i++) {
            float along = i * GRID_STEP;
            Color line = Fade(theme.grid, 1 - fabsf(along) / reach);   // fades out towards the edge
            DrawLine3D({VIEW_CENTRE.x + along, GRID_DROP, -reach}, {VIEW_CENTRE.x + along, GRID_DROP, reach}, line);
            DrawLine3D({VIEW_CENTRE.x - reach, GRID_DROP, along}, {VIEW_CENTRE.x + reach, GRID_DROP, along}, line);
        }
    }

    void draw (WeaponTree& tree, int selected, int revision, const Theme& theme) {
        if (revision != built_revision) {
            rebuild(tree);
            built_revision = revision;
        }
        vector<Placed_Part> placed = Layout::placeAll(tree, gap);

        BeginTextureMode(target);
        ClearBackground(theme.floor);   // clears the depth buffer too
        DrawRectangleGradientV(0, 0, target.texture.width, target.texture.height, theme.sky, theme.floor);
        BeginMode3D(camera);
        drawFloor(theme);
        for (const Placed_Part& part : placed) {
            Vector3 at = To_Scene(part.at);
            DrawMesh(meshes[part.part->type], material, MatrixTranslate(at.x, at.y, at.z));
            if (part.part->type == selected) DrawBoundingBox(sceneBox(part), theme.accent);
        }
        EndMode3D();
        EndTextureMode();
        DrawTexturePro(target.texture, {0, 0, (float)target.texture.width, -(float)target.texture.height}, bounds, {0, 0}, 0, WHITE);

        ////// callouts, after the 3D pass
        BeginScissorMode((int)bounds.x, (int)bounds.y, (int)bounds.width, (int)bounds.height);
        for (const Placed_Part& part : placed) {
            Rectangle label = calloutRect(part, theme);
            DrawRectangleRounded(label, 0.4f, 4, Fade(theme.panel, 0.88f));
            if (part.part->type == selected) DrawRectangleRoundedLinesEx(label, 0.4f, 4, 1.5f, theme.accent);
            theme.write(PART_TYPE_NAMES[part.part->type], label.x + 6, label.y + 2, part.part->type == selected ? theme.accent : theme.text);
        }
        EndScissorMode();
    }
};
