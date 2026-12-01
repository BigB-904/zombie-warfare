#pragma once
// Game rules, with no graphics code, so they can be unit tested.
//
// The field is a grid. Players start on their safe land along the edges and
// cut across the infected zone, leaving a trail. Reaching their land again
// seals the trail: every area the zombies can't reach becomes theirs.
#include <cstdlib>
#include <vector>

constexpr int ROWS = 25;
constexpr int COLS = 40;
constexpr int TILE = 18;               // pixels per cell
constexpr int WIN_PERCENT = 80;        // share of the field needed to win

enum Cell { MARK = -1, EMPTY = 0, LAND = 1, TRAIL1 = 2, TRAIL2 = 3, LAND2 = 4 };

struct Zombie {
    int x, y;     // pixel position inside the field
    int dx, dy;   // pixels per tick
};

struct Player {
    int row = 0, col = 0;
    int dr = 0, dc = 0;
    int trail = TRAIL1, land = LAND;
    int score = 0;
    int bonusCounter = 1;     // big captures early on earn bonus points
    int powerUps = 0;         // freeze charges ready to use
    int powerUpsEarned = 0;
    bool alive = true;
    bool hasTrail = false;
};

// Points for sealing off `converted` tiles, plus any freeze charges earned
inline void addCaptureScore(Player& p, int converted) {
    if (converted >= 10 && p.bonusCounter <= 3) {
        p.score += 2 * converted;
        p.bonusCounter++;
    } else if (converted >= 5 && p.bonusCounter > 5) {   // checked before "> 3", or it could never run
        p.score += 4 * converted;
        p.bonusCounter++;
    } else if (converted >= 5 && p.bonusCounter > 3) {
        p.score += 2 * converted;
        p.bonusCounter++;
    } else {
        p.score += converted;
    }
    // A freeze charge at 50 points, then at 70, 100, 130, ... (at most one per capture)
    if ((p.powerUpsEarned == 0 && p.score >= 50) ||
        (p.powerUpsEarned >= 1 && p.score >= 70 + (p.powerUpsEarned - 1) * 30)) {
        p.powerUps++;
        p.powerUpsEarned++;
    }
}

class Board {
public:
    int grid[ROWS][COLS];
    std::vector<Zombie> zombies;

    Board() { reset(false); }

    static bool inside(int r, int c) { return r >= 0 && r < ROWS && c >= 0 && c < COLS; }

    // Edges are safe land. With two players, player 1 owns the top and left
    // edges and player 2 the bottom and right ones.
    void reset(bool twoPlayers) {
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++)
                grid[r][c] = EMPTY;
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++) {
                if (r == 0 || c == 0) grid[r][c] = LAND;
                if (r == ROWS - 1 || c == COLS - 1) grid[r][c] = twoPlayers ? LAND2 : LAND;
            }
        zombies.clear();
    }

    // Zombies start on random infected cells and never stand still
    void spawnZombies(int count) {
        std::vector<int> free;
        for (int r = 1; r < ROWS - 1; r++)
            for (int c = 1; c < COLS - 1; c++)
                if (grid[r][c] == EMPTY) free.push_back(r * COLS + c);
        for (int i = 0; i < count && !free.empty(); i++) {
            const int pick = std::rand() % (int)free.size();
            const int cell = free[pick];
            free.erase(free.begin() + pick);
            Zombie z;
            z.x = (cell % COLS) * TILE + TILE / 2;
            z.y = (cell / COLS) * TILE + TILE / 2;
            z.dx = (2 + std::rand() % 3) * (std::rand() % 2 ? 1 : -1);
            z.dy = (2 + std::rand() % 3) * (std::rand() % 2 ? 1 : -1);
            zombies.push_back(z);
        }
    }

    bool solidAt(int x, int y) const {
        const int r = y / TILE, c = x / TILE;
        if (!inside(r, c)) return true;
        return grid[r][c] == LAND || grid[r][c] == LAND2;
    }

    // One tick of movement: zombies bounce off land
    void moveZombies() {
        for (Zombie& z : zombies) {
            z.x += z.dx;
            if (solidAt(z.x, z.y)) { z.dx = -z.dx; z.x += z.dx; }
            z.y += z.dy;
            if (solidAt(z.x, z.y)) { z.dy = -z.dy; z.y += z.dy; }
        }
    }

    bool zombieOnTrail(int trail) const {
        for (const Zombie& z : zombies) {
            const int r = z.y / TILE, c = z.x / TILE;
            if (inside(r, c) && grid[r][c] == trail) return true;
        }
        return false;
    }

    // Moves the player one cell in its current direction. Returns how many
    // tiles that move captured. `blocked` is the other player's land.
    int step(Player& p, int blocked) {
        if (!p.alive || (p.dr == 0 && p.dc == 0)) return 0;
        const int r = p.row + p.dr, c = p.col + p.dc;
        if (!inside(r, c) || grid[r][c] == blocked) return 0;
        p.row = r;
        p.col = c;

        int& cell = grid[r][c];
        if (cell == TRAIL1 || cell == TRAIL2) {   // crossed a trail
            p.alive = false;
            return 0;
        }
        if (cell == EMPTY) {
            cell = p.trail;
            p.hasTrail = true;
            return 0;
        }
        if (cell == p.land) {
            p.dr = p.dc = 0;   // stop on safe land
            if (p.hasTrail) {
                p.hasTrail = false;
                const int converted = capture(p.trail, p.land);
                addCaptureScore(p, converted);
                return converted;
            }
        }
        return 0;
    }

    // Seals a trail: marks everything the zombies can reach, then the trail
    // and every unreachable infected cell become `land`.
    int capture(int trail, int land) {
        for (const Zombie& z : zombies) mark(z.y / TILE, z.x / TILE);
        int converted = 0;
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++) {
                int& cell = grid[r][c];
                if (cell == MARK) {
                    cell = EMPTY;
                } else if (cell == trail || cell == EMPTY) {
                    cell = land;
                    converted++;
                }
            }
        return converted;
    }

    // Removes a trail (used when saving mid-move)
    void clearTrail(int trail) {
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++)
                if (grid[r][c] == trail) grid[r][c] = EMPTY;
    }

    // Share of the inner field (edges excluded) that is `land`, in percent
    int landPercent(int land) const {
        int owned = 0;
        for (int r = 1; r < ROWS - 1; r++)
            for (int c = 1; c < COLS - 1; c++)
                if (grid[r][c] == land) owned++;
        return owned * 100 / ((ROWS - 2) * (COLS - 2));
    }

private:
    // Flood fill from a zombie's cell (the original also checked r <= ROWS,
    // one row past the end of the grid)
    void mark(int r, int c) {
        if (!inside(r, c) || grid[r][c] != EMPTY) return;
        grid[r][c] = MARK;
        mark(r + 1, c);
        mark(r - 1, c);
        mark(r, c + 1);
        mark(r, c - 1);
    }
};
