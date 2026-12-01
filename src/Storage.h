#pragma once
// Accounts, saved games and the high-score table, all plain files in saves/.
//
//   saves/<name>.account   password hash
//   saves/<name>.save      score and grid of an unfinished single-player game
//   saves/highscores.txt   top five "name score" lines
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Board.h"

namespace storage {

inline std::string& dir() {
    static std::string d = "saves/";
    return d;
}

inline void ensureDir() {
    std::error_code ec;
    std::filesystem::create_directories(dir(), ec);
}

// 1 to 16 letters, digits, '_' or '-' (the name becomes part of a file name)
inline bool validUsername(const std::string& name) {
    if (name.empty() || name.size() > 16) return false;
    for (unsigned char ch : name)
        if (!std::isalnum(ch) && ch != '_' && ch != '-') return false;
    return true;
}

// FNV-1a. This only keeps passwords from being readable in the file; it is
// not real password security.
inline std::uint64_t hashPassword(const std::string& name, const std::string& password) {
    std::uint64_t h = 1469598103934665603ULL;
    for (unsigned char ch : name + ":" + password) {
        h ^= ch;
        h *= 1099511628211ULL;
    }
    return h;
}

enum class Result { Ok, BadName, Exists, NoUser, WrongPassword, IoError };

inline std::string accountPath(const std::string& name) { return dir() + name + ".account"; }
inline std::string savePath(const std::string& name) { return dir() + name + ".save"; }

inline Result signUp(const std::string& name, const std::string& password) {
    if (!validUsername(name)) return Result::BadName;
    if (std::filesystem::exists(accountPath(name))) return Result::Exists;
    ensureDir();
    std::ofstream out(accountPath(name));
    if (!out) return Result::IoError;
    out << std::hex << hashPassword(name, password) << "\n";
    return Result::Ok;
}

inline Result logIn(const std::string& name, const std::string& password) {
    if (!validUsername(name)) return Result::BadName;
    std::ifstream in(accountPath(name));
    if (!in) return Result::NoUser;   // the original went on to compare against an empty password here
    std::uint64_t stored = 0;
    in >> std::hex >> stored;
    return stored == hashPassword(name, password) ? Result::Ok : Result::WrongPassword;
}

inline bool hasSave(const std::string& name) { return std::filesystem::exists(savePath(name)); }

inline void deleteSave(const std::string& name) {
    std::error_code ec;
    std::filesystem::remove(savePath(name), ec);
}

// Saves a single-player game. A trail in progress is not kept.
inline bool saveGame(const std::string& name, const Board& board, const Player& p) {
    ensureDir();
    std::ofstream out(savePath(name), std::ios::trunc);
    if (!out) return false;
    out << "ZW1\n" << p.score << ' ' << p.bonusCounter << ' ' << p.powerUps << ' ' << p.powerUpsEarned << "\n";
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            const int cell = board.grid[r][c];
            out << (cell == LAND ? 1 : 0) << (c + 1 < COLS ? " " : "");
        }
        out << "\n";
    }
    return bool(out);
}

// Loads into `board` and `p` only if the whole file is valid
inline bool loadGame(const std::string& name, Board& board, Player& p) {
    std::ifstream in(savePath(name));
    std::string tag;
    if (!in || !(in >> tag) || tag != "ZW1") return false;
    Player loaded;
    if (!(in >> loaded.score >> loaded.bonusCounter >> loaded.powerUps >> loaded.powerUpsEarned)) return false;
    Board b;
    b.reset(false);
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++) {
            int cell;
            if (!(in >> cell) || (cell != 0 && cell != 1)) return false;
            b.grid[r][c] = cell;
        }
    for (int r = 0; r < ROWS; r++)   // the edges are always land
        for (int c = 0; c < COLS; c++)
            if (r == 0 || c == 0 || r == ROWS - 1 || c == COLS - 1) b.grid[r][c] = LAND;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            board.grid[r][c] = b.grid[r][c];
    board.zombies.clear();
    p = loaded;
    return true;
}

struct ScoreEntry {
    std::string name;
    int score;
};

inline std::vector<ScoreEntry> loadHighScores() {
    std::vector<ScoreEntry> list;
    std::ifstream in(dir() + "highscores.txt");
    ScoreEntry e;
    while (in >> e.name >> e.score)
        if (validUsername(e.name)) list.push_back(e);
    std::stable_sort(list.begin(), list.end(), [](const ScoreEntry& a, const ScoreEntry& b) { return a.score > b.score; });
    if (list.size() > 5) list.resize(5);
    return list;
}

// Adds a score and keeps the five best
inline void addHighScore(const std::string& name, int score) {
    std::vector<ScoreEntry> list = loadHighScores();
    list.push_back({name, score});
    std::stable_sort(list.begin(), list.end(), [](const ScoreEntry& a, const ScoreEntry& b) { return a.score > b.score; });
    if (list.size() > 5) list.resize(5);
    ensureDir();
    std::ofstream out(dir() + "highscores.txt", std::ios::trunc);
    for (const ScoreEntry& e : list) out << e.name << ' ' << e.score << "\n";
}

}  // namespace storage
