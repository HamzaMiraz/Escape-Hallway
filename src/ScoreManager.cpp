#include "ScoreManager.h"

#include <fstream>
#include <sstream>
#include <string>
#include <utility>

ScoreManager::ScoreManager(std::filesystem::path file) : file_(std::move(file)) {}

std::map<int, int>& ScoreManager::table(GameMode mode) {
    return mode == GameMode::RealTime ? bestTimeMs_ : bestTurns_;
}

const std::map<int, int>& ScoreManager::table(GameMode mode) const {
    return mode == GameMode::RealTime ? bestTimeMs_ : bestTurns_;
}

void ScoreManager::load() {
    bestTurns_.clear();
    bestTimeMs_.clear();
    std::ifstream in(file_);
    if (!in) {
        save();  // first run: create the file
        return;
    }

    // Lines: "<level> <turns>" (turn-based) or "time <level> <milliseconds>"
    // (real-time). Lines starting with '#' are comments.
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream fields(line);
        GameMode mode = GameMode::TurnBased;
        if (line.rfind("time", 0) == 0) {
            std::string tag;
            fields >> tag;
            mode = GameMode::RealTime;
        }
        int level = 0;
        int score = 0;
        if (fields >> level >> score && level > 0 && score > 0) {
            table(mode)[level] = score;
        }
    }
}

bool ScoreManager::save() const {
    std::ofstream out(file_, std::ios::trunc);
    if (!out) return false;
    out << "# Escape Hallway high scores\n"
        << "# turn-based: <level> <fewest turns>\n"
        << "# real-time:  time <level> <fastest milliseconds>\n";
    for (const auto& [level, turns] : bestTurns_) {
        out << level << ' ' << turns << '\n';
    }
    for (const auto& [level, ms] : bestTimeMs_) {
        out << "time " << level << ' ' << ms << '\n';
    }
    return static_cast<bool>(out);
}

int ScoreManager::best(GameMode mode, int level) const {
    const auto& scores = table(mode);
    const auto it = scores.find(level);
    return it == scores.end() ? 0 : it->second;
}

bool ScoreManager::submit(GameMode mode, int level, int score) {
    const int previous = best(mode, level);
    if (previous != 0 && score >= previous) {
        return false;
    }
    table(mode)[level] = score;
    save();
    return true;
}
