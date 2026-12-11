// Navigation meshes with Recast (baking) and Detour (paths): navmesh.h says what and why.
#include "noor/nav/navmesh.h"

#include "noor/foundation/log.h"
#include "noor/foundation/sha256.h"

#include <DetourCommon.h>
#include <DetourCrowd.h>
#include <DetourNavMesh.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>
#include <Recast.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>

namespace noor::nav {

using asset::Json;

// ---- Settings ----

Json Settings::to_json() const {
    return Json{{"agent_radius", agent_radius}, {"agent_height", agent_height}, {"max_climb", max_climb}, {"max_slope", max_slope},
                {"cell_size", cell_size}, {"cell_height", cell_height}, {"tile_size", tile_size},
                {"min_region_area", min_region_area}, {"merge_region_area", merge_region_area},
                {"edge_max_length", edge_max_length}, {"edge_max_error", edge_max_error},
                {"detail_sample_distance", detail_sample_distance}, {"detail_max_error", detail_max_error}};
}

Result<Settings> settings_from_json(const Json& j) {
    Settings s;
    if (j.is_null()) return s;
    if (!j.is_object()) return fail(ErrorCode::ParseError, "navigation settings: expected an object");
    const auto number = [&j](const char* key, float& out, float lo, float hi) -> Status {
        if (!j.contains(key)) return {};
        if (!j[key].is_number()) return fail(ErrorCode::ParseError, std::format("navigation settings: \"{}\" is a number", key));
        const float v = j[key].get<float>();
        if (!(v >= lo && v <= hi)) return fail(ErrorCode::ParseError, std::format("navigation settings: \"{}\" is {} to {} ({})", key, lo, hi, v));
        out = v;
        return {};
    };
    for (auto st : {number("agent_radius", s.agent_radius, 0.0f, 50.0f), number("agent_height", s.agent_height, 0.05f, 100.0f),
                    number("max_climb", s.max_climb, 0.0f, 50.0f), number("max_slope", s.max_slope, 0.0f, 89.0f),
                    number("cell_size", s.cell_size, 0.02f, 10.0f), number("cell_height", s.cell_height, 0.01f, 10.0f),
                    number("min_region_area", s.min_region_area, 0.0f, 10000.0f), number("merge_region_area", s.merge_region_area, 0.0f, 10000.0f),
                    number("edge_max_length", s.edge_max_length, 0.0f, 1000.0f), number("edge_max_error", s.edge_max_error, 0.1f, 10.0f),
                    number("detail_sample_distance", s.detail_sample_distance, 0.0f, 100.0f), number("detail_max_error", s.detail_max_error, 0.0f, 100.0f)})
        if (!st) return std::unexpected(st.error());
    if (j.contains("tile_size")) {
        if (!j["tile_size"].is_number_integer() || j["tile_size"].get<int>() < 16 || j["tile_size"].get<int>() > 1024)
            return fail(ErrorCode::ParseError, "navigation settings: \"tile_size\" is a whole number of cells, 16 to 1024");
        s.tile_size = j["tile_size"].get<int>();
    }
    return s;
}

// ---- Baking ----

namespace {

constexpr std::uint16_t kWalkFlag = 1;
constexpr std::uint16_t kLinkFlag = 2;
constexpr unsigned char kLinkArea = 1;

// Recast's messages go to our log (errors only: its progress chatter isn't wanted).
class Context final : public rcContext {
public:
    Context() : rcContext(true) {}

protected:
    void doLog(const rcLogCategory category, const char* msg, const int len) override {
        if (category == RC_LOG_ERROR) NOOR_LOG_WARN("Nav", "Recast: {}", std::string_view(msg, static_cast<std::size_t>(len)));
    }
};

// Recast's allocations, freed whatever happens.
struct Built {
    rcHeightfield* hf = nullptr;
    rcCompactHeightfield* chf = nullptr;
    rcContourSet* cset = nullptr;
    rcPolyMesh* pmesh = nullptr;
    rcPolyMeshDetail* dmesh = nullptr;
    ~Built() {
        rcFreeHeightField(hf);
        rcFreeCompactHeightfield(chf);
        rcFreeContourSet(cset);
        rcFreePolyMesh(pmesh);
        rcFreePolyMeshDetail(dmesh);
    }
};

struct Input {
    std::vector<float> verts;  // xyz
    std::vector<int> tris;
    float bmin[3]{}, bmax[3]{};
    // The links, as Detour takes them (every tile gets all of them; Detour keeps the ones that start in it).
    std::vector<float> link_verts, link_radius;
    std::vector<unsigned short> link_flags;
    std::vector<unsigned char> link_areas, link_dirs;
    std::vector<unsigned int> link_ids;
};

// One tile: Detour's data, or nothing walkable. `tris` are this tile's triangles (indices into the input's).
Result<std::vector<std::uint8_t>> build_tile(Context& ctx, const Input& in, const std::vector<int>& tris, const Settings& s, int tx, int tz,
                                             std::size_t& polygons) {
    rcConfig cfg{};
    cfg.cs = s.cell_size;
    cfg.ch = s.cell_height;
    cfg.walkableSlopeAngle = s.max_slope;
    cfg.walkableHeight = static_cast<int>(std::ceil(s.agent_height / cfg.ch));
    cfg.walkableClimb = static_cast<int>(std::floor(s.max_climb / cfg.ch));
    cfg.walkableRadius = static_cast<int>(std::ceil(s.agent_radius / cfg.cs));
    cfg.maxEdgeLen = static_cast<int>(s.edge_max_length / cfg.cs);
    cfg.maxSimplificationError = s.edge_max_error;
    cfg.minRegionArea = static_cast<int>(s.min_region_area / (cfg.cs * cfg.cs));
    cfg.mergeRegionArea = static_cast<int>(s.merge_region_area / (cfg.cs * cfg.cs));
    cfg.maxVertsPerPoly = DT_VERTS_PER_POLYGON;
    cfg.tileSize = s.tile_size;
    cfg.borderSize = cfg.walkableRadius + 3;  // cells outside the tile, so its edges match its neighbours'
    cfg.width = cfg.tileSize + cfg.borderSize * 2;
    cfg.height = cfg.tileSize + cfg.borderSize * 2;
    cfg.detailSampleDist = s.detail_sample_distance < 0.9f ? 0.0f : cfg.cs * s.detail_sample_distance;
    cfg.detailSampleMaxError = cfg.ch * s.detail_max_error;
    const float tile_world = static_cast<float>(cfg.tileSize) * cfg.cs;
    cfg.bmin[0] = in.bmin[0] + static_cast<float>(tx) * tile_world - static_cast<float>(cfg.borderSize) * cfg.cs;
    cfg.bmin[1] = in.bmin[1];
    cfg.bmin[2] = in.bmin[2] + static_cast<float>(tz) * tile_world - static_cast<float>(cfg.borderSize) * cfg.cs;
    cfg.bmax[0] = in.bmin[0] + static_cast<float>(tx + 1) * tile_world + static_cast<float>(cfg.borderSize) * cfg.cs;
    cfg.bmax[1] = in.bmax[1];
    cfg.bmax[2] = in.bmin[2] + static_cast<float>(tz + 1) * tile_world + static_cast<float>(cfg.borderSize) * cfg.cs;

    const auto failed = [tx, tz](const char* step) {
        return fail(ErrorCode::Unknown, std::format("navmesh tile ({}, {}): {} failed", tx, tz, step));
    };
    Built b;
    b.hf = rcAllocHeightfield();
    if (!b.hf || !rcCreateHeightfield(&ctx, *b.hf, cfg.width, cfg.height, cfg.bmin, cfg.bmax, cfg.cs, cfg.ch)) return failed("the heightfield");
    std::vector<unsigned char> areas(tris.size() / 3, 0);
    const int nverts = static_cast<int>(in.verts.size() / 3);
    const int ntris = static_cast<int>(tris.size() / 3);
    rcMarkWalkableTriangles(&ctx, cfg.walkableSlopeAngle, in.verts.data(), nverts, tris.data(), ntris, areas.data());
    if (!rcRasterizeTriangles(&ctx, in.verts.data(), nverts, tris.data(), areas.data(), ntris, *b.hf, cfg.walkableClimb)) return failed("rasterising");
    rcFilterLowHangingWalkableObstacles(&ctx, cfg.walkableClimb, *b.hf);
    rcFilterLedgeSpans(&ctx, cfg.walkableHeight, cfg.walkableClimb, *b.hf);
    rcFilterWalkableLowHeightSpans(&ctx, cfg.walkableHeight, *b.hf);
    b.chf = rcAllocCompactHeightfield();
    if (!b.chf || !rcBuildCompactHeightfield(&ctx, cfg.walkableHeight, cfg.walkableClimb, *b.hf, *b.chf)) return failed("the compact heightfield");
    if (!rcErodeWalkableArea(&ctx, cfg.walkableRadius, *b.chf)) return failed("eroding by the agent's radius");
    if (!rcBuildDistanceField(&ctx, *b.chf)) return failed("the distance field");
    if (!rcBuildRegions(&ctx, *b.chf, cfg.borderSize, cfg.minRegionArea, cfg.mergeRegionArea)) return failed("the regions");
    b.cset = rcAllocContourSet();
    if (!b.cset || !rcBuildContours(&ctx, *b.chf, cfg.maxSimplificationError, cfg.maxEdgeLen, *b.cset)) return failed("the contours");
    if (b.cset->nconts == 0) return std::vector<std::uint8_t>{};
    b.pmesh = rcAllocPolyMesh();
    if (!b.pmesh || !rcBuildPolyMesh(&ctx, *b.cset, cfg.maxVertsPerPoly, *b.pmesh)) return failed("the polygons");
    b.dmesh = rcAllocPolyMeshDetail();
    if (!b.dmesh || !rcBuildPolyMeshDetail(&ctx, *b.pmesh, *b.chf, cfg.detailSampleDist, cfg.detailSampleMaxError, *b.dmesh))
        return failed("the height detail");
    if (b.pmesh->npolys == 0) return std::vector<std::uint8_t>{};
    for (int i = 0; i < b.pmesh->npolys; ++i) {
        b.pmesh->areas[i] = b.pmesh->areas[i] == RC_WALKABLE_AREA ? 0 : b.pmesh->areas[i];
        b.pmesh->flags[i] = kWalkFlag;
    }
    dtNavMeshCreateParams params{};
    params.verts = b.pmesh->verts;
    params.vertCount = b.pmesh->nverts;
    params.polys = b.pmesh->polys;
    params.polyAreas = b.pmesh->areas;
    params.polyFlags = b.pmesh->flags;
    params.polyCount = b.pmesh->npolys;
    params.nvp = b.pmesh->nvp;
    params.detailMeshes = b.dmesh->meshes;
    params.detailVerts = b.dmesh->verts;
    params.detailVertsCount = b.dmesh->nverts;
    params.detailTris = b.dmesh->tris;
    params.detailTriCount = b.dmesh->ntris;
    params.offMeshConVerts = in.link_verts.empty() ? nullptr : in.link_verts.data();
    params.offMeshConRad = in.link_radius.empty() ? nullptr : in.link_radius.data();
    params.offMeshConFlags = in.link_flags.empty() ? nullptr : in.link_flags.data();
    params.offMeshConAreas = in.link_areas.empty() ? nullptr : in.link_areas.data();
    params.offMeshConDir = in.link_dirs.empty() ? nullptr : in.link_dirs.data();
    params.offMeshConUserID = in.link_ids.empty() ? nullptr : in.link_ids.data();
    params.offMeshConCount = static_cast<int>(in.link_ids.size());
    params.walkableHeight = s.agent_height;
    params.walkableRadius = s.agent_radius;
    params.walkableClimb = s.max_climb;
    params.tileX = tx;
    params.tileY = tz;
    params.tileLayer = 0;
    rcVcopy(params.bmin, b.pmesh->bmin);
    rcVcopy(params.bmax, b.pmesh->bmax);
    params.cs = cfg.cs;
    params.ch = cfg.ch;
    params.buildBvTree = true;
    unsigned char* data = nullptr;
    int size = 0;
    if (!dtCreateNavMeshData(&params, &data, &size)) return failed("Detour's tile");
    std::vector<std::uint8_t> out(data, data + size);
    dtFree(data);
    polygons += static_cast<std::size_t>(b.pmesh->npolys);
    return out;
}

} // namespace

std::string bake_key(const Geometry& geometry, const Settings& settings) {
    Sha256 h;
    h.update("noornav 1\n");
    h.update(settings.to_json().dump());
    h.update(std::string_view(reinterpret_cast<const char*>(geometry.positions.data()), geometry.positions.size() * sizeof(math::Vec3)));
    h.update(std::string_view(reinterpret_cast<const char*>(geometry.indices.data()), geometry.indices.size() * sizeof(std::uint32_t)));
    for (const auto& l : geometry.links)
        h.update(std::format("link {} {} {} {} {} {} {} {} {}\n", l.start.x, l.start.y, l.start.z, l.end.x, l.end.y, l.end.z, l.radius,
                             l.both_ways, l.id));
    const auto digest = h.finish();
    std::string out;
    for (const auto b : digest) out += std::format("{:02x}", b);
    return out;
}

Result<Baked> bake(const Geometry& geometry, const Settings& settings, BakeStats* stats) {
    const auto t0 = std::chrono::steady_clock::now();
    Baked baked;
    baked.settings = settings;
    baked.key = bake_key(geometry, settings);
    baked.tile_world_size = static_cast<float>(settings.tile_size) * settings.cell_size;
    if (stats) *stats = {};
    if (geometry.indices.size() < 3 || geometry.positions.empty()) return baked;

    Input in;
    in.verts.reserve(geometry.positions.size() * 3);
    for (const auto& p : geometry.positions) in.verts.insert(in.verts.end(), {p.x, p.y, p.z});
    in.tris.reserve(geometry.indices.size());
    for (const auto i : geometry.indices) {
        if (i >= geometry.positions.size()) return fail(ErrorCode::InvalidArgument, std::format("navmesh: triangle index {} past the {} positions", i, geometry.positions.size()));
        in.tris.push_back(static_cast<int>(i));
    }
    rcCalcBounds(in.verts.data(), static_cast<int>(geometry.positions.size()), in.bmin, in.bmax);
    for (const auto& l : geometry.links) {
        in.link_verts.insert(in.link_verts.end(), {l.start.x, l.start.y, l.start.z, l.end.x, l.end.y, l.end.z});
        in.link_radius.push_back(l.radius);
        in.link_flags.push_back(kLinkFlag);
        in.link_areas.push_back(kLinkArea);
        in.link_dirs.push_back(l.both_ways ? DT_OFFMESH_CON_BIDIR : 0);
        in.link_ids.push_back(l.id);
    }
    baked.origin = {in.bmin[0], in.bmin[1], in.bmin[2]};
    int gw = 0, gh = 0;
    rcCalcGridSize(in.bmin, in.bmax, settings.cell_size, &gw, &gh);
    baked.tiles_x = (gw + settings.tile_size - 1) / settings.tile_size;
    baked.tiles_z = (gh + settings.tile_size - 1) / settings.tile_size;
    if (static_cast<long long>(baked.tiles_x) * baked.tiles_z > 1'000'000)
        return fail(ErrorCode::InvalidArgument, std::format("navmesh: {} x {} tiles is too many (a bigger tile_size or cell_size)", baked.tiles_x, baked.tiles_z));

    // Each triangle into the tiles its footprint (and the border around them) touches.
    const int border = static_cast<int>(std::ceil(settings.agent_radius / settings.cell_size)) + 3;
    const float pad = static_cast<float>(border) * settings.cell_size;
    std::vector<std::vector<int>> buckets(static_cast<std::size_t>(baked.tiles_x) * static_cast<std::size_t>(baked.tiles_z));
    for (std::size_t t = 0; t + 2 < in.tris.size(); t += 3) {
        float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
        for (int k = 0; k < 3; ++k) {
            const float* v = &in.verts[static_cast<std::size_t>(in.tris[t + static_cast<std::size_t>(k)]) * 3];
            lo[0] = std::min(lo[0], v[0]), hi[0] = std::max(hi[0], v[0]);
            lo[1] = std::min(lo[1], v[2]), hi[1] = std::max(hi[1], v[2]);
        }
        const auto cell = [&](float w, float origin, int count) {
            return std::clamp(static_cast<int>(std::floor((w - origin) / baked.tile_world_size)), 0, count - 1);
        };
        const int x0 = cell(lo[0] - pad, in.bmin[0], baked.tiles_x), x1 = cell(hi[0] + pad, in.bmin[0], baked.tiles_x);
        const int z0 = cell(lo[1] - pad, in.bmin[2], baked.tiles_z), z1 = cell(hi[1] + pad, in.bmin[2], baked.tiles_z);
        for (int z = z0; z <= z1; ++z)
            for (int x = x0; x <= x1; ++x) {
                auto& b = buckets[static_cast<std::size_t>(z) * static_cast<std::size_t>(baked.tiles_x) + static_cast<std::size_t>(x)];
                b.insert(b.end(), {in.tris[t], in.tris[t + 1], in.tris[t + 2]});
            }
    }
    Context ctx;
    std::size_t polygons = 0;
    for (int z = 0; z < baked.tiles_z; ++z)
        for (int x = 0; x < baked.tiles_x; ++x) {
            const auto& tris = buckets[static_cast<std::size_t>(z) * static_cast<std::size_t>(baked.tiles_x) + static_cast<std::size_t>(x)];
            if (tris.empty()) continue;
            auto data = build_tile(ctx, in, tris, settings, x, z, polygons);
            if (!data) return std::unexpected(data.error());
            if (!data->empty()) baked.tiles.push_back({x, z, std::move(*data)});
        }
    if (stats) {
        stats->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        stats->triangles = geometry.indices.size() / 3;
        stats->tiles = baked.tiles.size();
        stats->polygons = polygons;
    }
    return baked;
}

// ---- The cooked file: "NNAV", a version, a JSON header's length and the header, then the tiles' data in order ----

std::vector<std::uint8_t> serialize(const Baked& baked) {
    Json header{{"settings", baked.settings.to_json()}, {"origin", {baked.origin.x, baked.origin.y, baked.origin.z}},
                {"tile_world_size", baked.tile_world_size}, {"tiles_x", baked.tiles_x}, {"tiles_z", baked.tiles_z}, {"key", baked.key}};
    Json tiles = Json::array();
    for (const auto& t : baked.tiles) tiles.push_back({t.x, t.z, t.data.size()});
    header["tiles"] = std::move(tiles);
    const std::string text = header.dump();
    std::vector<std::uint8_t> out{'N', 'N', 'A', 'V', 1, 0, 0, 0};
    const auto len = static_cast<std::uint32_t>(text.size());
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(len >> (8 * i)));
    out.insert(out.end(), text.begin(), text.end());
    for (const auto& t : baked.tiles) out.insert(out.end(), t.data.begin(), t.data.end());
    return out;
}

Result<Baked> deserialize(std::span<const std::uint8_t> bytes, std::string_view source) {
    const auto bad = [source](std::string_view why) { return fail(ErrorCode::ParseError, std::format("{}: {}", source, why)); };
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "NNAV", 4) != 0) return bad("not a navmesh");
    if (bytes[4] != 1) return bad(std::format("navmesh format {} (this NoorEngine reads 1: bake it again)", bytes[4]));
    std::uint32_t len = 0;
    for (int i = 0; i < 4; ++i) len |= static_cast<std::uint32_t>(bytes[8 + static_cast<std::size_t>(i)]) << (8 * i);
    if (12ull + len > bytes.size()) return bad("cut short");
    const Json header = Json::parse(bytes.begin() + 12, bytes.begin() + 12 + len, nullptr, false);
    if (header.is_discarded() || !header.is_object()) return bad("a damaged header");
    auto settings = settings_from_json(header.value("settings", Json::object()));
    if (!settings) return std::unexpected(settings.error());
    Baked b;
    b.settings = *settings;
    const auto& o = header.value("origin", Json::array({0, 0, 0}));
    b.origin = {o.at(0).get<float>(), o.at(1).get<float>(), o.at(2).get<float>()};
    b.tile_world_size = header.value("tile_world_size", 12.8f);
    b.tiles_x = header.value("tiles_x", 0);
    b.tiles_z = header.value("tiles_z", 0);
    b.key = header.value("key", std::string());
    std::size_t at = 12ull + len;
    for (const auto& t : header.value("tiles", Json::array())) {
        const auto size = t.at(2).get<std::size_t>();
        if (at + size > bytes.size()) return bad("a tile cut short");
        b.tiles.push_back({t.at(0).get<int>(), t.at(1).get<int>(), std::vector<std::uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                                                                                             bytes.begin() + static_cast<std::ptrdiff_t>(at + size))});
        at += size;
    }
    return b;
}

// ---- Questions ----

struct NavMesh::Impl {
    dtNavMesh* mesh = nullptr;
    dtNavMeshQuery* query = nullptr;
    dtQueryFilter filter;
    ~Impl() {
        dtFreeNavMeshQuery(query);
        dtFreeNavMesh(mesh);
    }
};

NavMesh::NavMesh() : impl_(std::make_unique<Impl>()) {}
NavMesh::~NavMesh() = default;

Result<std::unique_ptr<NavMesh>> NavMesh::create(const Baked& baked) {
    std::unique_ptr<NavMesh> nm(new NavMesh());
    auto& d = *nm->impl_;
    d.mesh = dtAllocNavMesh();
    dtNavMeshParams params{};
    params.orig[0] = baked.origin.x;
    params.orig[1] = baked.origin.y;
    params.orig[2] = baked.origin.z;
    params.tileWidth = baked.tile_world_size;
    params.tileHeight = baked.tile_world_size;
    params.maxTiles = std::max(1, static_cast<int>(baked.tiles.size()));
    params.maxPolys = 1 << 16;
    if (!d.mesh || dtStatusFailed(d.mesh->init(&params))) return fail(ErrorCode::Unknown, "navmesh: Detour couldn't start");
    for (const auto& t : baked.tiles) {
        auto* data = static_cast<unsigned char*>(dtAlloc(static_cast<int>(t.data.size()), DT_ALLOC_PERM));
        std::memcpy(data, t.data.data(), t.data.size());
        if (dtStatusFailed(d.mesh->addTile(data, static_cast<int>(t.data.size()), DT_TILE_FREE_DATA, 0, nullptr))) {
            dtFree(data);
            return fail(ErrorCode::ParseError, std::format("navmesh: tile ({}, {}) wasn't accepted (baked by another version?)", t.x, t.z));
        }
    }
    d.query = dtAllocNavMeshQuery();
    if (!d.query || dtStatusFailed(d.query->init(d.mesh, 4096))) return fail(ErrorCode::Unknown, "navmesh: Detour's query couldn't start");
    d.filter.setIncludeFlags(kWalkFlag | kLinkFlag);
    d.filter.setExcludeFlags(0);
    return nm;
}

std::optional<math::Vec3> NavMesh::closest(math::Vec3 point, float reach) const {
    const auto& d = *impl_;
    const float p[3] = {point.x, point.y, point.z};
    const float ext[3] = {reach, reach * 2.0f, reach};
    dtPolyRef ref = 0;
    float near[3];
    if (dtStatusFailed(d.query->findNearestPoly(p, ext, &d.filter, &ref, near)) || ref == 0) return std::nullopt;
    return math::Vec3{near[0], near[1], near[2]};
}

std::optional<Path> NavMesh::path(math::Vec3 from, math::Vec3 to, float reach) const {
    const auto& d = *impl_;
    const float ext[3] = {reach, reach * 2.0f, reach};
    const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
    dtPolyRef start = 0, goal = 0;
    float sa[3], sb[3];
    if (dtStatusFailed(d.query->findNearestPoly(a, ext, &d.filter, &start, sa)) || !start) return std::nullopt;
    if (dtStatusFailed(d.query->findNearestPoly(b, ext, &d.filter, &goal, sb)) || !goal) return std::nullopt;
    constexpr int kMaxPolys = 512;
    dtPolyRef polys[kMaxPolys];
    int npolys = 0;
    d.query->findPath(start, goal, sa, sb, &d.filter, polys, &npolys, kMaxPolys);
    Path out;
    if (npolys == 0) return out;
    out.complete = polys[npolys - 1] == goal;
    float end[3] = {sb[0], sb[1], sb[2]};
    if (!out.complete) d.query->closestPointOnPoly(polys[npolys - 1], sb, end, nullptr);  // as near as it gets
    float straight[kMaxPolys * 3];
    int count = 0;
    d.query->findStraightPath(sa, end, polys, npolys, straight, nullptr, nullptr, &count, kMaxPolys);
    for (int i = 0; i < count; ++i) out.points.push_back({straight[i * 3], straight[i * 3 + 1], straight[i * 3 + 2]});
    return out;
}

std::size_t NavMesh::tile_count() const {
    const dtNavMesh* m = impl_->mesh;
    std::size_t n = 0;
    for (int i = 0; i < m->getMaxTiles(); ++i)
        if (const dtMeshTile* t = m->getTile(i); t && t->header) ++n;
    return n;
}

std::size_t NavMesh::polygon_count() const {
    const dtNavMesh* m = impl_->mesh;
    std::size_t n = 0;
    for (int i = 0; i < m->getMaxTiles(); ++i)
        if (const dtMeshTile* t = m->getTile(i); t && t->header) n += static_cast<std::size_t>(t->header->polyCount);
    return n;
}

Geometry NavMesh::triangles(std::vector<std::uint32_t>* polygon) const {
    const dtNavMesh* m = impl_->mesh;
    Geometry g;
    std::uint32_t polygons = 0;
    for (int i = 0; i < m->getMaxTiles(); ++i) {
        const dtMeshTile* tile = m->getTile(i);
        if (!tile || !tile->header) continue;
        for (int c = 0; c < tile->header->offMeshConCount; ++c) {
            const dtOffMeshConnection& con = tile->offMeshCons[c];
            Link l;
            l.start = {con.pos[0], con.pos[1], con.pos[2]};
            l.end = {con.pos[3], con.pos[4], con.pos[5]};
            l.radius = con.rad;
            l.both_ways = (con.flags & DT_OFFMESH_CON_BIDIR) != 0;
            l.id = static_cast<std::uint32_t>(g.links.size());
            g.links.push_back(l);
        }
        for (int p = 0; p < tile->header->polyCount; ++p) {
            const dtPoly& poly = tile->polys[p];
            if (poly.getType() == DT_POLYTYPE_OFFMESH_CONNECTION) continue;
            const dtPolyDetail& pd = tile->detailMeshes[p];
            for (int j = 0; j < pd.triCount; ++j) {
                const unsigned char* t = &tile->detailTris[(pd.triBase + static_cast<unsigned>(j)) * 4];
                for (int k = 0; k < 3; ++k) {
                    const float* v = t[k] < poly.vertCount ? &tile->verts[poly.verts[t[k]] * 3]
                                                           : &tile->detailVerts[(pd.vertBase + t[k] - poly.vertCount) * 3];
                    g.indices.push_back(static_cast<std::uint32_t>(g.positions.size()));
                    g.positions.push_back({v[0], v[1], v[2]});
                }
                if (polygon) polygon->push_back(polygons);
            }
            ++polygons;
        }
    }
    return g;
}

// ---- Agents (part 9b) ----

struct Crowd::Impl {
    dtCrowd* crowd = nullptr;
    const NavMesh* mesh = nullptr;
    struct Agent {
        AgentParams params;
        AgentState::Goal goal = AgentState::Goal::Idle;
        math::Vec3 destination{0, 0, 0};
        std::optional<std::uint32_t> link;
        bool on_link = false;
        math::Vec3 anchor{0, 0, 0};  // where it was when it last got somewhere
        float waiting = 0.0f;        // seconds since then
    };
    std::vector<Agent> agents;
    ~Impl() { dtFreeCrowd(crowd); }

    // The link an agent stepping onto one at `at` is on: the one with an end nearest to it.
    std::optional<std::uint32_t> link_near(const float* at) const {
        const dtNavMesh* m = mesh->impl_->mesh;
        std::optional<std::uint32_t> best;
        float best_d = 1e30f;
        for (int i = 0; i < m->getMaxTiles(); ++i) {
            const dtMeshTile* t = m->getTile(i);
            if (!t || !t->header) continue;
            for (int c = 0; c < t->header->offMeshConCount; ++c) {
                const dtOffMeshConnection& con = t->offMeshCons[c];
                for (int e = 0; e < 2; ++e) {
                    const float d = dtVdist(at, &con.pos[e * 3]);
                    if (d < best_d) {
                        best_d = d;
                        best = con.userId;
                    }
                }
            }
        }
        return best;
    }
};

Crowd::Crowd() : impl_(std::make_unique<Impl>()) {}
Crowd::~Crowd() = default;

Result<std::unique_ptr<Crowd>> Crowd::create(const NavMesh& mesh, int max_agents, float max_radius) {
    std::unique_ptr<Crowd> c(new Crowd());
    auto& d = *c->impl_;
    d.mesh = &mesh;
    d.crowd = dtAllocCrowd();
    if (!d.crowd || !d.crowd->init(std::max(1, max_agents), std::max(0.05f, max_radius), mesh.impl_->mesh))
        return fail(ErrorCode::Unknown, "navigation: Detour's crowd couldn't start");
    d.crowd->getEditableFilter(0)->setIncludeFlags(kWalkFlag | kLinkFlag);
    // Avoidance as Recast's own demo has it at its best ("high"): more velocity samples, finer steering.
    dtObstacleAvoidanceParams p = *d.crowd->getObstacleAvoidanceParams(0);
    p.velBias = 0.5f;
    p.adaptiveDivs = 7;
    p.adaptiveRings = 3;
    p.adaptiveDepth = 3;
    d.crowd->setObstacleAvoidanceParams(3, &p);
    d.agents.resize(static_cast<std::size_t>(std::max(1, max_agents)));
    return c;
}

std::optional<int> Crowd::add(math::Vec3 position, const AgentParams& params) {
    auto& d = *impl_;
    const float pos[3] = {position.x, position.y, position.z};
    dtPolyRef ref = 0;
    float near[3];
    d.crowd->getNavMeshQuery()->findNearestPoly(pos, d.crowd->getQueryHalfExtents(), d.crowd->getFilter(0), &ref, near);
    if (!ref) return std::nullopt;
    dtCrowdAgentParams ap{};
    ap.radius = params.radius;
    ap.height = params.height;
    ap.maxAcceleration = params.acceleration;
    ap.maxSpeed = params.speed;
    ap.collisionQueryRange = params.radius * 12.0f;
    ap.pathOptimizationRange = params.radius * 30.0f;
    ap.updateFlags = DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS | DT_CROWD_OPTIMIZE_TOPO;
    if (params.avoidance) ap.updateFlags |= DT_CROWD_OBSTACLE_AVOIDANCE | DT_CROWD_SEPARATION;
    ap.obstacleAvoidanceType = 3;
    ap.separationWeight = 2.0f;
    ap.queryFilterType = 0;
    const int idx = d.crowd->addAgent(near, &ap);
    if (idx < 0) return std::nullopt;
    d.agents[static_cast<std::size_t>(idx)] = {params, AgentState::Goal::Idle, {near[0], near[1], near[2]}, std::nullopt, false};
    return idx;
}

void Crowd::remove(int agent) {
    if (agent < 0 || agent >= static_cast<int>(impl_->agents.size())) return;
    impl_->crowd->removeAgent(agent);
    impl_->agents[static_cast<std::size_t>(agent)] = {};
}

bool Crowd::move(int agent, math::Vec3 destination) {
    auto& d = *impl_;
    if (agent < 0 || agent >= static_cast<int>(d.agents.size()) || !d.crowd->getAgent(agent)->active) return false;
    const float pos[3] = {destination.x, destination.y, destination.z};
    dtPolyRef ref = 0;
    float near[3];
    d.crowd->getNavMeshQuery()->findNearestPoly(pos, d.crowd->getQueryHalfExtents(), d.crowd->getFilter(0), &ref, near);
    auto& a = d.agents[static_cast<std::size_t>(agent)];
    if (!ref || !d.crowd->requestMoveTarget(agent, ref, near)) {
        a.goal = AgentState::Goal::Unreachable;
        return false;
    }
    a.goal = AgentState::Goal::Moving;
    a.destination = {near[0], near[1], near[2]};
    const dtCrowdAgent* ca = d.crowd->getAgent(agent);
    a.anchor = {ca->npos[0], ca->npos[1], ca->npos[2]};
    a.waiting = 0.0f;
    return true;
}

void Crowd::stop(int agent) {
    if (agent < 0 || agent >= static_cast<int>(impl_->agents.size())) return;
    impl_->crowd->resetMoveTarget(agent);
    impl_->agents[static_cast<std::size_t>(agent)].goal = AgentState::Goal::Idle;
}

void Crowd::step(float dt) {
    auto& d = *impl_;
    d.crowd->update(dt, nullptr);
    for (int i = 0; i < static_cast<int>(d.agents.size()); ++i) {
        const dtCrowdAgent* a = d.crowd->getAgent(i);
        if (!a || !a->active) continue;
        auto& mine = d.agents[static_cast<std::size_t>(i)];
        // Links: which one, as the agent steps onto it.
        const bool on_link = a->state == DT_CROWDAGENT_STATE_OFFMESH;
        if (on_link && !mine.on_link) mine.link = d.link_near(a->npos);
        if (!on_link) mine.link.reset();
        mine.on_link = on_link;
        if (mine.goal != AgentState::Goal::Moving || on_link) continue;
        if (a->targetState == DT_CROWDAGENT_TARGET_FAILED) {
            mine.goal = AgentState::Goal::Unreachable;
            d.crowd->resetMoveTarget(i);
            continue;
        }
        if (a->targetState != DT_CROWDAGENT_TARGET_VALID) continue;  // still finding its way
        const float* end = a->corridor.getTarget();
        const float to_end = std::hypot(a->npos[0] - end[0], a->npos[2] - end[2]);
        // Getting nowhere: half a metre from where it was at least every `blocked_after` seconds, or blocked. (Moved,
        // not nearer: going round a wall takes it further from its goal for a while.)
        if (std::hypot(a->npos[0] - mine.anchor.x, a->npos[2] - mine.anchor.z) > 0.5f) {
            mine.anchor = {a->npos[0], a->npos[1], a->npos[2]};
            mine.waiting = 0.0f;
        } else if ((mine.waiting += dt) > mine.params.blocked_after && to_end > mine.params.radius) {
            mine.goal = AgentState::Goal::Blocked;
            d.crowd->resetMoveTarget(i);
            continue;
        }
        if (std::abs(a->npos[1] - end[1]) > mine.params.height) continue;
        // Close enough: within the stopping distance, or stopped within its own width of it (others standing round the
        // spot keep it from the exact point: as near as they let it is arrived).
        const float speed = std::hypot(a->vel[0], a->vel[2]);
        if (to_end > mine.params.stopping_distance && !(to_end <= mine.params.radius && speed < 0.25f)) continue;
        // At the end of its path: the destination, or as near to it as the navmesh allows.
        mine.goal = a->partial ? AgentState::Goal::Unreachable : AgentState::Goal::Arrived;
        d.crowd->resetMoveTarget(i);
    }
}

AgentState Crowd::state(int agent) const {
    AgentState s;
    if (agent < 0 || agent >= static_cast<int>(impl_->agents.size())) return s;
    const dtCrowdAgent* a = impl_->crowd->getAgent(agent);
    if (!a || !a->active) return s;
    const auto& mine = impl_->agents[static_cast<std::size_t>(agent)];
    s.goal = mine.goal;
    s.position = {a->npos[0], a->npos[1], a->npos[2]};
    s.velocity = {a->vel[0], a->vel[1], a->vel[2]};
    s.link = mine.link;
    return s;
}

int Crowd::count() const {
    int n = 0;
    for (int i = 0; i < static_cast<int>(impl_->agents.size()); ++i)
        if (const dtCrowdAgent* a = impl_->crowd->getAgent(i); a && a->active) ++n;
    return n;
}

} // namespace noor::nav
