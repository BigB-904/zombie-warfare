#pragma once
// Small helpers that hide the differences between SFML 2.5+ and SFML 3,
// so the game builds against either version.
#include <SFML/Graphics.hpp>
#include <cstdint>
#include <string>

#if SFML_VERSION_MAJOR >= 3
#include <optional>
#endif

namespace gfx {

inline sf::VideoMode videoMode(unsigned w, unsigned h) {
#if SFML_VERSION_MAJOR >= 3
    return sf::VideoMode({w, h});
#else
    return sf::VideoMode(w, h);
#endif
}

inline bool loadFont(sf::Font& font, const std::string& path) {
#if SFML_VERSION_MAJOR >= 3
    return font.openFromFile(path);
#else
    return font.loadFromFile(path);
#endif
}

inline sf::Text makeText(const sf::Font& font, const std::string& s, unsigned size, sf::Color color = sf::Color::White) {
#if SFML_VERSION_MAJOR >= 3
    sf::Text t(font, s, size);
#else
    sf::Text t(s, font, size);
#endif
    t.setFillColor(color);
    return t;
}

inline float textWidth(const sf::Text& t) {
#if SFML_VERSION_MAJOR >= 3
    return t.getLocalBounds().size.x;
#else
    return t.getLocalBounds().width;
#endif
}

// The events the game cares about, in one shape for both SFML versions
struct Event {
    enum Type { Other, Closed, KeyPressed, TextEntered } type = Other;
    sf::Keyboard::Key key = sf::Keyboard::Key::Unknown;
    std::uint32_t unicode = 0;
};

inline bool poll(sf::RenderWindow& window, Event& out) {
    out = Event{};
#if SFML_VERSION_MAJOR >= 3
    const std::optional<sf::Event> ev = window.pollEvent();
    if (!ev) return false;
    if (ev->is<sf::Event::Closed>()) {
        out.type = Event::Closed;
    } else if (const auto* key = ev->getIf<sf::Event::KeyPressed>()) {
        out.type = Event::KeyPressed;
        out.key = key->code;
    } else if (const auto* text = ev->getIf<sf::Event::TextEntered>()) {
        out.type = Event::TextEntered;
        out.unicode = static_cast<std::uint32_t>(text->unicode);
    }
#else
    sf::Event ev;
    if (!window.pollEvent(ev)) return false;
    if (ev.type == sf::Event::Closed) {
        out.type = Event::Closed;
    } else if (ev.type == sf::Event::KeyPressed) {
        out.type = Event::KeyPressed;
        out.key = ev.key.code;
    } else if (ev.type == sf::Event::TextEntered) {
        out.type = Event::TextEntered;
        out.unicode = ev.text.unicode;
    }
#endif
    return true;
}

inline bool held(sf::Keyboard::Key key) { return sf::Keyboard::isKeyPressed(key); }

// Saves what is currently in the window to a PNG (used for the README screenshot)
inline bool saveScreenshot(const sf::RenderWindow& window, const std::string& path) {
#if SFML_VERSION_MAJOR >= 3
    sf::Texture tex(window.getSize());
#else
    sf::Texture tex;
    if (!tex.create(window.getSize().x, window.getSize().y)) return false;
#endif
    tex.update(window);
    return tex.copyToImage().saveToFile(path);
}

}  // namespace gfx
