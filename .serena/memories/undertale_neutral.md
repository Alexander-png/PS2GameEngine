# Undertale on PS2 through the Neutral ending

Start with docs/status.md and docs/hardware-notes.md. The tester defeated Omega Flowey and reached the Neutral ending on the normal HDD build in r116. The game restarted into the menu. Next check a fresh boot with the existing save and continue the True Pacifist walkthrough. Keep the console save intact. No replay selection is needed.

- r104–r105 exposed the Asgore float comparison stall, background override and scripted restart. Test restart in an isolated directory using tools/gmltest/test_restart.sh. A restart is deferred to the next Step so nested Draw and event handlers can unwind.
- r106–r113 exposed GS eviction pressure, repeated HDD reads for large animation frames and invisible projectiles retained for rewind. Preserve the runner rules when changing the build. The large frame cache is room scoped. A capture has no backing asset and must stay pinned.
- r114 showed why rotating all collision masks is unsafe. r115 confirmed ordinary attacks recovered after limiting rotation to the group healing object's own collision events. Keep the six pickup shapes on the backlog for closer checks, especially the egg.
- r116 averaged 30.3 FPS in the battle and ending. Both scripted restarts completed and all six save writes reported success. The write results do not prove persistence after reboot.
- Use the optional replay targets only for repeatable battle tests. Selecting a replay keeps game writes in RAM. The regular BOOT and DEV builds persist progress. See docs/hardware-notes.md for inputs and build commands.
