#pragma once
#include <string>
using namespace std;

// the ten component types, one slot each
enum PartType { RECEIVER, BARREL, MAGAZINE, TRIGGER, GRIP, STOCK, MUZZLE, OPTIC, HANDGUARD, FOREGRIP, PART_TYPE_COUNT };
const char* PART_TYPE_NAMES[PART_TYPE_COUNT] = {"Receiver", "Barrel", "Magazine", "Trigger", "Grip", "Stock", "Muzzle", "Optic", "Handguard", "Foregrip"};

// the pointer on the mount that a part hangs from
enum Link { LINK_FRONT, LINK_BACK, LINK_TOP, LINK_BOTTOM0, LINK_BOTTOM1, LINK_BOTTOM2, LINK_COUNT };
const char* LINK_NAMES[LINK_COUNT] = {"Front", "Back", "Top", "Bottom0", "Bottom1", "Bottom2"};

// index of text in a name table, -1 when it is not there
int Find_Name (const char* const names[], int count, const string& text) {
    for (int i = 0; i < count; i++) {
        if (text == names[i]) return i;
    }
    return -1;
}

// where every part mounts, the one table behind linking, rules and layout
struct Mount {
    PartType host;
    Link link;
};
const Mount MOUNTS[PART_TYPE_COUNT] = {
    {RECEIVER,  LINK_COUNT},    // receiver, the base, mounts on nothing
    {RECEIVER,  LINK_FRONT},    // barrel, main component, sits on the handguard when one exists
    {RECEIVER,  LINK_BOTTOM0},  // magazine, main component, front of the receiver underside
    {RECEIVER,  LINK_BOTTOM1},  // trigger, main component, middle of the receiver underside
    {RECEIVER,  LINK_BOTTOM2},  // grip, main component, rear of the receiver underside
    {RECEIVER,  LINK_BACK},     // stock, optional
    {BARREL,    LINK_FRONT},    // muzzle, optional
    {RECEIVER,  LINK_TOP},      // optic, optional
    {RECEIVER,  LINK_FRONT},    // handguard, optional, sits between barrel and receiver
    {HANDGUARD, LINK_BOTTOM0},  // foregrip, optional, needs the handguard to exist
};

struct Part_Color {
    unsigned char r = 0x4A;
    unsigned char g = 0x4A;
    unsigned char b = 0x4A;
    unsigned char a = 0xFF;
};

bool Same_Color (Part_Color a, Part_Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// gun component
struct Gun_Part {
    int part_id = 0;                // 0 until the part is saved to the catalogue
    PartType type = RECEIVER;
    string name;
    float length = 0;               // along the bore axis, as rolled or saved
    float height = 0;
    float width = 0;
    Part_Color color;
    string seed;
    string created;
    float fit_length = 0;           // what the fit pass leaves on this gun
    float fit_height = 0;
    float fit_width = 0;
    Gun_Part* Part_Front  = NULL;
    Gun_Part* Part_Back   = NULL;
    Gun_Part* Part_Top    = NULL;
    Gun_Part* Part_Bottom[3] = {NULL, NULL, NULL}; // needed an array here cuz magizine, trigger and grip
};

// same saved record, ignoring where it is linked and how it was fitted
bool Same_Record (const Gun_Part& a, const Gun_Part& b) {
    return a.type == b.type && a.name == b.name && a.length == b.length && a.height == b.height
        && a.width == b.width && Same_Color(a.color, b.color);
}

/////////////////////////////////////////////////////////////

int LIVE_NODES = 0;     // every tree, AVL and list node alive, must be 0 at exit

Gun_Part*& Link_Ref (Gun_Part* part, Link link) {
    if (link == LINK_FRONT) return part->Part_Front;
    if (link == LINK_BACK)  return part->Part_Back;
    if (link == LINK_TOP)   return part->Part_Top;
    return part->Part_Bottom[link - LINK_BOTTOM0];
}

// the link a mounted part uses to point back at its mount
Link Opposite (Link link) {
    if (link == LINK_FRONT) return LINK_BACK;
    if (link == LINK_BACK)  return LINK_FRONT;
    if (link == LINK_TOP)   return LINK_BOTTOM0;
    return LINK_TOP;
}

void Attach (Gun_Part* host, Link link, Gun_Part* part) {
    Link_Ref(host, link) = part;
    Link_Ref(part, Opposite(link)) = host;
}

void Clear_Links (Gun_Part& part) {
    for (int i = 0; i < LINK_COUNT; i++) Link_Ref(&part, (Link)i) = NULL;
}

Gun_Part* New_Part (const Gun_Part& data) {
    LIVE_NODES++;
    Gun_Part* part = new Gun_Part(data);
    Clear_Links(*part);
    return part;
}

template <typename Visitor>
void Preorder (Gun_Part* part, Gun_Part* parent, Visitor& visit) {
    if (part == NULL) return;
    visit(part);
    for (int i = 0; i < LINK_COUNT; i++) {
        Gun_Part* child = Link_Ref(part, (Link)i);
        if (child != parent) Preorder(child, part, visit);
    }
}

// frees a part and everything mounted on it
void Free_Tree (Gun_Part* part, Gun_Part* parent = NULL) {
    if (part == NULL) return;
    for (int i = 0; i < LINK_COUNT; i++) {
        Gun_Part* child = Link_Ref(part, (Link)i);
        if (child != parent) Free_Tree(child, part);
    }
    LIVE_NODES--;
    delete part;
}

/////////////////////////////////////////////////////////////

// a whole gun by value, what undo and redo put back
struct Gun_Snapshot {
    bool present[PART_TYPE_COUNT] = {};
    Gun_Part parts[PART_TYPE_COUNT];
};

// full gun passthrough
struct WeaponTree {
    Gun_Part* receiver = NULL;

    template <typename Visitor>
    void preorder (Visitor visit) {
        Preorder(receiver, NULL, visit);
    }

    Gun_Part* find (PartType type) {
        Gun_Part* found = NULL;
        preorder([&](Gun_Part* part) { if (part->type == type) found = part; });
        return found;
    }

    int count () {
        int total = 0;
        preorder([&](Gun_Part*) { total++; });
        return total;
    }

    bool hasRequiredParts (const bool required[]) {
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            if (required[i] && find((PartType)i) == NULL) return false;
        }
        return true;
    }

    // takes the node when it returns true, an occupied slot is a swap
    bool insert (Gun_Part* part) {
        Gun_Part* existing = find(part->type);
        if (existing != NULL) {                             // new data, same links
            for (int i = 0; i < LINK_COUNT; i++) Link_Ref(part, (Link)i) = Link_Ref(existing, (Link)i);
            *existing = *part;
            LIVE_NODES--;
            delete part;
            return true;
        }
        if (part->type == RECEIVER) {
            receiver = part;
            return true;
        }

        Mount mount = MOUNTS[part->type];
        Gun_Part* host = find(mount.host);
        if (host == NULL) return false;
        if (part->type == BARREL && host->Part_Front != NULL) host = host->Part_Front;  // handguard exists, barrel sits on it

        Gun_Part* displaced = Link_Ref(host, mount.link);   // the barrel, when a handguard arrives between it and the receiver
        Attach(host, mount.link, part);
        if (displaced != NULL) Attach(part, mount.link, displaced);
        return true;
    }

    // makes the node itself, false when the mount is absent
    bool add (const Gun_Part& data) {
        Gun_Part* part = New_Part(data);
        if (insert(part)) return true;
        Free_Tree(part);
        return false;
    }

    // detaches the part together with everything mounted on it, the caller frees it
    Gun_Part* remove (PartType type) {
        Gun_Part* part = find(type);
        if (part == NULL) return NULL;
        if (part == receiver) {
            receiver = NULL;
            return part;
        }

        Link link = MOUNTS[type].link;
        Gun_Part* host = Link_Ref(part, Opposite(link));
        Link_Ref(host, link) = NULL;
        Link_Ref(part, Opposite(link)) = NULL;

        if (type == HANDGUARD && part->Part_Front != NULL) {    // no handguard, barrel goes back on the receiver
            Gun_Part* barrel = part->Part_Front;
            part->Part_Front = NULL;
            Attach(host, link, barrel);
        }
        return part;
    }

    void clear () {
        Free_Tree(receiver);
        receiver = NULL;
    }

    Gun_Snapshot snapshot () {
        Gun_Snapshot snap;
        preorder([&](Gun_Part* part) {
            snap.present[part->type] = true;
            snap.parts[part->type] = *part;
            Clear_Links(snap.parts[part->type]);
        });
        return snap;
    }

    // enum order puts every mount in before the parts that hang on it
    void restore (const Gun_Snapshot& snap) {
        clear();
        for (int i = 0; i < PART_TYPE_COUNT; i++) {
            if (snap.present[i]) add(snap.parts[i]);
        }
    }
};
