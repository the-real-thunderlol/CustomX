#pragma once
#include "raylib.h"
#include "raygui.h"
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
const int   LIST_ROW        = 24;

enum ButtonLook { LOOK_PLAIN, LOOK_PRIMARY, LOOK_DANGER };

// the one look of the app, used by the custom drawing and pushed into raygui.
// raygui keeps the input handling and the text of every control, the rounded chrome underneath is drawn here
struct Theme {
    ////// chrome
    Color background = { 18,  21,  27, 255};   // #12151B window, bars, wells
    Color panel      = { 26,  31,  40, 255};   // #1A1F28 cards
    Color stripe     = { 22,  26,  34, 255};   // every other list row
    Color control    = { 35,  42,  54, 255};   // #232A36 buttons
    Color focused    = { 45,  54,  69, 255};   // a button under the mouse
    Color border     = { 47,  56,  71, 255};   // #2F3847 hairlines
    Color thumb      = { 78,  90, 111, 255};   // scroll bar handle

    ////// text
    Color text       = {232, 235, 240, 255};
    Color muted      = {139, 149, 166, 255};
    Color ink        = { 24,  18,   8, 255};   // on solid amber

    ////// meaning
    Color accent       = {229, 154,  40, 255}; // #E59A28 selection, primary action, active toggles
    Color accent_hover = {243, 175,  72, 255};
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
        setColors(LISTVIEW, BORDER_COLOR_NORMAL, border, border, accent, border);
        GuiSetStyle(SCROLLBAR, BORDER_WIDTH, 0);
        GuiSetStyle(SCROLLBAR, ARROWS_VISIBLE, 0);
        setColors(SLIDER, BORDER_COLOR_NORMAL, thumb, muted, accent, border);

        GuiSetStyle(COLORPICKER, HUEBAR_WIDTH, 16);
        GuiSetStyle(COLORPICKER, HUEBAR_PADDING, 8);
        setColors(COLORPICKER, BORDER_COLOR_NORMAL, muted, text, accent, border);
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

    void card (Rectangle area) const {
        box(area, panel, border, CARD_RADIUS);
    }

    // a bar across the window, with a hairline on the edge that faces the content
    void bar (Rectangle area, bool line_below) const {
        DrawRectangleRec(area, background);
        DrawRectangleRec({area.x, line_below ? area.y + area.height - 1 : area.y, area.width, 1}, border);
    }

    void divider (float x, float y, float height) const {
        DrawRectangleRec({floorf(x), floorf(y), 1, height}, border);
    }

    // section header, small letterspaced capitals. returns its width
    float header (const char* words, float x, float y) const {
        writeIn(small, words, x, y, muted, LETTER_GAP + 1);
        return MeasureTextEx(small, words, (float)small.baseSize, LETTER_GAP + 1).x;
    }

    // a small amber tag around a word. returns its width
    float badge (const char* words, float x, float y, float height) const {
        Rectangle area = {x, y, ceilf(measureSmall(words)) + 14, height};
        box(area, accent_tint, Fade(accent, 0.55f));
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

    // the width a button needs, so no label is ever cut
    float buttonWidth (const char* words) const {
        return ceilf(measure(words)) + 2 * BUTTON_PADDING;
    }

    bool button (Rectangle area, const char* words, ButtonLook look = LOOK_PLAIN) const {
        bool over = hot(area);
        Color fill = over ? focused : control, line = border, letters = text;
        if (look == LOOK_PRIMARY) {
            fill = over ? accent_hover : accent;
            line = fill;
            letters = ink;
        }
        if (look == LOOK_DANGER) {
            fill = over ? bad_border : bad_tint;
            line = bad_border;
            letters = over ? text : bad;
        }
        if (over && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) fill = ColorBrightness(fill, -0.2f);
        box(area, fill, line);
        setColors(BUTTON, TEXT_COLOR_NORMAL, letters, letters, letters, muted);
        return GuiButton(area, words);
    }

    // amber while it is on
    void toggle (Rectangle area, const char* words, bool& on) const {
        bool over = hot(area);
        box(area, on ? accent_tint : over ? focused : control, on ? accent : border);
        Color letters = on ? accent : text;
        setColors(TOGGLE, TEXT_COLOR_NORMAL, letters, letters, letters, muted);
        GuiToggle(area, words, &on);
    }

    void textBox (Rectangle area, char* words, int size, bool& editing, const char* hint = "") const {
        box(area, background, editing ? accent : hot(area) ? muted : border);
        bool empty = words[0] == '\0' && !editing;
        if (empty) label({area.x + 8, area.y, area.width - 16, area.height}, hint, muted, true);
        BeginScissorMode((int)area.x + 4, (int)area.y, (int)area.width - 8, (int)area.height);     // raygui draws one letter too many
        if (GuiTextBox(area, words, size, editing)) editing = !editing;
        EndScissorMode();
    }
};
