#pragma once
#include "raylib.h"
#include <cstring>
#include <string>
using namespace std;

// select all, copy, cut and paste for a raygui text box, which has none of them.
// call update just before GuiTextBox, on the field being edited
struct TextShortcuts {
    const char* selected = NULL;    // the field whose whole text is selected

    static bool commandDown () {
        bool down = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
#ifdef __APPLE__
        down = down || IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);     // Cmd
#endif
        return down && !IsKeyDown(KEY_RIGHT_ALT);   // AltGr arrives as Ctrl + Alt on Windows, it types letters
    }

    // puts text at the cursor: control characters dropped, cut at the field's limit but never inside a UTF-8 letter
    static void insert (char* words, int size, int& cursor, const char* text) {
        string clean;
        for (const char* c = text; *c != '\0'; c++) {
            if ((unsigned char)*c >= 32 && *c != 127) clean += *c;
        }
        size_t length = strlen(words), room = size - 1 - length;
        if (clean.size() > room) {
            while (room > 0 && (clean[room] & 0xC0) == 0x80) room--;
            clean.resize(room);
        }
        memmove(words + cursor + clean.size(), words + cursor, length - cursor + 1);
        memcpy(words + cursor, clean.data(), clean.size());
        cursor += (int)clean.size();
    }

    void update (char* words, int size, int& cursor) {
        int length = (int)strlen(words);
        if (cursor > length) cursor = length;
        bool command = commandDown(), all = selected == words;

        if (command && IsKeyPressed(KEY_A) && length > 0) {
            selected = words;
            cursor = length;
            return;
        }

        bool cut = command && IsKeyPressed(KEY_X), paste = command && IsKeyPressed(KEY_V);
        if (all && (cut || (command && IsKeyPressed(KEY_C)))) SetClipboardText(words);
        const char* added = paste ? GetClipboardText() : NULL;

        if (all) {
            int typed = command ? 0 : GetCharPressed(), bytes = 0;
            const char* encoded = CodepointToUTF8(typed, &bytes);       // sets bytes, so it goes first
            string letter(encoded, typed >= 32 ? bytes : 0);
            bool replace = cut || (added != NULL && added[0] != '\0') || !letter.empty();
            if (replace || IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_DELETE)) {
                words[0] = '\0';
                cursor = 0;
                selected = NULL;
                insert(words, size, cursor, letter.c_str());
            }
            for (int key : {KEY_LEFT, KEY_RIGHT, KEY_HOME, KEY_END, KEY_ENTER}) {
                if (IsKeyPressed(key)) selected = NULL;
            }
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) selected = NULL;
        }
        if (added != NULL) insert(words, size, cursor, added);
    }
};
