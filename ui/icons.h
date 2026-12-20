#pragma once
#include "raylib.h"
#include <initializer_list>
using namespace std;

const float GLYPH_BOX    = 16;       // every icon is laid out in a square of this size, then scaled
const float GLYPH_STROKE = 1.4f;     // line width, the same at every scale

// not ICON_*, raygui owns those names
enum Glyph {
    GLYPH_NONE, GLYPH_DICE, GLYPH_LAYERS, GLYPH_RESET, GLYPH_GRID, GLYPH_UNDO, GLYPH_REDO,
    GLYPH_TRASH, GLYPH_BOOKMARK, GLYPH_FLOPPY, GLYPH_EXPORT, GLYPH_TRAY
};

// line icons out of raylib shapes, no files. x and y are the top left corner of the icon
struct Icons {
    float x;
    float y;
    float scale;
    Color color;

    Vector2 at (Vector2 p) const { return {x + p.x * scale, y + p.y * scale}; }

    void path (initializer_list<Vector2> points, bool closed = false) const {
        const Vector2* p = points.begin();
        int count = (int)points.size();
        for (int i = 0; i + 1 < count; i++) DrawLineEx(at(p[i]), at(p[i + 1]), GLYPH_STROKE, color);
        if (closed) DrawLineEx(at(p[count - 1]), at(p[0]), GLYPH_STROKE, color);
        if (color.a < 255) return;      // see through, a joint on top of two lines would show
        for (int i = 0; i < count; i++) DrawCircleV(at(p[i]), GLYPH_STROKE / 2, color);
    }

    // degrees, clockwise from the right
    void arc (Vector2 centre, float radius, float from, float to) const {
        float r = radius * scale;
        DrawRing(at(centre), r - GLYPH_STROKE / 2, r + GLYPH_STROKE / 2, from, to, 28, color);
    }

    void square (float left, float top, float size, float roundness) const {
        Vector2 corner = at({left, top});
        DrawRectangleRoundedLinesEx({corner.x, corner.y, size * scale, size * scale}, roundness, 5, GLYPH_STROKE, color);
    }

    void dot (float px, float py) const { DrawCircleV(at({px, py}), 1.45f * scale, color); }

    static void draw (Glyph glyph, float left, float top, Color color, float size = GLYPH_BOX) {
        Icons pen = {left, top, size / GLYPH_BOX, color};
        switch (glyph) {
        case GLYPH_NONE:
            break;
        case GLYPH_DICE:
            pen.square(2.5f, 2.5f, 11, 0.4f);
            pen.dot(5.5f, 5.5f);
            pen.dot(8, 8);
            pen.dot(10.5f, 10.5f);
            break;
        case GLYPH_LAYERS:
            pen.path({{8, 1.8f}, {14, 5}, {8, 8.2f}, {2, 5}}, true);
            pen.path({{2, 8.2f}, {8, 11.4f}, {14, 8.2f}});
            pen.path({{2, 11.2f}, {8, 14.4f}, {14, 11.2f}});
            break;
        case GLYPH_RESET:
            pen.arc({8, 8}, 5.8f, 225, 535);
            pen.path({{3.9f, 3.9f}, {2.2f, 5.6f}});
            pen.path({{2.2f, 2}, {2.2f, 5.6f}, {5.8f, 5.6f}});
            break;
        case GLYPH_GRID:
            for (float gx : {2.5f, 9.3f}) {
                for (float gy : {2.5f, 9.3f}) pen.square(gx, gy, 4.2f, 0.3f);
            }
            break;
        case GLYPH_UNDO:
            pen.path({{5.8f, 2.8f}, {2.5f, 6.1f}, {5.8f, 9.4f}});
            pen.path({{2.5f, 6.1f}, {9.8f, 6.1f}});
            pen.arc({9.8f, 9.7f}, 3.6f, -90, 90);
            pen.path({{9.8f, 13.3f}, {7, 13.3f}});
            break;
        case GLYPH_REDO:
            pen.path({{10.2f, 2.8f}, {13.5f, 6.1f}, {10.2f, 9.4f}});
            pen.path({{13.5f, 6.1f}, {6.2f, 6.1f}});
            pen.arc({6.2f, 9.7f}, 3.6f, 90, 270);
            pen.path({{6.2f, 13.3f}, {9, 13.3f}});
            break;
        case GLYPH_TRASH:
            pen.path({{2.5f, 4.4f}, {13.5f, 4.4f}});
            pen.path({{6, 4.4f}, {6, 2.3f}, {10, 2.3f}, {10, 4.4f}});
            pen.path({{3.9f, 4.4f}, {4.6f, 13.7f}, {11.4f, 13.7f}, {12.1f, 4.4f}});
            pen.path({{6.7f, 7.2f}, {6.7f, 11}});
            pen.path({{9.3f, 7.2f}, {9.3f, 11}});
            break;
        case GLYPH_BOOKMARK:
            pen.path({{4, 2.3f}, {12, 2.3f}, {12, 13.7f}, {8, 10.6f}, {4, 13.7f}}, true);
            break;
        case GLYPH_FLOPPY:
            pen.path({{2.5f, 2.5f}, {10.7f, 2.5f}, {13.5f, 5.3f}, {13.5f, 13.5f}, {2.5f, 13.5f}}, true);
            pen.path({{5, 2.5f}, {5, 5.8f}, {9.8f, 5.8f}, {9.8f, 2.5f}});
            pen.path({{5, 13.5f}, {5, 9}, {11, 9}, {11, 13.5f}});
            break;
        case GLYPH_EXPORT:
            pen.path({{8, 2}, {8, 10}});
            pen.path({{4.8f, 6.9f}, {8, 10.1f}, {11.2f, 6.9f}});
            pen.path({{2.5f, 10.6f}, {2.5f, 13.7f}, {13.5f, 13.7f}, {13.5f, 10.6f}});
            break;
        case GLYPH_TRAY:
            pen.path({{2, 8.6f}, {4.3f, 3.4f}, {11.7f, 3.4f}, {14, 8.6f}, {14, 12.8f}, {2, 12.8f}}, true);
            pen.path({{2, 8.6f}, {5.4f, 8.6f}, {6.4f, 10.4f}, {9.6f, 10.4f}, {10.6f, 8.6f}, {14, 8.6f}});
            break;
        }
    }
};
