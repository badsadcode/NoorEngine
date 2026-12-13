# The 64 km flight (9A part 2c-2, ADR-013): the far world's camera flies 64 km east over a sea, in rain under clouds,
# from 30 km out; the origin follows it. Checks: it moved as often as the distance says (one jump each time the camera
# gets 2,048 m from it), it ended near the camera, nothing logged an error, a shift's own work stays within the ADR's
# 2 ms, and a frame in which the origin moved costs the CPU no more than an ordinary frame's p99 plus 2 ms. Run alone:
# frame costs on a busy machine measure the machine (a shift frame is also often the one that flushes the log, which
# the log does at most once a second: with the disk busy, that once took 16 ms). A picture of the end is kept.
#   -DPLAYER=<noor_player> -DPROJECT=<tests/data/far_world> -DWORK=<folder>
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
# 1,600 frames at 40 m a frame: 64 km (and the first 60 frames, which the timings leave out as loading).
execute_process(COMMAND "${PLAYER}" "${PROJECT}" --scene Scenes/Flight.noorscene --frames 1660 --no-audio --no-input
                        --windowed --window 960x540 --screenshot "${WORK}/flight_end.bmp" --report "${WORK}/flight.json"
                        --log "${WORK}/flight.log"
                RESULT_VARIABLE code OUTPUT_QUIET ERROR_QUIET)
if(NOT code EQUAL 0 OR NOT EXISTS "${WORK}/flight.json")
    message(FATAL_ERROR "noor_player failed (${code}); see ${WORK}/flight.log")
endif()
file(READ "${WORK}/flight.json" report)
string(JSON errors GET "${report}" errors)
string(JSON shifts GET "${report}" origin shifts)
string(JSON origin_x GET "${report}" origin at 0)
string(JSON shift_worst GET "${report}" origin shift_worst_ms)
string(JSON shift_frames GET "${report}" origin shift_frames cpu frames)
string(JSON shift_max GET "${report}" origin shift_frames cpu max)
string(JSON shift_game_max GET "${report}" origin shift_frames game max)
string(JSON other_p99 GET "${report}" origin other_frames cpu p99)
string(JSON other_game_p99 GET "${report}" origin other_frames game p99)
string(JSON camera_x GET "${report}" entities Camera 0)
message(STATUS "origin moved ${shifts} times, ended at x ${origin_x} (the camera: ${camera_x} from it)")
message(STATUS "a shift's own work: ${shift_worst} ms at worst")
message(STATUS "CPU per frame: ${shift_frames} frames that moved it, worst ${shift_max} ms (game ${shift_game_max}); other frames p99 ${other_p99} ms (game ${other_game_p99})")
if(NOT errors EQUAL 0)
    message(FATAL_ERROR "errors were logged: see ${WORK}/flight.log")
endif()
# 64 km: the first jump comes 2 km on, then one every ~2 km (it lands on the camera's kilometre).
if(shifts LESS 28 OR shifts GREATER 34)
    message(FATAL_ERROR "the origin moved ${shifts} times in 64 km (expected about 31)")
endif()
function(whole out value)  # the integer part of a number (CMake compares whole numbers only)
    string(REGEX REPLACE "^-?([0-9]+).*" "\\1" n "${value}")
    set(${out} ${n} PARENT_SCOPE)
endfunction()
whole(cam "${camera_x}")
if(cam GREATER 2048)
    message(FATAL_ERROR "the camera ended ${camera_x} m from the origin: it stopped following")
endif()
whole(w "${shift_worst}")
if(w GREATER_EQUAL 2)
    message(FATAL_ERROR "a shift took ${shift_worst} ms (ADR-013's budget: 2 ms)")
endif()
whole(a "${shift_max}")
whole(b "${other_p99}")
math(EXPR limit "${b} + 3")  # the p99's whole part rounded up, plus 2 ms
if(a GREATER limit)
    message(FATAL_ERROR "a frame that moved the origin cost ${shift_max} ms of CPU (other frames' p99: ${other_p99} ms)")
endif()
