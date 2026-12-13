# A moving origin draws the same picture (9A part 2c-2, ADR-013): the far world's Sea scene (30 km out: a sea, rain,
# clouds, a pillar's shadow) drawn from three origins must give the same picture. Everything drawn from world
# positions (waves, ripples and foam, cloud textures and their shadows, rain drops, the shadow map's texel grid) has to
# be tied to the world, not to the origin, for that to hold.
#   -DPLAYER=<noor_player> -DCOMPARE=<noor_image_compare> -DPROJECT=<tests/data/far_world> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
# Origins 1.3 km, 0.7 km and 1.7 km from the camera (none far enough for the origin to move on by itself).
set(origins "28672,28672" "30720,30720" "31744,29696")
set(i 0)
foreach(origin IN LISTS origins)
    execute_process(COMMAND "${PLAYER}" "${PROJECT}" --scene Scenes/Sea.noorscene --frames 90 --no-audio --no-input
                            --windowed --window 960x540 --origin ${origin}
                            --screenshot "${WORK}/sea_${i}.bmp" --report "${WORK}/sea_${i}.json" --log "${WORK}/sea_${i}.log"
                    RESULT_VARIABLE code OUTPUT_QUIET ERROR_QUIET)
    if(NOT code EQUAL 0 OR NOT EXISTS "${WORK}/sea_${i}.bmp")
        message(FATAL_ERROR "noor_player failed (${code}) with the origin at ${origin}; see ${WORK}/sea_${i}.log")
    endif()
    math(EXPR i "${i} + 1")
endforeach()
# The first is the reference, at full size: the others must match it closely (rounding of a few millimetres in where
# things are, a hair of an edge here and there; a pattern that moved with the origin would differ everywhere).
execute_process(COMMAND "${COMPARE}" "${WORK}/sea_0.bmp" "${WORK}/sea_0.png" --update --size 960x540 OUTPUT_QUIET)
foreach(n 1 2)
    execute_process(COMMAND "${COMPARE}" "${WORK}/sea_${n}.bmp" "${WORK}/sea_0.png" --tolerance 8 --max-bad 0.3
                            --diff "${WORK}/sea_${n}_diff.png"
                    RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE out)
    string(STRIP "${out}" out)
    message(STATUS "origin ${n} against origin 0: ${out}")
    if(NOT code EQUAL 0)
        message(FATAL_ERROR "the picture changed with the origin: see ${WORK}/sea_${n}_diff.png")
    endif()
endforeach()
