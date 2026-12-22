#pragma once
#include "raylib.h"
#include "raygui.h"
#include "rlgl.h"
#include "icons.h"
#include "text_shortcuts.h"
#include <cmath>
#include <string>
using namespace std;

#ifdef __APPLE__
const char* FONT_FILE = "/System/Library/Fonts/Supplemental/Arial.ttf";
#else
const char* FONT_FILE = "C:/Windows/Fonts/segoeui.ttf";    // the built-in font is used where this one is missing
#endif
const int   FONT_SIZE       = 16;
const int   SMALL_FONT_SIZE = 14;   // section headers, readouts, callouts
const int   LETTER_GAP      = 1;    // pixels between letters, headers get one more
const float CARD_RADIUS     = 6;
const float CONTROL_RADIUS  = 4;
const float BUTTON_PADDING  = 11;   // left and right of a button label
const float GLYPH_GAP        = 6;    // between an icon and its label
const float TIP_DELAY       = 0.3f; // seconds the mouse rests on a control before its tooltip shows
const int   LIST_ROW        = 24;

enum ButtonLook { LOOK_PLAIN, LOOK_PRIMARY, LOOK_DANGER };

// the one look of the app, used by the custom drawing and pushed into raygui.
// raygui keeps the input handling and the text of every control, the rounded chrome underneath is drawn here
struct Theme {
    ////// chrome
    // depth comes from the tone: every step up from the window is a little lighter, only inputs and live states get a hairline
    Color background = { 15,  17,  22, 255};   // #0F1116 window, bars, sidebar, wells
    Color panel      = { 26,  30,  38, 255};   // #1A1E26 cards
    Color stripe     = { 20,  23,  29, 255};   // every other list row
    Color control    = { 38,  44,  55, 255};   // #262C37 buttons
    Color focused    = { 50,  58,  72, 255};   // a button under the mouse
    Color border     = { 49,  57,  71, 255};   // #313947 hairlines of inputs
    Color thumb      = { 78,  90, 111, 255};   // scroll bar handle

    ////// text
    Color text       = {232, 235, 240, 255};
    Color muted      = {139, 149, 166, 255};
    Color ink        = { 24,  18,   8, 255};   // on solid amber

    ////// meaning
    Color accent       = {229, 154,  40, 255}; // #E59A28 selection, primary action, active toggles
    Color accent_hover = {243, 175,  72, 255};
    Color accent_top   = {247, 184,  88, 255}; // the sheen of a primary button, top to bottom
    Color accent_low   = {217, 138,  28, 255};
    Color accent_tint  = { 58,  44,  26, 255}; // amber laid thinly over a card
    Color bad          = {236, 106,  98, 255};
    Color bad_border   = {102,  51,  54, 255};
    Color bad_tint     = { 46,  31,  37, 255};
    Color good         = { 98, 190, 132, 255};

    ////// studio backdrop of the viewports: charcoal top and bottom, a soft slate glow in the middle
    Color backdrop_top    = {20, 22, 26, 255};
    Color backdrop_bottom = { 9, 10, 12, 255};
    Color backdrop_glow   = {50, 56, 66, 255};
    Color grid            = {52, 58, 68, 255};

    Font font = {};
    Font small = {};
    bool own_font = false;

    ////// the tooltip asked for this frame, drawn last by drawTip
    mutable string tip;
    mutable Rectangle tip_area = {0, 0, 0, 0};
    mutable float tip_clock = 0;

    void open () {
        own_font = FileExists(FONT_FILE);
        font  = own_font ? LoadFontEx(FONT_FILE, FONT_SIZE, NULL, 0) : GetFontDefault();
        small = own_font ? LoadFontEx(FONT_FILE, SMALL_FONT_SIZE, NULL, 0) : GetFontDefault();
        if (own_font) {
            SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
            SetTextureFilter(small.texture, TEXTURE_FILTER_BILINEAR);
        }
        GuiSetFont(font);
        applyStyle();
    }

    void close () {
        if (!own_font) return;
        UnloadFont(font);
        UnloadFont(small);
    }

    ////// raygui, DEFAULT first because it spreads to every control

    static void setColors (int control, int property, Color normal, Color hover, Color pressed, Color disabled) {
        const int state = BORDER_COLOR_FOCUSED - BORDER_COLOR_NORMAL;   // properties per control state
        GuiSetStyle(control, property,             ColorToInt(normal));
        GuiSetStyle(control, property + state,     ColorToInt(hover));
        GuiSetStyle(control, property + 2 * state, ColorToInt(pressed));
        GuiSetStyle(control, property + 3 * state, ColorToInt(disabled));
    }

    void applyStyle () const {
        GuiSetStyle(DEFAULT, TEXT_SIZE, font.baseSize);
        GuiSetStyle(DEFAULT, TEXT_SPACING, LETTER_GAP);
        GuiSetStyle(DEFAULT, BACKGROUND_COLOR, ColorToInt(panel));
        GuiSetStyle(DEFAULT, LINE_COLOR, ColorToInt(border));
        setColors(DEFAULT, BORDER_COLOR_NORMAL, border, accent, accent, border);
        setColors(DEFAULT, BASE_COLOR_NORMAL, control, focused, accent_tint, panel);
        setColors(DEFAULT, TEXT_COLOR_NORMAL, text, text, accent, muted);

        // these three get their chrome from box() below
        for (int kind : {(int)BUTTON, (int)TOGGLE, (int)TEXTBOX}) {
            GuiSetStyle(kind, BORDER_WIDTH, 0);
            setColors(kind, BASE_COLOR_NORMAL, BLANK, BLANK, BLANK, BLANK);
        }
        GuiSetStyle(TEXTBOX, TEXT_PADDING, 8);
        setColors(TEXTBOX, TEXT_COLOR_NORMAL, text, text, text, muted);

        GuiSetStyle(LISTVIEW, LIST_ITEMS_HEIGHT, LIST_ROW);
        GuiSetStyle(LISTVIEW, LIST_ITEMS_SPACING, 0);
        GuiSetStyle(LISTVIEW, SCROLLBAR_WIDTH, 8);
        setColors(LISTVIEW, BORDER_COLOR_NORMAL, BLANK, BLANK, accent, BLANK);
        GuiSetStyle(SCROLLBAR, BORDER_WIDTH, 0);
        GuiSetStyle(SCROLLBAR, ARROWS_VISIBLE, 0);
        setColors(SLIDER, BORDER_COLOR_NORMAL, thumb, muted, accent, border);

        GuiSetStyle(COLORPICKER, HUEBAR_WIDTH, 16);
        GuiSetStyle(COLORPICKER, HUEBAR_PADDING, 8);
        setColors(COLORPICKER, BORDER_COLOR_NORMAL, border, muted, accent, border);
        GuiSetStyle(DROPDOWNBOX, DROPDOWN_ITEMS_SPACING, 0);
    }

    ////// text

    void writeIn (const Font& face, const char* words, float x, float y, Color color, float gap) const {
        DrawTextEx(face, words, {floorf(x), floorf(y)}, (float)face.baseSize, gap, color);
    }

    void write (const char* words, float x, float y, Color color) const {
        writeIn(font, words, x, y, color, LETTER_GAP);
    }

    void writeSmall (const char* words, float x, float y, Color color) const {
        writeIn(small, words, x, y, color, LETTER_GAP);
    }

    float measure (const char* words) const {
        return MeasureTextEx(font, words, (float)font.baseSize, LETTER_GAP).x;
    }

    float measureSmall (const char* words) const {
        return MeasureTextEx(small, words, (float)small.baseSize, LETTER_GAP).x;
    }

    // the text, or as much of it as fits the width with an ellipsis, never splitting a UTF-8 character
    string clip (const string& words, float width, bool tiny = false) const {
        auto wide = [&](const string& t) { return tiny ? measureSmall(t.c_str()) : measure(t.c_str()); };
        if (wide(words) <= width) return words;
        string kept = words;
        while (!kept.empty()) {
            while (kept.size() > 1 && ((unsigned char)kept.back() & 0xC0) == 0x80) kept.pop_back();
            kept.pop_back();
            if (wide(kept + "...") <= width) return kept + "...";
        }
        return "";
    }

    // y that centres a line of text in an area
    float middle (Rectangle area, bool tiny = false) const {
        return area.y + (area.height - (tiny ? small : font).baseSize) / 2;
    }

    void label (Rectangle area, const string& words, Color color, bool tiny = false) const {
        string shown = clip(words, area.width, tiny);
        if (tiny) writeSmall(shown.c_str(), area.x, middle(area, true), color);
        else      write(shown.c_str(), area.x, middle(area), color);
    }

    ////// containers

    // a rounded rectangle with a 1px border inside its edge
    static void box (Rectangle area, Color fill, Color line, float radius = CONTROL_RADIUS) {
        Rectangle inner = {area.x + 1, area.y + 1, area.width - 2, area.height - 2};
        if (inner.width <= 0 || inner.height <= 0) return;
        DrawRectangleRounded(area, fminf(1, 2 * radius / fminf(area.width, area.height)), 6, line);
        DrawRectangleRounded(inner, fminf(1, 2 * (radius - 1) / fminf(inner.width, inner.height)), 6, fill);
    }

    // the same without a border, for everything that is only a surface
    static void fill (Rectangle area, Color color, float radius = CONTROL_RADIUS) {
        DrawRectangleRounded(area, fminf(1, 2 * radius / fminf(area.width, area.height)), 6, color);
    }

    // a rounded rectangle that runs from one colour at the top to another at the bottom
    static void gradient (Rectangle area, Color top, Color bottom, float radius = CONTROL_RADIUS) {
        const int steps = 6, corners = 4 * (steps + 1);
        auto corner = [&](int i) {
            int quarter = (i % corners) / (steps + 1);
            float angle = (quarter + (float)((i % corners) % (steps + 1)) / steps) * PI / 2;
            bool right = quarter == 0 || quarter == 3, low = quarter < 2;
            return Vector2{(right ? area.x + area.width - radius : area.x + radius) + radius * cosf(angle),
                           (low ? area.y + area.height - radius : area.y + radius) + radius * sinf(angle)};
        };
        auto put = [&](Vector2 p) {
            Color shade = ColorLerp(top, bottom, (p.y - area.y) / area.height);
            rlColor4ub(shade.r, shade.g, shade.b, shade.a);
            rlVertex2f(p.x, p.y);
        };
        rlBegin(RL_TRIANGLES);
        for (int i = 0; i < corners; i++) {
            put({area.x + area.width / 2, area.y + area.height / 2});
            put(corner(i + 1));
            put(corner(i));
        }
        rlEnd();
    }

    void card (Rectangle area) const {
        fill(area, panel, CARD_RADIUS);
    }

    // a bar across the window, told from the content by its tone alone
    void bar (Rectangle area) const {
        DrawRectangleRec(area, background);
    }

    void divider (float x, float y, float height) const {
        DrawRectangleRec({floorf(x), floorf(y), 1, height}, border);
    }

    // section header, small letterspaced capitals. returns its width
    float header (const char* words, float x, float y) const {
        writeIn(small, words, x, y, muted, LETTER_GAP + 1);
        return headerWidth(words);
    }

    float headerWidth (const char* words) const {
        return MeasureTextEx(small, words, (float)small.baseSize, LETTER_GAP + 1).x;
    }

    // a small amber tag around a word. returns its width
    float badge (const char* words, float x, float y, float height) const {
        Rectangle area = {x, y, ceilf(measureSmall(words)) + 14, height};
        fill(area, accent_tint);
        writeSmall(words, x + 7, middle(area, true), accent);
        return area.width;
    }

    // a coloured dot and a word, ending at the right edge given
    void indicator (const string& words, float right, float y, Color color) const {
        float x = right - measureSmall(words.c_str());
        writeSmall(words.c_str(), x, y, color);
        DrawCircleV({floorf(x) - 8, y + small.baseSize / 2.0f}, 3, color);
    }

    // the dot on the status strip: red for refusals, green for success, grey when idle
    Color statusColor (bool refused, bool idle) const {
        return idle ? muted : refused ? bad : good;
    }

    ////// controls

    static bool hot (Rectangle area) {
        return !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), area);
    }

    // the width an icon and a label take up together
    float contentWidth (const char* words, Glyph glyph) const {
        bool both = glyph != GLYPH_NONE && words[0] != '\0';
        return ceilf(measure(words)) + (glyph != GLYPH_NONE ? GLYPH_BOX : 0) + (both ? GLYPH_GAP : 0);
    }

    // the width a button needs, so no label is ever cut
    float buttonWidth (const char* words, Glyph glyph = GLYPH_NONE) const {
        return contentWidth(words, glyph) + 2 * BUTTON_PADDING;
    }

    // icon and label, centred as one
    void content (Rectangle area, const char* words, Glyph glyph, Color color) const {
        float x = floorf(area.x + (area.width - contentWidth(words, glyph)) / 2);
        if (glyph != GLYPH_NONE) {
            Icons::draw(glyph, x, floorf(area.y + (area.height - GLYPH_BOX) / 2), color);
            x += GLYPH_BOX + GLYPH_GAP;
        }
        write(words, x, middle(area), color);
    }

    // raygui decides about the click, the look is all drawn here
    bool button (Rectangle area, const char* words, ButtonLook look = LOOK_PLAIN, Glyph glyph = GLYPH_NONE) const {
        bool over = hot(area), down = over && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        if (look == LOOK_PRIMARY) {
            Rectangle face = area;
            face.y += down ? 1 : over ? -1 : 0;     // lifts under the mouse, sinks under the click
            if (!down) fill({area.x, area.y + (over ? 3 : 2), area.width, area.height}, Fade(BLACK, over ? 0.45f : 0.30f));
            Color top = over ? ColorBrightness(accent_top, 0.15f) : accent_top, low = over ? accent : accent_low;
            if (down) gradient(face, accent_low, accent);
            else      gradient(face, top, low);
            if (!down) DrawRectangleRec({face.x + CONTROL_RADIUS, face.y + 1, face.width - 2 * CONTROL_RADIUS, 1}, Fade(WHITE, 0.28f));
            content(face, words, glyph, ink);
        }
        else if (look == LOOK_DANGER) {             // quiet until the mouse is on it
            if (over) box(area, down ? ColorBrightness(bad_tint, -0.2f) : bad_tint, bad_border);
            else      fill(area, Fade(control, 0.5f));
            content(area, words, glyph, over ? bad : muted);
        }
        else {
            fill(area, down ? ColorBrightness(focused, -0.25f) : over ? focused : control);
            content(area, words, glyph, text);
        }
        return GuiButton(area, "");
    }

    // amber while it is on
    void toggle (Rectangle area, const char* words, bool& on, Glyph glyph = GLYPH_NONE) const {
        if (on) box(area, accent_tint, accent);
        else    fill(area, hot(area) ? focused : control);
        content(area, words, glyph, on ? accent : text);
        GuiToggle(area, "", &on);
    }

    mutable TextShortcuts shortcuts;    // one field is edited at a time, so one is enough for all of them

    // tag is a fixed word at the left end, inside the box
    void textBox (Rectangle area, char* words, int size, bool& editing, const char* hint = "", const char* tag = "") const {
        box(area, background, editing ? accent : hot(area) ? muted : border);
        Rectangle field = area;
        if (tag[0] != '\0') {
            float width = 8 + header(tag, area.x + 9, middle(area, true));
            field.x += width;
            field.width -= width;
        }
        bool empty = words[0] == '\0' && !editing;
        if (empty) label({field.x + 8, field.y, field.width - 16, field.height}, hint, muted, true);
        BeginScissorMode((int)field.x + 4, (int)field.y, (int)field.width - 8, (int)field.height);     // raygui draws one letter too many
        if (editing) shortcuts.update(words, size, textBoxCursorIndex);
        if (GuiTextBox(field, words, size, editing)) editing = !editing;
        if (editing && shortcuts.selected == words) {
            float left = field.x + GuiGetStyle(TEXTBOX, TEXT_PADDING);
            DrawRectangleRec({left, field.y + 5, fminf((float)GetTextWidth(words), field.width), field.height - 10}, Fade(accent, 0.35f));
        }
        EndScissorMode();
        bool on_tag = hot(area) && GetMousePosition().x < field.x;
        if (on_tag && !editing && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editing = true;
    }

    ////// tooltips

    // call after the control it explains
    void explain (Rectangle area, const char* words) const {
        if (!hot(area)) return;
        tip = words;
        tip_area = area;
    }

    // once at the end of the frame, over everything. under its control, or above it near the bottom of the window
    void drawTip () const {
        tip_clock = tip.empty() || IsMouseButtonDown(MOUSE_BUTTON_LEFT) ? 0 : tip_clock + GetFrameTime();
        if (tip_clock >= TIP_DELAY) {
            float width = ceilf(measureSmall(tip.c_str())) + 16, height = 24;
            Rectangle area = {floorf(tip_area.x + (tip_area.width - width) / 2), tip_area.y + tip_area.height + 6, width, height};
            area.x = fmaxf(4, fminf(area.x, GetScreenWidth() - width - 4));
            if (area.y + height > GetScreenHeight() - 4) area.y = tip_area.y - height - 6;
            fill({area.x, area.y + 2, width, height}, Fade(BLACK, 0.4f));
            fill(area, focused);
            writeSmall(tip.c_str(), area.x + 8, middle(area, true), text);
        }
        tip.clear();
    }

    // an empty list: a faint icon over two centred lines. the icon goes first where the room is short
    void emptyState (Rectangle area, Glyph glyph, const char* title, const char* advice) const {
        const float icon = 28, line = 18;
        bool roomy = area.height >= icon + 8 + 2 * line;
        float y = floorf(area.y + (area.height - 2 * line - (roomy ? icon + 8 : 0)) / 2);
        if (roomy) {
            Icons::draw(glyph, floorf(area.x + (area.width - icon) / 2), y, thumb, icon);
            y += icon + 8;
        }
        auto centred = [&](const char* words, Color color) {
            string shown = clip(words, area.width - 8, true);
            writeSmall(shown.c_str(), area.x + (area.width - measureSmall(shown.c_str())) / 2, y, color);
            y += line;
        };
        centred(title, text);
        centred(advice, muted);
    }
};
