# Alden's lost map in a built game (gameplay foundations part 10e: the gate's "built games play to the bit"):
# samples/Hillside's Hillside_Adventure runs 900 frames (fifteen seconds: two pages found, Coth following) in the project
# and in the built Hillside game (whose navmesh noor_cli build cooked; the project bakes its own as the level starts),
# and must play the same: the same HUD, every bone posed the same (the animator's fingerprint), Alden and Coth in the
# same places, to the digit.
#   -DPLAYER=<noor_player> -DGAME=<the built Hillside.exe> -DPROJECT=<samples/Hillside> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
set(args --scene Scenes/Hillside_Adventure.noorscene --frames 900 --no-audio --no-input)
execute_process(COMMAND "${PLAYER}" "${PROJECT}" ${args} --user-dir "${WORK}/user_project" --report "${WORK}/project.json"
                        --log "${WORK}/project.log" RESULT_VARIABLE code OUTPUT_QUIET ERROR_QUIET)
if(NOT code EQUAL 0 OR NOT EXISTS "${WORK}/project.json")
    message(FATAL_ERROR "noor_player failed on the sample (${code}); see ${WORK}/project.log")
endif()
execute_process(COMMAND "${GAME}" ${args} --user-dir "${WORK}/user_game" --report "${WORK}/game.json" --log "${WORK}/game.log"
                RESULT_VARIABLE code OUTPUT_QUIET ERROR_QUIET)
if(NOT code EQUAL 0 OR NOT EXISTS "${WORK}/game.json")
    message(FATAL_ERROR "the built Hillside game failed (${code}); see ${WORK}/game.log")
endif()
file(READ "${WORK}/project.json" a)
file(READ "${WORK}/game.json" b)
foreach(side a b)
    string(JSON ${side}_hud GET "${${side}}" hud_text)
    string(JSON ${side}_print GET "${${side}}" animation fingerprint)
    string(JSON ${side}_alden GET "${${side}}" entities "Alden Wayfarer")
    string(JSON ${side}_coth GET "${${side}}" entities "Coth")
    string(JSON ${side}_errors GET "${${side}}" errors)
endforeach()
string(REGEX REPLACE "[ \n]+" " " a_alden "${a_alden}")
string(REGEX REPLACE "[ \n]+" " " b_alden "${b_alden}")
string(REGEX REPLACE "[ \n]+" " " a_coth "${a_coth}")
string(REGEX REPLACE "[ \n]+" " " b_coth "${b_coth}")
message(STATUS "project:    ${a_hud}, Alden ${a_alden}, Coth ${a_coth}, fingerprint ${a_print}")
message(STATUS "built game: ${b_hud}, Alden ${b_alden}, Coth ${b_coth}, fingerprint ${b_print}")
if(NOT a_errors EQUAL 0 OR NOT b_errors EQUAL 0)
    message(FATAL_ERROR "errors were logged: see ${WORK}/project.log and ${WORK}/game.log")
endif()
if(NOT a_hud STREQUAL b_hud OR NOT a_print STREQUAL b_print OR NOT a_alden STREQUAL b_alden OR NOT a_coth STREQUAL b_coth)
    message(FATAL_ERROR "the built game plays Alden's lost map differently from the project")
endif()
