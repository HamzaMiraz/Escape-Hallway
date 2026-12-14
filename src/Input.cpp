#include "Input.h"

#include <cctype>
#include <cstdio>
#include <iostream>
#include <thread>

#ifdef _WIN32
#include <conio.h>
#include <io.h>
#else
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace {

using std::chrono::milliseconds;

constexpr int EndOfInput = -1;
constexpr int CtrlC = 3;
constexpr int Esc = 27;

bool stdinIsTerminal() {
#ifdef _WIN32
    static const bool terminal = _isatty(_fileno(stdin)) != 0;
#else
    static const bool terminal = isatty(STDIN_FILENO) != 0;
#endif
    return terminal;
}

KeyEvent fromChar(int c) {
    KeyEvent event;
    if (c == EndOfInput || c == CtrlC) {
        event.key = Key::EndOfInput;
        return event;
    }
    event.ch = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    switch (event.ch) {
        case 'w': event.key = Key::Up; break;
        case 's': event.key = Key::Down; break;
        case 'a': event.key = Key::Left; break;
        case 'd': event.key = Key::Right; break;
        case 'q': event.key = Key::Quit; break;
        case 'r': event.key = Key::Restart; break;
        case 'p': event.key = Key::Pause; break;
        case '\r':
        case '\n':
        case ' ': event.key = Key::Enter; break;
        case Esc: event.key = Key::Escape; break;
        default: event.key = Key::Other; break;
    }
    return event;
}

KeyEvent special(Key key) {
    KeyEvent event;
    event.key = key;
    return event;
}

// ---------------------------------------------------------------------------
// Piped input with a virtual clock (automated tests)
// ---------------------------------------------------------------------------

namespace Piped {

constexpr milliseconds KeyGap(150);  // time between two piped key presses

Input::Clock::time_point virtualNow = Input::Clock::now();
int waiting = EndOfInput - 1;      // next character, read but not yet delivered
milliseconds untilWaiting(0);      // virtual time left before it is "pressed"
bool haveWaiting = false;

void fetch() {
    if (haveWaiting) return;
    int c = std::cin.get();
    while (c == '\n' || c == '\r') c = std::cin.get();
    waiting = c == std::char_traits<char>::eof() ? EndOfInput : c;
    untilWaiting = KeyGap;
    haveWaiting = true;
}

std::optional<KeyEvent> readFor(milliseconds timeout) {
    fetch();
    if (waiting != EndOfInput && untilWaiting > timeout) {
        untilWaiting -= timeout;
        virtualNow += timeout;
        return std::nullopt;  // the timeout runs out before the next key
    }
    virtualNow += waiting == EndOfInput ? milliseconds(0) : untilWaiting;
    haveWaiting = false;
    if (waiting == '.') return std::nullopt;  // '.' = no key pressed
    return fromChar(waiting);
}

KeyEvent read() {
    while (true) {
        fetch();
        if (waiting == EndOfInput) return fromChar(EndOfInput);
        if (auto event = readFor(untilWaiting)) return *event;
    }
}

}  // namespace Piped

// ---------------------------------------------------------------------------
// Real terminal
// ---------------------------------------------------------------------------

#ifdef _WIN32

KeyEvent readTerminal() {
    const int c = _getch();
    // Arrow keys arrive as a prefix (0 or 224) followed by a scan code.
    if (c == 0 || c == 224) {
        switch (_getch()) {
            case 72: return special(Key::Up);
            case 80: return special(Key::Down);
            case 75: return special(Key::Left);
            case 77: return special(Key::Right);
            default: return special(Key::Other);
        }
    }
    return fromChar(c);
}

bool waitForTerminalKey(milliseconds timeout) {
    const auto deadline = Input::Clock::now() + timeout;
    while (!_kbhit()) {
        if (Input::Clock::now() >= deadline) return false;
        std::this_thread::sleep_for(milliseconds(4));
    }
    return true;
}

void discardTerminal() {
    while (_kbhit()) _getch();
}

#else

// Raw mode (no line buffering, no echo, Ctrl+C read as a key) for the whole
// session; the original settings come back when the program ends.
class RawTerminal {
public:
    static void ensure() { static RawTerminal instance; }

    RawTerminal(const RawTerminal&) = delete;
    RawTerminal& operator=(const RawTerminal&) = delete;

private:
    RawTerminal() {
        active_ = tcgetattr(STDIN_FILENO, &original_) == 0;
        if (active_) {
            termios raw = original_;
            raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO | ISIG));
            raw.c_cc[VMIN] = 1;
            raw.c_cc[VTIME] = 0;
            tcsetattr(STDIN_FILENO, TCSANOW, &raw);
        }
    }
    ~RawTerminal() {
        if (active_) tcsetattr(STDIN_FILENO, TCSANOW, &original_);
    }

    termios original_{};
    bool active_ = false;
};

bool waitForTerminalKey(milliseconds timeout) {
    RawTerminal::ensure();
    pollfd fd{STDIN_FILENO, POLLIN, 0};
    return poll(&fd, 1, static_cast<int>(timeout.count())) > 0;
}

int readByte() {
    unsigned char c = 0;
    return read(STDIN_FILENO, &c, 1) == 1 ? c : EndOfInput;
}

KeyEvent readTerminal() {
    RawTerminal::ensure();
    const int c = readByte();
    if (c != Esc) return fromChar(c);

    // Arrow keys arrive as ESC [ A/B/C/D. A lone ESC is the Escape key.
    if (!waitForTerminalKey(milliseconds(30)) || readByte() != '[') return special(Key::Escape);
    if (!waitForTerminalKey(milliseconds(30))) return special(Key::Escape);
    switch (readByte()) {
        case 'A': return special(Key::Up);
        case 'B': return special(Key::Down);
        case 'C': return special(Key::Right);
        case 'D': return special(Key::Left);
        default: return special(Key::Other);
    }
}

void discardTerminal() {
    RawTerminal::ensure();
    tcflush(STDIN_FILENO, TCIFLUSH);
}

#endif

}  // namespace

namespace Input {

KeyEvent readKey() {
    std::cout.flush();
    return stdinIsTerminal() ? readTerminal() : Piped::read();
}

std::optional<KeyEvent> readKeyFor(milliseconds timeout) {
    std::cout.flush();
    if (timeout < milliseconds(0)) timeout = milliseconds(0);
    if (!stdinIsTerminal()) return Piped::readFor(timeout);
    if (!waitForTerminalKey(timeout)) return std::nullopt;
    return readTerminal();
}

void discardPending() {
    if (stdinIsTerminal()) discardTerminal();
}

Clock::time_point now() {
    return stdinIsTerminal() ? Clock::now() : Piped::virtualNow;
}

void waitForKey() {
    readKey();
}

}  // namespace Input
