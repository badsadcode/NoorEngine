# Saved levels (gameplay foundations, part 7b), in tests/data/ui_project's Persist scenes (Lua in the project, C# in a built
# game), each played twice with the same player's folder:
#   fresh:  coin A picked up, the door opened 3 times, saved while the crate falls; then coin B picked up and the door
#           opened again (after the save); paused 20 physics steps after saving.
#   loaded: the save loaded at the start; the level comes back the next frame; paused 20 physics steps after that.
# The loaded run must show the level as it was saved (coin A gone, coin B back, the door's script state back), and the
# crate, falling all along (its velocity saved and put back), must be in the same place to the bit in both runs, and
# in both languages.
#   -DPLAYER=<noor_player> -DGAME=<the built ui_project's .exe> -DPROJECT=<tests/data/ui_project> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(args --no-audio --no-input --windowed --frames 60)

function(play name lang)
    if(lang STREQUAL "lua")
        set(exe "${PLAYER}" "${PROJECT}" --scene Scenes/Persist.noorscene)
    else()
        set(exe "${GAME}" --scene Scenes/Persist_CSharp.noorscene)
    endif()
    execute_process(COMMAND ${exe} ${args} --user-dir "${WORK}/user_${lang}" --report "${WORK}/${name}.json"
                            --log "${WORK}/${name}.log"
                    RESULT_VARIABLE code OUTPUT_QUIET ERROR_QUIET)
    if(NOT code EQUAL 0 OR NOT EXISTS "${WORK}/${name}.json")
        message(FATAL_ERROR "${name}: the player failed (${code}); see ${WORK}/${name}.log")
    endif()
    file(READ "${WORK}/${name}.json" report)
    string(JSON errors GET "${report}" errors)
    if(NOT errors EQUAL 0)
        message(FATAL_ERROR "${name}: ${errors} error(s) logged; see ${WORK}/${name}.log")
    endif()
    string(JSON line GET "${report}" hud_text 0)
    string(JSON crate GET "${report}" entities Crate)
    string(JSON has_a ERROR_VARIABLE no_a GET "${report}" entities "Coin A")
    string(JSON has_b ERROR_VARIABLE no_b GET "${report}" entities "Coin B")
    message(STATUS "${name}: '${line}', crate ${crate}")
    set(line "${line}" PARENT_SCOPE)
    set(crate "${crate}" PARENT_SCOPE)
    set(coin_a_gone "${no_a}" PARENT_SCOPE)
    set(coin_b_gone "${no_b}" PARENT_SCOPE)
endfunction()

set(state "coin A gone, coin B here, door opened 3")
foreach(lang IN ITEMS lua csharp)
    play(${lang}_fresh ${lang})
    if(NOT line STREQUAL "saved: ${state}")
        message(FATAL_ERROR "${lang}_fresh: expected 'saved: ${state}'")
    endif()
    set(fresh_crate "${crate}")
    play(${lang}_loaded ${lang})
    if(NOT line STREQUAL "loaded (true): ${state}")
        message(FATAL_ERROR "${lang}_loaded: expected 'loaded (true): ${state}'")
    endif()
    if(NOT coin_a_gone OR coin_b_gone)
        message(FATAL_ERROR "${lang}_loaded: coin A should be gone and coin B back in the report's entities")
    endif()
    if(NOT crate STREQUAL fresh_crate)
        message(FATAL_ERROR "${lang}: the crate is at ${crate} after loading, ${fresh_crate} without: it should be the same, to the bit")
    endif()
    string(JSON crate_y GET "${crate}" 1)
    if(crate_y LESS 10)
        message(FATAL_ERROR "${lang}: the crate should still be falling (y ${crate_y}); the test needs it in the air")
    endif()
    set(${lang}_crate "${crate}")
endforeach()
if(NOT lua_crate STREQUAL csharp_crate)
    message(FATAL_ERROR "the crate ends at ${lua_crate} in Lua and ${csharp_crate} in C#: the same story should end the same")
endif()
message(STATUS "persist: the level came back to the bit, in Lua and C#")
