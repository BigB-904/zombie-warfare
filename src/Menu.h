#pragma once
// One vertical menu class for every screen. The original had a separate,
// nearly identical class per screen, and some of them let the selection run
// past the end of their text array.
#include <string>
#include <utility>
#include <vector>

#include "gfx.h"

class Menu {
public:
    Menu() = default;
    explicit Menu(std::vector<std::string> items) : items_(std::move(items)) {}

    void setItems(std::vector<std::string> items) {
        items_ = std::move(items);
        if (selected_ >= (int)items_.size()) selected_ = 0;
    }
    void up() { if (selected_ > 0) selected_--; }
    void down() { if (selected_ + 1 < (int)items_.size()) selected_++; }
    int selected() const { return selected_; }
    void select(int index) { if (index >= 0 && index < (int)items_.size()) selected_ = index; }
    int size() const { return (int)items_.size(); }

    void draw(sf::RenderWindow& window, const sf::Font& font, float x, float y, float spacing = 44.f) const {
        for (int i = 0; i < (int)items_.size(); i++) {
            const bool on = (i == selected_);
            sf::Text t = gfx::makeText(font, (on ? "> " : "  ") + items_[i], 28,
                                       on ? sf::Color(230, 60, 60) : sf::Color(235, 235, 235));
            t.setPosition(sf::Vector2f{x, y + i * spacing});
            window.draw(t);
        }
    }

private:
    std::vector<std::string> items_;
    int selected_ = 0;
};
