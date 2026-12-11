# Navigation (gameplay foundations, part 9a), in tests/data/ui_project's Nav scenes: a walker asks the level's navmesh for
# the way past a wall that ends at z 6, and follows it to the far side. The line must say the path is complete, bends
# round the wall's end (2 corners, worked out by hand in test_navmesh.cpp), and arrives.
#   - Lua, in a copy of the project: first with no cooked navmesh (baked as the level starts), then after
#     noor_cli bake-nav (read cooked).
#   - C#, in the built game: noor_cli build bakes it (read cooked).
#   -DPLAYER=<noor_player> -DCLI=<noor_cli> -DGAME=<the built ui_project's .exe> -DPROJECT=<tests/data/ui_project> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
file(COPY "${PROJECT}/" DESTINATION "${WORK}/project" PATTERN ".noor" EXCLUDE)
set(args --no-audio --no-input --windowed --frames 150)

function(play name)
    execute_process(COMMAND ${ARGN} ${args} --report "${WORK}/${name}.json" --log "${WORK}/${name}.log"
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
    string(JSON x GET "${report}" entities Walker 0)
    string(JSON z GET "${report}" entities Walker 2)
    message(STATUS "${name}: '${line}', the walker at ${x}, ${z}")
    set(line "${line}" PARENT_SCOPE)
    set(x "${x}" PARENT_SCOPE)
    set(z "${z}" PARENT_SCOPE)
endfunction()

function(expect name cooked)
    set(want "complete true, corners 2, round the wall true, arrived true, cooked ${cooked}")
    if(NOT line STREQUAL want)
        message(FATAL_ERROR "${name}: expected '${want}'")
    endif()
    if(x LESS 4.7 OR x GREATER 5.3 OR z LESS -0.3 OR z GREATER 0.3)
        message(FATAL_ERROR "${name}: the walker should be at the goal (5, 0)")
    endif()
endfunction()

play(lua_baked "${PLAYER}" "${WORK}/project" --scene Scenes/Nav.noorscene)
expect(lua_baked false)
file(READ "${WORK}/lua_baked.log" log)
if(NOT log MATCHES "navmesh baked as the level started")
    message(FATAL_ERROR "lua_baked: the warning about baking at the start is missing")
endif()

execute_process(COMMAND "${CLI}" bake-nav "${WORK}/project" Scenes/Nav.noorscene RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
message(STATUS "bake-nav: ${out}")
if(NOT code EQUAL 0 OR NOT out MATCHES "Baked 1 navmesh")
    message(FATAL_ERROR "noor_cli bake-nav failed (${code}): ${out}${err}")
endif()
play(lua_cooked "${PLAYER}" "${WORK}/project" --scene Scenes/Nav.noorscene)
expect(lua_cooked true)

play(csharp_built "${GAME}" --scene Scenes/Nav_CSharp.noorscene)
expect(csharp_built true)
message(STATUS "nav: the walker went round the wall, baked and cooked, Lua and C#")
