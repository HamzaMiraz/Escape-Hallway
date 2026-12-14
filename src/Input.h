#pragma once

#include <chrono>
#include <optional>

// Logical keys the game cares about.
enum class Key { Up, Down, Left, Right, Quit, Restart, Pause, Enter, Escape, EndOfInput, Other };

struct KeyEvent {
    Key key = Key::Other;
    char ch = 0;  // the raw character (lowercased), used by the menus
};

// Reads key presses without waiting for Enter.
// Windows uses <conio.h> (_getch, _kbhit); Linux/macOS put the terminal in raw
// mode with termios and wait with poll().
//
// When input is piped (not a terminal), used for automated tests, every
// character is one key press arriving 150 ms after the previous one, and '.'
// means "no key for 150 ms". Time then runs on a virtual clock (see now()).
namespace Input {

using Clock = std::chrono::steady_clock;

// Blocks until a key is pressed.
KeyEvent readKey();

// Waits at most 'timeout' for a key. Returns std::nullopt if none came.
std::optional<KeyEvent> readKeyFor(std::chrono::milliseconds timeout);

// Throws away key presses that are waiting in the buffer.
void discardPending();

// The game clock: real time on a terminal, virtual time for piped input.
Clock::time_point now();

// Blocks until any key is pressed.
void waitForKey();

}  // namespace Input
