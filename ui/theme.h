#pragma once
#include "raylib.h"
#include "raygui.h"

#ifdef __APPLE__
const char* FONT_FILE = "/System/Library/Fonts/Supplemental/Arial.ttf";
#else
const char* FONT_FILE = "C:/Windows/Fonts/segoeui.ttf";    // the built-in font is used where this one is missing
#endif
const int   FONT_SIZE = 16;

// the one look of the app, used by the custom drawing and pushed into raygui
struct Theme {
    Color background = { 18,  20,  24, 255};
    Color sky        = { 38,  43,  52, 255};   // top of the viewport backdrop
    Color floor      = { 13,  14,  17, 255};   // bottom of the viewport backdrop
    Color grid       = { 52,  58,  68, 255};
    Color panel      = { 30,  33,  39, 255};
    Color control    = { 44,  48,  56, 255};
    Color focused    = { 60,  66,  78, 255};
    Color pressed    = { 74, 100, 142, 255};
    Color border     = { 78,  84,  96, 255};
    Color text       = {226, 228, 232, 255};
    Color muted      = {136, 142, 152, 255};
    Color accent     = {240, 170,  60, 255};
    Color bad        = {240,  96,  84, 255};
    Font font = {};
    bool own_font = false;

    void open () {
        own_font = FileExists(FONT_FILE);
        font = own_font ? LoadFontEx(FONT_FILE, FONT_SIZE, NULL, 0) : GetFontDefault();
        if (own_font) SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);

        GuiSetFont(font);
        GuiSetStyle(DEFAULT, TEXT_SIZE, font.baseSize);
        GuiSetStyle(DEFAULT, BACKGROUND_COLOR, ColorToInt(panel));
        GuiSetStyle(DEFAULT, LINE_COLOR, ColorToInt(border));
        GuiSetStyle(LISTVIEW, TEXT_ALIGNMENT, TEXT_ALIGN_LEFT);
        GuiSetStyle(LISTVIEW, LIST_ITEMS_HEIGHT, 24);

        GuiSetStyle(DEFAULT, BORDER_COLOR_NORMAL, ColorToInt(border));
        GuiSetStyle(DEFAULT, BASE_COLOR_NORMAL, ColorToInt(control));
        GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, ColorToInt(text));

        GuiSetStyle(DEFAULT, BORDER_COLOR_FOCUSED, ColorToInt(accent));
        GuiSetStyle(DEFAULT, BASE_COLOR_FOCUSED, ColorToInt(focused));
        GuiSetStyle(DEFAULT, TEXT_COLOR_FOCUSED, ColorToInt(text));

        GuiSetStyle(DEFAULT, BORDER_COLOR_PRESSED, ColorToInt(accent));
        GuiSetStyle(DEFAULT, BASE_COLOR_PRESSED, ColorToInt(pressed));
        GuiSetStyle(DEFAULT, TEXT_COLOR_PRESSED, ColorToInt(text));

        GuiSetStyle(DEFAULT, BORDER_COLOR_DISABLED, ColorToInt(control));
        GuiSetStyle(DEFAULT, BASE_COLOR_DISABLED, ColorToInt(panel));
        GuiSetStyle(DEFAULT, TEXT_COLOR_DISABLED, ColorToInt(muted));
    }

    void close () {
        if (own_font) UnloadFont(font);
    }

    void write (const char* text, float x, float y, Color color) const {
        DrawTextEx(font, text, {x, y}, (float)font.baseSize, 1, color);
    }

    float measure (const char* text) const {
        return MeasureTextEx(font, text, (float)font.baseSize, 1).x;
    }
};
