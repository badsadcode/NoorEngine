# noor_player: runs a game outside the editor (ADR-028). noor_cli build copies it next to the game.
add_executable(noor_player main.cpp)
target_link_libraries(noor_player PRIVATE noor::foundation noor::platform noor::render noor::asset noor::scene noor::runtime noor::scripting noor::game noor::ui)
noor_set_target_options(noor_player)
set_target_properties(noor_player PROPERTIES FOLDER "Tools")
# A game, not a console program: no console window when it's double-clicked (main() stays the entry
# point). The log goes to <exe name>.log next to the executable (or --log <file>).
if(MSVC)
    target_link_options(noor_player PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
endif()
# Its icon (Sparky's app-player; tools/icons/make_ico.py makes the .ico): built games are noor_player renamed, so it's
# theirs too until a game sets its own.
if(WIN32)
    set(NOOR_PLAYER_ICON "${PROJECT_SOURCE_DIR}/art/icons/app/app-player.ico")
    configure_file(noor_player.rc.in ${CMAKE_CURRENT_BINARY_DIR}/noor_player.rc @ONLY)
    target_sources(noor_player PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/noor_player.rc)
endif()
