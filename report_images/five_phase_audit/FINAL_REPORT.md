# Gauley Ko Byatha — Five-Phase Audit Report

## 1. Bugs found and fixed, with root cause

- **Enemy-turn screenshots showed HP 1000/1000.**
  - Root cause: `GameWidget::applyCharacterCreatorAndStart` changed both current
    and maximum HP to keep automated late-game captures alive.
  - Fix: removed the progression mutation. Capture-only collision handling now
    lets the scripted dodge route survive without changing displayed player
    stats. All delivered enemy-turn screenshots now show normal `HP 100/100`.
- **Ban Jhankri outcomes called the enemy a goblin.**
  - Root cause: legacy generic-enemy strings remained in
    `BattleSystem::finishKilled` and `BattleSystem::finishSpared`.
  - Fix: outcome text now uses the actual enemy name.
- **New natural decoration could threaten the only traversable route.**
  - Root cause: route validation previously happened only after collision was
    applied, and the old `preserveSpawnToExitRoute` function only warned.
  - Fix: generated blocking scenery is rejected near authored travel surfaces,
    interaction space, NPC space, spawn, and exit. The warning-only function was
    renamed to state its real purpose.

## 2. Mismanagement issues fixed

- Added a processed portrait cache to `DialogSystem`; repeated dialogue no
  longer decodes, crops, and scales the same image again.
- Added source-aware caching for `OverworldScene` world sprites. Reloading an
  area no longer discards and rebuilds an unchanged sanctum guardian image.
- Added an appearance key to `Player`; map reloads no longer decode the same
  1024px customized movement sheet repeatedly.
- Cached the completed per-area placement list instead of rebuilding static and
  procedural prop placement during every paint.
- Audited Qt lifetime and state ownership:
  - `MainWindow` parents `GameWidget`.
  - Timers, audio objects, scenes, pixmaps, NPCs, animals, and battle objects use
    Qt/value lifetime.
  - `GameState` remains the shared persistent authority used by overworld and
    battle systems.
  - Signal connection is established once.
  - Save writes use `QSaveFile`, validate required fields before mutation, clamp
    imported values, and fail gracefully on missing/corrupt data.
- No manual-delete leak, double-free path, redundant signal connection, or
  unsafe direct save overwrite was found.

## 3. Biome and world-feel changes

- **Mustang Foothills:** rectangular grass and snow shelves became ragged
  elevation bands with transition zones. Added clustered boulders, scattered
  non-blocking stones, sparse pines/scrub, and a high-shelf yak.
- **Shadow Forest Pass:** retained authored roads and clearings while adding
  deterministic clusters of varied pine trees, berries, flowering bushes, and
  undergrowth. Cluster fields create dense pockets and deliberate gaps.
- **Frozen Shrine:** kept snow dominant, made ice and cavern margins irregular,
  and added sparse rocks and occasional high-altitude pines.
- **Spirit Realm:** added noisy terrain thresholds and walkable rubble/frost
  fringes around rifts, plus restrained realm-appropriate rocks, spectral
  vegetation, and gaps around the temple, treasure, cave, and echo road.
- **Village Heartland:** added light flower and berry variation without
  crowding the settlement.
- Large rocks, dense trees, and bushes use the existing decoration-collision
  system. Small scattered rocks and flowers remain non-blocking. No parallel
  collision layer was introduced.

## 4. Readability changes and known issues

- Renamed the warning-only route helper to
  `warnIfSpawnToExitRouteBlocked`.
- Split biome selection into `biomeDecorationKey`, placement generation into
  `appendBiomeDecorations`, and cached placement access from
  `buildPlacementsForArea`.
- Updated stale window and control documentation, including the `E` interaction
  key.
- Preserved the existing coordinators instead of rewriting working scene,
  battle, or state systems.
- Verification completed:
  - Fresh configure and build in `build/audit-5phase-clean`.
  - Main menu and playable state launched from that fresh executable.
  - `map_progression_smoke`: 100% passed.
  - 20,000 generated Spirit Realm maps across 5,000 seeds and four dimensions:
    all had valid, connected spawn-to-exit routes.
  - All four handcrafted maps retained post-decoration routes, reachable
    interaction approaches, and collision-safe NPC/animal routines.
  - All final regional and boss enemy-turn screenshots were refreshed.
- Known issues intentionally not rewritten:
  - The native tile set is finite, so repeated ground texture motifs remain
    visible in very large open fields even after mirroring, clustering, and
    border softening. Replacing the art set would violate the instruction to
    infer from existing assets.
  - `GameWidget`, `BattleSystem`, and `OverworldScene` remain large coordinating
    classes. Only high-value local decomposition was performed because a full
    architecture rewrite would add regression risk.
  - Qt’s offscreen multimedia backend prints timestamp warnings for the short
    looping MP3 files. The files load and play; retranscoding media was outside
    the repair scope.
