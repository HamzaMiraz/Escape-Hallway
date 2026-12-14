# Escape Hallway

*Reach the door... or die trying.*

A turn-based terminal maze game written in C++17 (standard library only).
You are trapped in a hallway maze full of ghosts that hunt you. Reach any
exit door before a ghost catches you.

---

## Quick start (Windows)

Double-click **`EscapeHallway.exe`**. That's it.

The exe is built with static linking, so it needs no compiler, no DLLs and no
setup. To play on another PC, copy the whole folder (or at least
`EscapeHallway.exe` together with the `levels` folder) and double-click the exe.
It runs on Windows 10 and 11.

## Controls

| Key                   | Action                |
|-----------------------|-----------------------|
| `W` / Up arrow        | move up               |
| `A` / Left arrow      | move left             |
| `S` / Down arrow      | move down             |
| `D` / Right arrow     | move right            |
| `P`                   | pause (real-time mode)|
| `R`                   | restart the level     |
| `Q`                   | quit to the main menu |

Keys work in upper and lower case, and you never need to press Enter.

## Game modes

Switch the mode with option **3** in the main menu.

| Mode                     | How the ghosts move                                                                  | High score     |
|--------------------------|---------------------------------------------------------------------------------------|----------------|
| **Real-time** (default)  | On their own clock, toward wherever you are *right now*, even if you stand still.     | fastest time   |
| **Turn-based**           | One tile after each of your moves. Nothing happens until you move.                    | fewest turns   |

In real-time mode you can take one step every 150 ms. Ghosts start at one step
every 420 ms on level 1 and get faster every level, down to 240 ms on level 5.
You are always faster than the ghosts, so every level can still be won.
To change the speeds, edit `PlayerStepTime` and `ghostStepTime()` at the top of
`src/Game.cpp`.

## Rules

- Everyone moves exactly one tile at a time: up, down, left or right. No diagonals,
  no walking through walls, no leaving the grid.
- Turn-based mode: **you move first, then every ghost moves one tile.**
- Bumping into a wall shows "You can't move there!" and does **not** cost a move.
- Step onto a door (`D`) and you escape: **you win**.
- If a ghost lands on your tile, you walk into a ghost, or you and a ghost swap
  tiles, **you die**.
- Ghosts can stand on doors, but only you can escape through them.
- Two ghosts can't share a tile. A ghost that is blocked by another ghost waits.

### Ghosts

| Symbol | Ghost    | Behaviour                                                       |
|--------|----------|-----------------------------------------------------------------|
| `G`    | Chaser   | Always takes the next step on the shortest path to you (BFS).   |
| `W`    | Wanderer | 50% of turns it chases like a Chaser, 50% it moves at random.   |

The status bar shows the closest ghost's real walking distance. It turns red
when a ghost is 2 steps away or closer.

### Tips

- A ghost directly behind you can never catch you while you keep moving.
  The dangerous ghost is the one **ahead** of you.
- Walk loops around blocks of wall to lead ghosts away from the door, then run for it.
- Your high score is the fewest turns you needed for a level.

## Screens

- **Title screen**: the logo and the tagline.
- **Main menu**: 1 Start Game, 2 Select Level, 3 Mode (Real-time / Turn-based),
  4 How to Play, 5 High Scores, 6 Exit.
- **Win**: "You escaped in 12.3 s (34 moves)!" (real-time) or "You escaped in N turns!"
  (turn-based), then Next Level or Main Menu.
  After the last level: "You escaped every level! You beat Escape Hallway!"
- **Lose**: "A ghost caught you!", then Retry or Main Menu.
- **High scores**: per level and per mode, saved in `scores.txt` next to the
  `levels` folder. The file is created automatically.

---

## Building from source

### Windows (MinGW g++)

Double-click **`build.bat`**, or run it in a terminal. It produces a static
`EscapeHallway.exe` in this folder. It uses:

1. a portable MinGW in `tools\mingw64\` if you put one there (optional), otherwise
2. any `g++` on your `PATH` (for example the MinGW that ships with Code::Blocks).

Manual command (static, runs on any Windows PC):

```
g++ -std=c++17 -Wall -Wextra -O2 -static -s src/*.cpp -o EscapeHallway.exe
```

Plain command from the specification (also compiles without warnings):

```
g++ -std=c++17 -Wall -Wextra src/*.cpp -o EscapeHallway
```

### Linux / macOS

```
./build.sh
./EscapeHallway
```

or `g++ -std=c++17 -Wall -Wextra -O2 src/*.cpp -o EscapeHallway`.
(With GCC 8 add `-lstdc++fs`. GCC 9 and newer need nothing extra.)

### CMake (any platform)

```
cmake -S . -B build
cmake --build build --config Release
```

CMake copies `levels/` next to the built executable, so it runs straight from `build/`.

## Where to run it from

The game finds its `levels` folder by looking, in order:

1. next to the executable,
2. one and two folders above the executable (for `build/` and `build/Release/`),
3. in the current working directory.

So double-clicking the exe works, and so does running it from the project folder.
`scores.txt` is saved in the same folder as `levels`.

---

## Levels

| Level | Size  | Chasers (G) | Wanderers (W) |
|-------|-------|-------------|---------------|
| 1     | 15x7  | 1           | 1             |
| 2     | 21x11 | 2           | 1             |
| 3     | 27x13 | 3           | 1             |
| 4     | 33x15 | 4           | 1             |
| 5     | 39x17 | 5           | 0             |

Every level is proven winnable by `tools/level_check.cpp`. It runs an exact
breadth-first search over complete game states (the player plus every ghost)
and checks that an escape exists in turn-based mode. On every level, walking
straight to the nearest door gets you killed, so you have to think.
In real-time mode you are faster than the ghosts. You could always copy a
turn-based win by moving once right after each ghost step, so real-time levels
can be won too.

### Make your own level

Levels are plain text files: `levels/level1.txt`, `levels/level2.txt`, ...
Add `level6.txt` and the game picks it up automatically.

| Symbol | Meaning                   |
|--------|---------------------------|
| `#`    | wall                      |
| `.`    | floor                     |
| `P`    | player start (exactly 1)  |
| `G`    | Chaser ghost start        |
| `W`    | Wanderer ghost start      |
| `D`    | exit door (1 or more)     |

Example:

```
###############
#P....#..G....#
#.##..#..##...D
#..#.....#W...#
##.#.###.#.####
#.............#
###############
```

A map is checked when it loads. It must be rectangular, have exactly one `P`, at
least one ghost and at least one door, and the player must be able to reach a door.
If not, the game shows what is wrong.

To check that your level can be beaten:

```
g++ -std=c++17 -O2 -Isrc tools/level_check.cpp src/Map.cpp src/Pathfinding.cpp src/Ghost.cpp src/ChaserGhost.cpp src/WandererGhost.cpp -o tools/level_check
tools/level_check 100 show
```

---

## Project structure

```
Escape Game/
├── EscapeHallway.exe        ready-to-play Windows build
├── build.bat / build.sh     build scripts
├── CMakeLists.txt
├── README.md
├── levels/level1.txt ... level5.txt
├── tools/level_check.cpp    level solver / difficulty checker (dev tool)
└── src/
    ├── main.cpp                   finds the game folder, starts the game
    ├── Game.h / Game.cpp          menus, level flow, real-time + turn-based loops, win/lose
    ├── GameMode.h                 RealTime / TurnBased
    ├── Map.h / Map.cpp            load, validate, query tiles
    ├── Position.h                 {row, col} + operators, the 4 directions
    ├── Entity.h                   base class: position + symbol
    ├── Player.h / Player.cpp      the player (inherits Entity)
    ├── Ghost.h / Ghost.cpp        abstract ghost, virtual nextMove(), factory
    ├── ChaserGhost.h / .cpp       always chases (inherits Ghost)
    ├── WandererGhost.h / .cpp     50% chase / 50% random (inherits Ghost)
    ├── Pathfinding.h / .cpp       BFS: distances, next step
    ├── Renderer.h / Renderer.cpp  screen clearing, ANSI colors, all screens
    ├── Input.h / Input.cpp        key presses with timeout (conio on Windows, termios + poll elsewhere)
    ├── ScoreManager.h / .cpp      high score file
    └── Paths.h / Paths.cpp        finds the levels folder from the exe location
```

Ghosts are stored as `std::vector<std::unique_ptr<Ghost>>` and move through the
virtual `nextMove()`. Random choices use `<random>` (`std::mt19937`).

### Real-time loop (`Game::runRealTime`)

The loop sleeps until the next event: a key press, the ghosts' next step, or
a screen refresh (every 100 ms, so the clock keeps running). A key moves the
player at once if 150 ms have passed since the last step. Otherwise the move
is remembered and made as soon as possible. When the ghost timer runs out,
every ghost takes one step toward the player's current tile.

### Turn order (`Game::runTurnBased`)

1. Draw the map and status bar.
2. Read the player's key.
3. Move the player. A wall or the grid edge blocks the move and costs no turn.
4. Player on a door: **win**.
5. Player walked into a ghost: **lose**.
6. Move every ghost one tile (blocked by other ghosts).
7. A ghost on the player's tile, or a ghost and the player swapped: **lose**.
8. Count the turn and repeat.
