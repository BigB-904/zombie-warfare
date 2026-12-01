#pragma once
// Theme inventory: the themes live in a self-balancing AVL tree keyed by
// theme ID. The Themes menu lists them with an in-order traversal, so they
// always come out sorted by ID however they were inserted.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

struct Theme {
    int idTheme = 0;
    std::string name;
    std::string description;
    // Colours as 0xRRGGBBAA
    std::uint32_t background = 0x101418ff;
    std::uint32_t land = 0x3a5f8fff;
    std::uint32_t trail = 0xd9a441ff;
    std::uint32_t player = 0xffffffff;
    std::uint32_t land2 = 0x8f3a5fff;
    std::uint32_t trail2 = 0x41d9c2ff;
    std::uint32_t zombie = 0x7fd13bff;

    bool operator<(const Theme& other) const { return idTheme < other.idTheme; }
    bool operator>(const Theme& other) const { return idTheme > other.idTheme; }
    bool operator==(const Theme& other) const { return idTheme == other.idTheme; }
};

class Node {
public:
    Theme theme;
    Node* left = nullptr;
    Node* right = nullptr;
    int height = 1;

    explicit Node(const Theme& th) : theme(th) {}
};

class AVL {
public:
    AVL() = default;
    ~AVL() { deleteTree(root); }
    AVL(const AVL&) = delete;             // the tree owns its nodes
    AVL& operator=(const AVL&) = delete;

    void insert(const Theme& key) { root = insert(root, key); }

    Theme* search(int idTheme) {
        Node* found = search(root, idTheme);
        return found ? &found->theme : nullptr;
    }

    // All themes in ID order (in-order traversal)
    std::vector<Theme> inOrder() const {
        std::vector<Theme> out;
        inOrder(root, out);
        return out;
    }

    int height() const { return height(root); }

private:
    Node* root = nullptr;

    static int height(const Node* node) { return node ? node->height : 0; }
    static int balanceCheck(const Node* node) { return node ? height(node->left) - height(node->right) : 0; }
    static void updateHeight(Node* node) { node->height = 1 + std::max(height(node->left), height(node->right)); }

    static Node* rotateRight(Node* y) {
        Node* x = y->left;
        Node* temp = x->right;
        x->right = y;
        y->left = temp;
        updateHeight(y);
        updateHeight(x);
        return x;
    }

    static Node* rotateLeft(Node* x) {
        Node* y = x->right;
        Node* temp = y->left;
        y->left = x;
        x->right = temp;
        updateHeight(x);
        updateHeight(y);
        return y;
    }

    static Node* insert(Node* node, const Theme& key) {
        if (node == nullptr) return new Node(key);
        if (key < node->theme)
            node->left = insert(node->left, key);
        else if (key > node->theme)
            node->right = insert(node->right, key);
        else
            return node;   // IDs are unique

        updateHeight(node);
        const int balance = balanceCheck(node);

        if (balance > 1 && key < node->left->theme) return rotateRight(node);    // left-left
        if (balance < -1 && key > node->right->theme) return rotateLeft(node);   // right-right
        if (balance > 1 && key > node->left->theme) {                            // left-right
            node->left = rotateLeft(node->left);
            return rotateRight(node);
        }
        if (balance < -1 && key < node->right->theme) {                          // right-left
            node->right = rotateRight(node->right);
            return rotateLeft(node);
        }
        return node;
    }

    static Node* search(Node* node, int idTheme) {
        while (node && node->theme.idTheme != idTheme)
            node = (idTheme < node->theme.idTheme) ? node->left : node->right;
        return node;
    }

    static void inOrder(const Node* node, std::vector<Theme>& out) {
        if (!node) return;
        inOrder(node->left, out);
        out.push_back(node->theme);
        inOrder(node->right, out);
    }

    static void deleteTree(Node* node) {
        if (!node) return;
        deleteTree(node->left);
        deleteTree(node->right);
        delete node;
    }
};
