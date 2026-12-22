#pragma once
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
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
const float TRAVEL_EASE   = 7;      // the same while a reset or a preset is moving it, a calmer move
const float TRAVEL_TIME   = 1;      // seconds until such a move has settled
const float TURN_SPEED    = 0.35f;  // turntable, radians per second
const float EXPLODE_TIME  = 0.25f;  // seconds the parts take to fly apart or back
const float HOVER_EASE    = 14;     // how fast a part lights up under the mouse
const float LONGEST_FRAME = 0.05f;  // a stalled frame counts as this long, so nothing jumps
const float CLICK_SLOP    = 4;      // pixels the mouse may travel and still count as a click
const int   CLICK_EMPTY   = -2;     // update returns this for a click that hit no part
const float CALLOUT_ROW   = 22;
const float CALLOUT_EDGE  = 8;      // labels stay this far inside the viewport
const float OPTIC_CLEAR   = 14;     // between the receiver's label and the optic
const float TRIGGER_DROP  = 12;     // extra room under the trigger's label neighbours
const int   SUPERSAMPLE   = 2;      // the viewport is rendered at twice its size and scaled down, for smooth edges
const float GRID_DROP     = -1.3f;  // the floor grid, below the longest magazine even when exploded
const int   GRID_LINES    = 14;
const float GRID_STEP     = 0.5f;
const float SHADOW_LIFT   = 0.005f; // the shadow floats this far over the grid
const float SHEEN_LIFT    = 0.002f; // the sheen lies between the two
const float SHEEN         = 0.34f;  // how strongly the floor mirrors the studio, at its brightest
const Vector3 VIEW_CENTRE = {1.6f, 0.1f, 0};   // the middle of a full rifle

// studio showroom lighting in the fragment shader, worked out in linear light:
// a warm key from above the camera's left shoulder and a cool rim from behind light the matte side of a finish,
// a procedural studio (charcoal horizon, slate dome, warm floor, three softbox strips) is mirrored by the glossy side.
// the studio hangs on the camera, so its strips frame the gun from every angle. roughness blurs it, Fresnel and
// the metal tint weigh it, and an ACES curve rolls the highlights off before the way back to sRGB.
// the grain is read from the part's own coordinates, so it stays on the part when the part moves:
// brushed along the bore on metal, stipple on polymer
const char* LIT_VERTEX =
    "#version 330\n"
    "in vec3 vertexPosition;\n"
    "in vec3 vertexNormal;\n"
    "in vec4 vertexColor;\n"
    "uniform mat4 mvp;\n"
    "uniform mat4 matModel;\n"
    "uniform mat4 matNormal;\n"
    "out vec3 fragPosition;\n"
    "out vec3 fragLocal;\n"
    "out vec3 fragNormal;\n"
    "out vec4 fragColor;\n"
    "void main() {\n"
    "    fragPosition = vec3(matModel * vec4(vertexPosition, 1.0));\n"
    "    fragLocal = vertexPosition;\n"
    "    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));\n"
    "    fragColor = vertexColor;\n"
    "    gl_Position = mvp * vec4(vertexPosition, 1.0);\n"
    "}\n";

const char* LIT_FRAGMENT =
    "#version 330\n"
    "in vec3 fragPosition;\n"
    "in vec3 fragLocal;\n"
    "in vec3 fragNormal;\n"
    "in vec4 fragColor;\n"
    "uniform vec4 colDiffuse;\n"
    "uniform mat4 matView;\n"      // raylib fills this one in for every mesh
    "uniform vec3 viewPos;\n"
    "uniform vec3 keyDir;\n"
    "uniform vec3 rimDir;\n"
    "uniform float uRoughness;\n"
    "uniform float uMetallic;\n"
    "uniform float uGrain;\n"
    "uniform float uHover;\n"
    "out vec4 finalColor;\n"
    "float hash(vec3 p) {\n"
    "    p = fract(p * vec3(0.1031, 0.1030, 0.0973));\n"
    "    p += dot(p, p.yzx + 33.33);\n"
    "    return fract((p.x + p.y) * p.z);\n"
    "}\n"
    "float noise(vec3 p) {\n"
    "    vec3 i = floor(p), f = fract(p);\n"
    "    f = f * f * (3.0 - 2.0 * f);\n"
    "    vec4 low  = vec4(hash(i), hash(i + vec3(1,0,0)), hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)));\n"
    "    vec4 high = vec4(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)));\n"
    "    vec4 z = mix(low, high, f.z);\n"
    "    vec2 y = mix(z.xy, z.zw, f.y);\n"
    "    return mix(y.x, y.y, f.x);\n"
    "}\n"
    // one softbox: a rectangle facing the gun from direction c, long side along u. blur softens it and spreads its light thinner
    "float softbox(vec3 R, vec3 c, vec3 u, vec2 size, float blur) {\n"
    "    c = normalize(c);\n"
    "    u = normalize(u - c * dot(u, c));\n"
    "    float ahead = dot(R, c);\n"
    "    vec2 at = abs(vec2(dot(R, u), dot(R, cross(c, u)))) / max(ahead, 0.05);\n"
    "    vec2 lit = smoothstep(vec2(-blur), vec2(blur), size - at);\n"
    "    float falloff = 1.0 - 0.65 * smoothstep(0.0, size.x, at.x);\n"      // hottest in the middle, so a flat face shows a gradient
    "    return lit.x * lit.y * falloff * smoothstep(0.0, 0.3, ahead) * size.y / (size.y + 0.5 * blur);\n"
    "}\n"
    // the studio in view space: x right, y up, z towards the camera
    "vec3 sampleStudioEnv(vec3 R, float roughness) {\n"
    "    float blur = mix(0.015, 0.75, roughness * roughness);\n"
    "    vec3 env = mix(vec3(0.20, 0.22, 0.25), vec3(0.60, 0.72, 0.90), smoothstep(-blur, 0.6 + blur, R.y));\n"
    "    env += vec3(0.34, 0.27, 0.20) * smoothstep(-0.5 * blur, 0.7 + blur, -R.y);\n"
    "    env += vec3(5.2, 4.9, 4.5) * softbox(R, vec3(-0.15, 0.80, 0.60), vec3(1, 0, 0), vec2(1.60, 0.11), blur);\n"
    "    env += vec3(2.3, 2.6, 3.0) * softbox(R, vec3(-0.50, 0.05, 0.85), vec3(0.25, 1, 0), vec2(1.10, 0.13), blur);\n"
    "    env += vec3(2.4, 2.9, 3.6) * softbox(R, vec3(0.35, 0.50, -0.80), vec3(1, 0, 0), vec2(1.40, 0.16), blur);\n"
    "    return env;\n"
    "}\n"
    "const float EXPOSURE = 0.95;\n"
    "vec3 aces(vec3 x) {\n"
    "    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);\n"
    "}\n"
    "void main() {\n"
    "    vec3 N = normalize(fragNormal);\n"
    "    vec3 V = normalize(viewPos - fragPosition);\n"
    "    vec3 grainAt = fragLocal * (uMetallic > 0.5 ? vec3(5.0, 110.0, 110.0) : vec3(140.0));\n"
    "    vec3 spread = fwidth(grainAt);\n"
    "    float visible = 1.0 - smoothstep(0.6, 1.6, max(spread.x, max(spread.y, spread.z)));\n"    // too small to see, fade it instead of letting it shimmer
    "    float grain = (noise(grainAt + 200.0) * 2.0 - 1.0) * uGrain * visible;\n"
    "    vec3 srgb = fragColor.rgb * colDiffuse.rgb * (1.0 + grain);\n"    // on the sRGB colour, so 5% of grain looks like 5%
    "    vec3 linearBase = pow(max(srgb, 0.0), vec3(2.2));\n"
    "    float facing = max(dot(N, V), 0.0);\n"
    "    vec3 F0 = max(mix(vec3(0.04), linearBase, uMetallic), vec3(0.04));\n"    // the floor is the oil film: black metal still shines
    "    vec3 F = F0 + (max(vec3(0.55 * (1.0 - uRoughness)), F0) - F0) * pow(1.0 - facing, 5.0);\n"    // Schlick, rough finishes keep a duller edge
    "    float cavity = mix(0.55, 1.0, smoothstep(-1.0, 0.1, N.y));\n"
    "    vec3 light = mix(vec3(0.16, 0.15, 0.145), vec3(0.40, 0.44, 0.50), 0.5 + 0.5 * N.y);\n"
    "    light += max(dot(N, keyDir), 0.0) * vec3(1.50, 1.37, 1.22);\n"
    "    light += max(dot(N, rimDir), 0.0) * vec3(0.35, 0.46, 0.64);\n"
    "    vec3 diffuse = linearBase * (1.0 - uMetallic) * (1.0 - F) * light;\n"
    "    vec3 R = mat3(matView) * reflect(-V, N);\n"
    "    float lift = mix(1.8, 1.0, smoothstep(0.0, 0.12, dot(linearBase, vec3(0.2126, 0.7152, 0.0722))));\n"     // black finishes live off their reflections, show them more
    "    vec3 specular = sampleStudioEnv(normalize(R), uRoughness) * F * lift * (1.0 + 2.0 * grain);\n"
    "    vec3 color = (diffuse + specular) * cavity;\n"
    "    color += uHover * (color * 0.45 + vec3(0.012));\n"
    "    color = aces(color * EXPOSURE);\n"
    "    finalColor = vec4(pow(color, vec3(1.0 / 2.2)), fragColor.a);\n"
    "}\n";

// what a part is made of, as the shader sees it
struct Finish {
    float roughness;
    float metallic;     // over 0.5 the grain is brushed, under it stippled
    float grain;        // how far the grain moves the brightness, 0.05 = 5%
};
const Finish SATIN_METAL = {0.48f, 0.60f, 0.055f};
const Finish OILED_STEEL = {0.26f, 0.95f, 0.030f};
const Finish GLOSS       = {0.12f, 0.55f, 0.000f};
const Finish POLYMER     = {0.78f, 0.00f, 0.060f};
const Finish FINISHES[PART_TYPE_COUNT] = {
    SATIN_METAL,    // receiver
    OILED_STEEL,    // barrel
    POLYMER,        // magazine
    OILED_STEEL,    // trigger
    POLYMER,        // grip
    POLYMER,        // stock
    OILED_STEEL,    // muzzle
    GLOSS,          // optic
    SATIN_METAL,    // handguard
    POLYMER,        // foregrip
};

// the switches in the top left corner. Labels is on every viewport, the rest on the workbench only
enum Pill { PILL_LABELS, PILL_SIDE, PILL_QUARTER, PILL_TOP, PILL_ORBIT, PILL_COUNT };
const char* PILL_NAMES[PILL_COUNT] = {"Labels", "Side", "3/4", "Top", "Orbit"};

// the mouse controls: what the hand does, and what that does to the view
struct Hint {
    const char* action;
    const char* result;
};
const Hint HINTS[] = {{"Drag:", "Orbit"}, {"Scroll:", "Zoom"}, {"Middle-drag:", "Pan"}, {"Click:", "Select"}};
const float HINT_GAP   = 16;    // between two hints, with a dot in the middle
const float HINT_SPACE = 4;     // between an action and its result
const float HINT_INSET = 12;    // from the ends of the pill around them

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
    float travel_left = 0;                              // seconds left of a reset or preset move, 0 = none
    int preset = -1;                                    // the camera pill the view still stands on, -1 after a drag
    bool turntable = false;                             // turning by itself, until the user drags
    float explode = 0, explode_from = 0, explode_to = 0;    // 0 = assembled, 1 = fully apart
    float explode_clock = EXPLODE_TIME;                 // seconds since Explode was last switched
    float gap = 0;                                      // how far the parts are apart right now, from explode
    Mesh meshes[PART_TYPE_COUNT] = {};
    bool uploaded[PART_TYPE_COUNT] = {};
    int built_revision = -1;                            // the gun revision the meshes were built from
    Vector2 pressed_at = {0, 0};
    bool orbiting = false;
    bool labels = true;                                 // the callouts, switched by the pill in the corner
    bool workbench = false;                             // the main viewport: presets, hover and the control hint
    int hovered = -1;                                   // slot under the mouse, -1 for none
    float glow[PART_TYPE_COUNT] = {};                   // how lit up every part is, follows hovered
    int view_loc = -1, key_loc = -1, rim_loc = -1;      // lighting uniforms, set every frame from the camera
    int roughness_loc = -1, metallic_loc = -1, grain_loc = -1, hover_loc = -1;     // finish uniforms, set for every part

    // a label pill, the point on the part it belongs to, and which way it was pushed off the part
    struct Callout {
        Rectangle rect;
        Vector2 anchor;
        float side;     // -1 above the part, +1 below it
        bool shown;     // false while the part is out of view
    };

    void open (bool main_view = false) {
        workbench = main_view;
        material = LoadMaterialDefault();
        material.shader = LoadShaderFromMemory(LIT_VERTEX, LIT_FRAGMENT);
        view_loc = GetShaderLocation(material.shader, "viewPos");
        key_loc  = GetShaderLocation(material.shader, "keyDir");
        rim_loc  = GetShaderLocation(material.shader, "rimDir");
        roughness_loc = GetShaderLocation(material.shader, "uRoughness");
        metallic_loc  = GetShaderLocation(material.shader, "uMetallic");
        grain_loc     = GetShaderLocation(material.shader, "uGrain");
        hover_loc     = GetShaderLocation(material.shader, "uHover");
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

    // glide to a view of the whole gun, the short way round
    void travel (float to_yaw, float to_pitch, float to_distance) {
        goal_target = VIEW_CENTRE;
        goal_yaw = to_yaw;
        goal_pitch = to_pitch;
        goal_distance = to_distance;
        yaw = goal_yaw + remainderf(yaw - goal_yaw, 2 * PI);
        travel_left = TRAVEL_TIME;
        turntable = false;
    }

    // side on, muzzle to the left
    void reset () {
        preset = -1;
        travel(3.6f, 0.3f, 6);
    }

    // the user takes over: a move that is still going stops where it is
    void takeOver () {
        if (travel_left <= 0) return;
        travel_left = 0;
        goal_yaw = yaw;
        goal_pitch = pitch;
        goal_distance = distance;
        goal_target = camera.target;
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

    // one frame of motion, frame rate independent
    void animate (bool exploded) {
        float seconds = fminf(GetFrameTime(), LONGEST_FRAME);
        if (turntable) goal_yaw += TURN_SPEED * seconds;
        float camera_blend = 1 - expf(-(travel_left > 0 ? TRAVEL_EASE : CAMERA_EASE) * seconds);
        travel_left = fmaxf(0, travel_left - seconds);
        yaw      += (goal_yaw - yaw) * camera_blend;
        pitch    += (goal_pitch - pitch) * camera_blend;
        distance += (goal_distance - distance) * camera_blend;
        camera.target = Vector3Lerp(camera.target, goal_target, camera_blend);
        aim();

        ////// explode, cubic ease out from wherever the parts are. ends exactly on 0 or 1
        float wanted = exploded ? 1.0f : 0.0f;
        if (wanted != explode_to) {
            explode_from = explode;
            explode_to = wanted;
            explode_clock = 0;
        }
        explode_clock = fminf(explode_clock + seconds, EXPLODE_TIME);
        float left = 1 - explode_clock / EXPLODE_TIME;
        explode = explode_to + (explode_from - explode_to) * left * left * left;
        gap = EXPLODE_GAP * explode;
    }

    void animateGlow () {
        float blend = 1 - expf(-HOVER_EASE * fminf(GetFrameTime(), LONGEST_FRAME));
        for (int i = 0; i < PART_TYPE_COUNT; i++) glow[i] += ((i == hovered ? 1.0f : 0.0f) - glow[i]) * blend;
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

    static bool hasDot (int pill) {
        return pill == PILL_LABELS || pill == PILL_ORBIT;   // the two that switch something on and off
    }

    static bool isPreset (int pill) {
        return pill >= PILL_SIDE && pill <= PILL_TOP;       // joined into one segmented bar
    }

    int pillCount () const {
        return workbench ? PILL_COUNT : 1;
    }

    Rectangle pillArea (int pill, const Theme& theme) const {
        float x = bounds.x + 10, width = 0;
        for (int i = 0; i <= pill; i++) {
            if (i > 0) x += width + (isPreset(i - 1) && isPreset(i) ? 0 : 6);
            width = ceilf(theme.measureSmall(PILL_NAMES[i])) + (hasDot(i) ? 32 : 20);
        }
        return {x, bounds.y + 10, width, 22};
    }

    // the pill under the mouse, -1 for none
    int pillAt (Vector2 mouse, const Theme& theme) const {
        for (int i = 0; i < pillCount(); i++) {
            if (CheckCollisionPointRec(mouse, pillArea(i, theme))) return i;
        }
        return -1;
    }

    void press (int pill) {
        if (pill == PILL_LABELS)  labels = !labels;
        if (pill == PILL_SIDE)    travel(PI, 0, 5.6f);
        if (pill == PILL_QUARTER) travel(PI - 0.75f, 0.42f, 5.6f);     // from the muzzle end
        if (pill == PILL_TOP)     travel(PI, PITCH_LIMIT, 5.6f);
        if (pill == PILL_ORBIT)   turntable = !turntable;
        if (isPreset(pill)) preset = pill;
        if (turntable)      preset = -1;        // it turns away from the preset right away
    }

    static float hintWidth (const Hint& hint, const Theme& theme) {
        return ceilf(theme.measureSmall(hint.action)) + HINT_SPACE + ceilf(theme.measureSmall(hint.result));
    }

    Rectangle hintArea (const Theme& theme) const {
        float width = 2 * HINT_INSET - HINT_GAP, height = 24;
        for (const Hint& hint : HINTS) width += hintWidth(hint, theme) + HINT_GAP;
        return {bounds.x + 10, bounds.y + bounds.height - 10 - height, width, height};
    }

    // the part count in the top right corner, as wide as its longest text so it never moves
    Rectangle countArea (const Theme& theme) const {
        float width = ceilf(theme.measureSmall(TextFormat("%d/%d parts", PART_TYPE_COUNT, PART_TYPE_COUNT))) + 20;
        return {bounds.x + bounds.width - 10 - width, bounds.y + 10, width, 22};
    }

    // inside the viewport, off the pills, the part count and the hint
    void keepInside (Rectangle& rect, const Theme& theme) const {
        rect.x = Clamp(rect.x, bounds.x + CALLOUT_EDGE, bounds.x + bounds.width - CALLOUT_EDGE - rect.width);
        rect.y = Clamp(rect.y, bounds.y + CALLOUT_EDGE, bounds.y + bounds.height - CALLOUT_EDGE - rect.height);
        Rectangle corner = pillArea(PILL_LABELS, theme), last = pillArea(pillCount() - 1, theme), hint = hintArea(theme);
        corner.width = last.x + last.width - corner.x;
        if (CheckCollisionRecs(rect, corner)) rect.y = corner.y + corner.height + 4;
        if (workbench && CheckCollisionRecs(rect, countArea(theme))) rect.y = corner.y + corner.height + 4;
        if (workbench && CheckCollisionRecs(rect, hint)) rect.y = hint.y - rect.height - 4;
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

    // mouse over the viewport: left drag orbits, middle drag pans, wheel zooms. returns the slot that was clicked,
    // CLICK_EMPTY for a click beside the gun, -1 for no click.
    // while something else owns the mouse (live is false) the motion goes on and the input is ignored
    int update (WeaponTree& tree, bool exploded, const Theme& theme, bool live = true) {
        Vector2 mouse = GetMousePosition();
        Vector2 moved = GetMouseDelta();
        bool inside = live && CheckCollisionPointRec(mouse, bounds);
        bool dragged = moved.x != 0 || moved.y != 0;
        int pill = inside ? pillAt(mouse, theme) : -1;
        bool panning = inside && IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);

        float wheel = inside ? GetMouseWheelMove() : 0;
        if (wheel != 0) {
            takeOver();
            zoom(wheel);
        }
        if (panning && dragged) {
            takeOver();
            turntable = false;
            preset = -1;
            pan(moved.x, moved.y);
        }
        if (inside && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (pill >= 0) press(pill);
            else {
                orbiting = true;
                pressed_at = mouse;
            }
        }

        bool released = false;
        if (orbiting && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            if (dragged) {
                takeOver();
                turntable = false;
                if (Vector2Distance(mouse, pressed_at) > CLICK_SLOP) preset = -1;       // a shaky click is not a drag
                orbit(moved.x, moved.y);
            }
        }
        else if (orbiting) {
            orbiting = false;
            released = Vector2Distance(mouse, pressed_at) <= CLICK_SLOP;
        }

        ////// move first, then pick, so the mouse hits what this frame draws
        animate(exploded);
        int clicked = live && released ? pick(tree, mouse, theme) : -1;
        if (live && released && clicked < 0) clicked = CLICK_EMPTY;
        bool hovering = workbench && inside && pill < 0 && !orbiting && !panning && IsCursorOnScreen();
        hovered = hovering ? pick(tree, mouse, theme) : -1;
        animateGlow();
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

    // an ellipse on the floor. shade(ring, point) sets the colour of every corner, ring runs from 0 in the middle to 1.
    // it never writes depth, so it cannot fight the grid or hide a part
    template <typename Shade>
    static void drawPool (Vector3 middle, float radius_x, float radius_z, Shade shade) {
        const int rings = 14, slices = 48;
        auto corner = [&](int ring, int slice) {
            float r = (float)ring / rings, angle = slice * 2 * PI / slices;
            Vector3 at = {middle.x + radius_x * r * cosf(angle), middle.y, middle.z - radius_z * r * sinf(angle)};
            shade(r, at);
            rlVertex3f(at.x, at.y, at.z);
        };
        rlDrawRenderBatchActive();      // what is under it goes down before the depth mask changes
        rlDisableDepthMask();
        rlBegin(RL_TRIANGLES);
        for (int ring = 0; ring < rings; ring++) {
            for (int slice = 0; slice < slices; slice++) {
                corner(ring, slice);     corner(ring + 1, slice); corner(ring + 1, slice + 1);
                corner(ring, slice);     corner(ring + 1, slice + 1); corner(ring, slice + 1);
            }
        }
        rlEnd();
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
    }

    // the floor right under the gun: a satin sheen that mirrors a softbox behind the gun and moves with the camera,
    // and over it a soft dark shadow, wider and fainter as the parts fly apart
    void drawContact (const vector<Placed_Part>& placed) const {
        if (placed.empty()) return;
        BoundingBox all = sceneBox(placed[0]);
        for (const Placed_Part& part : placed) {
            BoundingBox box = sceneBox(part);
            all.min = Vector3Min(all.min, box.min);
            all.max = Vector3Max(all.max, box.max);
        }
        Vector3 middle = Vector3Lerp(all.min, all.max, 0.5f);
        float radius_x = (all.max.x - all.min.x) * 0.5f * (1.12f + 0.10f * explode);
        float radius_z = (all.max.z - all.min.z) * 0.5f + 0.42f + 0.20f * explode;
        float darkness = 0.62f - 0.20f * explode;

        Vector3 softbox = Vector3Normalize({-sinf(yaw), 0.55f, -cosf(yaw)});
        middle.y = GRID_DROP + SHEEN_LIFT;
        drawPool(middle, radius_x * 1.30f, radius_z + 1.10f, [&](float r, Vector3 at) {
            Vector3 mirrored = Vector3Normalize(Vector3Subtract(at, camera.position));
            mirrored.y = -mirrored.y;
            float glint = powf(fmaxf(Vector3DotProduct(mirrored, softbox), 0), 10);
            float fade = (1 - r * r) * (1 - r * r);
            rlColor4f(0.46f, 0.52f, 0.62f, SHEEN * fade * (0.25f + 0.75f * glint));
        });
        middle.y = GRID_DROP + SHADOW_LIFT;
        drawPool(middle, radius_x, radius_z, [&](float r, Vector3) {
            rlColor4f(0, 0, 0, darkness * (1 - r * r) * (1 - r * r));
        });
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

    // what the next mesh is made of, and how lit up it is
    void applyFinish (PartType type) {
        const Finish& finish = FINISHES[type];
        SetShaderValue(material.shader, roughness_loc, &finish.roughness, SHADER_UNIFORM_FLOAT);
        SetShaderValue(material.shader, metallic_loc, &finish.metallic, SHADER_UNIFORM_FLOAT);
        SetShaderValue(material.shader, grain_loc, &finish.grain, SHADER_UNIFORM_FLOAT);
        SetShaderValue(material.shader, hover_loc, &glow[type], SHADER_UNIFORM_FLOAT);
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
        drawContact(placed);
        for (const Placed_Part& part : placed) {
            Vector3 at = To_Scene(part.at);
            applyFinish(part.part->type);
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
        drawPill(PILL_LABELS, theme);
        if (workbench) {
            drawPresets(theme);
            drawPill(PILL_ORBIT, theme);
            drawCount((int)placed.size(), theme);
            drawHint(theme);
        }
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
            bool chosen = placed[i].part->type == selected, over = placed[i].part->type == hovered;
            Color edge = chosen ? theme.accent : over ? Fade(theme.text, 0.65f) : Fade(theme.border, 0.9f);
            DrawRectangleRounded(c.rect, 1.0f, 8, Fade(theme.panel, 0.90f));
            DrawRectangleRoundedLinesEx(c.rect, 1.0f, 8, 1.0f, edge);
            theme.writeSmall(PART_TYPE_NAMES[placed[i].part->type], c.rect.x + 7, theme.middle(c.rect, true), chosen ? theme.accent : theme.text);
        }
    }

    // a switch with a dot that lights up while it is on
    void drawPill (int index, const Theme& theme) const {
        Rectangle pill = pillArea(index, theme);
        bool on = index == PILL_LABELS ? labels : turntable;
        DrawRectangleRounded(pill, 1.0f, 8, Fade(Theme::hot(pill) ? theme.focused : theme.panel, 0.88f));
        Vector2 centre = {pill.x + 13, pill.y + pill.height / 2};
        if (on) DrawCircleV(centre, 3.5f, theme.accent);
        else    DrawRing(centre, 2.5f, 3.5f, 0, 360, 16, theme.muted);
        theme.writeSmall(PILL_NAMES[index], pill.x + 22, theme.middle(pill, true), on ? theme.text : theme.muted);
    }

    // the camera presets as one bar, the one the view stands on lit up
    void drawPresets (const Theme& theme) const {
        Rectangle bar = pillArea(PILL_SIDE, theme), last = pillArea(PILL_TOP, theme);
        bar.width = last.x + last.width - bar.x;
        DrawRectangleRounded(bar, 1.0f, 8, Fade(theme.panel, 0.88f));
        for (int i = PILL_SIDE; i <= PILL_TOP; i++) {
            Rectangle segment = pillArea(i, theme);
            bool on = i == preset, over = Theme::hot(segment);
            Rectangle inner = {segment.x + 2, segment.y + 2, segment.width - 4, segment.height - 4};
            if (on)        DrawRectangleRounded(inner, 1.0f, 8, Fade(theme.accent, 0.22f));
            else if (over) DrawRectangleRounded(inner, 1.0f, 8, theme.focused);
            if (i > PILL_SIDE && !on && i - 1 != preset) theme.divider(segment.x, segment.y + 6, segment.height - 12);
            theme.writeSmall(PILL_NAMES[i], segment.x + 10, theme.middle(segment, true), on ? theme.accent_hover : over ? theme.text : theme.muted);
        }
    }

    void drawCount (int mounted, const Theme& theme) const {
        Rectangle area = countArea(theme);
        const char* words = TextFormat("%d/%d parts", mounted, PART_TYPE_COUNT);
        DrawRectangleRounded(area, 1.0f, 8, Fade(theme.background, 0.65f));
        theme.writeSmall(words, area.x + (area.width - theme.measureSmall(words)) / 2, theme.middle(area, true), theme.muted);
    }

    // the mouse controls on one faint pill, the actions brighter than the rest. the dots are drawn, the font is loaded with ASCII only
    void drawHint (const Theme& theme) const {
        Rectangle area = hintArea(theme);
        Color quiet = Fade(theme.muted, 0.8f), bright = ColorLerp(theme.muted, theme.text, 0.65f);
        DrawRectangleRounded(area, 1.0f, 8, Fade(theme.background, 0.55f));
        float x = area.x + HINT_INSET, y = theme.middle(area, true);
        for (const Hint& hint : HINTS) {
            if (x > area.x + HINT_INSET) DrawCircleV({x - HINT_GAP / 2, area.y + area.height / 2}, 1.5f, quiet);
            theme.writeSmall(hint.action, x, y, bright);
            theme.writeSmall(hint.result, x + ceilf(theme.measureSmall(hint.action)) + HINT_SPACE, y, quiet);
            x += hintWidth(hint, theme) + HINT_GAP;
        }
    }
};
