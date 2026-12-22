#pragma once
#include "raylib.h"
#include "raygui.h"
#include "theme.h"
#include "viewport.h"
#include "../globals.h"
#include "../core/workbench.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
using namespace std;

const float GAP            = 8;
const float PAD            = 10;    // inside a card
const float CONTROL_HEIGHT = 30;
const float SMALL_CONTROL  = 26;    // controls inside the right panel
const float HEADER_HEIGHT  = 16;    // section header text
const float HEADER_GAP     = 8;     // under a section header
const float BAR_HEIGHT     = 46;    // top bar of every screen
const float STATUS_HEIGHT  = 26;    // status strip, the last row of every screen
const float BOTTOM_HEIGHT  = 46 + STATUS_HEIGHT;    // save and export above the status strip
const float PANEL_WIDTH    = 300;   // right panel
const float SWATCH_HEIGHT  = 30;
const float PICKER_HEIGHT  = 84;    // at the smallest window, taller when there is room
const float PICKER_GROWTH  = 40;
const float TABLE_ROW      = 20;    // one slot of the compare table
const int   TEXT_LIMIT     = 64;
const int   PATH_LIMIT     = 256;

// one click finishes, the colours builders ask for by name
struct Swatch {
    const char* name;
    Part_Color color;
};
const Swatch SWATCHES[] = {
    {"Black",     {0x1C, 0x1D, 0x1F, 0xFF}},
    {"Gunmetal",  {0x3E, 0x43, 0x49, 0xFF}},
    {"FDE",       {0x9E, 0x84, 0x60, 0xFF}},
    {"OD Green",  {0x56, 0x5B, 0x3F, 0xFF}},
    {"Wolf Grey", {0x6C, 0x70, 0x74, 0xFF}},
    {"Coyote",    {0x7A, 0x66, 0x4A, 0xFF}},
};
const int SWATCH_COUNT = sizeof(SWATCHES) / sizeof(SWATCHES[0]);

// one line of a saved parts or saved guns list
struct ListRow {
    string id;
    string type;        // empty where the list is of one type
    string name;
    string mark;        // small amber note at the right end
};

enum Screen { SCREEN_WORKBENCH, SCREEN_LIBRARY, SCREEN_COMPARE };

// hands out control rectangles along a row
struct Cursor {
    float x;
    float y;
    float height = CONTROL_HEIGHT;

    Rectangle right (float width) {
        Rectangle area = {x, y, width, height};
        x += width + GAP;
        return area;
    }

    // a hairline between two groups
    void split (const Theme& theme) {
        theme.divider(x, y + 3, height - 6);
        x += 1 + GAP;
    }
};

struct ScreenStateMachine {
    Screen current = SCREEN_WORKBENCH;
    Theme theme;
    string type_list;                   // the ten slot names for the dropdown

    ////// workbench screen
    Viewport3D viewport;
    int selected = -1;                  // selected slot, -1 for none
    int type_choice = RECEIVER;
    bool type_open = false;
    char seed_text[TEXT_LIMIT] = "";
    bool seed_edit = false;
    char gun_name[TEXT_LIMIT] = "";
    bool name_edit = false;
    char export_path[PATH_LIMIT] = "";
    bool path_edit = false;
    string default_path;                // exports/<gun name or seed>.glb, followed until the user types another
    bool selected_only = false;
    Color picked = WHITE;               // colour picker value, committed when the mouse lets go
    bool picking = false;
    bool custom_open = false;           // the picker under the swatches, folded away until asked for
    char saved_search[TEXT_LIMIT] = "";
    bool saved_edit = false;
    int saved_scroll = 0;

    ////// library screen
    char part_search[TEXT_LIMIT] = "";
    bool part_edit = false;
    SortKey part_sort = SORT_ID;
    int part_scroll = 0;
    int part_selected = 0;              // part ID, 0 for none
    char gun_search[TEXT_LIMIT] = "";
    bool gun_edit = false;
    SortKey gun_sort = SORT_ID;
    int gun_scroll = 0;
    int gun_selected = 0;               // gun ID, 0 for none
    int compare_first = 0;              // gun ID marked as A

    ////// compare screen
    Viewport3D compare_view[2];
    WeaponTree compare_tree[2];
    string compare_name[2];
    int compare_revision = 0;

    void open () {
        theme.open();
        for (int i = 0; i < PART_TYPE_COUNT; i++) type_list += string(i > 0 ? ";" : "") + PART_TYPE_NAMES[i];
        viewport.open(true);
        for (int i = 0; i < 2; i++) compare_view[i].open();
        arrange();
    }

    void close () {
        viewport.close();
        for (int i = 0; i < 2; i++) {
            compare_view[i].close();
            compare_tree[i].clear();
        }
        theme.close();
    }

    // every frame, so the viewports follow the window when it is resized
    void arrange () {
        viewport.fit({0, BAR_HEIGHT, SCREEN_WIDTH - PANEL_WIDTH, SCREEN_HEIGHT - BAR_HEIGHT - BOTTOM_HEIGHT});

        for (int i = 0; i < 2; i++) {
            Rectangle card = halfCard(i);
            float top = card.y + 38;
            float height = card.height - 38 - GAP - PART_TYPE_COUNT * TABLE_ROW - PAD;
            compare_view[i].fit({card.x + PAD, top, card.width - 2 * PAD, height});
        }
    }

    // the left or right card of the library and compare screens
    static Rectangle halfCard (int side) {
        float half = floorf((SCREEN_WIDTH - 3 * GAP) / 2);
        return {GAP + side * (half + GAP), BAR_HEIGHT + GAP, half, SCREEN_HEIGHT - BAR_HEIGHT - STATUS_HEIGHT - 2 * GAP};
    }

    ////// small pieces shared by the screens

    static void setText (char* buffer, int size, const string& value) {
        snprintf(buffer, size, "%s", value.c_str());
    }

    void sortButton (Rectangle area, const char* label, SortKey key, SortKey& current_key) {
        bool chosen = current_key == key;
        theme.toggle(area, label, chosen);
        if (chosen) current_key = key;
    }

    // raygui runs the list (scrolling, hover, selection), the rows are drawn here in columns
    void listView (Rectangle area, const vector<ListRow>& rows, int& scroll, int& active, const char* nothing, const char* advice) {
        int count = (int)rows.size();
        int visible = min((int)area.height / LIST_ROW, count);
        if (scroll < 0 || scroll > count - visible) scroll = 0;

        Theme::fill(area, theme.background);
        for (int i = 1; i < visible; i += 2) {
            DrawRectangleRec({area.x, area.y + 1 + i * LIST_ROW, area.width, (float)LIST_ROW}, theme.stripe);
        }

        vector<const char*> blank(rows.size(), "");
        GuiSetStyle(DEFAULT, BACKGROUND_COLOR, 0);      // see through, the rows are already down
        GuiListViewEx(area, blank.data(), count, &scroll, &active, NULL);
        GuiSetStyle(DEFAULT, BACKGROUND_COLOR, ColorToInt(theme.panel));

        float right = area.x + area.width - 8 - (visible < count ? GuiGetStyle(LISTVIEW, SCROLLBAR_WIDTH) : 0);
        for (int i = scroll; i < scroll + visible; i++) {
            const ListRow& row = rows[i];
            Rectangle line = {area.x + 8, area.y + 1 + (i - scroll) * LIST_ROW, 0, (float)LIST_ROW};
            float end = right;
            if (!row.mark.empty()) {
                end -= theme.measureSmall(row.mark.c_str());
                theme.writeSmall(row.mark.c_str(), end, theme.middle(line, true), theme.accent);
                end -= GAP;
            }
            theme.writeSmall(row.id.c_str(), line.x, theme.middle(line, true), theme.muted);
            line.x += fmaxf(34, theme.measureSmall(row.id.c_str()) + 8);
            if (!row.type.empty()) {
                theme.writeSmall(row.type.c_str(), line.x, theme.middle(line, true), theme.muted);
                line.x += 78;
            }
            line.width = end - line.x;
            theme.label(line, row.name, i == active ? theme.accent : theme.text);
        }
        if (count == 0) theme.emptyState(area, GLYPH_TRAY, nothing, advice);
    }

    bool typing () {
        return seed_edit || name_edit || path_edit || saved_edit || part_edit || gun_edit;
    }

    void select (int slot) {
        selected = slot;
        type_choice = slot;
    }

    // the strip along the bottom: a coloured dot, what the last action did, and the frame rate
    void drawStatus (Workbench& bench) {
        Rectangle strip = {0, SCREEN_HEIGHT - STATUS_HEIGHT, (float)SCREEN_WIDTH, STATUS_HEIGHT};
        DrawRectangleRec(strip, theme.panel);       // a shade up from the bar above it
        const char* fps = TextFormat("%d FPS", GetFPS());
        float fps_x = SCREEN_WIDTH - theme.measureSmall(fps) - GAP - 4;
        theme.writeSmall(fps, fps_x, theme.middle(strip, true), theme.muted);

        bool idle = bench.status.empty();
        DrawCircleV({GAP + 8, strip.y + strip.height / 2}, 4, theme.statusColor(bench.refused, idle));
        Rectangle message = {GAP + 20, strip.y, fps_x - GAP - 36, strip.height};
        theme.label(message, idle ? "Ready" : bench.status, idle ? theme.muted : bench.refused ? theme.bad : theme.text, true);
    }

    // top bar of the library and compare screens, true when Back is clicked
    bool titleBar (const char* title) {
        theme.bar({0, 0, (float)SCREEN_WIDTH, BAR_HEIGHT});
        theme.write(title, GAP + 4, theme.middle({0, 0, 0, BAR_HEIGHT}), theme.text);
        float width = theme.buttonWidth("Back");
        return theme.button({SCREEN_WIDTH - GAP - width, (BAR_HEIGHT - CONTROL_HEIGHT) / 2, width, CONTROL_HEIGHT}, "Back");
    }

    /////////////////////////////////////////////////////////////

    // keyboard shortcuts and viewport mouse, before anything is drawn
    void update (Workbench& bench) {
        arrange();
        if (current == SCREEN_WORKBENCH) {
            bool control = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
#ifdef __APPLE__
            control = control || IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);   // Cmd
#endif
            if (!typing() && control && IsKeyPressed(KEY_Z)) bench.undo();
            if (!typing() && control && IsKeyPressed(KEY_Y)) bench.redo();
            if (IsKeyPressed(KEY_ESCAPE)) selected = -1;

            int clicked = viewport.update(bench.tree, bench.exploded, theme, !type_open);
            if (clicked >= 0) select(clicked);
            else if (clicked == CLICK_EMPTY) selected = -1;     // the dropdown keeps its type, as with escape
        }
        if (current == SCREEN_COMPARE) {
            for (int i = 0; i < 2; i++) compare_view[i].update(compare_tree[i], false, theme);
        }
    }

    void drawUI (Workbench& bench) {
        // one screen a frame: the click that changes the screen must not reach the buttons of the next one
        Screen shown = current;
        if (shown == SCREEN_WORKBENCH) drawWorkbench(bench);
        if (shown == SCREEN_LIBRARY)   drawLibrary(bench);
        if (shown == SCREEN_COMPARE)   drawCompare(bench);
        drawStatus(bench);
        theme.drawTip();
    }

    ////// workbench screen

    void drawWorkbench (Workbench& bench) {
        viewport.draw(bench.tree, selected, bench.revision, theme);
        if (type_open) GuiLock();       // the open dropdown owns the mouse
        Rectangle type_box = drawTopBar(bench);
        drawPanel(bench);
        drawBottomBar(bench);

        ////// the dropdown last, so its open list draws over everything
        GuiUnlock();
        theme.box(type_box, Theme::hot(type_box) ? theme.focused : theme.control, theme.border);
        GuiSetStyle(DROPDOWNBOX, BORDER_WIDTH, type_open ? 1 : 0);
        GuiSetStyle(DROPDOWNBOX, BASE_COLOR_NORMAL, type_open ? ColorToInt(theme.control) : 0);      // closed, the box shows through
        GuiSetStyle(DROPDOWNBOX, BASE_COLOR_FOCUSED, type_open ? ColorToInt(theme.focused) : 0);
        if (GuiDropdownBox(type_box, type_list.c_str(), &type_choice, type_open)) {
            type_open = !type_open;
            if (!type_open) select(type_choice);
        }
    }

    // generate | one part | view and history, Library at the right end. returns where the slot dropdown goes
    Rectangle drawTopBar (Workbench& bench) {
        theme.bar({0, 0, (float)SCREEN_WIDTH, BAR_HEIGHT});
        const float type_width = 118, square = CONTROL_HEIGHT;
        const float weapon  = theme.buttonWidth("Generate Weapon", GLYPH_DICE), part = theme.buttonWidth("Generate Part");
        const float explode = theme.buttonWidth("Explode", GLYPH_LAYERS), camera = theme.buttonWidth("Reset Camera", GLYPH_RESET);
        const float clear   = theme.buttonWidth("Clear All"), library = theme.buttonWidth("Library", GLYPH_GRID);
        // the seed box takes what is left: nine controls and four hairlines, a gap after each and one in front
        float used = weapon + type_width + part + explode + camera + 2 * square + clear + library + 4 + 14 * GAP + GAP;
        float seed_width = Clamp(SCREEN_WIDTH - used, 80, 320);

        Cursor top = {GAP, (BAR_HEIGHT - CONTROL_HEIGHT) / 2};
        theme.textBox(top.right(seed_width), seed_text, TEXT_LIMIT, seed_edit, "Random", "SEED");
        if (theme.button(top.right(weapon), "Generate Weapon", LOOK_PRIMARY, GLYPH_DICE)) {
            string seed = seed_text;
            bench.generate(seed);
            setText(seed_text, TEXT_LIMIT, seed);       // a blank seed comes back as the random one
        }
        top.split(theme);

        Rectangle type_box = top.right(type_width);
        if (theme.button(top.right(part), "Generate Part")) {
            string seed = seed_text;
            bench.generatePart((PartType)type_choice, seed);
            setText(seed_text, TEXT_LIMIT, seed);
            select(type_choice);
        }
        top.split(theme);

        bool exploded = bench.exploded;
        theme.toggle(top.right(explode), "Explode", exploded, GLYPH_LAYERS);
        if (exploded != bench.exploded) bench.toggleExplode();
        if (theme.button(top.right(camera), "Reset Camera", LOOK_PLAIN, GLYPH_RESET)) viewport.reset();
        top.split(theme);
#ifdef __APPLE__
        const char* undo_tip = "Undo (Cmd+Z)";
        const char* redo_tip = "Redo (Cmd+Y)";
#else
        const char* undo_tip = "Undo (Ctrl+Z)";
        const char* redo_tip = "Redo (Ctrl+Y)";
#endif
        Rectangle undo = top.right(square), redo = top.right(square);
        if (theme.button(undo, "", LOOK_PLAIN, GLYPH_UNDO)) bench.undo();
        if (theme.button(redo, "", LOOK_PLAIN, GLYPH_REDO)) bench.redo();
        theme.explain(undo, undo_tip);
        theme.explain(redo, redo_tip);
        if (theme.button(top.right(clear), "Clear All")) bench.clearAll();

        top.x = SCREEN_WIDTH - GAP - library;
        theme.divider(top.x - GAP - 1, top.y + 3, CONTROL_HEIGHT - 6);
        if (theme.button(top.right(library), "Library", LOOK_PLAIN, GLYPH_GRID)) current = SCREEN_LIBRARY;
        return type_box;
    }

    // save on the left, export on the right, the two text boxes share what is left
    void drawBottomBar (Workbench& bench) {
        theme.bar({0, SCREEN_HEIGHT - BOTTOM_HEIGHT, (float)SCREEN_WIDTH, BOTTOM_HEIGHT});
        string default_now = string("exports/") + (gun_name[0] != '\0' ? gun_name : bench.seed.empty() ? "gun" : bench.seed.c_str()) + ".glb";
        if (!path_edit && default_path == export_path) setText(export_path, PATH_LIMIT, default_now);
        default_path = default_now;

        float row = BOTTOM_HEIGHT - STATUS_HEIGHT;
        Cursor at = {GAP + 4, SCREEN_HEIGHT - BOTTOM_HEIGHT + (row - CONTROL_HEIGHT) / 2};
        float header_y = theme.middle({0, at.y, 0, CONTROL_HEIGHT}, true);
        auto caption = [&](const char* words) {
            float width = ceilf(theme.measureSmall(words));
            theme.writeSmall(words, at.x, header_y, theme.text);
            at.x += width + GAP;
        };

        ////// the fixed widths first, then the name and the path split the rest, neither longer than it needs
        auto small = [&](const char* words) { return ceilf(theme.measureSmall(words)) + GAP; };
        const float title = 12, around = 6;         // after a group title, and extra air on both sides of the hairline
        const float save_title = ceilf(theme.headerWidth("SAVE")) + title, export_title = ceilf(theme.headerWidth("EXPORT")) + title;
        const float save = theme.buttonWidth("Save Gun", GLYPH_FLOPPY), part_only = theme.buttonWidth("Part only");
        const float glb = theme.buttonWidth("Export GLB", GLYPH_EXPORT), obj = theme.buttonWidth("Export OBJ", GLYPH_EXPORT);
        float save_fixed = at.x + save_title + small("Gun name") + GAP + save + GAP + around;
        float export_fixed = 1 + GAP + around + export_title + small("Export path") + 3 * GAP + part_only + glb + obj + GAP;
        float room = SCREEN_WIDTH - save_fixed - export_fixed;
        float name_width = Clamp(room * 0.44f, 120, 240), path_width = Clamp(room - name_width, 120, 340);

        theme.header("SAVE", at.x, header_y);
        at.x += save_title;
        caption("Gun name");
        theme.textBox(at.right(floorf(name_width)), gun_name, TEXT_LIMIT, name_edit, "Name this build...");
        if (theme.button(at.right(save), "Save Gun", LOOK_PLAIN, GLYPH_FLOPPY)) bench.saveGun(gun_name);

        at.x = floorf(SCREEN_WIDTH - export_fixed - path_width);       // flush right, also where a wide window leaves room over
        at.split(theme);
        at.x += around;
        theme.header("EXPORT", at.x, header_y);
        at.x += export_title;
        caption("Export path");
        theme.textBox(at.right(floorf(path_width)), export_path, PATH_LIMIT, path_edit, "exports/gun.glb");
        theme.toggle(at.right(part_only), "Part only", selected_only);
        int target = selected_only ? selected : WHOLE_GUN;     // nothing selected exports the whole gun
        if (theme.button(at.right(glb), "Export GLB", LOOK_PLAIN, GLYPH_EXPORT)) bench.exportGlb(export_path, target);
        if (theme.button(at.right(obj), "Export OBJ", LOOK_PLAIN, GLYPH_EXPORT)) bench.exportObj(export_path, target);
    }

    ////// right panel: the selected part on top, the saved parts for its slot always listed underneath

    // a card of the right panel with its header. y moves to the next card, the rectangle left for content comes back
    Rectangle section (float& y, float content, const char* title) {
        Rectangle card = {SCREEN_WIDTH - PANEL_WIDTH + GAP, y, PANEL_WIDTH - 2 * GAP, content + HEADER_HEIGHT + HEADER_GAP + 2 * PAD};
        theme.card(card);
        theme.header(title, card.x + PAD, card.y + PAD);
        y += card.height + GAP;
        return {card.x + PAD, card.y + PAD + HEADER_HEIGHT + HEADER_GAP, card.width - 2 * PAD, content};
    }

    void drawPanel (Workbench& bench) {
        DrawRectangleRec({SCREEN_WIDTH - PANEL_WIDTH, BAR_HEIGHT, PANEL_WIDTH, SCREEN_HEIGHT - BAR_HEIGHT - BOTTOM_HEIGHT}, theme.background);
        float y = BAR_HEIGHT + GAP;
        Gun_Part* part = selected >= 0 ? bench.tree.find((PartType)selected) : NULL;
        if (part == NULL) picking = custom_open = false;

        drawSelected(bench, part, y);
        if (part != NULL) {
            drawFinish(bench, *part, y);

            Cursor buttons = {SCREEN_WIDTH - PANEL_WIDTH + GAP, y};        // straight on the sidebar, no card around them
            float half = (PANEL_WIDTH - 3 * GAP) / 2;
            if (theme.button(buttons.right(half), "Remove", LOOK_DANGER, GLYPH_TRASH)) bench.strip((PartType)selected);
            if (theme.button(buttons.right(half), "Save Part", LOOK_PLAIN, GLYPH_BOOKMARK)) bench.savePart((PartType)selected);
            y += CONTROL_HEIGHT + GAP;
        }
        drawSaved(bench, y);
    }

    void drawSelected (Workbench& bench, Gun_Part* part, float& y) {
        const float line = 20, pill = 24;
        Rectangle area = section(y, part != NULL ? line + GAP + pill : line, "SELECTED PART");
        Rectangle name = {area.x, area.y, area.width, line};
        if (selected < 0) {
            theme.label(name, "Click a part or pick a slot above", theme.muted, true);
            return;
        }
        float tag = theme.badge(PART_TYPE_NAMES[selected], name.x, name.y, line) + GAP;
        name.x += tag;
        name.width -= tag;
        if (part == NULL) {
            theme.label(name, "Empty, pick a saved part", theme.muted, true);
            return;
        }
        theme.label(name, part->name, theme.text);

        ////// saved, changed since it was saved, or never saved
        Gun_Part* record = part->part_id > 0 ? bench.catalogue.search(part->part_id) : NULL;
        bool same = record != NULL && Same_Record(*record, *part);
        theme.indicator(record == NULL ? "Not saved" : (same ? "Saved #" : "Edited #") + to_string(part->part_id),
                        area.x + area.width, area.y - HEADER_HEIGHT - HEADER_GAP, record == NULL ? theme.muted : same ? theme.good : theme.accent);

        const char* axis[3] = {"L", "H", "W"};
        float size[3] = {part->fit_length, part->fit_height, part->fit_width};
        const float between = 6, inset = 7;
        float width = floorf((area.width - 2 * between) / 3);
        float unit = theme.measureSmall("mm");
        for (int i = 0; i < 3; i++) {
            Rectangle box = {area.x + i * (width + between), area.y + line + GAP, width, pill};
            Theme::fill(box, theme.background);
            theme.writeSmall(axis[i], box.x + inset, theme.middle(box, true), theme.muted);
            const char* value = TextFormat("%.1f", size[i]);
            float unit_x = box.x + box.width - inset - unit;
            theme.writeSmall("mm", unit_x, theme.middle(box, true), theme.muted);
            theme.writeSmall(value, unit_x - 3 - theme.measureSmall(value), theme.middle(box, true), theme.text);
        }
    }

    // quick swatches, and under them the picker while Custom is open. the picker makes one edit per drag instead of one per frame
    void drawFinish (Workbench& bench, const Gun_Part& part, float& y) {
        const float between = 6, ring = 3;
        const bool open = custom_open;      // a click on the button below counts from the next frame
        float height = PICKER_HEIGHT + Clamp((SCREEN_HEIGHT - 600) * 0.4f, 0, PICKER_GROWTH);
        Rectangle area = section(y, SWATCH_HEIGHT + (open ? GAP + height : 0), "FINISH");
        Part_Color color = part.color;      // read before a click below recolours the part

        int clicked = -1, worn = -1;
        float width = floorf((area.width - (SWATCH_COUNT - 1) * between) / SWATCH_COUNT);
        for (int i = 0; i < SWATCH_COUNT; i++) {
            Rectangle box = {area.x + i * (width + between), area.y, width, SWATCH_HEIGHT}, chip = box;
            bool over = Theme::hot(box);
            if (Same_Color(color, SWATCHES[i].color)) {
                worn = i;
                theme.box(box, theme.panel, theme.accent, CARD_RADIUS);
                DrawRectangleRoundedLinesEx({box.x + 1, box.y + 1, box.width - 2, box.height - 2}, 0.36f, 6, 1, theme.accent);
                chip = {box.x + ring + 1, box.y + ring + 1, box.width - 2 * ring - 2, box.height - 2 * ring - 2};
            }
            Color paint = To_Color(SWATCHES[i].color);
            Theme::box(chip, paint, ColorBrightness(paint, over ? 0.45f : 0.12f), chip.width < box.width ? CONTROL_RADIUS - 1 : CARD_RADIUS);   // a lit edge, so black still reads on the card
            if (GuiLabelButton(box, "")) clicked = i;
            theme.explain(box, SWATCHES[i].name);
        }

        ////// header row: what the part wears now, and the switch for the picker
        float header_y = area.y - HEADER_HEIGHT - HEADER_GAP;
        const char* label = open ? "Done" : "Custom...";
        float button_width = ceilf(theme.measureSmall(label)) + 16;
        Rectangle button = {area.x + area.width - button_width, header_y - 4, button_width, 22};
        bool over = Theme::hot(button);
        if (open) theme.box(button, theme.accent_tint, over ? theme.accent_hover : theme.accent);
        else      Theme::fill(button, over ? theme.focused : theme.control);
        theme.writeSmall(label, button.x + 8, theme.middle(button, true), open ? theme.accent : theme.text);
        if (GuiLabelButton(button, "")) custom_open = !custom_open;

        Part_Color shown = picking ? To_Part_Color(picked) : color;
        string finish = worn >= 0 && !picking ? SWATCHES[worn].name : TextFormat("#%02X%02X%02X", shown.r, shown.g, shown.b);
        theme.writeSmall(finish.c_str(), button.x - 10 - theme.measureSmall(finish.c_str()), header_y, theme.muted);

        if (open) {
            Rectangle hue_and_all = {area.x, area.y + SWATCH_HEIGHT + GAP, area.width, height};
            Rectangle picker = hue_and_all;
            picker.width -= GuiGetStyle(COLORPICKER, HUEBAR_WIDTH) + GuiGetStyle(COLORPICKER, HUEBAR_PADDING);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && Theme::hot(hue_and_all)) picking = true;
            if (!picking) picked = To_Color(color);
            GuiColorPicker(picker, NULL, &picked);
        }
        if (picking && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            picking = false;
            bench.recolor((PartType)selected, To_Part_Color(picked));
        }
        else if (clicked >= 0) bench.recolor((PartType)selected, SWATCHES[clicked].color);
    }

    // one click equips. the search box shares the header row, the list takes the rest of the panel
    void drawSaved (Workbench& bench, float& y) {
        float bottom = SCREEN_HEIGHT - BOTTOM_HEIGHT - GAP;
        Rectangle list = section(y, bottom - y - HEADER_HEIGHT - HEADER_GAP - 2 * PAD, "SAVED PARTS");
        const float title = 118;
        Rectangle search = {list.x + title, list.y - HEADER_HEIGHT - HEADER_GAP - 4, list.width - title, SMALL_CONTROL - 2};
        theme.textBox(search, saved_search, TEXT_LIMIT, saved_edit, selected < 0 ? "Search all slots" : TextFormat("Search %s", PART_TYPE_NAMES[selected]));
        list.y += 2;        // the box is taller than the header, the list ends a little lower to keep its rows

        vector<Gun_Part*> parts = bench.listParts(selected, SORT_ID, saved_search);
        vector<ListRow> rows;
        int on_gun = -1;        // the row of the part that is on the gun right now
        for (size_t i = 0; i < parts.size(); i++) {
            rows.push_back({"#" + to_string(parts[i]->part_id), selected < 0 ? PART_TYPE_NAMES[parts[i]->type] : "", parts[i]->name, ""});
            Gun_Part* fitted = bench.tree.find(parts[i]->type);
            if (fitted != NULL && fitted->part_id == parts[i]->part_id && Same_Record(*fitted, *parts[i])) on_gun = (int)i;
        }
        int clicked = on_gun;
        string nothing = "No saved parts yet", advice = "Select a part, then click Save Part";
        if (saved_search[0] != '\0') {
            nothing = "No saved part matches";
            advice = "Try a different search";
        }
        else if (selected >= 0) {
            nothing = string("No saved ") + PART_TYPE_NAMES[selected] + "s yet";
            advice = bench.tree.find((PartType)selected) != NULL ? "Click Save Part above to store one" : "Generate one, then click Save Part";
        }
        listView(list, rows, saved_scroll, clicked, nothing.c_str(), advice.c_str());
        if (clicked >= 0 && clicked != on_gun && bench.equip(parts[clicked]->part_id)) select(parts[clicked]->type);
    }

    ////// library screen

    void drawLibrary (Workbench& bench) {
        if (titleBar("Library")) current = SCREEN_WORKBENCH;
        drawPartLibrary(bench, halfCard(0));
        drawGunLibrary(bench, halfCard(1));
    }

    // a library card: header and count, then room for the sort row, the list and the buttons
    struct LibraryCard {
        Cursor sort;
        Rectangle list;
        Cursor actions;
        float right;
    };

    LibraryCard libraryCard (Rectangle card, const char* title, int count) {
        theme.card(card);
        float x = card.x + PAD, y = card.y + PAD;
        float after = x + theme.header(title, x, y) + GAP;
        theme.writeSmall(TextFormat("%d", count), after, y, theme.text);

        float sort_y = y + HEADER_HEIGHT + HEADER_GAP, actions_y = card.y + card.height - PAD - CONTROL_HEIGHT;
        float list_y = sort_y + CONTROL_HEIGHT + GAP;
        return {{x, sort_y}, {x, list_y, card.width - 2 * PAD, actions_y - GAP - list_y}, {x, actions_y}, card.x + card.width - PAD};
    }

    void drawPartLibrary (Workbench& bench, Rectangle card) {
        vector<Gun_Part*> parts = bench.listParts(-1, part_sort, part_search);
        LibraryCard at = libraryCard(card, "SAVED PARTS", (int)parts.size());
        sortButton(at.sort.right(theme.buttonWidth("Name")), "Name", SORT_NAME, part_sort);
        sortButton(at.sort.right(theme.buttonWidth("Type")), "Type", SORT_TYPE, part_sort);
        sortButton(at.sort.right(theme.buttonWidth("ID")), "ID", SORT_ID, part_sort);
        theme.textBox(at.sort.right(at.right - at.sort.x), part_search, TEXT_LIMIT, part_edit, "Search parts by name");

        vector<ListRow> rows;
        int active = -1;
        for (size_t i = 0; i < parts.size(); i++) {
            rows.push_back({"#" + to_string(parts[i]->part_id), PART_TYPE_NAMES[parts[i]->type], parts[i]->name, ""});
            if (parts[i]->part_id == part_selected) active = (int)i;
        }
        listView(at.list, rows, part_scroll, active, part_search[0] != '\0' ? "No saved part matches" : "No parts saved yet",
                 part_search[0] != '\0' ? "Try a different search" : "Use Save Part on the workbench to store one");
        part_selected = active >= 0 ? parts[active]->part_id : 0;

        if (theme.button(at.actions.right(theme.buttonWidth("Load into slot")), "Load into slot", LOOK_PRIMARY) && bench.equip(part_selected)) {
            select(parts[active]->type);       // back to the gun, with the loaded part selected
            current = SCREEN_WORKBENCH;
        }
        float remove = theme.buttonWidth("Delete", GLYPH_TRASH);
        at.actions.x = at.right - remove;
        if (theme.button(at.actions.right(remove), "Delete", LOOK_DANGER, GLYPH_TRASH)) bench.deletePart(part_selected);
    }

    void drawGunLibrary (Workbench& bench, Rectangle card) {
        vector<GunNode*> guns = bench.listGuns(gun_sort, gun_search);
        LibraryCard at = libraryCard(card, "SAVED GUNS", (int)guns.size());
        sortButton(at.sort.right(theme.buttonWidth("Name")), "Name", SORT_NAME, gun_sort);
        sortButton(at.sort.right(theme.buttonWidth("ID")), "ID", SORT_ID, gun_sort);
        theme.textBox(at.sort.right(at.right - at.sort.x), gun_search, TEXT_LIMIT, gun_edit, "Search guns by name");

        ////// the gun marked as A, at the right end of the header
        GunNode* first = bench.guns.find(compare_first);
        string marked = theme.clip(first != NULL ? "Compare A: " + first->name : "Compare A: not marked", card.width / 2, true);
        theme.writeSmall(marked.c_str(), at.right - theme.measureSmall(marked.c_str()), card.y + PAD, first != NULL ? theme.accent : theme.muted);

        vector<ListRow> rows;
        int active = -1;
        for (size_t i = 0; i < guns.size(); i++) {
            rows.push_back({"#" + to_string(guns[i]->gun_id), "", guns[i]->name, guns[i] == first ? "A" : ""});
            if (guns[i]->gun_id == gun_selected) active = (int)i;
        }
        listView(at.list, rows, gun_scroll, active, gun_search[0] != '\0' ? "No saved gun matches" : "No guns saved yet",
                 gun_search[0] != '\0' ? "Try a different search" : "Use Save Gun on the workbench to store one");
        gun_selected = active >= 0 ? guns[active]->gun_id : 0;

        GunNode* gun = bench.guns.find(gun_selected);
        if (theme.button(at.actions.right(theme.buttonWidth("Load")), "Load", LOOK_PRIMARY) && bench.loadGun(gun_selected)) {
            setText(gun_name, TEXT_LIMIT, gun->name);
            setText(seed_text, TEXT_LIMIT, gun->seed);
            current = SCREEN_WORKBENCH;
        }
        if (theme.button(at.actions.right(theme.buttonWidth("Previous")), "Previous") && bench.guns.head != NULL) gun_selected = (gun != NULL ? bench.guns.prev(gun) : bench.guns.tail)->gun_id;
        if (theme.button(at.actions.right(theme.buttonWidth("Next")), "Next") && bench.guns.head != NULL)         gun_selected = (gun != NULL ? bench.guns.next(gun) : bench.guns.head)->gun_id;
        at.actions.split(theme);
        if (theme.button(at.actions.right(theme.buttonWidth("Mark A")), "Mark A")) compare_first = gun_selected;
        if (theme.button(at.actions.right(theme.buttonWidth("Compare")), "Compare")) openCompare(bench, first, bench.guns.find(gun_selected));

        float remove = theme.buttonWidth("Delete", GLYPH_TRASH);         // last, it frees the node the others read
        at.actions.x = at.right - remove;
        if (theme.button(at.actions.right(remove), "Delete", LOOK_DANGER, GLYPH_TRASH)) bench.deleteGun(gun_selected);
    }

    ////// compare screen

    void openCompare (Workbench& bench, GunNode* first, GunNode* second) {
        if (first == NULL || second == NULL || first == second) {
            bench.refuse("Cannot compare: mark one gun with Mark A, then select a different gun");
            return;
        }
        GunNode* chosen[2] = {first, second};
        for (int i = 0; i < 2; i++) {
            bench.buildGun(*chosen[i], compare_tree[i]);
            compare_name[i] = chosen[i]->name;
            compare_view[i].reset();
        }
        compare_revision++;
        current = SCREEN_COMPARE;
    }

    void drawCompare (Workbench&) {
        if (titleBar("Compare")) current = SCREEN_LIBRARY;
        for (int i = 0; i < 2; i++) {
            Viewport3D& view = compare_view[i];
            Rectangle card = halfCard(i);
            theme.card(card);
            float tag = theme.badge(i == 0 ? "A" : "B", card.x + PAD, card.y + 9, 20) + GAP;
            theme.label({card.x + PAD + tag, card.y + 9, card.width - 2 * PAD - tag, 20}, compare_name[i], theme.text);
            view.draw(compare_tree[i], -1, compare_revision, theme);

            ////// slot table
            Rectangle row = {view.bounds.x, view.bounds.y + view.bounds.height + GAP, view.bounds.width, TABLE_ROW};
            for (int slot = 0; slot < PART_TYPE_COUNT; slot++) {
                Gun_Part* part = compare_tree[i].find((PartType)slot);
                DrawRectangleRec(row, slot % 2 == 1 ? theme.stripe : theme.background);
                theme.label({row.x + 8, row.y, 92, row.height}, PART_TYPE_NAMES[slot], theme.muted, true);
                theme.label({row.x + 100, row.y, row.width - 108, row.height}, part != NULL ? part->name : "(empty)", part != NULL ? theme.text : theme.muted, true);
                row.y += TABLE_ROW;
            }
        }
    }
};
