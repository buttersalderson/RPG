# Full Game Polish Audit

This gallery records the completed visual and interaction pass across the game.
The screenshots were captured from real menu navigation and battle inputs in the
current build.

## Boss hierarchy

- **Final boss:** Kiri of the Frozen Shrine — Mythic Guardian and Final Guardian.
- **Regional main bosses:** Bhulu, Setok, Lemlema, Khyaak, Pahiro, Kaalo, and Simsime.
- **Mini-bosses:** Landslide Golem, Cave Imp Matriarch, Shadow Crow Alpha, and Ice
  Wraith Keeper. Ice Wraith Keeper is the Frozen Shrine dungeon warden, not the
  final boss.

## Polished screens

- `polished/settings.png` — functional music and effects controls.
- `polished/opening_dialog.png` — compact dialogue layout and progress prompt.
- `polished/worldscene.png` — revised overworld help and presentation.
- `polished/gameover.png` — corrected button text fit.
- `polished/kiri_fight.png`, `kiri_act.png`, `kiri_mercy.png`, and
  `kiri_enemy.png` — all major battle states.
- `polished/kiri_outro.png` — arena-specific final-boss aftermath.
- `polished/regions/` — all five maps, including the separated Spirit Realm
  temple and dungeon.
- `polished/boss_enemy_turns/` — live dodge-pattern screenshots for all eight
  regional bosses.

## Complete encounter gallery

The complete boss and mini-boss menu-state gallery is in `../boss_fights/`.
Every encounter now has an identity-specific arrival line, approach story,
arena treatment, battle motion, and resolution story.

## Verification coverage

- Menus, character creation path, settings, opening dialogue, overworld regions,
  journal/world UI, battle menus, strike timing, ACT, MERCY, active enemy turns,
  boss outro, and game-over presentation.
- Route, collision, interaction, save/progression, sprite, and boss-arena asset
  checks through the automated progression smoke test.
