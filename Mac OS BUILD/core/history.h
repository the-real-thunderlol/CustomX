#pragma once
#include "gun.h"
using namespace std;

const int HISTORY_LIMIT = 50;

enum CommandKind { CMD_EQUIP, CMD_SWAP, CMD_REMOVE, CMD_RECOLOR, CMD_CLEAR, CMD_GENERATE, CMD_LOAD };

// one reversible edit
struct EditCommand {
    CommandKind kind = CMD_EQUIP;
    PartType slot = RECEIVER;
    Gun_Part oldPart;
    Gun_Part newPart;
    Part_Color oldColor;
    Part_Color newColor;
    Gun_Snapshot before;    // whole gun, so an edit that touches several slots still reverses in one step
    Gun_Snapshot after;
};

// fixed array used as a ring, so dropping the oldest command costs nothing
struct CommandStack {
    EditCommand items[HISTORY_LIMIT];
    int base = 0;   // where the oldest command sits
    int top  = 0;   // how many commands are held

    bool isFull () {
        return top == HISTORY_LIMIT;
    }

    bool isEmpty () {
        return top == 0;
    }

    // false when the oldest command had to be discarded to make room
    bool push (const EditCommand& command) {
        bool kept_all = !isFull();
        if (!kept_all) {
            base = (base + 1) % HISTORY_LIMIT;
            top--;
        }
        items[(base + top) % HISTORY_LIMIT] = command;
        top++;
        return kept_all;
    }

    bool pop (EditCommand& command) {
        if (isEmpty()) return false;
        top--;
        command = items[(base + top) % HISTORY_LIMIT];
        return true;
    }

    void clear () {
        base = 0;
        top = 0;
    }
};

struct HistoryStacks {
    CommandStack undoStack;
    CommandStack redoStack;

    // false when the undo stack was full and lost its oldest command
    bool record (const EditCommand& command) {
        redoStack.clear();
        return undoStack.push(command);
    }

    bool undo (WeaponTree& tree) {
        EditCommand command;
        if (!undoStack.pop(command)) return false;
        tree.restore(command.before);
        redoStack.push(command);
        return true;
    }

    bool redo (WeaponTree& tree) {
        EditCommand command;
        if (!redoStack.pop(command)) return false;
        tree.restore(command.after);
        undoStack.push(command);
        return true;
    }
};
