#pragma once
#include "gun.h"
#include "rng.h"
#include "tables.h"
#include <cmath>
#include <string>
using namespace std;

// a finish a builder would actually order: anodised metal, darker steel, polymer furniture
struct Palette {
    const char* name;
    Part_Color metal;       // receiver, the anodised aluminium
    Part_Color steel;       // barrel, muzzle, trigger, darker parkerised or nitrided steel
    Part_Color furniture;   // stock, handguard, magazine, grip, optic, foregrip
};

const Palette PALETTES[] = {
    {"Stealth gunmetal",     {0x2C, 0x2E, 0x31, 0xFF}, {0x1C, 0x1D, 0x1F, 0xFF}, {0x36, 0x38, 0x3B, 0xFF}},
    {"Black and FDE",        {0x2A, 0x2B, 0x2D, 0xFF}, {0x1E, 0x1F, 0x20, 0xFF}, {0x9E, 0x84, 0x60, 0xFF}},
    {"Black and OD green",   {0x2A, 0x2B, 0x2D, 0xFF}, {0x1E, 0x1F, 0x20, 0xFF}, {0x56, 0x5B, 0x3F, 0xFF}},
    {"Wolf grey",            {0x4E, 0x52, 0x56, 0xFF}, {0x2A, 0x2C, 0x2E, 0xFF}, {0x6C, 0x70, 0x74, 0xFF}},
    {"Tungsten and charcoal",{0x5E, 0x5D, 0x59, 0xFF}, {0x2E, 0x2F, 0x31, 0xFF}, {0x3A, 0x3B, 0x3D, 0xFF}},
    {"FDE and coyote",       {0x8E, 0x77, 0x58, 0xFF}, {0x24, 0x25, 0x26, 0xFF}, {0x7A, 0x66, 0x4A, 0xFF}},
};
const int PALETTE_COUNT = sizeof(PALETTES) / sizeof(PALETTES[0]);

enum Tone { TONE_METAL, TONE_STEEL, TONE_FURNITURE };
const Tone PART_TONES[PART_TYPE_COUNT] = {
    TONE_METAL,      // receiver
    TONE_STEEL,      // barrel
    TONE_FURNITURE,  // magazine
    TONE_STEEL,      // trigger
    TONE_FURNITURE,  // grip
    TONE_FURNITURE,  // stock
    TONE_STEEL,      // muzzle
    TONE_FURNITURE,  // optic
    TONE_FURNITURE,  // handguard
    TONE_FURNITURE,  // foregrip
};

struct Generator {
    // whole units
    static float roll (Rng& rng, float lo, float hi) {
        return floorf(rng.range(lo, hi) + 0.5f);
    }

    static int rollPalette (Rng& rng) {
        int index = (int)rng.range(0, (float)PALETTE_COUNT);
        return index < PALETTE_COUNT ? index : PALETTE_COUNT - 1;
    }

    // the part's tone from the palette, nudged a few steps so parts read as separate pieces
    static Part_Color shade (PartType type, int palette, Rng& rng) {
        const Palette& p = PALETTES[palette];
        Tone tone = PART_TONES[type];
        Part_Color base = tone == TONE_METAL ? p.metal : tone == TONE_STEEL ? p.steel : p.furniture;
        float nudge = floorf(rng.range(-6, 6) + 0.5f);
        unsigned char* channel[3] = {&base.r, &base.g, &base.b};
        for (unsigned char* c : channel) {
            float value = *c + nudge;
            *c = (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
        }
        return base;
    }

    static Gun_Part rollDimensions (PartType type, Rng& rng, const PartTypeTable& types) {
        const DimensionRange& range = types.ranges[type];
        Gun_Part part;
        part.type = type;
        part.length = roll(rng, range.min_length, range.max_length);
        part.height = roll(rng, range.min_height, range.max_height);
        part.width  = roll(rng, range.min_width,  range.max_width);
        return part;
    }

    // colour always takes four draws, as it did before palettes: the same seed keeps rolling the same sizes
    static const int COLOR_DRAWS = 4;
    static void skip (Rng& rng, int draws) {
        for (int i = 0; i < draws; i++) rng.next();
    }

    // one part on its own: its own numbers pick the palette too
    static Gun_Part rollPart (PartType type, Rng& rng, const PartTypeTable& types) {
        Gun_Part part = rollDimensions(type, rng, types);
        part.color = shade(type, rollPalette(rng), rng);
        skip(rng, COLOR_DRAWS - 2);
        return part;
    }

    // all ten slots, rolled in enum order, one palette for the whole build
    static void generateWeapon (WeaponTree& tree, Rng& rng, const PartTypeTable& types, const string& seed) {
        tree.clear();
        Rng finish(seed + ":palette");
        int palette = rollPalette(finish);
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            Gun_Part part = rollDimensions((PartType)i, rng, types);
            part.color = shade((PartType)i, palette, rng);
            skip(rng, COLOR_DRAWS - 1);
            part.name = string(PART_TYPE_NAMES[i]) + " " + seed;
            part.seed = seed;
            tree.add(part);
        }
    }
};
