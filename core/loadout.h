#pragma once
#include "gun.h"
#include <string>
using namespace std;

// one saved gun
struct GunNode {
    int gun_id = 0;
    string name;
    string seed;
    string created;
    int partIds[PART_TYPE_COUNT] = {};  // catalogue ID per slot, 0 = empty slot
    GunNode* prev = NULL;
    GunNode* next = NULL;
};

// saved guns, doubly linked in save order
struct LoadoutList {
    GunNode* head = NULL;
    GunNode* tail = NULL;
    int size = 0;

    GunNode* append (const GunNode& record) {
        LIVE_NODES++;
        size++;
        GunNode* node = new GunNode(record);
        node->prev = tail;
        node->next = NULL;
        if (tail != NULL) tail->next = node;
        else              head = node;
        tail = node;
        return node;
    }

    GunNode* find (int gun_id) {
        GunNode* node = head;
        while (node != NULL && node->gun_id != gun_id) node = node->next;
        return node;
    }

    GunNode* findByName (const string& name) {
        GunNode* node = head;
        while (node != NULL && node->name != name) node = node->next;
        return node;
    }

    bool remove (int gun_id) {
        GunNode* node = find(gun_id);
        if (node == NULL) return false;
        if (node->prev != NULL) node->prev->next = node->next;
        else                    head = node->next;
        if (node->next != NULL) node->next->prev = node->prev;
        else                    tail = node->prev;
        LIVE_NODES--;
        size--;
        delete node;
        return true;
    }

    // both wrap around, so Next and Previous cycle
    GunNode* next (GunNode* node) {
        return node->next != NULL ? node->next : head;
    }

    GunNode* prev (GunNode* node) {
        return node->prev != NULL ? node->prev : tail;
    }

    int maxId () {
        int highest = 0;
        for (GunNode* node = head; node != NULL; node = node->next) {
            if (node->gun_id > highest) highest = node->gun_id;
        }
        return highest;
    }

    void clear () {
        while (head != NULL) remove(head->gun_id);
    }
};
