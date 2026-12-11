# Saving and loading (gameplay foundations, part 7a), in tests/data/ui_project's SaveV1 and SaveV2 scenes: the game's
# first version saves the journey (data version 1, money called "gold") and the volume; its next version loads it, upgrades
# version 1's data ("coins") and saves version 2; run again, it finds version 2. Lua in the project and C# in a built game
# must show the same lines, a save written by one language loads in the other, the files on the disk are a version 2 save
# with the version 1 save kept as its backup, and a damaged save falls back to its backup.
#   -DPLAYER=<noor_player> -DGAME=<the built ui_project's .exe> -DPROJECT=<tests/data/ui_project> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(args --no-audio --no-input --windowed --frames 5)

function(play name lang user)
    if(lang STREQUAL "lua")
        set(exe "${PLAYER}" "${PROJECT}")
    else()
        set(exe "${GAME}")
    endif()
    execute_process(COMMAND ${exe} ${ARGN} ${args} --user-dir "${WORK}/${user}" --report "${WORK}/${name}.json"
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
    set(report "${report}" PARENT_SCOPE)
endfunction()

function(expect_hud name expect)
    string(JSON line GET "${report}" hud_text 0)
    message(STATUS "${name}: '${line}'")
    if(NOT line STREQUAL expect)
        message(FATAL_ERROR "${name}: expected '${expect}'")
    endif()
endfunction()

set(tail "coins 12, exact true, volume true, missing true, bad slot true, saves 1")
set(v1_lua --scene Scenes/SaveV1.noorscene)
set(v2_lua --scene Scenes/SaveV2.noorscene)
set(v1_csharp --scene Scenes/SaveV1_CSharp.noorscene)
set(v2_csharp --scene Scenes/SaveV2_CSharp.noorscene)

# Each language on its own: version 1 saves, version 2 upgrades it, and finds its own save the next time.
foreach(lang IN ITEMS lua csharp)
    play(v1_${lang} ${lang} user_${lang} ${v1_${lang}})
    expect_hud(v1_${lang} "saved v1")
    play(v2_${lang}_first ${lang} user_${lang} ${v2_${lang}})
    expect_hud(v2_${lang}_first "loaded v1: ${tail}")
    play(v2_${lang}_again ${lang} user_${lang} ${v2_${lang}})
    expect_hud(v2_${lang}_again "loaded v2: ${tail}")
endforeach()

# One language's save in the other.
play(v1_lua_for_cs lua cross_1 ${v1_lua})
play(v2_csharp_from_lua csharp cross_1 ${v2_csharp})
expect_hud(v2_csharp_from_lua "loaded v1: ${tail}")
play(v1_csharp_for_lua csharp cross_2 ${v1_csharp})
play(v2_lua_from_cs lua cross_2 ${v2_lua})
expect_hud(v2_lua_from_cs "loaded v1: ${tail}")

# The files: a version 2 save, the save before it kept, the settings apart, nothing left over.
set(saves "${WORK}/user_lua/saves")
file(READ "${saves}/journey.json" save)
string(JSON format GET "${save}" noor_save)
string(JSON version GET "${save}" version)
string(JSON game GET "${save}" game)
string(JSON coins GET "${save}" data coins)
if(NOT format EQUAL 1 OR NOT version EQUAL 2 OR NOT game STREQUAL "UI Test" OR NOT coins EQUAL 12)
    message(FATAL_ERROR "journey.json: format ${format}, version ${version}, game '${game}', coins ${coins}")
endif()
if(NOT EXISTS "${saves}/journey.json.bak" OR NOT EXISTS "${WORK}/user_lua/settings.json" OR EXISTS "${saves}/journey.json.tmp")
    message(FATAL_ERROR "the backup or the settings are missing, or a .tmp was left over in ${saves}")
endif()

# A damaged save (cut in half): the one before it is loaded, with a warning, and the game goes on.
string(LENGTH "${save}" length)
math(EXPR half "${length} / 2")
string(SUBSTRING "${save}" 0 ${half} broken)
file(WRITE "${saves}/journey.json" "${broken}")
play(v2_lua_damaged lua user_lua ${v2_lua})
expect_hud(v2_lua_damaged "loaded v2: ${tail}")
file(READ "${WORK}/v2_lua_damaged.log" log)
if(NOT log MATCHES "the save before it is loaded instead")
    message(FATAL_ERROR "the damaged save's warning is missing; see ${WORK}/v2_lua_damaged.log")
endif()
message(STATUS "saves: every line matched")
