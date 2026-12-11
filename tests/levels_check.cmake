# Changing levels (gameplay foundations, part 8), in tests/data/ui_project:
#   - the tour (Start scene: Tour.luau in the project, CsTour.cs in a built game): three levels walked through and back,
#     a fade and a loading page on the way, the game's state carried by kept entities (coins, what was seen), level 1
#     remembering its coin, level 2's own page open, the player brought the only one and at the spawn point, and a save
#     made in level 3 loaded in level 2 going back there. Lua and C# must end on the same line.
#   - the cycle (Cycle scene): Level1 and Level2 swapped every frame, 20 times and 800 times: the same number of
#     entities and listeners afterwards, and memory that doesn't grow. (One run's memory differs from another's by up to
#     about 10 MB, the graphics driver's own; 780 more changes make a leak of even 30 KB a change show above that.)
#   - the frame each change happened in, measured (the swap and the new level's first draw), printed and kept under a
#     second.
#   -DPLAYER=<noor_player> -DGAME=<the built ui_project's .exe> -DPROJECT=<tests/data/ui_project> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(args --no-audio --no-input --windowed)

function(play name lang scene frames)
    if(lang STREQUAL "lua")
        set(exe "${PLAYER}" "${PROJECT}")
    else()
        set(exe "${GAME}")
    endif()
    execute_process(COMMAND ${exe} --scene ${scene} --frames ${frames} ${args} --user-dir "${WORK}/user_${name}"
                            --report "${WORK}/${name}.json" --log "${WORK}/${name}.log"
                    RESULT_VARIABLE code OUTPUT_QUIET ERROR_QUIET)
    if(NOT code EQUAL 0 OR NOT EXISTS "${WORK}/${name}.json")
        message(FATAL_ERROR "${name}: the player failed (${code}); see ${WORK}/${name}.log")
    endif()
    file(READ "${WORK}/${name}.json" report)
    string(JSON errors GET "${report}" errors)
    if(NOT errors EQUAL 0)
        message(FATAL_ERROR "${name}: ${errors} error(s) logged; see ${WORK}/${name}.log")
    endif()
    string(JSON changes GET "${report}" levels changes)
    string(JSON swap GET "${report}" levels last_swap_ms)
    string(JSON worst GET "${report}" levels worst_change_frame_ms)
    string(JSON entities GET "${report}" world entities)
    string(JSON listeners GET "${report}" world listeners)
    string(JSON private GET "${report}" process private_mb)
    message(STATUS "${name}: ${changes} changes, last swap ${swap} ms, slowest frame with a change ${worst} ms, "
                   "${entities} entities, ${listeners} listeners, ${private} MB private")
    if(worst GREATER 1000)
        message(FATAL_ERROR "${name}: a frame with a change of level took ${worst} ms")
    endif()
    foreach(v report changes entities listeners private)
        set(${v} "${${v}}" PARENT_SCOPE)
    endforeach()
endfunction()

# The tour.
set(trip "Level1>Level2>Level3>Level1>Level2>Level3; coins 1; level 1 remembered true; level page true; players 1; loaded into Level3; rooms true")
foreach(lang IN ITEMS lua csharp)
    if(lang STREQUAL "lua")
        play(tour_lua lua Scenes/Start.noorscene 120)
        set(expect "Start>${trip}")
    else()
        play(tour_csharp csharp Scenes/Start_CSharp.noorscene 120)
        set(expect "Start_CSharp>${trip}")
    endif()
    string(JSON line GET "${report}" hud_text 0)
    message(STATUS "tour_${lang}: '${line}'")
    if(NOT line STREQUAL expect)
        message(FATAL_ERROR "tour_${lang}: expected '${expect}'")
    endif()
    string(JSON scene GET "${report}" levels scene)
    string(JSON px GET "${report}" entities Player 0)
    string(JSON pz GET "${report}" entities Player 2)
    if(NOT scene STREQUAL "Scenes/Level3.noorscene" OR NOT changes EQUAL 6 OR NOT px EQUAL 6 OR NOT pz EQUAL -1)
        message(FATAL_ERROR "tour_${lang}: ended in ${scene} after ${changes} changes with the player at x ${px}, z ${pz}; "
                            "expected Level3 after 6, at its Entry (6, -1)")
    endif()
endforeach()

# The cycle: 20 changes, then 800.
play(cycle_short lua Scenes/Cycle.noorscene 22)
set(short_entities ${entities})
set(short_listeners ${listeners})
set(short_private ${private})
play(cycle_long lua Scenes/Cycle.noorscene 802)
if(changes LESS 780)
    message(FATAL_ERROR "cycle_long: only ${changes} changes")
endif()
if(NOT entities EQUAL short_entities OR NOT listeners EQUAL short_listeners)
    message(FATAL_ERROR "cycle: ${entities} entities and ${listeners} listeners after the long run, "
                        "${short_entities} and ${short_listeners} after the short one: something piles up")
endif()
string(REGEX REPLACE "\\..*" "" long_mb "${private}")          # whole megabytes: math() has no decimals
string(REGEX REPLACE "\\..*" "" short_mb "${short_private}")
math(EXPR grew "${long_mb} - ${short_mb}")
if(grew GREATER 20)
    message(FATAL_ERROR "cycle: memory grew by ${grew} MB over 780 more changes")
endif()
message(STATUS "levels: the tour ended the same in Lua and C#; 780 more changes left nothing behind")
