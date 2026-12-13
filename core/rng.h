#pragma once
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
using namespace std;

// seed text -> FNV-1a 64 -> xorshift64*, same text gives the same rolls on every machine
struct Rng {
    uint64_t state;

    Rng (const string& seedText) {
        state = fnv1a(seedText);
        if (state == 0) state = 0x9E3779B97F4A7C15ULL;  // xorshift cannot leave zero
    }

    static uint64_t fnv1a (const string& text) {
        uint64_t hash = 0xCBF29CE484222325ULL;
        for (unsigned char c : text) {
            hash ^= c;
            hash *= 0x100000001B3ULL;
        }
        return hash;
    }

    uint64_t next () {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        return state * 0x2545F4914F6CDD1DULL;
    }

    // top 24 bits, so the float holds it exactly
    float range (float lo, float hi) {
        return lo + (hi - lo) * ((next() >> 40) / 16777216.0f);
    }
};

// what an empty seed box turns into
string Random_Seed () {
    Rng rng(to_string(chrono::high_resolution_clock::now().time_since_epoch().count()));
    char text[16];
    snprintf(text, sizeof(text), "%08X", (unsigned)(rng.next() >> 32));
    return text;
}
