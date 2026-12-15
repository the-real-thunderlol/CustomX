#pragma once
#include "gun.h"
#include "rng.h"
#include "tables.h"
#include <cmath>
#include <string>
using namespace std;

struct Generator {
    // whole units
    static float roll (Rng& rng, float lo, float hi) {
        return floorf(rng.range(lo, hi) + 0.5f);
    }

    static Gun_Part rollPart (PartType type, Rng& rng, const PartTypeTable& types) {
        const DimensionRange& range = types.ranges[type];
        Gun_Part part;
        part.type = type;
        part.length = roll(rng, range.min_length, range.max_length);
        part.height = roll(rng, range.min_height, range.max_height);
        part.width  = roll(rng, range.min_width,  range.max_width);

        float shade = rng.range(35, 120);               // dark base with a small tint per channel
        part.color.r = (unsigned char)(shade + rng.range(0, 30));
        part.color.g = (unsigned char)(shade + rng.range(0, 30));
        part.color.b = (unsigned char)(shade + rng.range(0, 30));
        return part;
    }

    // all ten slots, rolled in enum order
    static void generateWeapon (WeaponTree& tree, Rng& rng, const PartTypeTable& types, const string& seed) {
        tree.clear();
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            Gun_Part part = rollPart((PartType)i, rng, types);
            part.name = string(PART_TYPE_NAMES[i]) + " " + seed;
            part.seed = seed;
            tree.add(part);
        }
    }
};
