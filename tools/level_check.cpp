// Developer tool: checks that every level can be won, and estimates difficulty.
// The game does not need this tool. It exists to design and verify levels.
//
// For each level it reports:
//   solvable   An exact BFS over full game states (player + every ghost), with
//              all ghosts acting as Chasers (deterministic worst case). Gives the
//              minimum number of turns needed to escape.
//   naive      The player just walks the shortest path to the nearest door.
//              In harder levels this should die, so the level needs thinking.
//   win rate   Many games with the real ghost classes (random Wanderers) and a
//              player that re-plans with the solver every turn.
//   stalls     Back-and-forth moves in the best solution (waiting for ghosts).
//   closest    The closest a ghost gets during the best solution.
//
// Build (from the project folder):
//   g++ -std=c++17 -O2 -Isrc tools/level_check.cpp src/Map.cpp src/Pathfinding.cpp
//       src/Ghost.cpp src/ChaserGhost.cpp src/WandererGhost.cpp -o tools/level_check
// Run:
//   tools/level_check [games] [show]          check all levels (show = print solutions)
//   tools/level_check tune <level> <G> <W> <trials> <minWinRate> [naive|easy]
//                                             search ghost spots for a level layout
//                                             (naive = straight path may win,
//                                              easy  = straight path must win)

#include "Ghost.h"
#include "Map.h"
#include "Pathfinding.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

enum class Outcome { Invalid, Win, Lose, Continue };

struct State {
    Position player;
    std::vector<Position> ghosts;
};

// All-pairs BFS distances (walls only), so a chase step costs O(1).
class Board {
public:
    explicit Board(const Map& map) : map_(map), cells_(map.rows() * map.cols()) {
        dist_.assign(static_cast<std::size_t>(cells_) * cells_, Pathfinding::Unreachable);
        for (int r = 0; r < map.rows(); ++r) {
            for (int c = 0; c < map.cols(); ++c) {
                if (!map.isWalkable({r, c})) continue;
                const DistanceGrid grid = Pathfinding::distancesFrom(map, {r, c});
                for (int r2 = 0; r2 < map.rows(); ++r2)
                    for (int c2 = 0; c2 < map.cols(); ++c2)
                        dist_[index(id({r, c}), id({r2, c2}))] = grid[r2][c2];
            }
        }
    }

    const Map& map() const { return map_; }
    int distance(Position a, Position b) const { return dist_[index(id(a), id(b))]; }

    int doorDistance(Position p) const {
        int best = -1;
        for (const Position& door : map_.doors()) {
            const int d = distance(p, door);
            if (d >= 0 && (best < 0 || d < best)) best = d;
        }
        return best;
    }

    // Same rule and tie-break order as Pathfinding::nextStep (Up, Down, Left, Right).
    Position chaseStep(Position ghost, Position target) const {
        const int current = distance(ghost, target);
        if (current <= 0) return ghost;
        for (const Position& dir : Direction::All) {
            const Position next = ghost + dir;
            if (map_.isWalkable(next) && distance(next, target) == current - 1) return next;
        }
        return ghost;
    }

private:
    int id(Position p) const { return p.row * map_.cols() + p.col; }
    std::size_t index(int a, int b) const { return static_cast<std::size_t>(a) * cells_ + b; }

    const Map& map_;
    int cells_;
    std::vector<int> dist_;
};

// Applies one turn using the game's turn order. 'moveGhost' decides each ghost's target.
template <class MoveGhost>
Outcome applyTurn(const Map& map, State& s, Position dir, MoveGhost moveGhost) {
    const Position from = s.player;
    const Position to = from + dir;
    if (!map.isWalkable(to)) return Outcome::Invalid;
    s.player = to;
    if (map.isDoor(to)) return Outcome::Win;
    for (const Position& g : s.ghosts)
        if (g == to) return Outcome::Lose;

    bool caught = false;
    for (std::size_t i = 0; i < s.ghosts.size(); ++i) {
        const Position ghostFrom = s.ghosts[i];
        const Position target = moveGhost(i, ghostFrom, to);
        bool occupied = false;
        for (const Position& other : s.ghosts) occupied = occupied || other == target;
        if (target != ghostFrom && map.isWalkable(target) && !occupied) s.ghosts[i] = target;
        if (s.ghosts[i] == to || (s.ghosts[i] == from && ghostFrom == to)) caught = true;
    }
    return caught ? Outcome::Lose : Outcome::Continue;
}

std::string key(const State& s) {
    std::string k;
    k += static_cast<char>(s.player.row);
    k += static_cast<char>(s.player.col);
    for (const Position& g : s.ghosts) {
        k += static_cast<char>(g.row);
        k += static_cast<char>(g.col);
    }
    return k;
}

// BFS over game states with deterministic chasers. Returns the shortest list
// of moves (indexes into Direction::All), or nullopt if no escape was found.
std::optional<std::vector<int>> solve(const Board& board, const State& start,
                                      std::size_t maxStates = 4'000'000) {
    struct Node {
        State state;
        int parent;
        int move;
    };
    std::vector<Node> nodes{{start, -1, -1}};
    std::unordered_map<std::string, int> seen{{key(start), 0}};
    std::deque<int> queue{0};
    auto chase = [&](std::size_t, Position g, Position p) { return board.chaseStep(g, p); };

    while (!queue.empty() && nodes.size() < maxStates) {
        const int current = queue.front();
        queue.pop_front();
        for (int m = 0; m < 4; ++m) {
            State next = nodes[current].state;
            const Outcome outcome = applyTurn(board.map(), next, Direction::All[m], chase);
            if (outcome == Outcome::Invalid || outcome == Outcome::Lose) continue;
            if (outcome == Outcome::Win) {
                std::vector<int> moves{m};
                for (int n = current; nodes[n].parent != -1; n = nodes[n].parent)
                    moves.insert(moves.begin(), nodes[n].move);
                return moves;
            }
            if (seen.emplace(key(next), static_cast<int>(nodes.size())).second) {
                nodes.push_back({next, current, m});
                queue.push_back(static_cast<int>(nodes.size()) - 1);
            }
        }
    }
    return std::nullopt;
}

State startState(const Board& board, const std::vector<GhostSpawn>& spawns) {
    State s{board.map().playerStart(), {}};
    for (const GhostSpawn& spawn : spawns) s.ghosts.push_back(spawn.position);
    return s;
}

// Naive player: always walks toward the nearest door. Returns true if it escapes.
bool naiveRun(const Board& board, State s) {
    auto chase = [&](std::size_t, Position g, Position p) { return board.chaseStep(g, p); };
    for (int turn = 0; turn < 1000; ++turn) {
        Position best = s.player;
        int bestDist = 1 << 30;
        for (const Position& door : board.map().doors()) {
            const int d = board.distance(s.player, door);
            if (d >= 0 && d < bestDist) {
                bestDist = d;
                best = board.chaseStep(s.player, door);
            }
        }
        const Position dir(best.row - s.player.row, best.col - s.player.col);
        const Outcome outcome = applyTurn(board.map(), s, dir, chase);
        if (outcome == Outcome::Win) return true;
        if (outcome != Outcome::Continue) return false;
    }
    return false;
}

// Fallback when the solver sees no sure escape: keep the most distance from ghosts.
int safestMove(const Board& board, const State& s) {
    int bestMove = 0;
    int bestScore = -1;
    auto chase = [&](std::size_t, Position g, Position p) { return board.chaseStep(g, p); };
    for (int m = 0; m < 4; ++m) {
        State next = s;
        const Outcome outcome = applyTurn(board.map(), next, Direction::All[m], chase);
        if (outcome == Outcome::Invalid) continue;
        int score = outcome == Outcome::Lose ? 0 : 1000;
        for (const Position& g : next.ghosts) {
            const int d = board.distance(next.player, g);
            if (outcome != Outcome::Lose && d >= 0 && d + 1 < score) score = d + 1;
        }
        if (score > bestScore) {
            bestScore = score;
            bestMove = m;
        }
    }
    return bestMove;
}

// One game with the real ghost classes. Returns turns used, or -1 if caught.
int simulate(const Board& board, const std::vector<GhostSpawn>& spawns, std::mt19937& rng) {
    const Map& map = board.map();
    std::vector<std::unique_ptr<Ghost>> ghosts;
    for (const GhostSpawn& spawn : spawns) ghosts.push_back(Ghost::create(spawn.type, spawn.position));
    State s = startState(board, spawns);

    for (int turn = 1; turn <= 600; ++turn) {
        const auto plan = solve(board, s, 300'000);
        const int move = plan ? plan->front() : safestMove(board, s);
        auto real = [&](std::size_t i, Position g, Position p) {
            ghosts[i]->setPosition(g);
            return ghosts[i]->nextMove(map, p, rng);
        };
        const Outcome outcome = applyTurn(map, s, Direction::All[move], real);
        for (std::size_t i = 0; i < ghosts.size(); ++i) ghosts[i]->setPosition(s.ghosts[i]);
        if (outcome == Outcome::Win) return turn;
        if (outcome == Outcome::Lose) return -1;
    }
    return -1;
}

struct Report {
    std::optional<std::vector<int>> plan;
    bool naive = false;
    int stalls = 0;
    int closest = 99;
    int winRate = -1;
    int avgTurns = 0;
};

// Deterministic part of the report: solution, stalls, closest call, naive run.
Report analyse(const Board& board, const std::vector<GhostSpawn>& spawns, std::size_t maxStates) {
    Report r;
    const State start = startState(board, spawns);
    r.plan = solve(board, start, maxStates);
    r.naive = naiveRun(board, start);
    if (!r.plan) return r;

    State s = start;
    auto chase = [&](std::size_t, Position g, Position p) { return board.chaseStep(g, p); };
    const std::vector<int>& moves = *r.plan;
    for (std::size_t i = 0; i < moves.size(); ++i) {
        if (i > 0 && (moves[i] ^ 1) == moves[i - 1]) ++r.stalls;  // Up<->Down, Left<->Right
        if (applyTurn(board.map(), s, Direction::All[moves[i]], chase) != Outcome::Continue) break;
        for (const Position& g : s.ghosts) {
            const int d = board.distance(s.player, g);
            if (d >= 0) r.closest = std::min(r.closest, d);
        }
    }
    return r;
}

void addWinRate(Report& r, const Board& board, const std::vector<GhostSpawn>& spawns, int games,
                std::mt19937& rng) {
    int wins = 0;
    long total = 0;
    for (int i = 0; i < games; ++i) {
        const int turns = simulate(board, spawns, rng);
        if (turns > 0) {
            ++wins;
            total += turns;
        }
    }
    r.winRate = games > 0 ? wins * 100 / games : 0;
    r.avgTurns = wins > 0 ? static_cast<int>(total / wins) : 0;
}

void printReport(const char* label, const Map& map, const Report& r, bool showPlan) {
    int chasers = 0;
    int wanderers = 0;
    for (const GhostSpawn& g : map.ghostSpawns()) (g.type == 'G' ? chasers : wanderers)++;
    std::printf("%s %2dx%-2d G=%d W=%d | solvable: %-3s", label, map.cols(), map.rows(), chasers,
                wanderers, r.plan ? "yes" : "NO");
    if (r.plan) std::printf(" best %3zu turns, stalls %2d, closest %d", r.plan->size(), r.stalls, r.closest);
    std::printf(" | naive: %-4s", r.naive ? "wins" : "dies");
    if (r.winRate >= 0) std::printf(" | win rate %3d%% (avg %d turns)", r.winRate, r.avgTurns);
    std::printf("\n");
    if (showPlan && r.plan) {
        const char names[] = {'w', 's', 'a', 'd'};
        std::printf("    solution: ");
        for (int m : *r.plan) std::printf("%c", names[m]);
        std::printf("\n");
    }
}

std::vector<std::string> readLines(const std::string& path) {
    std::vector<std::string> lines;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

int checkAll(int games, bool showPlan) {
    std::mt19937 rng(12345);
    bool allGood = true;
    for (int level = 1;; ++level) {
        const std::string path = "levels/level" + std::to_string(level) + ".txt";
        if (!std::ifstream(path)) {
            if (level == 1) {
                std::printf("No levels found. Run from the project folder.\n");
                return 1;
            }
            break;
        }
        Map map;
        std::string error;
        if (!map.loadFromFile(path, error)) {
            std::printf("Level %d: INVALID - %s\n", level, error.c_str());
            allGood = false;
            continue;
        }
        const Board board(map);
        Report r = analyse(board, map.ghostSpawns(), 4'000'000);
        addWinRate(r, board, map.ghostSpawns(), games, rng);
        const std::string label = "Level " + std::to_string(level);
        printReport(label.c_str(), map, r, showPlan);
        if (!r.plan) allGood = false;
    }
    return allGood ? 0 : 1;
}

// Tries random ghost placements on a level's walls/doors/start and prints the best map.
// mode: "" = the naive path must die, "naive" = either way, "easy" = the naive path must win.
int tune(int level, int chasers, int wanderers, int trials, int minWinRate, const std::string& mode) {
    const bool naiveOk = mode == "naive" || mode == "easy";
    const bool mustBeNaive = mode == "easy";
    const std::string path = "levels/level" + std::to_string(level) + ".txt";
    std::vector<std::string> layout = readLines(path);
    for (std::string& line : layout)
        for (char& c : line)
            if (c == 'G' || c == 'W') c = '.';

    // A copy with one dummy ghost, only so the map validates for the Board.
    std::vector<std::string> baseLines = layout;
    bool placed = false;
    for (std::string& line : baseLines) {
        const std::size_t c = line.find('.');
        if (!placed && c != std::string::npos) {
            line[c] = 'G';
            placed = true;
        }
    }
    std::vector<Position> floor;
    std::string error;
    Map base;
    if (!base.loadFromLines(baseLines, error)) {
        std::printf("Layout invalid: %s\n", error.c_str());
        return 1;
    }
    const Board board(base);
    const Position start = base.playerStart();
    const int shortest = board.doorDistance(start);

    for (int r = 0; r < base.rows(); ++r)
        for (int c = 0; c < base.cols(); ++c)
            if (layout[r][c] == '.' && board.distance(start, {r, c}) >= 6) floor.push_back({r, c});

    struct Candidate {
        std::vector<GhostSpawn> spawns;
        Report report;
        int score;
    };
    std::vector<Candidate> best;
    std::mt19937 rng(static_cast<unsigned>(level * 7919 + trials));
    const int count = chasers + wanderers;

    for (int t = 0; t < trials; ++t) {
        std::shuffle(floor.begin(), floor.end(), rng);
        std::vector<GhostSpawn> spawns;
        for (int i = 0; i < count; ++i) spawns.push_back({floor[i], i < chasers ? 'G' : 'W'});
        std::sort(spawns.begin(), spawns.end(),
                  [](const GhostSpawn& a, const GhostSpawn& b) { return a.position < b.position; });

        Report r = analyse(board, spawns, 250'000);
        if (!r.plan || (r.naive && !naiveOk) || (!r.naive && mustBeNaive)) continue;
        if (r.closest > 3) continue;  // no tension: the escape never meets a ghost
        const int detour = std::min(30, static_cast<int>(r.plan->size()) - shortest);
        const int tension = r.closest <= 1 ? 12 : r.closest == 2 ? 8 : 0;
        const int score = detour + tension - 4 * r.stalls;
        best.push_back({spawns, r, score});
    }
    std::sort(best.begin(), best.end(), [](const Candidate& a, const Candidate& b) { return a.score > b.score; });
    if (best.size() > 10) best.resize(10);
    if (best.empty()) {
        std::printf("No candidate found.\n");
        return 1;
    }

    // Rank the top candidates again with the simulated win rate.
    const Candidate* pick = nullptr;
    int pickScore = -1000;
    for (Candidate& c : best) {
        if (wanderers > 0) addWinRate(c.report, board, c.spawns, 40, rng);
        else c.report.winRate = 100;
        if (c.report.winRate < minWinRate) continue;
        const int total = c.score + c.report.winRate / 5;
        if (total > pickScore) {
            pickScore = total;
            pick = &c;
        }
    }
    if (pick == nullptr) {
        std::printf("No candidate reached a %d%% win rate.\n", minWinRate);
        return 1;
    }

    std::vector<std::string> out = layout;
    for (const GhostSpawn& g : pick->spawns) out[g.position.row][g.position.col] = g.type;
    Map result;
    result.loadFromLines(out, error);
    printReport("Tuned", result, pick->report, true);
    for (const std::string& line : out) std::printf("%s\n", line.c_str());
    return 0;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "tune") {
        if (argc < 7) {
            std::printf("usage: level_check tune <level> <G> <W> <trials> <minWinRate> [naive|easy]\n");
            return 1;
        }
        return tune(std::atoi(argv[2]), std::atoi(argv[3]), std::atoi(argv[4]), std::atoi(argv[5]),
                    std::atoi(argv[6]), argc > 7 ? argv[7] : "");
    }
    const int games = argc > 1 ? std::atoi(argv[1]) : 100;
    return checkAll(games, argc > 2);
}
