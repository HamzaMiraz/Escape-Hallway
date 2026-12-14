#include "Game.h"

#include "Pathfinding.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;
using std::chrono::milliseconds;

namespace {

// ---------------------------------------------------------------------------
// Real-time speeds. Change these to make the game easier or harder.
// ---------------------------------------------------------------------------

// The player can take one step every PlayerStepTime.
constexpr milliseconds PlayerStepTime(150);

// Ghosts take one step every ghostStepTime(level), and get faster each level.
// They are always slower than the player, so any level that can be won in
// turn-based mode can be won in real-time mode too.
milliseconds ghostStepTime(int level) {
    static const int stepMs[] = {420, 360, 310, 270, 240};
    const int count = static_cast<int>(sizeof(stepMs) / sizeof(stepMs[0]));
    return milliseconds(level >= 1 && level <= count ? stepMs[level - 1] : 220);
}

// How often the screen refreshes when nothing moves (keeps the clock ticking).
constexpr milliseconds RedrawEvery(100);

// Seeds the generator from the OS and the clock, so every game plays differently.
std::mt19937 makeRng() {
    std::random_device device;
    const auto now = static_cast<std::uint32_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    std::seed_seq seed{device(), device(), now};
    return std::mt19937(seed);
}

bool directionFor(Key key, Position& direction) {
    switch (key) {
        case Key::Up: direction = Direction::Up; return true;
        case Key::Down: direction = Direction::Down; return true;
        case Key::Left: direction = Direction::Left; return true;
        case Key::Right: direction = Direction::Right; return true;
        default: return false;
    }
}

bool isBackKey(const KeyEvent& event) {
    return event.key == Key::Quit || event.key == Key::Escape || event.key == Key::EndOfInput;
}

int millisecondsBetween(Input::Clock::time_point from, Input::Clock::time_point to) {
    return static_cast<int>(std::chrono::duration_cast<milliseconds>(to - from).count());
}

}  // namespace

Game::Game(fs::path gameDirectory)
    : directory_(std::move(gameDirectory)),
      scores_(directory_ / "scores.txt"),
      rng_(makeRng()) {
    levelCount_ = countLevels();
    scores_.load();
}

// ---------------------------------------------------------------------------
// Menus
// ---------------------------------------------------------------------------

void Game::run() {
    renderer_.drawTitle();
    if (Input::readKey().key == Key::EndOfInput) return;

    while (true) {
        renderer_.drawMainMenu(mode_);
        const KeyEvent event = Input::readKey();
        if (event.key == Key::EndOfInput) break;

        if (event.ch == '1') {
            playFrom(1);
        } else if (event.ch == '2') {
            selectLevel();
        } else if (event.ch == '3') {
            mode_ = mode_ == GameMode::RealTime ? GameMode::TurnBased : GameMode::RealTime;
        } else if (event.ch == '4') {
            renderer_.drawHowToPlay();
            Input::waitForKey();
        } else if (event.ch == '5') {
            renderer_.drawHighScores(scores_, levelCount_);
            Input::waitForKey();
        } else if (event.ch == '6' || isBackKey(event)) {
            break;
        }
    }
    renderer_.drawGoodbye();
}

void Game::selectLevel() {
    while (true) {
        renderer_.drawLevelSelect(scores_, levelCount_, mode_);
        const KeyEvent event = Input::readKey();
        if (isBackKey(event)) return;

        const int choice = event.ch - '0';
        if (choice >= 1 && choice <= levelCount_ && choice <= 9) {
            playFrom(choice);
            return;
        }
    }
}

// Plays levels in order, starting at 'level', until the player stops or wins them all.
void Game::playFrom(int level) {
    while (level >= 1 && level <= levelCount_) {
        const int previousBest = scores_.best(mode_, level);
        const LevelResult result = playLevel(level);

        if (result == LevelResult::Quit || result == LevelResult::LoadError) {
            return;
        }
        if (result == LevelResult::Lost) {
            if (!askRetry()) return;
            continue;  // same level again
        }
        if (!askNextLevel(level, previousBest)) return;
        ++level;
    }
}

bool Game::askNextLevel(int level, int previousBest) {
    const bool newRecord = scores_.submit(mode_, level, score());
    const bool lastLevel = level == levelCount_;
    renderer_.drawWinPanel(mode_, score(), turn_, previousBest, newRecord, lastLevel);

    Input::discardPending();  // ignore keys still held from the last move
    if (lastLevel) {
        Input::waitForKey();
        return false;
    }
    while (true) {
        const KeyEvent event = Input::readKey();
        if (event.ch == 'n' || event.key == Key::Enter) return true;
        if (event.ch == 'm' || isBackKey(event)) return false;
    }
}

bool Game::askRetry() {
    renderer_.drawLosePanel();
    Input::discardPending();
    while (true) {
        const KeyEvent event = Input::readKey();
        if (event.ch == 'r' || event.key == Key::Enter) return true;
        if (event.ch == 'm' || isBackKey(event)) return false;
    }
}

// ---------------------------------------------------------------------------
// One level
// ---------------------------------------------------------------------------

Game::LevelResult Game::playLevel(int level) {
    std::string error;
    if (!loadLevel(level, error)) {
        renderer_.drawError(error);
        Input::waitForKey();
        return LevelResult::LoadError;
    }
    Input::discardPending();
    return mode_ == GameMode::RealTime ? runRealTime() : runTurnBased();
}

// Real-time loop. Ghosts move on their own timer, toward wherever the player is
// at that moment. The player moves as soon as a key is pressed, at most one
// step every PlayerStepTime. A key pressed too early is remembered and used as
// soon as the player is ready again.
Game::LevelResult Game::runRealTime() {
    const milliseconds ghostStep = ghostStepTime(level_);
    auto start = Input::now();
    auto nextGhostStep = start + ghostStep;
    auto playerReady = start;
    auto nextRedraw = start;
    std::optional<Position> queuedMove;
    std::string message = "The ghosts are coming. Run for a door (D)!";
    bool changed = true;

    while (true) {
        auto now = Input::now();

        // The player's move, if one is waiting and the player is ready.
        if (queuedMove && now >= playerReady) {
            const MoveResult result = movePlayer(*queuedMove);
            queuedMove.reset();
            changed = true;
            if (result == MoveResult::Blocked) {
                message = "You can't move there!";
            } else {
                message.clear();
                playerReady = now + PlayerStepTime;
            }
            elapsedMs_ = millisecondsBetween(start, now);
            if (result == MoveResult::Won) {
                drawBoard("You found the exit!", BoardState::Escaped);
                return LevelResult::Won;
            }
            if (result == MoveResult::Lost) {
                drawBoard("", BoardState::Caught);
                return LevelResult::Lost;
            }
        }

        // The ghosts' step, whenever their timer runs out.
        if (now >= nextGhostStep) {
            nextGhostStep += ghostStep;
            if (nextGhostStep < now) nextGhostStep = now + ghostStep;  // after a long stall
            changed = true;
            if (moveGhosts(player_.position())) {
                elapsedMs_ = millisecondsBetween(start, now);
                drawBoard("", BoardState::Caught);
                return LevelResult::Lost;
            }
        }

        // Redraw after any change, and regularly so the clock keeps running.
        elapsedMs_ = millisecondsBetween(start, now);
        if (changed || now >= nextRedraw) {
            drawBoard(message);
            changed = false;
            nextRedraw = now + RedrawEvery;
        }

        // Sleep until the next thing happens, or a key arrives.
        auto wakeUp = std::min(nextGhostStep, nextRedraw);
        if (queuedMove) wakeUp = std::min(wakeUp, playerReady);
        const std::optional<KeyEvent> event =
            Input::readKeyFor(std::chrono::duration_cast<milliseconds>(wakeUp - now));
        if (!event) continue;

        if (isBackKey(*event)) return LevelResult::Quit;
        if (event->key == Key::Restart) {
            resetLevel();
            start = Input::now();
            nextGhostStep = start + ghostStep;
            playerReady = start;
            queuedMove.reset();
            message = "Level restarted.";
            changed = true;
            continue;
        }
        if (event->key == Key::Pause) {
            const auto pausedAt = Input::now();
            drawBoard("PAUSED - press any key to continue (Q = main menu)");
            const KeyEvent resume = Input::readKey();
            if (isBackKey(resume)) return LevelResult::Quit;
            // Shift every timer by the pause, so the pause costs no time.
            const auto paused = Input::now() - pausedAt;
            start += paused;
            nextGhostStep += paused;
            playerReady += paused;
            message.clear();
            changed = true;
            continue;
        }

        Position direction;
        if (directionFor(event->key, direction)) {
            queuedMove = direction;  // the newest key wins
        } else {
            message = "Use W A S D or the arrow keys to move. P pauses.";
            changed = true;
        }
    }
}

// Turn-based loop, one turn at a time:
//   1. draw  2. read a key  3. move the player (walls cost no turn)
//   4. door = win  5. walked into a ghost = lose  6. move every ghost
//   7. ghost on the player (or swapped tiles) = lose  8. count the turn, repeat
Game::LevelResult Game::runTurnBased() {
    std::string message = "Find a door (D) before the ghosts find you!";
    while (true) {
        drawBoard(message);                        // 1
        message.clear();

        const KeyEvent event = Input::readKey();  // 2
        if (isBackKey(event)) return LevelResult::Quit;
        if (event.key == Key::Restart) {
            resetLevel();
            message = "Level restarted.";
            continue;
        }
        Position direction;
        if (!directionFor(event.key, direction)) {
            message = "Use W A S D or the arrow keys to move.";
            continue;
        }

        const Position from = player_.position();
        MoveResult result = movePlayer(direction);  // 3, 4, 5 and 8
        if (result == MoveResult::Continue && moveGhosts(from)) {  // 6 and 7
            result = MoveResult::Lost;
        }

        switch (result) {
            case MoveResult::Continue:
                break;
            case MoveResult::Blocked:
                message = "You can't move there!";
                break;
            case MoveResult::Won:
                drawBoard("You found the exit!", BoardState::Escaped);
                return LevelResult::Won;
            case MoveResult::Lost:
                drawBoard("", BoardState::Caught);
                return LevelResult::Lost;
        }
    }
}

bool Game::loadLevel(int level, std::string& error) {
    Map loaded;
    if (!loaded.loadFromFile(levelPath(level), error)) {
        return false;
    }
    map_ = std::move(loaded);
    level_ = level;
    resetLevel();
    return true;
}

// Puts the player and ghosts back on their start tiles.
void Game::resetLevel() {
    turn_ = 0;
    elapsedMs_ = 0;
    player_ = Player(map_.playerStart());
    ghosts_.clear();
    for (const GhostSpawn& spawn : map_.ghostSpawns()) {
        if (auto ghost = Ghost::create(spawn.type, spawn.position)) {
            ghosts_.push_back(std::move(ghost));
        }
    }
}

// ---------------------------------------------------------------------------
// Rules shared by both modes
// ---------------------------------------------------------------------------

// Moves the player one tile and checks the result.
Game::MoveResult Game::movePlayer(Position direction) {
    // Walls and the grid edge block the move, and it does not count.
    if (!player_.tryMove(map_, direction)) {
        return MoveResult::Blocked;
    }
    ++turn_;  // counted now, so the winning (or fatal) move counts too

    // On a door: escaped. Checked before any ghost can move again.
    if (map_.isDoor(player_.position())) {
        return MoveResult::Won;
    }
    // Walked straight into a ghost.
    if (isGhostAt(player_.position())) {
        return MoveResult::Lost;
    }
    return MoveResult::Continue;
}

bool Game::moveGhosts(Position playerFrom) {
    const Position playerNow = player_.position();
    bool caught = false;

    // Ghosts move one at a time in map order, so a ghost sees where the
    // earlier ghosts have already moved. Each one heads for the player's
    // CURRENT position (BFS is recomputed every step).
    for (auto& ghost : ghosts_) {
        const Position ghostFrom = ghost->position();
        const Position target = ghost->nextMove(map_, playerNow, rng_);

        // Two ghosts can't share a tile: if the target is taken, wait this step.
        if (target != ghostFrom && map_.isWalkable(target) && !isGhostAt(target)) {
            ghost->setPosition(target);
        }

        const bool sameTile = ghost->position() == playerNow;
        const bool swapped = playerFrom != playerNow && ghost->position() == playerFrom &&
                             ghostFrom == playerNow;
        if (sameTile || swapped) {
            caught = true;
        }
    }
    return caught;
}

bool Game::isGhostAt(Position p) const {
    for (const auto& ghost : ghosts_) {
        if (ghost->position() == p) return true;
    }
    return false;
}

// BFS distance from the player to the nearest ghost, or -1 if none can reach.
int Game::closestGhostDistance() const {
    const DistanceGrid fromPlayer = Pathfinding::distancesFrom(map_, player_.position());
    int closest = Pathfinding::Unreachable;
    for (const auto& ghost : ghosts_) {
        const int d = Pathfinding::distanceAt(fromPlayer, ghost->position());
        if (d != Pathfinding::Unreachable && (closest == Pathfinding::Unreachable || d < closest)) {
            closest = d;
        }
    }
    return closest;
}

int Game::score() const {
    return mode_ == GameMode::RealTime ? std::max(1, elapsedMs_) : turn_;
}

void Game::drawBoard(const std::string& message, BoardState state) {
    HudInfo hud;
    hud.mode = mode_;
    hud.level = level_;
    hud.levelCount = levelCount_;
    hud.turn = turn_;
    hud.elapsedMs = elapsedMs_;
    hud.ghostCount = static_cast<int>(ghosts_.size());
    hud.closestGhost = closestGhostDistance();
    hud.best = scores_.best(mode_, level_);
    hud.message = message;
    renderer_.drawGame(map_, player_, ghosts_, hud, state);
}

// ---------------------------------------------------------------------------
// Files
// ---------------------------------------------------------------------------

fs::path Game::levelPath(int level) const {
    return directory_ / "levels" / ("level" + std::to_string(level) + ".txt");
}

// Levels are level1.txt, level2.txt, ... Adding a file adds a level.
int Game::countLevels() const {
    int count = 0;
    std::error_code ec;
    while (fs::exists(levelPath(count + 1), ec)) {
        ++count;
    }
    return count;
}
