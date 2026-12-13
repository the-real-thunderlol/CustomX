#pragma once
#include "gun.h"
using namespace std;

struct AvlNode {
    Gun_Part data;
    int height = 1;
    AvlNode* left  = NULL;
    AvlNode* right = NULL;
};

// saved-part catalogue, keyed by part ID
struct AttachmentAVL {
    AvlNode* root = NULL;
    int size = 0;

    static int height (AvlNode* node) {
        return node == NULL ? 0 : node->height;
    }

    static int balance (AvlNode* node) {
        return node == NULL ? 0 : height(node->left) - height(node->right);
    }

    static void update (AvlNode* node) {
        int left = height(node->left);
        int right = height(node->right);
        node->height = 1 + (left > right ? left : right);
    }

    // left-left heavy, rotate right
    static AvlNode* rotateLL (AvlNode* node) {
        AvlNode* pivot = node->left;
        node->left = pivot->right;
        pivot->right = node;
        update(node);
        update(pivot);
        return pivot;
    }

    // right-right heavy, rotate left
    static AvlNode* rotateRR (AvlNode* node) {
        AvlNode* pivot = node->right;
        node->right = pivot->left;
        pivot->left = node;
        update(node);
        update(pivot);
        return pivot;
    }

    static AvlNode* rotateLR (AvlNode* node) {
        node->left = rotateRR(node->left);
        return rotateLL(node);
    }

    static AvlNode* rotateRL (AvlNode* node) {
        node->right = rotateLL(node->right);
        return rotateRR(node);
    }

    static AvlNode* rebalance (AvlNode* node) {
        update(node);
        if (balance(node) > 1)  return balance(node->left)  >= 0 ? rotateLL(node) : rotateLR(node);
        if (balance(node) < -1) return balance(node->right) <= 0 ? rotateRR(node) : rotateRL(node);
        return node;
    }

    AvlNode* insertAt (AvlNode* node, const Gun_Part& part) {
        if (node == NULL) {
            LIVE_NODES++;
            size++;
            AvlNode* leaf = new AvlNode;
            leaf->data = part;
            return leaf;
        }
        if (part.part_id < node->data.part_id)      node->left  = insertAt(node->left, part);
        else if (part.part_id > node->data.part_id) node->right = insertAt(node->right, part);
        else                                        node->data  = part;     // same ID, replace the record
        return rebalance(node);
    }

    AvlNode* removeAt (AvlNode* node, int part_id, bool& removed) {
        if (node == NULL) return NULL;
        if (part_id < node->data.part_id)      node->left  = removeAt(node->left, part_id, removed);
        else if (part_id > node->data.part_id) node->right = removeAt(node->right, part_id, removed);
        else {
            removed = true;
            if (node->left == NULL || node->right == NULL) {    // at most one child, it takes the place
                AvlNode* child = node->left != NULL ? node->left : node->right;
                LIVE_NODES--;
                size--;
                delete node;
                return child;
            }
            AvlNode* successor = node->right;                   // two children, pull up the next ID
            while (successor->left != NULL) successor = successor->left;
            node->data = successor->data;
            node->right = removeAt(node->right, successor->data.part_id, removed);
        }
        return rebalance(node);
    }

    template <typename Visitor>
    static void inorderAt (AvlNode* node, Visitor& visit) {
        if (node == NULL) return;
        inorderAt(node->left, visit);
        visit(node->data);
        inorderAt(node->right, visit);
    }

    static void freeAt (AvlNode* node) {
        if (node == NULL) return;
        freeAt(node->left);
        freeAt(node->right);
        LIVE_NODES--;
        delete node;
    }

    /////////////////////////////////////////////////////////////

    void insert (const Gun_Part& part) {
        root = insertAt(root, part);
    }

    bool remove (int part_id) {
        bool removed = false;
        root = removeAt(root, part_id, removed);
        return removed;
    }

    Gun_Part* search (int part_id) {
        AvlNode* node = root;
        while (node != NULL && node->data.part_id != part_id) {
            node = part_id < node->data.part_id ? node->left : node->right;
        }
        return node == NULL ? NULL : &node->data;
    }

    // ascending part ID
    template <typename Visitor>
    void inorder (Visitor visit) {
        inorderAt(root, visit);
    }

    int maxId () {
        AvlNode* node = root;
        while (node != NULL && node->right != NULL) node = node->right;
        return node == NULL ? 0 : node->data.part_id;
    }

    void clear () {
        freeAt(root);
        root = NULL;
        size = 0;
    }
};
