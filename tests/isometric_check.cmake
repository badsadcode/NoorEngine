# NoorIsometric's dungeon (gameplay foundations, part 10b), in the sample as it ships, under Vulkan validation:
#   - the autopilot finds its way (grid paths) to the key, through the door it opens, into the cellar and to the chest:
#     "You found the treasure!", in the Cellar;
#   - a simulated pad nudges the stick once (the autopilot stops) and lets the slimes have Coth: caught, back to the
#     Room from scratch (hearts refilled, no key); then the stick walks him to the right: he can walk in the room he's back in.
#   -DPLAYER=<noor_player> -DPROJECT=<samples/NoorIsometric> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(args --no-audio --no-input --validation --windowed --user-dir "${WORK}/user")

function(play name)
    execute_process(COMMAND "${PLAYER}" "${PROJECT}" ${ARGN} ${args} --report "${WORK}/${name}.json" --log "${WORK}/${name}.log"
                    RESULT_VARIABLE code OUTPUT_QUIET ERROR_QUIET)
    if(NOT code EQUAL 0 OR NOT EXISTS "${WORK}/${name}.json")
        message(FATAL_ERROR "${name}: noor_player failed (${code}); see ${WORK}/${name}.log")
    endif()
    file(READ "${WORK}/${name}.json" report)
    string(JSON errors GET "${report}" errors)
    string(JSON hud GET "${report}" hud_text)
    string(JSON scene GET "${report}" levels scene)
    message(STATUS "${name}: ${scene}: ${hud}")
    if(NOT errors EQUAL 0)
        message(FATAL_ERROR "${name}: ${errors} error(s) logged; see ${WORK}/${name}.log")
    endif()
    set(report "${report}" PARENT_SCOPE)
    set(hud "${hud}" PARENT_SCOPE)
    set(scene "${scene}" PARENT_SCOPE)
endfunction()

play(autopilot --scene Scenes/Room.noorscene --frames 900)
string(FIND "${hud}" "You found the treasure!" won)
if(won EQUAL -1 OR NOT scene STREQUAL "Scenes/Cellar.noorscene")
    message(FATAL_ERROR "autopilot: Coth should have reached the chest in the Cellar")
endif()

# Caught (about 7 s in), the Room again from scratch; at frame 600 the stick walks him right for a second.
file(WRITE "${WORK}/caught_script.json" [=[{"events": [
  {"frame": 1, "player": 1, "connect": "Test pad"},
  {"frame": 2, "axes": {"LeftX": 0.6}}, {"frame": 4, "axes": {"LeftX": 0}},
  {"frame": 600, "axes": {"LeftX": 1}}, {"frame": 660, "axes": {"LeftX": 0}}
]}]=])
play(caught --scene Scenes/Room.noorscene --frames 700 --pad-script "${WORK}/caught_script.json")
string(JSON changes GET "${report}" levels changes)
string(JSON x GET "${report}" entities Coth 0)
# Caught at 0 hearts; started again with 3 (walking right he may meet a slime again: 2 is fine, 0 is not).
string(REGEX MATCH "Hearts ([0-9]) / 3" hearts_text "${hud}")
set(hearts "${CMAKE_MATCH_1}")
string(FIND "${hud}" "Key: not yet" no_key)
if(changes LESS 1 OR hearts STREQUAL "" OR hearts EQUAL 0 OR no_key EQUAL -1)
    message(FATAL_ERROR "caught: Coth should have been caught and the Room started again (hearts refilled, no key); ${changes} change(s), hearts '${hearts}'")
endif()
if(x LESS 1.5)
    message(FATAL_ERROR "caught: in the Room he's back in, the stick should walk him right (from x 0), not leave him at ${x}")
endif()
message(STATUS "NoorIsometric: the treasure found by the autopilot; caught, back to the Room, and walking again (x ${x})")
