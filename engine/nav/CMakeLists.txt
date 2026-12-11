# nav: navigation meshes and paths (gameplay foundations part 9, ADR-042). Recast Navigation (zlib) stays behind its
# headers; nothing else includes it.
noor_add_module(nav
    SOURCES
        src/navmesh.cpp
        src/grid.cpp
    PUBLIC_DEPS
        noor::foundation
        noor::asset
    PRIVATE_DEPS
        RecastNavigation::Recast
        RecastNavigation::Detour
        RecastNavigation::DetourCrowd
)
