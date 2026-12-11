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
    string(JSON x ERROR_VARIABLE no_walker GET "${report}" entities Walker 0)
    string(JSON z ERROR_VARIABLE no_walker GET "${report}" entities Walker 2)
    if(no_walker)
        message(STATUS "${name}: '${line}'")
    else()
        message(STATUS "${name}: '${line}', the walker at ${x}, ${z}")
    endif()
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
# Agents (part 9b), in the Agents scenes: three nav_agents sent off by a director that listens to them. Ann walks round
# a wall's end, Ben crosses a gap by the jump link (and says so), Cy walks the far floor; all arrive at their goals.
set(args --no-audio --no-input --windowed --frames 600)
set(agents "arrived Ann Ben Cy; links Ben:jump; at their goals true")
foreach(lang IN ITEMS lua csharp)
    if(lang STREQUAL "lua")
        play(agents_lua "${PLAYER}" "${WORK}/project" --scene Scenes/Agents.noorscene)
    else()
        play(agents_csharp "${GAME}" --scene Scenes/Agents_CSharp.noorscene)
    endif()
    if(NOT line STREQUAL agents)
        message(FATAL_ERROR "agents_${lang}: expected '${agents}'")
    endif()
endforeach()
# Grid paths (part 9c), in the Keep scenes (Sparky's Flooded Keep, tools/samples/make_flooded_keep.py): no navmesh, two
# tilemaps (ground and props). The cleric's way to the spider: with the iron gate shut, the long way by a ladder (and
# never through water or lava); the gate opened (a tile set), shorter, through it; then walked. Off to the side, an
# isometric yard and a hexagonal patch, round a wall each, ending on their goal's marker. The numbers are the
# generator's own Dijkstra, not the engine's.
set(args --no-audio --no-input --windowed --frames 300)
set(keep "gate shut: complete true, 21 steps, cost 23.90, by a ladder true, dry true; gate open: 18 steps, cost 19.66, through the gate true; yard cost 13.24, on the goal true; hexes cost 11.00, on the goal true; there true")
foreach(lang IN ITEMS lua csharp)
    if(lang STREQUAL "lua")
        play(keep_lua "${PLAYER}" "${WORK}/project" --scene Scenes/Keep.noorscene)
    else()
        play(keep_csharp "${GAME}" --scene Scenes/Keep_CSharp.noorscene)
    endif()
    if(NOT line STREQUAL keep)
        message(FATAL_ERROR "keep_${lang}: expected '${keep}'")
    endif()
endforeach()
message(STATUS "nav: the walker went round the wall, baked and cooked; agents round a wall and over a jump; grid paths in the Keep; Lua and C#")
