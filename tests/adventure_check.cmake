# Alden's lost map on Hillside (gameplay foundations, part 10c), as the sample ships, under Vulkan validation:
#   - the autopilot walks Alden to the three map pages by navmesh paths; Coth follows him (by navmesh paths too) and is
#     near him at the end; Alden's walk is his clips' root motion, so his hips stay over him (no rubber-banding: with
#     the clips played in place while a script moved him, they ran up to 2.3 m ahead and snapped back every stride);
#   - saving and loading from the pause menu with a simulated pad: one run saves after the first page and ends while
#     paused (so where he stood is known); the next run loads it: one page found, that page still gone (it persists),
#     Alden back where he saved, Coth beside him.
#   -DPLAYER=<noor_player> -DPROJECT=<samples/Hillside> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(args --no-audio --no-input --validation --windowed --user-dir "${WORK}/user" --scene Scenes/Hillside_Adventure.noorscene)

function(play name)
    execute_process(COMMAND "${PLAYER}" "${PROJECT}" ${args} ${ARGN} --report "${WORK}/${name}.json" --log "${WORK}/${name}.log"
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

# A number of the report as whole millimetres (CMake's maths is integers only).
function(mm out value)
    if(value MATCHES "^(-?)([0-9]+)\\.?([0-9]*)")
        set(sign "${CMAKE_MATCH_1}")
        string(SUBSTRING "${CMAKE_MATCH_3}000" 0 3 frac)
        math(EXPR v "${CMAKE_MATCH_2} * 1000 + ${frac}")
        if(sign STREQUAL "-")
            math(EXPR v "-${v}")
        endif()
        set(${out} ${v} PARENT_SCOPE)
    else()
        message(FATAL_ERROR "not a number: '${value}'")
    endif()
endfunction()

# The horizontal distance (mm, squared) between where two things are: entities of the report, or "x;z" in metres.
function(where out what)
    if(what MATCHES ";")
        list(GET what 0 x)
        list(GET what 1 z)
    else()
        string(JSON x GET "${report}" entities "${what}" 0)
        string(JSON z GET "${report}" entities "${what}" 2)
    endif()
    mm(x "${x}")
    mm(z "${z}")
    set(${out} "${x};${z}" PARENT_SCOPE)
endfunction()
function(apart out a b limit_m)  # TRUE if a and b are more than limit_m metres apart (horizontally)
    where(pa "${a}")
    where(pb "${b}")
    list(GET pa 0 ax)
    list(GET pa 1 az)
    list(GET pb 0 bx)
    list(GET pb 1 bz)
    math(EXPR d2 "(${ax} - (${bx})) * (${ax} - (${bx})) + (${az} - (${bz})) * (${az} - (${bz}))")
    math(EXPR l2 "${limit_m} * ${limit_m} * 1000000")
    if(d2 GREATER l2)
        set(${out} TRUE PARENT_SCOPE)
    else()
        set(${out} FALSE PARENT_SCOPE)
    endif()
endfunction()

# The autopilot: all three pages in 25 s; Coth near (within 4 m); the hips over the character (within half a metre).
play(autopilot --frames 1500)
expect(autopilot "Map pages 3 / 3")
expect(autopilot "The map is whole again!")
apart(far "Alden Wayfarer" "Coth" 4)
if(far)
    message(FATAL_ERROR "autopilot: Coth should be near Alden at the end")
endif()
apart(drift "Alden Wayfarer" "DEF-hips" 1)
if(drift)
    message(FATAL_ERROR "autopilot: Alden's hips should stay over him (root motion), not run ahead")
endif()

# Saved after the first page (about frame 230): paused at 300, Down to Save, South; the run ends at 330, still paused.
file(WRITE "${WORK}/save_script.json" [=[{"events": [
  {"frame": 1, "player": 1, "connect": "Test pad"},
  {"frame": 300, "press": ["Pad.Start"]}, {"frame": 302, "release": ["Pad.Start"]},
  {"frame": 310, "press": ["Pad.Down"]}, {"frame": 312, "release": ["Pad.Down"]},
  {"frame": 320, "press": ["Pad.South"]}, {"frame": 322, "release": ["Pad.South"]}
]}]=])
play(save --frames 330 --pad-script "${WORK}/save_script.json")
expect(save "Map pages 1 / 3")
string(JSON sx GET "${report}" entities "Alden Wayfarer" 0)
string(JSON sz GET "${report}" entities "Alden Wayfarer" 2)
if(NOT EXISTS "${WORK}/user/saves/adventure.json")
    file(GLOB_RECURSE saved "${WORK}/user/*adventure*")
    if(NOT saved)
        message(FATAL_ERROR "save: no save 'adventure' in ${WORK}/user")
    endif()
endif()

# Loaded at the start of the next run: paused at 60, Down twice to Load, South; 100 frames in all.
file(WRITE "${WORK}/load_script.json" [=[{"events": [
  {"frame": 1, "player": 1, "connect": "Test pad"},
  {"frame": 60, "press": ["Pad.Start"]}, {"frame": 62, "release": ["Pad.Start"]},
  {"frame": 70, "press": ["Pad.Down"]}, {"frame": 72, "release": ["Pad.Down"]},
  {"frame": 80, "press": ["Pad.Down"]}, {"frame": 82, "release": ["Pad.Down"]},
  {"frame": 90, "press": ["Pad.South"]}, {"frame": 92, "release": ["Pad.South"]}
]}]=])
play(load --frames 100 --pad-script "${WORK}/load_script.json")
expect(load "Map pages 1 / 3")
apart(moved "Alden Wayfarer" "${sx};${sz}" 1)
if(moved)
    message(FATAL_ERROR "load: Alden should be back where he saved (${sx}, ${sz})")
endif()
apart(far "Alden Wayfarer" "Coth" 3)
if(far)
    message(FATAL_ERROR "load: Coth should be beside Alden")
endif()
string(JSON gone ERROR_VARIABLE kept GET "${report}" entities "Map page 1")
string(JSON second ERROR_VARIABLE missing GET "${report}" entities "Map page 2")
if(NOT kept OR missing)
    message(FATAL_ERROR "load: the first page should stay gone (it persists) and the second still be there")
endif()
message(STATUS "Hillside adventure: three pages by navmesh paths, Coth along, saved after one page and loaded back")
