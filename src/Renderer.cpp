#include "Renderer.h"

#include "Ghost.h"
#include "Map.h"
#include "Player.h"
#include "ScoreManager.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace {

namespace Color {
constexpr const char* Reset = "\x1b[0m";
constexpr const char* Bold = "\x1b[1m";
constexpr const char* Gray = "\x1b[90m";
constexpr const char* Red = "\x1b[91m";
constexpr const char* Green = "\x1b[92m";
constexpr const char* Yellow = "\x1b[93m";
constexpr const char* Cyan = "\x1b[96m";
constexpr const char* White = "\x1b[97m";
constexpr const char* BoldRed = "\x1b[1;91m";
constexpr const char* BoldGreen = "\x1b[1;92m";
constexpr const char* BoldYellow = "\x1b[1;93m";
constexpr const char* CaughtTile = "\x1b[1;97;41m";  // white on red
constexpr const char* LogoTop = "\x1b[43m";            // yellow block
constexpr const char* LogoBottom = "\x1b[41m";         // red block
}  // namespace Color

// 5x5 pixel font for the title logo. Only the letters we need.
const char* const* glyph(char letter) {
    static const char* const E[] = {"#####", "#....", "####.", "#....", "#####"};
    static const char* const S[] = {".####", "#....", ".###.", "....#", "####."};
    static const char* const C[] = {".####", "#....", "#....", "#....", ".####"};
    static const char* const A[] = {".###.", "#...#", "#####", "#...#", "#...#"};
    static const char* const P[] = {"####.", "#...#", "####.", "#....", "#...."};
    static const char* const H[] = {"#...#", "#...#", "#####", "#...#", "#...#"};
    static const char* const L[] = {"#....", "#....", "#....", "#....", "#####"};
    static const char* const W[] = {"#...#", "#...#", "#.#.#", "##.##", "#...#"};
    static const char* const Y[] = {"#...#", ".#.#.", "..#..", "..#..", "..#.."};
    static const char* const Blank[] = {".....", ".....", ".....", ".....", "....."};
    switch (letter) {
        case 'E': return E;
        case 'S': return S;
        case 'C': return C;
        case 'A': return A;
        case 'P': return P;
        case 'H': return H;
        case 'L': return L;
        case 'W': return W;
        case 'Y': return Y;
        default: return Blank;
    }
}

int terminalWidth() {
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
        return info.srWindow.Right - info.srWindow.Left + 1;
    }
#else
    winsize size{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col > 0) {
        return size.ws_col;
    }
#endif
    return 80;
}

#ifdef _WIN32
// The classic Windows console opens at 120x30, a little short for the largest
// level plus the win panel. Grow it if needed (terminals that refuse just ignore it).
void growConsole(HANDLE out, int minCols, int minRows) {
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (!GetConsoleScreenBufferInfo(out, &info)) return;
    const int width = info.srWindow.Right - info.srWindow.Left + 1;
    const int height = info.srWindow.Bottom - info.srWindow.Top + 1;
    if (width >= minCols && height >= minRows) return;

    const COORD largest = GetLargestConsoleWindowSize(out);
    const int cols = std::min(std::max(minCols, width), static_cast<int>(largest.X));
    const int rows = std::min(std::max(minRows, height), static_cast<int>(largest.Y));
    if (cols <= 0 || rows <= 0) return;

    COORD buffer = info.dwSize;
    buffer.X = static_cast<SHORT>(std::max(static_cast<int>(buffer.X), cols));
    buffer.Y = static_cast<SHORT>(std::max(static_cast<int>(buffer.Y), rows));
    SetConsoleScreenBufferSize(out, buffer);

    const int top = std::min(static_cast<int>(info.srWindow.Top), buffer.Y - rows);
    SMALL_RECT window;
    window.Left = 0;
    window.Top = static_cast<SHORT>(top);
    window.Right = static_cast<SHORT>(cols - 1);
    window.Bottom = static_cast<SHORT>(top + rows - 1);
    SetConsoleWindowInfo(out, TRUE, &window);
}
#endif

std::string stepsText(int steps) {
    return std::to_string(steps) + (steps == 1 ? " step" : " steps");
}

std::string turnsText(int turns) {
    return std::to_string(turns) + (turns == 1 ? " turn" : " turns");
}

std::string movesText(int moves) {
    return std::to_string(moves) + (moves == 1 ? " move" : " moves");
}

// 12345 ms -> "12.3 s"
std::string secondsText(int ms) {
    const int tenths = ms / 100;
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " s";
}

// A score in the unit of its mode: turns (turn-based) or seconds (real-time).
std::string scoreText(GameMode mode, int score) {
    return mode == GameMode::RealTime ? secondsText(score) : turnsText(score);
}

const char* modeName(GameMode mode) {
    return mode == GameMode::RealTime ? "Real-time" : "Turn-based";
}

}  // namespace

Renderer::Renderer() {
#ifdef _WIN32
    // Windows 10+ understands ANSI codes once virtual terminal processing is on.
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    console_ = out != INVALID_HANDLE_VALUE && GetConsoleMode(out, &mode);
    ansi_ = console_ && SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    if (console_) {
        SetConsoleTitleA("Escape Hallway");
        growConsole(out, 100, 38);
    }
#else
    console_ = isatty(STDOUT_FILENO) != 0;
    ansi_ = console_;
    if (ansi_) std::cout << "\x1b]0;Escape Hallway\x07";
#endif
    if (ansi_) std::cout << "\x1b[?25l";  // hide the cursor while playing
}

Renderer::~Renderer() {
    if (ansi_) std::cout << Color::Reset << "\x1b[?25h";  // restore colors and cursor
    std::cout.flush();
}

std::string Renderer::paint(const std::string& text, const char* color) const {
    return ansi_ ? std::string(color) + text + Color::Reset : text;
}

void Renderer::present(const std::string& frame, bool inPlace) {
    if (ansi_) {
        // Game turns: move to the top-left and overwrite in place, clearing each
        // line's leftovers. This avoids the flicker of a full clear every turn.
        // Other screens: clear the screen and the scrollback first.
        std::string out = inPlace ? "\x1b[H" : "\x1b[H\x1b[2J\x1b[3J";
        out.reserve(frame.size() * 2);
        for (const char c : frame) {
            if (c == '\n') out += "\x1b[K";
            out += c;
        }
        out += "\x1b[J";
        std::cout << out << std::flush;
        return;
    }
#ifdef _WIN32
    if (console_) std::system("cls");
#else
    if (console_) std::system("clear");
#endif
    if (!console_) std::cout << "\n========================================\n";
    std::cout << frame << std::flush;
}

void Renderer::append(const std::string& text) {
    std::cout << text << std::flush;
}

std::string Renderer::logo() const {
    // Two pixels per cell look square on most fonts; fall back to one on narrow terminals.
    const int pixelWidth = terminalWidth() >= 88 ? 2 : 1;
    const std::string words[2] = {"ESCAPE", "HALLWAY"};
    const char* colors[2] = {Color::LogoTop, Color::LogoBottom};

    std::string art = "\n";
    for (int w = 0; w < 2; ++w) {
        for (int row = 0; row < 5; ++row) {
            std::string line = "  ";
            for (std::size_t i = 0; i < words[w].size(); ++i) {
                if (i > 0) line += std::string(pixelWidth, ' ');
                const char* bits = glyph(words[w][i])[row];
                for (int col = 0; col < 5; ++col) {
                    const std::string cell(pixelWidth, bits[col] == '#' ? '#' : ' ');
                    line += bits[col] == '#' && ansi_ ? paint(std::string(pixelWidth, ' '), colors[w])
                                                      : cell;
                }
            }
            art += line + "\n";
        }
        art += "\n";
    }
    return art;
}

std::string Renderer::tagline() const {
    return "  " + paint("Reach the door... or die trying.", Color::BoldYellow) + "\n";
}

void Renderer::drawTitle() {
    std::ostringstream out;
    out << logo() << tagline() << "\n\n"
        << "  " << paint("Press any key to continue...", Color::Gray) << "\n";
    present(out.str());
}

void Renderer::drawMainMenu(GameMode mode) {
    const char* modeHelp = mode == GameMode::RealTime ? "ghosts hunt you even when you stand still"
                                                      : "ghosts move only after you move";
    std::ostringstream out;
    out << logo() << tagline() << "\n"
        << "  " << paint("1", Color::BoldYellow) << "  Start Game\n"
        << "  " << paint("2", Color::BoldYellow) << "  Select Level\n"
        << "  " << paint("3", Color::BoldYellow) << "  Mode: " << paint(modeName(mode), Color::BoldGreen)
        << paint(std::string(" - ") + modeHelp + "  [3 = switch]", Color::Gray) << "\n"
        << "  " << paint("4", Color::BoldYellow) << "  How to Play\n"
        << "  " << paint("5", Color::BoldYellow) << "  High Scores\n"
        << "  " << paint("6", Color::BoldYellow) << "  Exit\n\n"
        << "  " << paint("Choose an option (1-6)", Color::Gray) << "\n";
    present(out.str());
}

void Renderer::drawHowToPlay() {
    std::ostringstream out;
    out << "\n  " << paint("HOW TO PLAY", Color::BoldYellow) << "\n\n"
        << "  You are trapped in a haunted hallway maze. Reach any exit door\n"
        << "  (" << paint("D", Color::BoldYellow) << ") before a ghost reaches you.\n\n"
        << "  " << paint("CONTROLS", Color::Cyan) << "\n"
        << "    W / Up arrow       move up\n"
        << "    A / Left arrow     move left\n"
        << "    S / Down arrow     move down\n"
        << "    D / Right arrow    move right\n"
        << "    P                  pause (real-time mode)\n"
        << "    R                  restart the level\n"
        << "    Q                  quit to the main menu\n\n"
        << "  " << paint("MODES", Color::Cyan) << "  (switch with option 3 in the main menu)\n"
        << "    Real-time   The ghosts move on their own clock and hunt you down, even\n"
        << "                while you stand still. They get faster every level, but\n"
        << "                you are always a little faster. Score = fastest time.\n"
        << "    Turn-based  The ghosts move one tile after each of your moves.\n"
        << "                Take your time and think. Score = fewest turns.\n\n"
        << "  " << paint("RULES", Color::Cyan) << "\n"
        << "    - Everyone moves one tile at a time: no diagonals, no walking through walls.\n"
        << "    - Bumping into a wall does not cost a move.\n"
        << "    - Step onto a door to escape. Ghosts can stand on doors but can't use them.\n"
        << "    - If a ghost reaches your tile, or you walk into a ghost, you die.\n\n"
        << "  " << paint("GHOSTS", Color::Cyan) << "\n"
        << "    " << paint("G", Color::BoldRed) << "  Chaser    always takes the shortest path to you.\n"
        << "    " << paint("W", Color::Red) << "  Wanderer  chases half the time, wanders randomly otherwise.\n\n"
        << "  " << paint("TIPS", Color::Cyan) << "\n"
        << "    - A ghost right behind you can't catch you while you keep moving.\n"
        << "      The danger is the ghost AHEAD of you.\n"
        << "    - Walk loops around wall blocks to lead ghosts away from the door.\n\n"
        << "  " << paint("Press any key to go back...", Color::Gray) << "\n";
    present(out.str());
}

void Renderer::drawHighScores(const ScoreManager& scores, int levelCount) {
    std::ostringstream out;
    auto cell = [&](GameMode mode, int level) {
        const int best = scores.best(mode, level);
        std::string text = best > 0 ? scoreText(mode, best) : "--";
        text.resize(16, ' ');
        return best > 0 ? paint(text, Color::BoldGreen) : paint(text, Color::Gray);
    };

    out << "\n  " << paint("HIGH SCORES", Color::BoldYellow) << "\n\n"
        << "    " << paint("Level     Real-time       Turn-based", Color::Cyan) << "\n"
        << "    " << paint("          (fastest)       (fewest turns)", Color::Gray) << "\n";
    for (int level = 1; level <= levelCount; ++level) {
        out << "    " << level << (level < 10 ? "         " : "        ")
            << cell(GameMode::RealTime, level) << cell(GameMode::TurnBased, level) << "\n";
    }
    out << "\n  " << paint("Press any key to go back...", Color::Gray) << "\n";
    present(out.str());
}

void Renderer::drawLevelSelect(const ScoreManager& scores, int levelCount, GameMode mode) {
    std::ostringstream out;
    out << "\n  " << paint("SELECT LEVEL", Color::BoldYellow) << "   "
        << paint(std::string("(") + modeName(mode) + " mode)", Color::Gray) << "\n\n";
    for (int level = 1; level <= levelCount && level <= 9; ++level) {
        const int best = scores.best(mode, level);
        out << "    " << paint(std::to_string(level), Color::BoldYellow) << "  Level " << level;
        if (best > 0) out << "   " << paint("best: " + scoreText(mode, best), Color::Green);
        out << "\n";
    }
    const int last = levelCount < 9 ? levelCount : 9;
    out << "\n  " << paint("Press 1-" + std::to_string(last) + " to play, Q to go back", Color::Gray)
        << "\n";
    present(out.str());
}

void Renderer::drawGame(const Map& map, const Player& player,
                        const std::vector<std::unique_ptr<Ghost>>& ghosts, const HudInfo& hud,
                        BoardState state) {
    const bool caught = state == BoardState::Caught;
    std::ostringstream out;
    out << "\n  " << paint("ESCAPE HALLWAY", Color::BoldYellow) << "   "
        << paint("Level " + std::to_string(hud.level) + " of " + std::to_string(hud.levelCount),
                 Color::White)
        << "   " << paint(std::string(modeName(hud.mode)) + " mode", Color::Gray) << "\n\n";

    // Each tile is drawn two characters wide so the maze looks square.
    for (int r = 0; r < map.rows(); ++r) {
        std::string line = "  ";
        for (int c = 0; c < map.cols(); ++c) {
            const Position here(r, c);
            const Ghost* ghostHere = nullptr;
            for (const auto& ghost : ghosts) {
                if (ghost->position() == here) ghostHere = ghost.get();
            }

            if (here == player.position()) {
                line += caught ? paint("X ", Color::CaughtTile) : paint("@ ", Color::BoldGreen);
            } else if (ghostHere != nullptr) {
                const char* color = ghostHere->symbol() == 'G' ? Color::BoldRed : Color::Red;
                line += paint(std::string(1, ghostHere->symbol()) + " ", color);
            } else {
                switch (map.tileAt(here)) {
                    case Tile::Wall: line += paint("##", Color::Gray); break;
                    case Tile::Door: line += paint("D ", Color::BoldYellow); break;
                    case Tile::Floor: line += "  "; break;
                }
            }
        }
        out << line << "\n";
    }

    // Legend and status bar.
    out << "\n  " << paint("@", Color::BoldGreen) << " You   " << paint("G", Color::BoldRed)
        << " Chaser   " << paint("W", Color::Red) << " Wanderer   " << paint("D", Color::BoldYellow)
        << " Door\n\n";

    out << "  Level: " << paint(std::to_string(hud.level) + "/" + std::to_string(hud.levelCount), Color::White);
    if (hud.mode == GameMode::RealTime) {
        out << "   Time: " << paint(secondsText(hud.elapsedMs), Color::White)
            << "   Moves: " << paint(std::to_string(hud.turn), Color::White);
    } else {
        out << "   Turn: " << paint(std::to_string(hud.turn), Color::White);
    }
    out << "   Ghosts: " << paint(std::to_string(hud.ghostCount), Color::White) << "   Best: "
        << (hud.best > 0 ? paint(scoreText(hud.mode, hud.best), Color::Green) : paint("--", Color::Gray))
        << "\n";

    if (caught || hud.closestGhost == 0) {
        out << "  " << paint("A ghost got you!", Color::BoldRed) << "\n";
    } else if (hud.closestGhost < 0) {
        out << "  " << paint("No ghost can reach you.", Color::Green) << "\n";
    } else if (hud.closestGhost <= 2) {
        out << "  " << paint("Closest ghost: " + stepsText(hud.closestGhost) + " away!", Color::BoldRed)
            << "\n";
    } else {
        out << "  Closest ghost: " << stepsText(hud.closestGhost) << " away.\n";
    }

    out << "  " << (hud.message.empty() ? "" : paint("> " + hud.message, Color::Yellow)) << "\n\n";
    if (state == BoardState::Playing) {
        const char* keys = hud.mode == GameMode::RealTime
                               ? "W A S D / Arrows: move    P: pause    R: restart    Q: main menu"
                               : "W A S D / Arrows: move    R: restart    Q: main menu";
        out << "  " << paint(keys, Color::Gray) << "\n";
    }
    present(out.str(), true);
}

void Renderer::drawWinPanel(GameMode mode, int score, int moves, int previousBest, bool newRecord,
                            bool lastLevel) {
    std::ostringstream out;
    out << "  " << paint("*** YOU ESCAPED! ***", Color::BoldGreen) << "\n";
    if (mode == GameMode::RealTime) {
        out << "  You escaped in " << paint(secondsText(score), Color::BoldYellow) << " ("
            << movesText(moves) << ")!\n";
    } else {
        out << "  You escaped in " << paint(turnsText(score), Color::BoldYellow) << "!\n";
    }
    if (newRecord) {
        out << "  " << paint("NEW RECORD!", Color::BoldYellow);
        if (previousBest > 0) {
            out << paint("  (previous best: " + scoreText(mode, previousBest) + ")", Color::Gray);
        }
        out << "\n";
    } else {
        out << "  " << paint("Best: " + scoreText(mode, previousBest), Color::Gray) << "\n";
    }
    out << "\n";
    if (lastLevel) {
        out << "  " << paint("You escaped every level! You beat Escape Hallway!", Color::BoldYellow) << "\n\n"
            << "  " << paint("Press any key to return to the main menu...", Color::Gray) << "\n";
    } else {
        out << "  " << paint("N", Color::BoldYellow) << "  Next level     "
            << paint("M", Color::BoldYellow) << "  Main menu\n";
    }
    append(out.str());
}

void Renderer::drawLosePanel() {
    std::ostringstream out;
    out << "  " << paint("*** A ghost caught you! ***", Color::BoldRed) << "\n\n"
        << "  " << paint("R", Color::BoldYellow) << "  Retry     " << paint("M", Color::BoldYellow)
        << "  Main menu\n";
    append(out.str());
}

void Renderer::drawError(const std::string& message) {
    std::ostringstream out;
    out << "\n  " << paint("ERROR", Color::BoldRed) << "\n\n  " << message << "\n\n"
        << "  " << paint("Press any key to continue...", Color::Gray) << "\n";
    present(out.str());
}

void Renderer::drawGoodbye() {
    std::ostringstream out;
    out << "\n  " << paint("Thanks for playing Escape Hallway. See you in the dark...", Color::BoldYellow)
        << "\n\n";
    present(out.str());
}
