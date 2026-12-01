// Unit tests for the game rules, the theme tree and the save files.
// They need no window or graphics: make test
#include <cstdio>
#include <filesystem>
#include <string>

#include "AVL.h"
#include "Board.h"
#include "Storage.h"

static int failures = 0, checks = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        checks++;                                                         \
        if (!(cond)) {                                                    \
            failures++;                                                   \
            std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                                 \
    } while (0)

static void walk(Board& b, Player& p, int dr, int dc, int n) {
    for (int i = 0; i < n; i++) {
        p.dr = dr;
        p.dc = dc;
        b.step(p, LAND2);
    }
}

static Zombie zombieAt(int row, int col) { return Zombie{col * TILE + TILE / 2, row * TILE + TILE / 2, 2, 2}; }

static void testCaptureFillsSafeSide() {
    Board b;
    b.zombies = {zombieAt(15, 30)};
    Player p;
    walk(b, p, 0, 1, 5);    // along the top edge to column 5
    walk(b, p, 1, 0, 6);    // down into the infected zone
    CHECK(p.hasTrail);
    CHECK(b.grid[3][5] == TRAIL1);
    walk(b, p, 0, -1, 5);   // back to the left edge
    CHECK(!p.hasTrail);
    CHECK(b.grid[3][5] == LAND);             // trail became land
    CHECK(b.grid[3][3] == LAND);             // enclosed area became land
    CHECK(b.grid[15][30] == EMPTY);          // the zombie's side stays infected
    CHECK(b.grid[10][10] == EMPTY);
    CHECK(p.score == 2 * (6 + 4 + 5 * 4));   // 10 trail + 20 enclosed tiles; first big capture scores double
    CHECK(b.landPercent(LAND) > 0);
}

static void testCrossingOwnTrailEndsRun() {
    Board b;
    b.zombies = {zombieAt(20, 35)};
    Player p;
    walk(b, p, 0, 1, 5);
    walk(b, p, 1, 0, 3);
    walk(b, p, -1, 0, 1);   // back onto the trail
    CHECK(!p.alive);
}

static void testZombieOnTrail() {
    Board b;
    b.zombies = {zombieAt(5, 5)};
    b.grid[5][5] = TRAIL1;
    CHECK(b.zombieOnTrail(TRAIL1));
    CHECK(!b.zombieOnTrail(TRAIL2));
}

static void testZombiesBounceAndStayInside() {
    Board b;
    std::srand(3);
    b.spawnZombies(4);
    CHECK(b.zombies.size() == 4);
    for (int t = 0; t < 5000; t++) b.moveZombies();
    for (const Zombie& z : b.zombies) {
        CHECK(z.dx != 0 && z.dy != 0);
        CHECK(b.grid[z.y / TILE][z.x / TILE] == EMPTY);
    }
}

static void testTwoPlayerEdgesAndBlocking() {
    Board b;
    b.reset(true);
    CHECK(b.grid[0][5] == LAND);
    CHECK(b.grid[ROWS - 1][5] == LAND2);
    CHECK(b.grid[5][COLS - 1] == LAND2);
    Player p2;
    p2.row = ROWS - 1;
    p2.col = 1;
    p2.trail = TRAIL2;
    p2.land = LAND2;
    p2.dc = -1;
    b.step(p2, LAND);   // (ROWS-1, 0) is player 2's land: allowed
    CHECK(p2.col == 0);
    p2.dr = -1;
    p2.dc = 0;
    b.step(p2, LAND);   // (ROWS-2, 0) belongs to player 1: blocked
    CHECK(p2.row == ROWS - 1);
}

static void testPowerUps() {
    Player p;
    p.bonusCounter = 10;
    addCaptureScore(p, 3);    // 3 points
    CHECK(p.powerUps == 0);
    addCaptureScore(p, 12);   // 3 + 48 = 51: first charge at 50
    CHECK(p.score == 51);
    CHECK(p.powerUps == 1);
    addCaptureScore(p, 20);   // 51 + 80 = 131: past 70, 100 and 130, but one charge per capture
    CHECK(p.powerUps == 2);
    addCaptureScore(p, 1);    // 132: still past 100, so another charge
    CHECK(p.powerUps == 3);
}

static void testThemeTree() {
    AVL tree;
    for (int id : {5, 2, 8, 1, 3, 9, 7, 4, 6}) {
        Theme t;
        t.idTheme = id;
        t.name = "T" + std::to_string(id);
        tree.insert(t);
    }
    tree.insert(Theme{});   // duplicate IDs are ignored, a new ID 0 is not
    const auto sorted = tree.inOrder();
    CHECK(sorted.size() == 10);
    for (size_t i = 1; i < sorted.size(); i++) CHECK(sorted[i - 1].idTheme < sorted[i].idTheme);
    CHECK(tree.height() <= 4);   // balanced: 10 nodes fit in 4 levels
    CHECK(tree.search(7) && tree.search(7)->name == "T7");
    CHECK(tree.search(42) == nullptr);
}

static void testStorage() {
    namespace fs = std::filesystem;
    const fs::path tmp = fs::temp_directory_path() / "zombie_warfare_tests";
    fs::remove_all(tmp);
    storage::dir() = (tmp / "").string();

    CHECK(storage::validUsername("player_1"));
    CHECK(!storage::validUsername("../etc"));
    CHECK(!storage::validUsername(""));
    CHECK(storage::signUp("alex", "secret") == storage::Result::Ok);
    CHECK(storage::signUp("alex", "other") == storage::Result::Exists);
    CHECK(storage::logIn("alex", "secret") == storage::Result::Ok);
    CHECK(storage::logIn("alex", "wrong") == storage::Result::WrongPassword);
    CHECK(storage::logIn("nobody", "x") == storage::Result::NoUser);

    Board b;
    b.grid[4][4] = LAND;
    b.grid[6][6] = TRAIL1;   // trails are not saved
    Player p;
    p.score = 77;
    p.powerUps = 2;
    CHECK(storage::saveGame("alex", b, p));
    Board loaded;
    Player lp;
    CHECK(storage::loadGame("alex", loaded, lp));
    CHECK(lp.score == 77 && lp.powerUps == 2);
    CHECK(loaded.grid[4][4] == LAND);
    CHECK(loaded.grid[6][6] == EMPTY);
    storage::deleteSave("alex");
    CHECK(!storage::loadGame("alex", loaded, lp));

    for (int s : {40, 90, 10, 70, 55, 99, 5}) storage::addHighScore("alex", s);
    const auto top = storage::loadHighScores();
    CHECK(top.size() == 5);
    CHECK(top.front().score == 99 && top.back().score == 40);

    fs::remove_all(tmp);
}

int main() {
    testCaptureFillsSafeSide();
    testCrossingOwnTrailEndsRun();
    testZombieOnTrail();
    testZombiesBounceAndStayInside();
    testTwoPlayerEdgesAndBlocking();
    testPowerUps();
    testThemeTree();
    testStorage();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
