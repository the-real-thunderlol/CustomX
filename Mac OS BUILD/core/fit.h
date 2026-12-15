#pragma once
#include "gun.h"
#include "log.h"
#include "tables.h"
#include <string>
#include <vector>
using namespace std;

const float FIT_EPSILON   = 0.001f;
const float BORE_WALL     = 8;      // F3, handguard bore is this much smaller than the handguard
const float MUZZLE_LIP    = 4;      // F4, muzzle is at least this much bigger than the barrel
const float RECEIVER_EDGE = 10;     // F5, receiver underside kept clear of hangers
const float EXPLODE_GAP   = 40;

// resizes the fitted dimensions so neighbouring parts match, the rolled ones stay as they are
struct FitPass {
    static void matchConnector (Gun_Part* mount, Gun_Part* part) {
        if (part == NULL) return;
        part->fit_height = mount->fit_height;
        part->fit_width  = mount->fit_width;
    }

    static void clampMax (float& value, float limit) {
        if (value > limit) value = limit;
    }

    // F8, nothing on the top or bottom of a host is wider than the host
    static void boundHangers (Gun_Part* host) {
        for (int link = LINK_TOP; link < LINK_COUNT; link++) {
            Gun_Part* hanger = Link_Ref(host, (Link)link);
            if (hanger != NULL) clampMax(hanger->fit_width, host->fit_width);
        }
    }

    static void run (WeaponTree& tree, const PartTypeTable& types, Log& log) {
        Gun_Part* part[PART_TYPE_COUNT];
        float before[PART_TYPE_COUNT][3] = {};
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            part[i] = tree.find((PartType)i);
            if (part[i] == NULL) continue;
            before[i][0] = part[i]->fit_length;
            before[i][1] = part[i]->fit_height;
            before[i][2] = part[i]->fit_width;
            part[i]->fit_length = part[i]->length;
            part[i]->fit_height = part[i]->height;
            part[i]->fit_width  = part[i]->width;
        }

        Gun_Part* receiver = part[RECEIVER];
        if (receiver == NULL) return;
        Gun_Part* handguard = part[HANDGUARD];
        Gun_Part* barrel = part[BARREL];

        ////// spine, receiver outward
        matchConnector(receiver, part[STOCK]);          // F1
        matchConnector(receiver, handguard);            // F2

        if (barrel != NULL && handguard != NULL) {      // F3, through the handguard bore
            clampMax(barrel->fit_height, handguard->fit_height - BORE_WALL);
            clampMax(barrel->fit_width,  handguard->fit_width  - BORE_WALL);
        }
        else if (barrel != NULL) {                      // F3, straight on the receiver
            clampMax(barrel->fit_height, receiver->fit_height);
            clampMax(barrel->fit_width,  receiver->fit_width);
        }

        Gun_Part* muzzle = part[MUZZLE];
        if (muzzle != NULL && barrel != NULL) {         // F4
            if (muzzle->fit_height < barrel->fit_height + MUZZLE_LIP) muzzle->fit_height = barrel->fit_height + MUZZLE_LIP;
            if (muzzle->fit_width  < barrel->fit_width  + MUZZLE_LIP) muzzle->fit_width  = barrel->fit_width  + MUZZLE_LIP;
        }

        ////// hangers
        float under = 0;                                // F5, magazine, trigger and grip share the underside
        for (Gun_Part* hanger : receiver->Part_Bottom) {
            if (hanger != NULL) under += hanger->fit_length;
        }
        float room = receiver->fit_length - RECEIVER_EDGE;
        if (under > room + FIT_EPSILON) {
            for (Gun_Part* hanger : receiver->Part_Bottom) {
                if (hanger != NULL) hanger->fit_length *= room / under;
            }
        }

        if (part[OPTIC] != NULL) clampMax(part[OPTIC]->fit_length, receiver->fit_length);                           // F6
        if (part[FOREGRIP] != NULL && handguard != NULL) clampMax(part[FOREGRIP]->fit_length, handguard->fit_length / 4);  // F7

        boundHangers(receiver);                         // F8
        if (handguard != NULL) boundHangers(handguard);

        ////// F9, the mount wins over the range, say so once when it happens
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            if (part[i] == NULL) continue;
            const DimensionRange& range = types.ranges[i];
            float fitted[3] = {part[i]->fit_length, part[i]->fit_height, part[i]->fit_width};
            float low[3]    = {range.min_length, range.min_height, range.min_width};
            float high[3]   = {range.max_length, range.max_height, range.max_width};
            for (int k = 0; k < 3; k++) {
                if (Outside(fitted[k], low[k], high[k]) && fitted[k] != before[i][k]) {
                    log.warn(string(PART_TYPE_NAMES[i]) + " resized outside its range to fit its mount");
                    break;
                }
            }
        }
    }
};

/////////////////////////////////////////////////////////////

// rear-bottom-centre of a part, x forward along the bore, y up, z sideways
struct Position {
    float x = 0;
    float y = 0;
    float z = 0;
};

struct Bounds {
    Position min;
    Position max;
};

// one part and where it sits, what the viewport and the exporters work from
struct Placed_Part {
    Gun_Part* part;
    Position at;
};

struct Layout {
    // gap 0 is the assembled layout, a gap pushes every part away from its mount
    static Position place (WeaponTree& tree, PartType type, float gap) {
        Position at;
        Gun_Part* part = tree.find(type);
        Gun_Part* receiver = tree.receiver;
        if (part == NULL || part == receiver) return at;

        Mount mount = MOUNTS[type];
        float bore_y = receiver->fit_height / 2;

        if (mount.link == LINK_FRONT) {                 // handguard, barrel, muzzle, chained forward
            Gun_Part* host = part->Part_Back;
            at.x = place(tree, host->type, gap).x + host->fit_length + gap;
            at.y = bore_y - part->fit_height / 2;
        }
        else if (mount.link == LINK_BACK) {             // stock
            at.x = -part->fit_length - gap;
            at.y = bore_y - part->fit_height / 2;
        }
        else if (mount.link == LINK_TOP) {              // optic, centred along the receiver
            at.x = (receiver->fit_length - part->fit_length) / 2;
            at.y = receiver->fit_height + gap;
        }
        else if (mount.host == RECEIVER) {              // magazine, trigger, grip, front to rear
            int index = mount.link - LINK_BOTTOM0;
            at.x = receiver->fit_length - RECEIVER_EDGE / 2 + gap * (1 - index);
            for (int i = 0; i <= index; i++) {
                if (receiver->Part_Bottom[i] != NULL) at.x -= receiver->Part_Bottom[i]->fit_length;
            }
            at.y = -part->fit_height - gap;
        }
        else {                                          // foregrip, centred under the handguard
            Gun_Part* host = part->Part_Top;
            Position host_at = place(tree, host->type, gap);
            at.x = host_at.x + (host->fit_length - part->fit_length) / 2;
            at.y = host_at.y - part->fit_height - gap;
        }
        return at;
    }

    static Position assembled (WeaponTree& tree, PartType type) {
        return place(tree, type, 0);
    }

    static Position exploded (WeaponTree& tree, PartType type, float gap) {
        return place(tree, type, gap);
    }

    static vector<Placed_Part> placeAll (WeaponTree& tree, float gap) {
        vector<Placed_Part> placed;
        tree.preorder([&](Gun_Part* part) { placed.push_back({part, place(tree, part->type, gap)}); });
        return placed;
    }

    static Bounds bounds (const Placed_Part& placed) {
        const Gun_Part& part = *placed.part;
        Bounds box;
        box.min = {placed.at.x, placed.at.y, placed.at.z - part.fit_width / 2};
        box.max = {placed.at.x + part.fit_length, placed.at.y + part.fit_height, placed.at.z + part.fit_width / 2};
        return box;
    }

    // touching faces do not count
    static bool intersect (const Bounds& a, const Bounds& b) {
        return a.min.x < b.max.x - FIT_EPSILON && b.min.x < a.max.x - FIT_EPSILON
            && a.min.y < b.max.y - FIT_EPSILON && b.min.y < a.max.y - FIT_EPSILON
            && a.min.z < b.max.z - FIT_EPSILON && b.min.z < a.max.z - FIT_EPSILON;
    }
};
