#pragma once
#include "raylib.h"
#include "raygui.h"
#include "theme.h"
#include "viewport.h"
#include "../globals.h"
#include "../core/workbench.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace std;

const float GAP            = 8;
const float CONTROL_HEIGHT = 30;
const float LABEL_HEIGHT   = 20;
const float BAR_HEIGHT     = 46;    // top bar of the workbench
const float BOTTOM_HEIGHT  = 78;    // bottom bar, the status line is its last row
const float PANEL_WIDTH    = 300;   // right panel
const float STATUS_HEIGHT  = 30;
const float PICKER_HEIGHT  = 120;
const float TABLE_ROW      = 22;    // one slot of the compare table
const int   TEXT_LIMIT     = 64;
const int   PATH_LIMIT     = 256;

enum Screen { SCREEN_WORKBENCH, SCREEN_LIBRARY, SCREEN_COMPARE };

// hands out control rectangles, along a row or down a column
struct Cursor {
    float x;
    float y;

    Rectangle right (float width) {
        Rectangle area = {x, y, width, CONTROL_HEIGHT};
        x += width + GAP;
        return area;
    }

    Rectangle down (float width, float height) {
        Rectangle area = {x, y, width, height};
        y += height + GAP;
        return area;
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
        viewport.open();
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

        float half = (SCREEN_WIDTH - 3 * GAP) / 2;
        float height = SCREEN_HEIGHT - BAR_HEIGHT - 2 * GAP - PART_TYPE_COUNT * TABLE_ROW - STATUS_HEIGHT;
        compare_view[0].fit({GAP, BAR_HEIGHT, half, height});
        compare_view[1].fit({2 * GAP + half, BAR_HEIGHT, half, height});
    }

    ////// small pieces shared by the screens

    static void setText (char* buffer, int size, const string& value) {
        snprintf(buffer, size, "%s", value.c_str());
    }

    static void textBox (Rectangle area, char* text, int size, bool& editing) {
        if (GuiTextBox(area, text, size, editing)) editing = !editing;
    }

    static void sortButton (Rectangle area, const char* label, SortKey key, SortKey& current_key) {
        bool chosen = current_key == key;
        GuiToggle(area, label, &chosen);
        if (chosen) current_key = key;
    }

    static void listView (Rectangle area, const vector<string>& labels, int& scroll, int& active) {
        vector<const char*> rows;
        for (const string& label : labels) rows.push_back(label.c_str());
        GuiListViewEx(area, rows.data(), (int)rows.size(), &scroll, &active, NULL);
    }

    bool typing () {
        return seed_edit || name_edit || path_edit || saved_edit || part_edit || gun_edit;
    }

    void select (int slot) {
        selected = slot;
        type_choice = slot;
    }

    // refusals and failures in red, everything else in the accent colour
    void drawStatus (Workbench& bench) {
        float y = SCREEN_HEIGHT - STATUS_HEIGHT + 4;
        theme.write(bench.status.c_str(), GAP, y, bench.refused ? theme.bad : theme.accent);
        const char* fps = TextFormat("%d FPS", GetFPS());
        theme.write(fps, SCREEN_WIDTH - theme.measure(fps) - GAP, y, theme.muted);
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

            if (!type_open) {
                int clicked = viewport.update(bench.tree, bench.exploded, theme);
                if (clicked >= 0) select(clicked);
            }
        }
        if (current == SCREEN_COMPARE) {
            for (int i = 0; i < 2; i++) compare_view[i].update(compare_tree[i], false, theme);
        }
    }

    void drawUI (Workbench& bench) {
        if (current == SCREEN_WORKBENCH) drawWorkbench(bench);
        if (current == SCREEN_LIBRARY)   drawLibrary(bench);
        if (current == SCREEN_COMPARE)   drawCompare(bench);
        drawStatus(bench);
    }

    ////// workbench screen

    void drawWorkbench (Workbench& bench) {
        viewport.draw(bench.tree, selected, bench.revision, theme);
        DrawRectangleRec({0, 0, (float)SCREEN_WIDTH, BAR_HEIGHT}, theme.panel);
        DrawRectangleRec({SCREEN_WIDTH - PANEL_WIDTH, BAR_HEIGHT, PANEL_WIDTH, SCREEN_HEIGHT - BAR_HEIGHT}, theme.panel);
        DrawRectangleRec({0, SCREEN_HEIGHT - BOTTOM_HEIGHT, (float)SCREEN_WIDTH, BOTTOM_HEIGHT}, theme.panel);
        if (type_open) GuiLock();       // the open dropdown owns the mouse

        ////// top bar
        Cursor top = {GAP, (BAR_HEIGHT - CONTROL_HEIGHT) / 2};
        textBox(top.right(150), seed_text, TEXT_LIMIT, seed_edit);
        if (GuiButton(top.right(140), "Generate Weapon")) {
            string seed = seed_text;
            bench.generate(seed);
            setText(seed_text, TEXT_LIMIT, seed);       // a blank seed comes back as the random one
        }
        Rectangle type_box = top.right(120);
        if (GuiButton(top.right(120), "Generate Part")) {
            string seed = seed_text;
            bench.generatePart((PartType)type_choice, seed);
            setText(seed_text, TEXT_LIMIT, seed);
            select(type_choice);
        }

        bool exploded = bench.exploded;
        GuiToggle(top.right(80), "Explode", &exploded);
        if (exploded != bench.exploded) bench.toggleExplode();

        if (GuiButton(top.right(116), "Reset Camera")) viewport.reset();
        if (GuiButton(top.right(60), "Undo")) bench.undo();
        if (GuiButton(top.right(60), "Redo")) bench.redo();
        if (GuiButton(top.right(80), "Clear All")) bench.clearAll();
        if (GuiButton(top.right(76), "Library")) current = SCREEN_LIBRARY;

        drawPanel(bench);

        ////// bottom bar
        string default_now = string("exports/") + (gun_name[0] != '\0' ? gun_name : bench.seed.empty() ? "gun" : bench.seed.c_str()) + ".glb";
        if (!path_edit && default_path == export_path) setText(export_path, PATH_LIMIT, default_now);
        default_path = default_now;

        Cursor bottom = {GAP, SCREEN_HEIGHT - BOTTOM_HEIGHT + GAP};
        GuiLabel(bottom.right(66), "Gun name");
        textBox(bottom.right(160), gun_name, TEXT_LIMIT, name_edit);
        if (GuiButton(bottom.right(90), "Save Gun")) bench.saveGun(gun_name);
        GuiLabel(bottom.right(78), "Export path");
        textBox(bottom.right(300), export_path, PATH_LIMIT, path_edit);

        Rectangle check = bottom.right(150);
        GuiCheckBox({check.x, check.y + 7, 16, 16}, "Selected part only", &selected_only);
        int target = selected_only ? selected : WHOLE_GUN;     // nothing selected exports the whole gun
        if (GuiButton(bottom.right(100), "Export GLB")) bench.exportGlb(export_path, target);
        if (GuiButton(bottom.right(100), "Export OBJ")) bench.exportObj(export_path, target);

        ////// the dropdown last, so its open list draws over everything
        GuiUnlock();
        if (GuiDropdownBox(type_box, type_list.c_str(), &type_choice, type_open)) {
            type_open = !type_open;
            if (!type_open) select(type_choice);
        }
    }

    // right panel: the selected part on top, the saved parts for its slot always listed underneath
    void drawPanel (Workbench& bench) {
        float width = PANEL_WIDTH - 2 * GAP;
        Cursor at = {SCREEN_WIDTH - PANEL_WIDTH + GAP, BAR_HEIGHT + GAP};
        Gun_Part* part = selected >= 0 ? bench.tree.find((PartType)selected) : NULL;
        if (part == NULL) picking = false;

        GuiLabel(at.down(width, LABEL_HEIGHT), "SELECTED PART");
        if (selected < 0) {
            GuiLabel(at.down(width, LABEL_HEIGHT), "Click a part or pick a slot above");
        }
        else if (part == NULL) {
            GuiLabel(at.down(width, LABEL_HEIGHT), TextFormat("%s: empty slot, pick a saved part below", PART_TYPE_NAMES[selected]));
        }
        else {
            GuiLabel(at.down(width, LABEL_HEIGHT), TextFormat("%s: %s", PART_TYPE_NAMES[selected], part->name.c_str()));
            GuiLabel(at.down(width, LABEL_HEIGHT), TextFormat("Length %.1f   Height %.1f   Width %.1f", part->fit_length, part->fit_height, part->fit_width));
            GuiLabel(at.down(width, LABEL_HEIGHT), part->part_id > 0 ? TextFormat("Saved as part #%d", part->part_id) : "Not saved yet");

            ////// colour, one edit per drag instead of one per frame
            Rectangle picker = at.down(width - 32, PICKER_HEIGHT);
            Rectangle picker_area = {picker.x, picker.y, width, picker.height};     // with the hue bar beside it
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), picker_area)) picking = true;
            if (!picking) picked = To_Color(part->color);
            GuiColorPicker(picker, NULL, &picked);
            if (picking && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
                picking = false;
                bench.recolor((PartType)selected, To_Part_Color(picked));
            }

            Cursor buttons = {at.x, at.y};
            float half = (width - GAP) / 2;
            if (GuiButton(buttons.right(half), "Remove")) bench.strip((PartType)selected);
            if (GuiButton(buttons.right(half), "Save Part")) bench.savePart((PartType)selected);
            at.y += CONTROL_HEIGHT + GAP;
        }

        ////// saved parts, one click equips
        GuiLabel(at.down(width, LABEL_HEIGHT), selected < 0 ? "SAVED PARTS: all slots" : TextFormat("SAVED PARTS: %s", PART_TYPE_NAMES[selected]));
        textBox(at.down(width, CONTROL_HEIGHT), saved_search, TEXT_LIMIT, saved_edit);

        vector<Gun_Part*> parts = bench.listParts(selected, SORT_ID, saved_search);
        vector<string> labels;
        int on_gun = -1;        // the row of the part that is on the gun right now
        for (size_t i = 0; i < parts.size(); i++) {
            labels.push_back("#" + to_string(parts[i]->part_id) + "  " + (selected < 0 ? string(PART_TYPE_NAMES[parts[i]->type]) + "  " : "") + parts[i]->name);
            Gun_Part* fitted = bench.tree.find(parts[i]->type);
            if (fitted != NULL && fitted->part_id == parts[i]->part_id && Same_Record(*fitted, *parts[i])) on_gun = (int)i;
        }

        Rectangle list = at.down(width, SCREEN_HEIGHT - BOTTOM_HEIGHT - GAP - at.y);
        int clicked = on_gun;
        listView(list, labels, saved_scroll, clicked);
        if (clicked >= 0 && clicked != on_gun && bench.equip(parts[clicked]->part_id)) select(parts[clicked]->type);
        if (parts.empty()) theme.write("Nothing saved for this slot yet", list.x + GAP, list.y + GAP, theme.muted);
    }

    ////// library screen

    void drawLibrary (Workbench& bench) {
        float half = (SCREEN_WIDTH - 3 * GAP) / 2;
        float list_height = SCREEN_HEIGHT - 2 * (CONTROL_HEIGHT + 2 * GAP) - STATUS_HEIGHT;

        ////// left, saved parts
        Cursor part_bar = {GAP, GAP};
        GuiLabel(part_bar.right(100), "SAVED PARTS");
        sortButton(part_bar.right(60), "Name", SORT_NAME, part_sort);
        sortButton(part_bar.right(60), "Type", SORT_TYPE, part_sort);
        sortButton(part_bar.right(50), "ID", SORT_ID, part_sort);
        textBox(part_bar.right(GAP + half - part_bar.x), part_search, TEXT_LIMIT, part_edit);

        vector<Gun_Part*> parts = bench.listParts(-1, part_sort, part_search);
        vector<string> part_labels;
        int part_active = -1;
        for (size_t i = 0; i < parts.size(); i++) {
            part_labels.push_back("#" + to_string(parts[i]->part_id) + "  " + PART_TYPE_NAMES[parts[i]->type] + "  " + parts[i]->name);
            if (parts[i]->part_id == part_selected) part_active = (int)i;
        }
        Cursor part_list = {GAP, CONTROL_HEIGHT + 2 * GAP};
        listView(part_list.down(half, list_height), part_labels, part_scroll, part_active);
        part_selected = part_active >= 0 ? parts[part_active]->part_id : 0;

        if (GuiButton(part_list.right(130), "Load into slot") && bench.equip(part_selected)) {
            select(parts[part_active]->type);       // back to the gun, with the loaded part selected
            current = SCREEN_WORKBENCH;
        }
        if (GuiButton(part_list.right(70), "Delete")) bench.deletePart(part_selected);

        ////// right, saved guns
        Cursor gun_bar = {2 * GAP + half, GAP};
        GuiLabel(gun_bar.right(100), "SAVED GUNS");
        sortButton(gun_bar.right(60), "Name", SORT_NAME, gun_sort);
        sortButton(gun_bar.right(50), "ID", SORT_ID, gun_sort);
        textBox(gun_bar.right(160), gun_search, TEXT_LIMIT, gun_edit);
        GunNode* first = bench.guns.find(compare_first);
        GuiLabel(gun_bar.right(SCREEN_WIDTH - GAP - gun_bar.x), first != NULL ? TextFormat("A: %s", first->name.c_str()) : "A: not marked");

        vector<GunNode*> guns = bench.listGuns(gun_sort, gun_search);
        vector<string> gun_labels;
        int gun_active = -1;
        for (size_t i = 0; i < guns.size(); i++) {
            gun_labels.push_back("#" + to_string(guns[i]->gun_id) + "  " + guns[i]->name);
            if (guns[i]->gun_id == gun_selected) gun_active = (int)i;
        }
        Cursor gun_list = {2 * GAP + half, CONTROL_HEIGHT + 2 * GAP};
        listView(gun_list.down(half, list_height), gun_labels, gun_scroll, gun_active);
        gun_selected = gun_active >= 0 ? guns[gun_active]->gun_id : 0;

        GunNode* gun = bench.guns.find(gun_selected);
        if (GuiButton(gun_list.right(80), "Previous") && bench.guns.head != NULL) gun_selected = (gun != NULL ? bench.guns.prev(gun) : bench.guns.tail)->gun_id;
        if (GuiButton(gun_list.right(60), "Next") && bench.guns.head != NULL)     gun_selected = (gun != NULL ? bench.guns.next(gun) : bench.guns.head)->gun_id;
        if (GuiButton(gun_list.right(60), "Load") && bench.loadGun(gun_selected)) {
            setText(gun_name, TEXT_LIMIT, gun->name);
            setText(seed_text, TEXT_LIMIT, gun->seed);
            current = SCREEN_WORKBENCH;
        }
        if (GuiButton(gun_list.right(70), "Delete")) bench.deleteGun(gun_selected);
        if (GuiButton(gun_list.right(70), "Mark A")) compare_first = gun_selected;
        if (GuiButton(gun_list.right(80), "Compare")) openCompare(bench, first, bench.guns.find(gun_selected));
        if (GuiButton(gun_list.right(60), "Back")) current = SCREEN_WORKBENCH;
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
        for (int i = 0; i < 2; i++) {
            Viewport3D& view = compare_view[i];
            GuiLabel({view.bounds.x, GAP, view.bounds.width - 80, CONTROL_HEIGHT}, compare_name[i].c_str());
            view.draw(compare_tree[i], -1, compare_revision, theme);

            ////// slot table
            float y = view.bounds.y + view.bounds.height + GAP;
            for (int slot = 0; slot < PART_TYPE_COUNT; slot++) {
                Gun_Part* part = compare_tree[i].find((PartType)slot);
                theme.write(PART_TYPE_NAMES[slot], view.bounds.x, y, theme.muted);
                theme.write(part != NULL ? part->name.c_str() : "(empty)", view.bounds.x + 100, y, part != NULL ? theme.text : theme.muted);
                y += TABLE_ROW;
            }
        }
        if (GuiButton({SCREEN_WIDTH - 60 - GAP, GAP, 60, CONTROL_HEIGHT}, "Back")) current = SCREEN_LIBRARY;
    }
};
