// Escape Hallway: a turn-based terminal maze game.
// Reach the door... or die trying.

#include "Game.h"
#include "Input.h"
#include "Paths.h"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::string error;
    const auto directory = Paths::findGameDirectory(argc > 0 ? argv[0] : nullptr, error);
    if (directory.empty()) {
        std::cerr << "Escape Hallway: " << error << "\nPress any key to exit...\n";
        Input::waitForKey();  // keep the window open when started by double-click
        return 1;
    }

    Game game(directory);
    game.run();
    return 0;
}
