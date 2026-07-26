# Phase 2 Bug Inventory

No game-logic changes were made while compiling this inventory.

## Confirmed defects

### 1. Enemy-turn report captures display 1000 HP

- **Reproduction:** Launch a visual-QA boss capture with
  `GAULEY_CAPTURE_BATTLE_PHASE=enemy`.
- **Observed:** The player HUD displays `HP 1000/1000`.
- **Expected:** Report captures should display the real starting value,
  `HP 100/100`, while remaining alive long enough to show a pattern.
- **Root location:** `GameWidget::applyCharacterCreatorAndStart`.
- **Cause:** The capture harness changes both live HP and maximum HP instead of
  separating screenshot survivability from player progression.

### 2. Wandering Ban Jhankri outcome text calls it a goblin

- **Reproduction:** Kill or spare a normal, non-scripted Ban Jhankri encounter.
- **Observed:** The result says “The goblin is defeated” or “You spare the
  goblin.”
- **Expected:** The result should name the Ban Jhankri/spirit actually fought.
- **Root location:** `BattleSystem::finishKilled` and
  `BattleSystem::finishSpared`.
- **Cause:** Legacy generic-enemy copy remained after the encounter was changed
  from a goblin to Ban Jhankri.

## World/readability defects reserved for Phases 4–5

### 3. Biome surfaces have hard, mechanical boundaries

- **Reproduction:** Visit Mustang Foothills, Shadow Forest Pass, Frozen Shrine,
  or the Spirit Realm.
- **Observed:** Large rectangular terrain bands, abrupt ice/dark-ground
  boundaries, and repeated rows remain visually obvious.
- **Expected:** Short transition zones, clustered terrain, undergrowth, sparse
  mountain vegetation, rocks, snow cover, and natural gaps.
- **Root locations:** `TileMap::setMustangFoothillsMap`,
  `TileMap::setShadowForestMap`, `TileMap::setFrozenShrineMap`,
  `ProceduralMap::generate`, and `OverworldScene::placementsForArea`.

### 4. Spawn-to-exit preservation is diagnostic-only

- **Reproduction:** Add a blocking decorative cluster across the only remaining
  route, then call `OverworldScene::applyDecorationCollision`.
- **Observed:** `preserveSpawnToExitRoute` only logs a warning; it does not
  reject or remove the decoration that caused the blockage.
- **Expected:** New biome decorations must be accepted only when the existing
  collision graph remains navigable.
- **Root location:** `OverworldScene::preserveSpawnToExitRoute`.
- **Cause:** The function name implies repair, but its implementation is only a
  postcondition warning.

## Mismanagement observations reserved for Phase 3

- Dialogue portraits are decoded and cleaned again whenever a dialogue starts,
  despite a small, repeated portrait set.
- The current sanctum-guardian world sprite is removed and decoded again on
  every area reload, even when its asset path did not change.
- Ownership itself is sound: `MainWindow` parents `GameWidget`; scene, audio,
  timer, pixmap, player, NPC, and battle objects use Qt/value lifetime rather
  than unmanaged allocation. No duplicate signal connection was found.

## Systems exercised

- Fresh configure/build, title launch, character creator, settings, new game,
  opening dialogue, journal, all five regions, boss menu states, FIGHT timing,
  ACT, MERCY, active dodge turns, final-boss outro, and game-over presentation.
- Temporary-directory save/load, empty inventory, legacy migration, corrupt
  JSON, invalid JSON objects, New Game+, karma/stat saturation, inventory use,
  Vow Guard, player/enemy damage, collision, NPC routines, animals, caves,
  interaction approaches, and chapter transition through the smoke test.
- **20,000 real procedural maps:** 5,000 boss-number seeds at each of four map
  sizes. All retained a valid, walkable spawn and exit with a connected route.
