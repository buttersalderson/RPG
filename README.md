# Gauley Ko Byatha

Gauley Ko Byatha is a Nepal-inspired top-down role-playing game built with C++17 and Qt 6. Explore connected villages, forests, mountain roads, caves, shrines, and the Spirit Realm while helping local people and confronting folklore-inspired guardians.

The project is a work in progress.

## Highlights

- Four handcrafted regions followed by procedurally generated Spirit Realm maps.
- Animated player movement, working collision, caves, roads, forests, towns, and hidden boss sanctums.
- Villagers with routines, localized conversations, side quests, and persistent world memory.
- Animated dogs, horses, cows, chickens, birds, goats, and yaks.
- Choice-driven battles with FIGHT, ACT, ITEM, and MERCY actions.
- Eight original pixel-art boss arenas with animated weather, embers, shadows, spirit effects, precision strike timing, and readable dodge telegraphs.
- Persistent music and effects volume controls with keyboard and mouse support.
- Karma, upgrades, relics, blessings, and multiple ending states.
- Fullscreen 4:3 presentation with keyboard and mouse support.

## Requirements

- CMake 3.16 or newer
- A C++17 compiler
- Qt 6 with the Widgets and Multimedia modules

## Build

### Qt Creator

1. Open `CMakeLists.txt` in Qt Creator.
2. Select a Qt 6 Desktop kit.
3. Configure, build, and run the `GauleyKoByatha` target.

### Command line

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="path/to/Qt/6.x/compiler"
cmake --build build
ctest --test-dir build --output-on-failure
```

CMake copies the complete `assets` directory beside the executable after each build.

### Portable Windows package

From PowerShell, create a release folder and ZIP containing the game, assets,
Qt libraries, multimedia plugins, and MinGW runtime:

```powershell
.\tools\package_windows.ps1
```

The playable package is written to `dist/GauleyKoByatha-Windows-x64/` and
`dist/GauleyKoByatha-Windows-x64.zip`. Run `GauleyKoByatha.exe` inside the
extracted folder; Qt does not need to be installed on the player's computer.

## Controls

| Action | Keys |
| --- | --- |
| Move | WASD or arrow keys |
| Interact | Z, E, or Enter |
| Confirm menus | Z or Enter |
| Quest journal | Q |
| Cancel / menu | Escape |
| Toggle fullscreen | F11 or Alt+Enter |
| Small window mode | F10 |

Battle menus also support the mouse. During enemy attacks, use WASD or the arrow keys to move the heart.

## Tests

The `map_progression_smoke` test verifies map routes, cave and interaction access, scenery collision, NPC and animal routines, sprite-sheet integrity, progression, saves, and packaged assets.

```sh
ctest --test-dir build --output-on-failure
```

## Project structure

```text
assets/   Art, fonts, music, sound effects, tiles, and sprite sheets
src/      Qt/C++ game source
tests/    Progression, collision, route, and asset smoke tests
```

Save data is written as `world_remembers.json` beside the executable and is intentionally excluded from version control.
