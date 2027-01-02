#!/usr/bin/env bash
# Undertale 1.0u3 integration test. Use the graphics harness and a local game pack.
set -euo pipefail
runner=$(realpath "${1:?expected path to gmltest}")
pack=$(realpath "${2:?expected path to GAME.GMP}")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"

# Start just before the cutscene writes its checkpoint. The game itself must
# choose the next room after restart, using files in this isolated directory.
"$runner" 25 "pack=$pack" run=SCR_GAMESTART msgend=300 roomname=room_castle_barrier step=1 \
    set=plot:200 set=hp:20 set=battlegroup:100 roomname=room_battle step=1 \
    obj_asgore_lastcutscene setv=obj_asgore_lastcutscene:con:106 snap=frame.ppm >warm.log 2>&1
test -s file8 && test -s undertale.ini || exit 1
grep -F '(room_emptywhite)' warm.log
grep -F 'game_end' warm.log
grep -F '(room_start)' warm.log
grep -F '(room_f_intro)' warm.log
"$runner" 25 "pack=$pack" room=0 >cold.log 2>&1
grep -F '(room_f_intro)' cold.log

# Both exit paths must work repeatedly, including with persistent objects.
"$runner" 15 "pack=$pack" draw=1 roomname=room_emptyblack step=10 \
    roomname=room_emptywhite step=10 roomname=room_emptyblack >repeat.log 2>&1
test "$(grep -c 'restart: room' repeat.log)" -eq 3
grep -F 'game_restart' repeat.log
grep -F '(room_f_intro)' repeat.log
