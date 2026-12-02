# Zombie Warfare

A territory-capture arcade game in the classic area-capture style, written in C++17 with SFML. You cut across a zombie-infested field and race back to safe land. Every area the zombies can't reach becomes yours. Capture 80% of the field to win, and don't let a zombie touch your trail.

![Zombie Warfare: a game in progress](docs/screenshot.png)

## Features

- **Single player and local two-player modes.** Player 2 owns the bottom and right edges, and the two players can't walk on each other's land.
- **Accounts:** sign up and log in inside the game window. Each account has its own saved game.
- **Saving:** single-player games are saved after every capture and when you quit. Choose *Continue* to pick a game back up.
- **High scores:** a top-five table stored on disk.
- **Themes:** four colour themes (Classic, Bricks, Retro, Graveyard), each with a live preview.
- **Freeze power-up:** stops every zombie for two seconds.
- **No image files.** Everything is drawn in code: the tiles, the zombies and the menus.

## Controls

| | Player 1 | Player 2 |
| --- | --- | --- |
| Move | Arrow keys | W A S D |
| Freeze the zombies | Space | Left Shift |

In the menus, use the Up and Down arrows, then Enter to choose. During a game, Esc saves and returns to the menu.

## Rules

- When you leave your safe land, you draw a trail through the infected zone. Get back to your land to seal it.
- Sealing a trail turns the trail into land. Any area with no zombie in it becomes yours too.
- You are bitten if a zombie touches your trail or if you cross your own trail. Two players also can't cross each other's trails.
- The first three big captures (10 or more tiles) score double. Later on, captures of 5 or more tiles score double, then quadruple.
- Captures earn freeze charges, at most one per capture. The first comes at 50 points, the next at 70, then one every 30 points after that.
- Single player: capture 80% of the inner field to win.
- Two players: if one player is bitten, the other wins. Once the two players together hold 80% of the field, whoever holds more wins.

## Data structures inside

| Structure | Where | What it does |
| --- | --- | --- |
| **AVL tree** | `src/AVL.h` | Holds the theme inventory, keyed by theme ID, with single and double rotations to stay balanced. The Themes menu lists the themes with an in-order traversal, so they come out sorted however they were inserted. Choosing one looks it up with an AVL search. |
| **Recursive flood fill** | `Board::capture` in `src/Board.h` | Marks every cell the zombies can still reach. All the unmarked infected cells then become the player's land. |
| **2D grid** | `Board::grid` | 25 × 40 cells. Each cell is empty, land, or a trail belonging to player 1 or player 2. |
| **Files** | `src/Storage.h` | One account file and one save file per player, plus a sorted top-five high-score file. Everything lives under `saves/`. |

The game rules (`Board.h`), the theme tree and the storage code don't depend on SFML at all. That is what lets `tests/tests.cpp` test them without a window.

## Build and run

You need a C++17 compiler and SFML.

**Linux / WSL**

```bash
sudo apt install libsfml-dev
make            # builds ./zombie-warfare
make run        # builds and starts the game
make test       # unit tests, no window needed
```

**CMake** (any platform with SFML installed; this setup hasn't been tested yet, the Makefile has)

```bash
cmake -B build
cmake --build build
./build/zombie-warfare
```

Run the game from the project folder, because it loads its font from `assets/fonts/`. It creates a `saves/` folder there for accounts, saved games and high scores.

**SFML version:** the code supports both SFML 3 and SFML 2.6 through a small compatibility header (`src/gfx.h`). It has been built and tested with SFML 3.0 only. The SFML 2.6 code path compiles in principle, but I haven't tested it.

Passwords are stored as a hash so they can't be read straight from the file. The hash is not cryptographic, so don't reuse a real password.

## Project structure

```
src/
  main.cpp     window, screens, input, drawing and the HUD
  Board.h      game rules: grid, movement, flood-fill capture, zombies, scoring
  AVL.h        AVL tree for the theme inventory
  Storage.h    accounts, saved games and high scores
  Menu.h       one menu class used by every screen
  gfx.h        SFML 2.6 / SFML 3 compatibility helpers
tests/
  tests.cpp    unit tests for the rules, the AVL tree and storage
assets/fonts/  DejaVu Sans Bold and its license
docs/          screenshot
```

`./zombie-warfare --screenshot docs/screenshot.png` regenerates the screenshot above. You can also pass `menu`, `themes` or `howto` as a third argument to capture those screens.

## What changed from the original version

This is a cleaned-up version of an earlier build of the game. The gameplay idea, the scoring, the AVL theme inventory, the login and the save files are all kept. These are the changes:

**Building and running**
- It builds with a Makefile or CMake against an installed SFML instead of a copy bundled with the project. Visual Studio and Windows-only SFML files are no longer required.
- Login used to happen in the console while the game window froze. It now happens inside the window.

**Crashes and bugs**
- An unknown username could log in, because the login result was never initialised.
- Player 2 started at column 200 of a 40-column grid, so two-player mode read memory outside the grid.
- The flood fill could read one row past the end of the grid.
- The theme menu's selection could run past the end of its text array.
- Esc closed the game from any screen. In a game it now saves and returns to the menu.
- After a game ended there was no way back to the menu. A finished game also stayed saved, so *Continue* reloaded it.
- The game wrote its save file on every frame (60 times a second). It now saves after each capture and when you leave.
- Zombies could spawn with zero speed, or inside land on a continued game. They now always start on a free cell and keep moving.
- One scoring branch could never run, because a broader condition was checked before it.

**Features finished**
- The high-score screen showed hard-coded names. It now keeps a real top five.
- Player 2 now has a score and their own freeze key. In two-player games, areas a player seals off count for them too, not just the trail.

**Assets**
- The downloaded menu images and the shareware fonts were removed.
- Everything is drawn in code now, with DejaVu Sans as the only font.

## Credits

Made by Muhammad Bilal ([@BigB-904](https://github.com/BigB-904), 23i-0595).

The font is [DejaVu Sans](https://dejavu-fonts.github.io/); its license is in `assets/fonts/DejaVu-LICENSE.txt`.

## License

[MIT](LICENSE)
