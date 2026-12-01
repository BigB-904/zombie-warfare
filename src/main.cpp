// Zombie Warfare: a territory-capture arcade game.
//
// Cut across the infected zone and get back to safe land to seal it off.
// Every area the zombies can't reach becomes yours. Capture 80% of the field
// to win, and don't let a zombie touch your trail.
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <string>
#include <vector>

#include "AVL.h"
#include "Board.h"
#include "Menu.h"
#include "Storage.h"
#include "gfx.h"

namespace {

constexpr int HUD = 40;   // height of the score bar above the field
constexpr unsigned WIDTH = COLS * TILE;
constexpr unsigned HEIGHT = HUD + ROWS * TILE;
constexpr float STEP_DELAY = 0.07f;          // seconds per player move
constexpr float ZOMBIE_TICK = 1.f / 60.f;    // zombies move a few pixels per tick
constexpr float FREEZE_SECONDS = 2.f;
constexpr int ZOMBIE_COUNT = 4;

using Key = sf::Keyboard::Key;

sf::Color color(std::uint32_t rgba) { return sf::Color(rgba); }

sf::Color shade(sf::Color c, float f) {
    auto ch = [f](std::uint8_t v) { const float s = v * f; return std::uint8_t(s > 255.f ? 255.f : s); };
    return sf::Color(ch(c.r), ch(c.g), ch(c.b), c.a);
}

// Two triangles per rectangle: one vertex array draws the whole field at once
void addRect(sf::VertexArray& va, float x, float y, float w, float h, sf::Color c) {
    const sf::Vertex a{sf::Vector2f{x, y}, c}, b{sf::Vector2f{x + w, y}, c};
    const sf::Vertex d{sf::Vector2f{x, y + h}, c}, e{sf::Vector2f{x + w, y + h}, c};
    va.append(a); va.append(b); va.append(d);
    va.append(b); va.append(e); va.append(d);
}

bool loadAnyFont(sf::Font& font) {
    const char* paths[] = {
        "assets/fonts/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "C:/Windows/Fonts/arialbd.ttf",
        "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
    };
    for (const char* p : paths)
        if (gfx::loadFont(font, p)) return true;
    return false;
}

void fillThemes(AVL& themes) {
    // Inserted out of order on purpose: the tree keeps them sorted by ID
    Theme bricks{2, "Bricks", "Bricks and some more bricks",
                 0x1a1210ff, 0x9c4a2fff, 0xe8d39aff, 0xfff4e0ff, 0x4f6b3aff, 0x9ad0e8ff, 0x9be04bff};
    Theme graveyard{4, "Graveyard", "Moonlit stone and fresh soil",
                    0x0e1111ff, 0x5c6466ff, 0xc9b27cff, 0xe8f0f0ff, 0x6b4f3aff, 0xa3c4d9ff, 0x8fd14fff};
    Theme classic{1, "Classic", "Blue tiles, like the first version",
                  0x0b0f1aff, 0x2f6fb5ff, 0xf2c14eff, 0xffffffff, 0xb53f6aff, 0x4ef2d0ff, 0x7fd13bff};
    Theme retro{3, "Retro", "Pixel art and neon colours",
                0x0d0221ff, 0xff2a6dff, 0x05d9e8ff, 0xfdfdfdff, 0x7b2cbfff, 0xf9f871ff, 0x39ff14ff};
    themes.insert(bricks);
    themes.insert(graveyard);
    themes.insert(classic);
    themes.insert(retro);
}

enum class Screen { Login, EnterName, EnterPassword, Main, Mode, Themes, HighScores, HowTo, Ready, Playing, Over };

class Game {
public:
    Game(sf::RenderWindow& window, const sf::Font& font) : window_(window), font_(font) {
        fillThemes(themes_);
        themeList_ = themes_.inOrder();
        theme_ = *themes_.search(1);
        std::vector<std::string> names;
        for (const Theme& t : themeList_) names.push_back(t.name);
        names.push_back("Back");
        themeMenu_.setItems(names);
    }

    void run() {
        sf::Clock frameClock;
        while (window_.isOpen()) {
            gfx::Event ev;
            while (gfx::poll(window_, ev)) {
                if (ev.type == gfx::Event::Closed) {
                    if (screen_ == Screen::Playing || screen_ == Screen::Ready) leaveGame();
                    window_.close();
                } else if (ev.type == gfx::Event::KeyPressed) {
                    onKey(ev.key);
                } else if (ev.type == gfx::Event::TextEntered) {
                    onText(ev.unicode);
                }
            }
            if (!window_.isOpen()) break;
            float dt = frameClock.restart().asSeconds();
            if (dt > 0.1f) dt = 0.1f;   // e.g. after the window was dragged
            if (screen_ == Screen::Playing) update(dt);
            draw();
            window_.display();
        }
    }

    // Draws one frame of a screen and saves it (README screenshots).
    // `which` is "game" (a game in progress), "menu", "themes" or "howto".
    bool screenshot(const std::string& path, const std::string& which) {
        user_ = "demo";
        if (which != "game") {
            screen_ = which == "themes" ? Screen::Themes : which == "howto" ? Screen::HowTo : Screen::Main;
            themeMenu_.select(2);
            draw();
            const bool ok = gfx::saveScreenshot(window_, path);
            window_.display();
            return ok;
        }
        board_.reset(false);
        twoPlayers_ = false;
        p1_ = Player{};
        board_.zombies = {{26 * TILE + 9, 8 * TILE + 9, 3, 2}, {33 * TILE + 9, 18 * TILE + 9, -2, 3},
                          {20 * TILE + 9, 21 * TILE + 9, 4, -2}, {30 * TILE + 5, 12 * TILE + 9, -3, -3}};
        auto walk = [this](int dr, int dc, int n) {
            for (int i = 0; i < n; i++) {
                p1_.dr = dr;
                p1_.dc = dc;
                board_.step(p1_, LAND2);
            }
        };
        walk(0, 1, 9);  walk(1, 0, 13);  walk(0, -1, 9);    // seal off the top-left
        walk(1, 0, 11); walk(0, 1, 14);  walk(-1, 0, 7);  walk(0, -1, 14);   // and the bottom-left
        walk(-1, 0, 4); walk(0, 1, 10);  walk(1, 0, 2);   walk(0, 1, 5);     // a trail in progress
        screen_ = Screen::Playing;
        draw();
        const bool ok = gfx::saveScreenshot(window_, path);
        window_.display();
        return ok;
    }

private:
    sf::RenderWindow& window_;
    const sf::Font& font_;

    AVL themes_;
    std::vector<Theme> themeList_;
    Theme theme_;

    Screen screen_ = Screen::Login;
    Menu loginMenu_{{"Log in", "Sign up", "Quit"}};
    Menu mainMenu_{{"Continue", "New game", "High scores", "Themes", "How to play", "Log out", "Quit"}};
    Menu modeMenu_{{"Single player", "Two players", "Back"}};
    Menu themeMenu_;

    bool signingUp_ = false;
    std::string user_, nameInput_, passwordInput_;
    std::string status_;
    sf::Color statusColor_ = sf::Color(240, 200, 90);

    Board board_;
    Player p1_, p2_;
    bool twoPlayers_ = false;
    float stepTimer_ = 0.f, zombieTimer_ = 0.f, freezeLeft_ = 0.f;
    std::string overTitle_, overDetail_;
    sf::Color overColor_ = sf::Color::White;
    sf::Clock blink_;

    void setStatus(const std::string& text, bool error = false) {
        status_ = text;
        statusColor_ = error ? sf::Color(240, 90, 80) : sf::Color(240, 200, 90);
    }

    void go(Screen s) {
        screen_ = s;
        if (s != Screen::Main && s != Screen::Login) status_.clear();
    }

    // ── Input ────────────────────────────────────────────────────────────────
    // Menus react to key-press events. The original polled held keys inside
    // the event loop, so one press of Enter could fire on two screens.
    void onKey(Key key) {
        switch (screen_) {
        case Screen::Login:
            if (key == Key::Up) loginMenu_.up();
            if (key == Key::Down) loginMenu_.down();
            if (key == Key::Escape) window_.close();
            if (key == Key::Enter) {
                if (loginMenu_.selected() == 2) {
                    window_.close();
                } else {
                    signingUp_ = (loginMenu_.selected() == 1);
                    nameInput_.clear();
                    passwordInput_.clear();
                    status_.clear();
                    screen_ = Screen::EnterName;
                }
            }
            break;

        case Screen::EnterName:
            if (key == Key::Escape) screen_ = Screen::Login;
            if (key == Key::Backspace && !nameInput_.empty()) nameInput_.pop_back();
            if (key == Key::Enter) {
                if (!storage::validUsername(nameInput_)) {
                    setStatus("Use 1 to 16 letters, digits, _ or -", true);
                } else {
                    status_.clear();
                    screen_ = Screen::EnterPassword;
                }
            }
            break;

        case Screen::EnterPassword:
            if (key == Key::Escape) screen_ = Screen::EnterName;
            if (key == Key::Backspace && !passwordInput_.empty()) passwordInput_.pop_back();
            if (key == Key::Enter) submitLogin();
            break;

        case Screen::Main:
            if (key == Key::Up) mainMenu_.up();
            if (key == Key::Down) mainMenu_.down();
            if (key == Key::Escape) window_.close();
            if (key == Key::Enter) onMainMenu(mainMenu_.selected());
            break;

        case Screen::Mode:
            if (key == Key::Up) modeMenu_.up();
            if (key == Key::Down) modeMenu_.down();
            if (key == Key::Escape) go(Screen::Main);
            if (key == Key::Enter) {
                if (modeMenu_.selected() == 2) go(Screen::Main);
                else startGame(modeMenu_.selected() == 1);
            }
            break;

        case Screen::Themes:
            if (key == Key::Up) themeMenu_.up();
            if (key == Key::Down) themeMenu_.down();
            if (key == Key::Escape) go(Screen::Main);
            if (key == Key::Enter) {
                const int i = themeMenu_.selected();
                if (i == (int)themeList_.size()) {
                    go(Screen::Main);
                } else {
                    theme_ = *themes_.search(themeList_[i].idTheme);   // AVL lookup by ID
                    setStatus("Theme set to " + theme_.name);
                }
            }
            break;

        case Screen::HighScores:
        case Screen::HowTo:
            if (key == Key::Escape || key == Key::Enter) go(Screen::Main);
            break;

        case Screen::Ready:
            if (key == Key::Escape) go(Screen::Main);
            if (key == Key::Space) {
                stepTimer_ = zombieTimer_ = 0.f;
                screen_ = Screen::Playing;
            }
            break;

        case Screen::Playing:
            if (key == Key::Escape) leaveGame();
            if (key == Key::Space) useFreeze(p1_);
            if (key == Key::LShift && twoPlayers_) useFreeze(p2_);
            break;

        case Screen::Over:
            if (key == Key::Enter || key == Key::Escape) go(Screen::Main);
            break;
        }
    }

    void onText(std::uint32_t unicode) {
        if (unicode < 33 || unicode > 126) return;   // printable ASCII only
        const char ch = static_cast<char>(unicode);
        if (screen_ == Screen::EnterName && nameInput_.size() < 16 &&
            (std::isalnum(static_cast<unsigned char>(ch)) || ch == '_' || ch == '-'))
            nameInput_ += ch;
        if (screen_ == Screen::EnterPassword && passwordInput_.size() < 24) passwordInput_ += ch;
    }

    void submitLogin() {
        if (passwordInput_.empty()) {
            setStatus("Enter a password", true);
            return;
        }
        using storage::Result;
        const Result r = signingUp_ ? storage::signUp(nameInput_, passwordInput_)
                                    : storage::logIn(nameInput_, passwordInput_);
        if (r == Result::Ok) {
            user_ = nameInput_;
            passwordInput_.clear();
            mainMenu_.select(storage::hasSave(user_) ? 0 : 1);
            setStatus(signingUp_ ? "Account created. Welcome, " + user_ + "!" : "Welcome back, " + user_ + "!");
            screen_ = Screen::Main;
            return;
        }
        passwordInput_.clear();
        if (r == Result::Exists) {
            setStatus("That name is taken. Pick another one.", true);
            screen_ = Screen::EnterName;
        } else if (r == Result::NoUser) {
            setStatus("No account called " + nameInput_ + ". Choose Sign up to create it.", true);
            screen_ = Screen::Login;
        } else if (r == Result::WrongPassword) {
            setStatus("Wrong password. Try again.", true);
        } else {
            setStatus("Couldn't write to the saves folder", true);
        }
    }

    void onMainMenu(int item) {
        switch (item) {
        case 0: continueGame(); break;
        case 1: modeMenu_.select(0); go(Screen::Mode); break;
        case 2: go(Screen::HighScores); break;
        case 3: go(Screen::Themes); break;
        case 4: go(Screen::HowTo); break;
        case 5:
            user_.clear();
            loginMenu_.select(0);
            setStatus("Logged out");
            screen_ = Screen::Login;
            break;
        case 6: window_.close(); break;
        default: break;
        }
    }

    // ── Game flow ────────────────────────────────────────────────────────────
    void startGame(bool twoPlayers) {
        twoPlayers_ = twoPlayers;
        board_.reset(twoPlayers);
        p1_ = Player{};
        p2_ = Player{};
        if (twoPlayers) {
            // The original started player 2 at column 200 of a 40-column grid
            p2_.row = ROWS - 1;
            p2_.col = COLS - 1;
            p2_.trail = TRAIL2;
            p2_.land = LAND2;
        } else {
            storage::deleteSave(user_);
        }
        board_.spawnZombies(ZOMBIE_COUNT);
        freezeLeft_ = 0.f;
        go(Screen::Ready);
    }

    void continueGame() {
        if (!storage::loadGame(user_, board_, p1_)) {
            setStatus("No saved game yet. Choose New game.", true);
            return;
        }
        twoPlayers_ = false;
        board_.spawnZombies(ZOMBIE_COUNT);   // zombies start on free cells of the saved field
        freezeLeft_ = 0.f;
        go(Screen::Ready);
    }

    // Esc or closing the window: a single-player game is saved for later
    void leaveGame() {
        if (!twoPlayers_ && p1_.alive) {
            board_.clearTrail(TRAIL1);
            if (storage::saveGame(user_, board_, p1_)) setStatus("Game saved. Choose Continue to pick it up.");
        }
        mainMenu_.select(0);
        go(Screen::Main);
    }

    void useFreeze(Player& p) {
        if (p.powerUps > 0 && freezeLeft_ <= 0.f) {
            p.powerUps--;
            freezeLeft_ = FREEZE_SECONDS;
        }
    }

    static void steer(Player& p, Key left, Key right, Key up, Key down) {
        if (gfx::held(left)) { p.dc = -1; p.dr = 0; }
        if (gfx::held(right)) { p.dc = 1; p.dr = 0; }
        if (gfx::held(up)) { p.dc = 0; p.dr = -1; }
        if (gfx::held(down)) { p.dc = 0; p.dr = 1; }
    }

    void update(float dt) {
        steer(p1_, Key::Left, Key::Right, Key::Up, Key::Down);
        if (twoPlayers_) steer(p2_, Key::A, Key::D, Key::W, Key::S);

        stepTimer_ += dt;
        if (stepTimer_ >= STEP_DELAY) {
            stepTimer_ = 0.f;
            const int captured = board_.step(p1_, LAND2);
            if (twoPlayers_) board_.step(p2_, LAND);
            // Saved after each capture, not every frame as before
            if (captured > 0 && !twoPlayers_) storage::saveGame(user_, board_, p1_);
        }

        if (freezeLeft_ > 0.f) {
            freezeLeft_ -= dt;
        } else {
            zombieTimer_ += dt;
            while (zombieTimer_ >= ZOMBIE_TICK) {
                board_.moveZombies();
                zombieTimer_ -= ZOMBIE_TICK;
            }
        }

        if (board_.zombieOnTrail(p1_.trail)) p1_.alive = false;
        if (twoPlayers_ && board_.zombieOnTrail(p2_.trail)) p2_.alive = false;

        if (!twoPlayers_) {
            if (!p1_.alive) finish("BITTEN!", "Score: " + std::to_string(p1_.score), sf::Color(230, 70, 60));
            else if (board_.landPercent(LAND) >= WIN_PERCENT)
                finish("FIELD CLEARED!", "You win with " + std::to_string(p1_.score) + " points", color(theme_.zombie));
            return;
        }

        const int land1 = board_.landPercent(LAND), land2 = board_.landPercent(LAND2);
        const std::string detail = "Player 1: " + std::to_string(land1) + "%    Player 2: " + std::to_string(land2) + "%";
        if (!p1_.alive && !p2_.alive) finish("BOTH BITTEN", detail, sf::Color(230, 70, 60));
        else if (!p1_.alive) finish("PLAYER 2 WINS", "Player 1 was bitten", color(theme_.trail2));
        else if (!p2_.alive) finish("PLAYER 1 WINS", "Player 2 was bitten", color(theme_.trail));
        else if (land1 + land2 >= WIN_PERCENT) {
            if (land1 == land2) finish("DRAW", detail, sf::Color::White);
            else finish(land1 > land2 ? "PLAYER 1 WINS" : "PLAYER 2 WINS", detail,
                        color(land1 > land2 ? theme_.trail : theme_.trail2));
        }
    }

    void finish(const std::string& title, const std::string& detail, sf::Color c) {
        overTitle_ = title;
        overDetail_ = detail;
        overColor_ = c;
        if (!twoPlayers_) {
            storage::addHighScore(user_, p1_.score);
            storage::deleteSave(user_);   // a finished game can't be continued
        }
        screen_ = Screen::Over;
    }

    // ── Drawing ──────────────────────────────────────────────────────────────
    void text(const std::string& s, float x, float y, unsigned size, sf::Color c = sf::Color::White) {
        sf::Text t = gfx::makeText(font_, s, size, c);
        t.setPosition(sf::Vector2f{x, y});
        window_.draw(t);
    }

    void centered(const std::string& s, float y, unsigned size, sf::Color c = sf::Color::White) {
        sf::Text t = gfx::makeText(font_, s, size, c);
        t.setPosition(sf::Vector2f{(WIDTH - gfx::textWidth(t)) / 2.f, y});
        window_.draw(t);
    }

    void drawZombie(float x, float y, bool frozen, float scale = 1.f) {
        sf::CircleShape body(7.f * scale);
        body.setOrigin(sf::Vector2f{7.f * scale, 7.f * scale});
        body.setPosition(sf::Vector2f{x, y});
        const sf::Color skin = frozen ? sf::Color(170, 215, 255) : color(theme_.zombie);
        body.setFillColor(skin);
        body.setOutlineThickness(1.5f);
        body.setOutlineColor(shade(skin, 0.45f));
        window_.draw(body);
        sf::CircleShape eye(1.7f * scale);
        eye.setOrigin(sf::Vector2f{1.7f * scale, 1.7f * scale});
        eye.setFillColor(frozen ? sf::Color(40, 70, 120) : sf::Color(150, 20, 20));
        eye.setPosition(sf::Vector2f{x - 3.f * scale, y - 2.f * scale});
        window_.draw(eye);
        eye.setPosition(sf::Vector2f{x + 3.f * scale, y - 2.f * scale});
        window_.draw(eye);
        sf::RectangleShape mouth(sf::Vector2f{6.f * scale, 1.5f * scale});
        mouth.setFillColor(sf::Color(30, 30, 30));
        mouth.setPosition(sf::Vector2f{x - 3.f * scale, y + 2.5f * scale});
        window_.draw(mouth);
    }

    void drawBackdrop() {
        sf::VertexArray bg(sf::PrimitiveType::TriangleStrip, 4);
        const sf::Color top = shade(color(theme_.background), 2.2f), bottom(4, 6, 6);
        bg[0].position = sf::Vector2f{0.f, 0.f};
        bg[1].position = sf::Vector2f{(float)WIDTH, 0.f};
        bg[2].position = sf::Vector2f{0.f, (float)HEIGHT};
        bg[3].position = sf::Vector2f{(float)WIDTH, (float)HEIGHT};
        bg[0].color = bg[1].color = top;
        bg[2].color = bg[3].color = bottom;
        window_.draw(bg);

        // A strip of safe land with a few zombies along the bottom
        sf::VertexArray strip(sf::PrimitiveType::Triangles);
        for (int c = 0; c < COLS; c++)
            addRect(strip, c * TILE + 0.5f, HEIGHT - TILE + 0.5f, TILE - 1.f, TILE - 1.f, color(theme_.land));
        window_.draw(strip);
        drawZombie(90.f, HEIGHT - TILE - 12.f, false, 1.3f);
        drawZombie(560.f, HEIGHT - TILE - 12.f, false, 1.3f);
        drawZombie(610.f, HEIGHT - TILE - 12.f, false, 1.3f);
    }

    void drawTitle(const std::string& subtitle) {
        centered("ZOMBIE WARFARE", 26.f + 3.f, 48, sf::Color(0, 0, 0, 160));
        centered("ZOMBIE WARFARE", 26.f, 48, color(theme_.zombie));
        if (!subtitle.empty()) centered(subtitle, 88.f, 19, sf::Color(190, 200, 195));
    }

    void drawStatus() {
        if (!status_.empty()) centered(status_, HEIGHT - 62.f, 18, statusColor_);
    }

    void drawInputBox(const std::string& label, const std::string& value, float y, bool active) {
        text(label, 180.f, y, 20, sf::Color(200, 210, 205));
        sf::RectangleShape box(sf::Vector2f{360.f, 42.f});
        box.setPosition(sf::Vector2f{180.f, y + 28.f});
        box.setFillColor(sf::Color(0, 0, 0, 150));
        box.setOutlineThickness(2.f);
        box.setOutlineColor(active ? color(theme_.zombie) : sf::Color(90, 95, 95));
        window_.draw(box);
        const bool caret = active && (int)(blink_.getElapsedTime().asSeconds() * 2) % 2 == 0;
        text(value + (caret ? "_" : ""), 192.f, y + 35.f, 22);
    }

    void drawField() {
        sf::VertexArray tiles(sf::PrimitiveType::Triangles);
        addRect(tiles, 0.f, (float)HUD, (float)WIDTH, (float)(ROWS * TILE), color(theme_.background));
        const sf::Color emptyTile = shade(color(theme_.background), 2.6f);
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++) {
                sf::Color fill = emptyTile;
                switch (board_.grid[r][c]) {
                case LAND: fill = color(theme_.land); break;
                case LAND2: fill = color(theme_.land2); break;
                case TRAIL1: fill = color(theme_.trail); break;
                case TRAIL2: fill = color(theme_.trail2); break;
                default: break;
                }
                const float inset = (board_.grid[r][c] == EMPTY) ? 8.f : 0.5f;   // empty cells show as dots
                addRect(tiles, c * TILE + inset, HUD + r * TILE + inset, TILE - 2 * inset, TILE - 2 * inset, fill);
            }
        window_.draw(tiles);

        auto drawPlayer = [this](const Player& p, sf::Color outline) {
            sf::RectangleShape body(sf::Vector2f{TILE - 5.f, TILE - 5.f});
            body.setPosition(sf::Vector2f{p.col * TILE + 2.5f, HUD + p.row * TILE + 2.5f});
            body.setFillColor(color(theme_.player));
            body.setOutlineThickness(2.f);
            body.setOutlineColor(p.alive ? outline : sf::Color(230, 60, 60));
            window_.draw(body);
        };
        drawPlayer(p1_, shade(color(theme_.trail), 0.7f));
        if (twoPlayers_) drawPlayer(p2_, shade(color(theme_.trail2), 0.7f));

        for (const Zombie& z : board_.zombies) drawZombie((float)z.x, (float)(HUD + z.y), freezeLeft_ > 0.f);
    }

    void drawHud() {
        sf::RectangleShape bar(sf::Vector2f{(float)WIDTH, (float)HUD});
        bar.setFillColor(sf::Color(8, 10, 10));
        window_.draw(bar);
        const sf::Color dim(170, 180, 175);
        if (!twoPlayers_) {
            text("Score " + std::to_string(p1_.score), 12.f, 9.f, 19);
            text("Captured " + std::to_string(board_.landPercent(LAND)) + "% of " + std::to_string(WIN_PERCENT) + "%",
                 220.f, 9.f, 19, dim);
            sf::Text freeze = gfx::makeText(font_, "Freeze x" + std::to_string(p1_.powerUps) + " (Space)", 19,
                                            freezeLeft_ > 0.f ? sf::Color(170, 215, 255) : dim);
            freeze.setPosition(sf::Vector2f{WIDTH - gfx::textWidth(freeze) - 12.f, 9.f});
            window_.draw(freeze);
        } else {
            text("P1  " + std::to_string(p1_.score) + " pts  " + std::to_string(board_.landPercent(LAND)) + "%  freeze x" +
                     std::to_string(p1_.powerUps),
                 12.f, 10.f, 17, color(theme_.trail));
            text("P2  " + std::to_string(p2_.score) + " pts  " + std::to_string(board_.landPercent(LAND2)) + "%  freeze x" +
                     std::to_string(p2_.powerUps),
                 380.f, 10.f, 17, color(theme_.trail2));
        }
    }

    void drawPanel(float y, float h) {
        sf::RectangleShape panel(sf::Vector2f{560.f, h});
        panel.setPosition(sf::Vector2f{80.f, y});
        panel.setFillColor(sf::Color(0, 0, 0, 200));
        panel.setOutlineThickness(2.f);
        panel.setOutlineColor(color(theme_.zombie));
        window_.draw(panel);
    }

    void drawThemePreview(const Theme& t, float x, float y) {
        const float s = 14.f;
        const int cols = 14, rows = 9;
        sf::VertexArray va(sf::PrimitiveType::Triangles);
        addRect(va, x, y, cols * s, rows * s, color(t.background));
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++) {
                std::uint32_t fill = 0;
                if (r == 0 || c == 0) fill = t.land;
                else if (r == rows - 1 || c == cols - 1) fill = t.land2;
                else if ((c == 4 && r < 6) || (r == 5 && c >= 4 && c < 9)) fill = t.trail;
                else if (c == 10 && r > 3) fill = t.trail2;
                if (fill) addRect(va, x + c * s + 0.5f, y + r * s + 0.5f, s - 1.f, s - 1.f, color(fill));
            }
        window_.draw(va);
        sf::RectangleShape player(sf::Vector2f{s - 4.f, s - 4.f});
        player.setFillColor(color(t.player));
        player.setPosition(sf::Vector2f{x + 9 * s + 2.f, y + 5 * s + 2.f});
        window_.draw(player);
        const Theme saved = theme_;
        theme_ = t;
        drawZombie(x + 7.5f * s, y + 2.5f * s, false);
        theme_ = saved;
    }

    void draw() {
        window_.clear(sf::Color::Black);
        switch (screen_) {
        case Screen::Login:
            drawBackdrop();
            drawTitle("Log in or create an account");
            loginMenu_.draw(window_, font_, WIDTH / 2.f - 100.f, 150.f);
            drawStatus();
            break;

        case Screen::EnterName:
        case Screen::EnterPassword: {
            drawBackdrop();
            drawTitle(signingUp_ ? "Create an account" : "Log in");
            const bool onName = screen_ == Screen::EnterName;
            drawInputBox("Username", nameInput_, 130.f, onName);
            if (!onName) drawInputBox("Password", std::string(passwordInput_.size(), '*'), 215.f, true);
            centered("Enter to continue      Esc to go back", 320.f, 16, sf::Color(150, 160, 155));
            drawStatus();
            break;
        }

        case Screen::Main:
            drawBackdrop();
            drawTitle("Logged in as " + user_);
            mainMenu_.draw(window_, font_, WIDTH / 2.f - 110.f, 122.f, 38.f);
            drawStatus();
            break;

        case Screen::Mode:
            drawBackdrop();
            drawTitle("Choose a mode");
            modeMenu_.draw(window_, font_, WIDTH / 2.f - 120.f, 150.f);
            centered("Two players share one keyboard: arrows and WASD", 310.f, 16, sf::Color(150, 160, 155));
            break;

        case Screen::Themes: {
            drawBackdrop();
            drawTitle("Themes");
            themeMenu_.draw(window_, font_, 70.f, 130.f, 42.f);
            const int i = themeMenu_.selected();
            if (i < (int)themeList_.size()) {
                const Theme& t = themeList_[i];
                drawThemePreview(t, 400.f, 135.f);
                text(t.description, 400.f, 275.f, 16, sf::Color(200, 210, 205));
                if (t.idTheme == theme_.idTheme) text("In use", 400.f, 300.f, 16, color(theme_.zombie));
            }
            drawStatus();
            break;
        }

        case Screen::HighScores: {
            drawBackdrop();
            drawTitle("High scores");
            const std::vector<storage::ScoreEntry> scores = storage::loadHighScores();
            if (scores.empty()) centered("No scores yet. Finish a game to get on the board.", 180.f, 18);
            for (size_t k = 0; k < scores.size(); k++) {
                const sf::Color c = (k == 0) ? color(theme_.zombie) : sf::Color::White;
                text(std::to_string(k + 1) + ".", 210.f, 135.f + k * 42.f, 26, c);
                text(scores[k].name, 260.f, 135.f + k * 42.f, 26, c);
                text(std::to_string(scores[k].score), 450.f, 135.f + k * 42.f, 26, c);
            }
            centered("Enter or Esc to go back", 360.f, 16, sf::Color(150, 160, 155));
            break;
        }

        case Screen::HowTo: {
            drawBackdrop();
            drawTitle("How to play");
            const char* lines[] = {
                "Arrow keys move. Leave your safe land to draw a trail",
                "through the infected zone, then get back to seal it off.",
                "Every area the zombies can't reach becomes yours.",
                "A zombie touching your trail, or crossing it yourself, ends the run.",
                "Space freezes the zombies for 2 seconds. Captures earn charges",
                "at 50 points, then every 30 more. Big early captures score double.",
                "Capture 80% of the field to win. Esc saves and goes to the menu.",
                "Two players: player 2 uses WASD and Left Shift.",
            };
            float y = 122.f;
            for (const char* line : lines) {
                text(line, 50.f, y, 17, sf::Color(220, 228, 224));
                y += 30.f;
            }
            centered("Enter or Esc to go back", 376.f, 16, sf::Color(150, 160, 155));
            break;
        }

        case Screen::Ready:
            drawHud();
            drawField();
            drawPanel(140.f, 190.f);
            centered(twoPlayers_ ? "Two players" : "Single player", 158.f, 30, color(theme_.zombie));
            if (twoPlayers_) {
                centered("Player 1: arrows to move, Space to freeze", 210.f, 18);
                centered("Player 2: WASD to move, Left Shift to freeze", 238.f, 18);
            } else {
                centered("Arrows to move, Space to freeze the zombies", 215.f, 18);
                centered("Capture " + std::to_string(WIN_PERCENT) + "% of the field to win", 243.f, 18);
            }
            centered("Press Space to start", 285.f, 22, sf::Color(240, 200, 90));
            break;

        case Screen::Playing:
            drawHud();
            drawField();
            break;

        case Screen::Over:
            drawHud();
            drawField();
            drawPanel(150.f, 170.f);
            centered(overTitle_, 168.f, 38, overColor_);
            centered(overDetail_, 228.f, 20);
            centered("Press Enter to return to the menu", 272.f, 18, sf::Color(240, 200, 90));
            break;
        }
    }
};

}  // namespace

int main(int argc, char** argv) {
    std::srand(static_cast<unsigned>(std::time(nullptr)));
    // --screenshot <file.png> [game|menu|themes|howto]
    const bool shot = (argc >= 3 && std::string(argv[1]) == "--screenshot");

    sf::RenderWindow window(gfx::videoMode(WIDTH, HEIGHT), "Zombie Warfare", sf::Style::Titlebar | sf::Style::Close);
    window.setFramerateLimit(60);

    sf::Font font;
    if (!loadAnyFont(font)) {
        std::cerr << "No font found. Run the game from the project folder (it needs assets/fonts/).\n";
        return 1;
    }

    Game game(window, font);
    if (shot) return game.screenshot(argv[2], argc >= 4 ? argv[3] : "game") ? 0 : 1;
    game.run();
    return 0;
}
