"""The far scene (9A part 2a, ADR-013): the same small yard at the origin and 30 km out.

    python tools/samples/make_far_world.py

Writes tests/data/far_world, a project with two scenes that differ only by where everything is:
  Scenes/Origin.noorscene   the yard around (0, 0, 0)
  Scenes/Far.noorscene      the same yard around (30,000, 0, 30,000): every root entity moved by that much
The yard: a ground slab, walls, pillars; thin details where precision shows first (a 1 cm plate lying on the ground, a
row of 5 cm cubes, a 2 cm rail); physics: a stack of ten boxes, a box sliding and a ball rolling down a slope; a sun
with shadows; a camera that orbits the yard slowly (Scripts/Orbit.luau, round its `centre` param), because a moving
camera is where a far scene shakes; a lantern held 0.6 m in front of it (where rounding is pixels). Everything is a primitive: no assets.

tests/far_world_check.cmake compares the two (pictures, a still camera frame to frame, the bodies' resting places).

  Scenes/Sea.noorscene      (9A part 2c-2) a still view 30 km out over a sea, in rain under clouds, with a pillar
                            casting a shadow: everything drawn from world positions. tests/origin_patterns_check.cmake
                            draws it from three origins (noor_player --origin): the pictures must be the same.
  Scenes/Flight.noorscene   (9A part 2c-2) a camera flying 64 km east over the same sea from 30 km out, past a pillar
                            every kilometre (Scripts/Fly.luau): the origin follows it ~60 times;
                            tests/origin_flight_check.cmake checks how often and what those frames cost.
"""
import json
import math
import pathlib
import uuid

ROOT = pathlib.Path(__file__).resolve().parents[2]
PROJECT = ROOT / "tests" / "data" / "far_world"
NS = uuid.UUID("9a02a000-0000-4000-8000-00000000fa40")
FAR = (30000.0, 0.0, 30000.0)


def gid(name):
    return str(uuid.uuid5(NS, name))


def write(rel, text):
    p = PROJECT / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(text, encoding="utf-8", newline="\n")


def yaw(deg):
    h = math.radians(deg) / 2
    return [0.0, math.sin(h), 0.0, math.cos(h)]


def roll(deg):  # about Z
    h = math.radians(deg) / 2
    return [0.0, 0.0, math.sin(h), math.cos(h)]


def yard():
    """(name, position, rotation, components) for every root entity of the yard, around the origin."""
    ents = []

    def add(name, pos, comps, rotation=(0, 0, 0, 1)):
        ents.append((name, list(pos), list(rotation), comps))

    def block(name, pos, size, colour, rotation=(0, 0, 0, 1), body=None):
        comps = {"primitive": {"shape": "box", "size": list(size), "color": colour, "roughness": 0.8},
                 "collider": {"shape": "box", "size": list(size)}}
        if body:
            comps["rigidbody"] = body
        add(name, pos, comps, rotation)

    add("Sun", (0, 30, 0), {"light": {"type": "directional", "color": "#FFF1DE", "illuminance": 100000, "shadows": True}},
        rotation=(-0.33, 0.30, 0.11, 0.89))
    block("Ground", (0, -0.5, 0), (40, 1, 40), "#6E7F5A")
    for name, pos, size in [("Wall north", (0, 1, -12), (24, 2, 0.4)), ("Wall west", (-12, 1, 0), (0.4, 2, 24))]:
        block(name, pos, size, "#9A8F80")
    for i, (x, z) in enumerate([(-6, -6), (6, -6), (-6, 6)]):
        block(f"Pillar {i + 1}", (x, 1.5, z), (0.6, 3, 0.6), "#8C8478")
    # Thin details: where a float's spacing shows first.
    add("Plate", (2, 0.005, 3), {"primitive": {"shape": "box", "size": [3, 0.01, 2], "color": "#C8B27A"}})
    for i in range(8):
        add(f"Pebble {i + 1}", (-3 + i * 0.4, 0.025, 6), {"primitive": {"shape": "box", "size": [0.05, 0.05, 0.05], "color": "#3A3550"}})
    add("Rail", (0, 0.4, -4), {"primitive": {"shape": "box", "size": [8, 0.02, 0.02], "color": "#FFC857"}})
    # Physics.
    for i in range(10):
        block(f"Box {i + 1}", (3, 0.25 + i * 0.5, -2), (0.5, 0.5, 0.5), "#B85A3C", body={"type": "dynamic", "mass": 5})
    block("Slope", (-4, 1.0, -2), (4, 0.2, 2), "#8C8478", rotation=roll(-20))
    block("Slider", (-5.4, 1.8, -2), (0.4, 0.4, 0.4), "#5FD3A8", rotation=roll(-20), body={"type": "dynamic", "mass": 2})
    add("Ball", (-5.2, 2.0, -1.4), {"primitive": {"shape": "sphere", "radius": 0.3, "color": "#6BB8FF"},  # rolls down the slope
                                    "collider": {"shape": "sphere", "radius": 0.3},
                                    "rigidbody": {"type": "dynamic", "mass": 1}})
    return ents


def scene(name, offset):
    ents = []
    for ename, pos, rotation, comps in yard():
        p = [pos[0] + offset[0], pos[1] + offset[1], pos[2] + offset[2]]
        ents.append({"id": gid(f"{name} {ename}"), "name": ename, "layer": "default", "tags": [], "parent": None,
                     "transform": {"position": p, "rotation": rotation, "scale": [1, 1, 1]}, "components": comps})
    cx, cz = offset[0], offset[2]
    ents.append({"id": gid(f"{name} Camera"), "name": "Camera", "layer": "default", "tags": [], "parent": None,
                 "transform": {"position": [cx, 4, cz + 14], "rotation": [0, 0, 0, 1], "scale": [1, 1, 1]},
                 "components": {"camera": {"fov": 60, "near": 0.1, "ev100": 14},
                                "script": {"file": "Scripts/Orbit.luau",
                                           "params": {"centre": [cx, 0.5, cz], "radius": 14, "height": 4,
                                                      "degrees_per_second": 6, "still_after": 180}}}})
    # Held in front of the camera, 0.6 m away: where 2 mm of rounding is pixels (a first-person hand or weapon).
    ents.append({"id": gid(f"{name} Lantern"), "name": "Lantern", "layer": "default", "tags": [], "parent": gid(f"{name} Camera"),
                 "transform": {"position": [0.22, -0.16, -0.6], "rotation": [0, 0, 0, 1], "scale": [1, 1, 1]},
                 "components": {"primitive": {"shape": "box", "size": [0.08, 0.12, 0.08], "color": "#FF4FA0"}}})
    write(f"Scenes/{name}.noorscene", json.dumps({"noor_scene": 2, "id": gid("scene " + name), "name": name,
                                                  "entities": ents}, indent=2) + "\n")


write("Far World.noorproj", json.dumps({"noor_project": 1, "id": gid("project"), "name": "Far World", "engine": "0.0.1",
                                        "created": "2026-12-13T12:00:00Z"}, indent=2) + "\n")
write("Scripts/Orbit.luau", """-- The far scene's camera (9A part 2a): orbits `centre` at `radius` and `height`, `degrees_per_second`, looking at it;
-- from frame `still_after` on it stands still (a still camera must give the same picture every frame). Counted in
-- frames so the origin's run and the far run take the same views.
local Orbit = {}

function Orbit:on_start()
    self.frame = 0
end

function Orbit:on_update()
    local p = self.params
    if self.frame < p.still_after then self.frame += 1 end
    local a = math.rad(self.frame / 60 * p.degrees_per_second)
    -- The centre is an absolute place (30 km out in the far scene): positions are measured from the world's origin.
    local c = noor.to_local(p.centre[1], p.centre[2], p.centre[3])
    local eye = c + vector.create(math.sin(a) * p.radius, p.height, math.cos(a) * p.radius)
    self.entity:set_position(eye)
    local d = c - eye
    local yaw = math.deg(math.atan2(-d.x, -d.z))
    local pitch = math.deg(math.atan2(d.y, math.sqrt(d.x * d.x + d.z * d.z)))
    self.entity:set_euler(vector.create(pitch, yaw, 0))
end

return Orbit
""")
write(".gitignore", "# Derived data, rebuilt on demand\n.noor/\n")
write("Assets/README.md", "No assets: the far scene is made of primitives (a project needs its Assets folder).\n")
def sea():
    fx, fz = FAR[0], FAR[2]

    def ent(name, pos, comps, rotation=(0, 0, 0, 1)):
        return {"id": gid(f"Sea {name}"), "name": name, "layer": "default", "tags": [], "parent": None,
                "transform": {"position": [pos[0] + fx, pos[1], pos[2] + fz], "rotation": list(rotation), "scale": [1, 1, 1]},
                "components": comps}

    h = math.radians(-12) / 2  # looking a little down: sea, shore, pillar and clouds in one view
    ents = [
        ent("Sun", (0, 30, 0), {"light": {"type": "directional", "color": "#FFF1DE", "illuminance": 100000, "shadows": True}},
            rotation=(-0.33, 0.30, 0.11, 0.89)),
        ent("Sky", (0, 0, 0), {"environment": {"sky": "atmosphere", "time_of_day": 15.0, "latitude": 50, "day_of_year": 172,
                                               "rain": 0.7, "wind_speed": 4, "wind_direction": 60, "weather_seed": 3,
                                               "cloud_coverage": 0.45, "cloud_altitude": 1800, "cloud_scale": 3000,
                                               "cloud_wind_speed": 12, "cloud_wind_direction": 80, "cloud_seed": 5}}),
        ent("Sea", (0, 0, 0), {"water": {"shape": "sea", "preset": "Deep sea"}}),
        ent("Shore", (0, -0.4, 6), {"primitive": {"shape": "box", "size": [14, 1, 6], "color": "#B8A27A", "roughness": 0.9}}),
        ent("Pillar", (2.5, 1.5, 5), {"primitive": {"shape": "box", "size": [0.6, 3, 0.6], "color": "#8C8478"}}),
        ent("Camera", (0, 3, 12), {"camera": {"fov": 60, "near": 0.1, "ev100": 14}},
            rotation=(math.sin(h), 0.0, 0.0, math.cos(h))),
    ]
    write("Scenes/Sea.noorscene", json.dumps({"noor_scene": 2, "id": gid("scene Sea"), "name": "Sea", "entities": ents},
                                             indent=2) + "\n")


def flight():
    fx, fz = FAR[0], FAR[2]

    def ent(name, pos, comps, rotation=(0, 0, 0, 1), parent=None):
        p = list(pos) if parent else [pos[0] + fx, pos[1], pos[2] + fz]
        return {"id": gid(f"Flight {name}"), "name": name, "layer": "default", "tags": [], "parent": parent,
                "transform": {"position": p, "rotation": list(rotation), "scale": [1, 1, 1]}, "components": comps}

    ents = [
        ent("Sun", (0, 30, 0), {"light": {"type": "directional", "color": "#FFF1DE", "illuminance": 100000, "shadows": True}},
            rotation=(-0.33, 0.30, 0.11, 0.89)),
        ent("Sky", (0, 0, 0), {"environment": {"sky": "atmosphere", "time_of_day": 15.0, "latitude": 50, "day_of_year": 172,
                                               "rain": 0.4, "wind_speed": 4, "wind_direction": 60, "weather_seed": 3,
                                               "cloud_coverage": 0.45, "cloud_altitude": 1800, "cloud_scale": 3000,
                                               "cloud_wind_speed": 12, "cloud_wind_direction": 80, "cloud_seed": 5}}),
        ent("Sea", (0, 0, 0), {"water": {"shape": "sea", "preset": "Deep sea"}}),
    ]
    for k in range(66):  # a pillar every kilometre along the way, 30 m to the left
        ents.append(ent(f"Pillar {k}", (k * 1000.0, 4, -30), {"primitive": {"shape": "box", "size": [2, 10, 2], "color": "#8C8478"}}))
    h = math.radians(-90) / 2  # looking east (+X), along the flight
    ents.append(ent("Camera", (0, 12, 0), {"camera": {"fov": 60, "near": 0.1, "ev100": 14},
                                          "script": {"file": "Scripts/Fly.luau",
                                                     "params": {"start": [fx, 12, fz], "metres_per_frame": 40}}},
                    rotation=(0.0, math.sin(h), 0.0, math.cos(h))))
    ents[-1]["tags"] = ["player"]
    ents.append(ent("Lantern", (0.22, -0.16, -0.6), {"primitive": {"shape": "box", "size": [0.08, 0.12, 0.08], "color": "#FF4FA0"}},
                    parent=gid("Flight Camera")))
    write("Scenes/Flight.noorscene", json.dumps({"noor_scene": 2, "id": gid("scene Flight"), "name": "Flight",
                                                 "entities": ents}, indent=2) + "\n")


write("Scripts/Fly.luau", """-- The far world's flight (9A part 2c-2): flies east from `start` (an absolute place) at `metres_per_frame`, counted in
-- frames so every run takes the same path. Kept as an absolute distance, turned into a position each frame: the
-- origin moving underneath doesn't disturb it.
local Fly = {}

function Fly:on_start()
    self.frame = 0
end

function Fly:on_update()
    local p = self.params
    self.frame += 1
    self.entity:set_position(noor.to_local(p.start[1] + self.frame * p.metres_per_frame, p.start[2], p.start[3]))
end

return Fly
""")
scene("Origin", (0.0, 0.0, 0.0))
scene("Far", FAR)
sea()
flight()
print("far world written to", PROJECT)
