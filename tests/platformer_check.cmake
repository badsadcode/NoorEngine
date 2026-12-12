# NoorPlatformer's run (gameplay foundations, part 10a), in the sample as it ships, under Vulkan validation:
#   - the autopilot plays both levels to the end (the door changes level, the hero is kept and arrives at Level 2's
#     Start with the run's coins): "You made it!" and "New best"; played again with the same player folder, the best
#     time is read back ("Best:");
#   - a simulated pad runs the hero right from Level 2's Start into its first pit and lets go: the fall sends it back to
#     the last checkpoint (the Start); then Start pauses the game (its clock stops, so the HUD's time does too) and
#     South presses the menu's Resume (focused when it opens). The time on the HUD says how long it was paused.
#   -DPLAYER=<noor_player> -DPROJECT=<samples/NoorPlatformer> -DWORK=<folder>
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
    message(STATUS "${name}: ${hud}")
    if(NOT errors EQUAL 0)
        message(FATAL_ERROR "${name}: ${errors} error(s) logged; see ${WORK}/${name}.log")
    endif()
    set(report "${report}" PARENT_SCOPE)
    set(hud "${hud}" PARENT_SCOPE)
endfunction()

function(expect name text)
    string(FIND "${hud}" "${text}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "${name}: the HUD should say '${text}'")
    endif()
endfunction()

# Both levels, twice: a new best, then the best read back.
play(first --scene Scenes/Level.noorscene --frames 1500)
expect(first "You made it!")
expect(first "New best: ")
play(again --scene Scenes/Level.noorscene --frames 1500)
expect(again "You made it!")
expect(again "Best: ")

# The pad: right into the first pit, let go; paused at frame 160, resumed at 220 (South on Resume), 280 frames in all.
file(WRITE "${WORK}/pad_script.json" [=[{"events": [
  {"frame": 1, "player": 1, "connect": "Test pad"},
  {"frame": 2, "axes": {"LeftX": 1}},
  {"frame": 100, "axes": {"LeftX": 0}},
  {"frame": 160, "press": ["Pad.Start"]}, {"frame": 162, "release": ["Pad.Start"]},
  {"frame": 220, "press": ["Pad.South"]}, {"frame": 222, "release": ["Pad.South"]}
]}]=])
play(pad --scene Scenes/Level2.noorscene --frames 280 --pad-script "${WORK}/pad_script.json")
string(JSON x GET "${report}" entities Hero 0)
if(x LESS 2.5 OR x GREATER 3.5)
    message(FATAL_ERROR "pad: after falling into the pit the hero should be back at the Start (x 3), not at ${x}")
endif()
# 280 frames at 60 a second, 60 of them paused: about 3.7 s on the game's clock (4.7 if the pause didn't stop it, 2.7 if
# Resume didn't work).
string(REGEX MATCH "([0-9]+\\.[0-9]) s" time_text "${hud}")
set(time "${CMAKE_MATCH_1}")
if(time STREQUAL "" OR time LESS 3.4 OR time GREATER 3.9)
    message(FATAL_ERROR "pad: the HUD's time should be about 3.7 s (paused 1 s of 4.7), not '${time}'")
endif()
# Restart run: in Level 1, paused at frame 120 (the autopilot has collected some coins), Down to Restart run, South on it:
# back at the Start of Level 1 with nothing collected (Coins 0 / 8, not the coins left over from before).
file(WRITE "${WORK}/restart_script.json" [=[{"events": [
  {"frame": 1, "player": 1, "connect": "Test pad"},
  {"frame": 120, "press": ["Pad.Start"]}, {"frame": 122, "release": ["Pad.Start"]},
  {"frame": 130, "press": ["Pad.Down"]}, {"frame": 132, "release": ["Pad.Down"]},
  {"frame": 140, "press": ["Pad.South"]}, {"frame": 142, "release": ["Pad.South"]}
]}]=])
play(restart --scene Scenes/Level.noorscene --frames 200 --pad-script "${WORK}/restart_script.json")
expect(restart "Coins 0 / 8")
string(JSON rx GET "${report}" entities Hero 0)
string(JSON changes GET "${report}" levels changes)
if(rx GREATER 4.5 OR changes LESS 1)
    message(FATAL_ERROR "restart: the run should have started again at the Start (x 3, a level change), not x ${rx}, ${changes} change(s)")
endif()
message(STATUS "NoorPlatformer: both levels finished, the best time kept, a fall back to the Start (x ${x}), paused and resumed (${time} s)")
