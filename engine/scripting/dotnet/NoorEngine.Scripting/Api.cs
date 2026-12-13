using System.Numerics;
using System.Text.Json.Nodes;
using NoorEngine.Interop;

namespace NoorEngine;

/// <summary>
/// A NoorEngine C# script. Derive from it, name the class like the file (Scripts/Spinner.cs →
/// class Spinner), override the hooks you need. Same hooks and API as Lua (docs/scripting).
/// </summary>
public abstract class NoorScript
{
    /// <summary>The entity this script runs on.</summary>
    public Entity Entity { get; internal set; } = null!;  // set before OnStart

    /// <summary>The script component's params (edit them in the Inspector with + Param).</summary>
    public JsonObject Params { get; internal set; } = new();

    /// <summary>A number param, or <paramref name="fallback"/> if it's missing or not a number.</summary>
    protected float Param(string name, float fallback) =>
        Params[name] is JsonValue v && v.TryGetValue<double>(out var d) ? (float)d : fallback;

    // ---- Timers and waiting (gameplay foundations, part 2) ----
    internal readonly Scheduler Jobs = new();

    /// <summary>Calls `action` once, `seconds` from now (game time; `real`: real time, which runs while paused for
    /// scripts marked "pause": "always"). Cancel with the returned timer. Gone with the entity.</summary>
    protected Timer After(double seconds, Action action, bool real = false) => Jobs.Add(seconds, 0, () => { action(); return true; }, real);
    /// <summary>Calls `action` every `seconds`; it stops when `action` returns false, or when cancelled.</summary>
    protected Timer Every(double seconds, Func<bool> action, bool real = false) =>
        Jobs.Add(seconds, seconds > 0 ? seconds : throw new ArgumentException("Every: the period must be more than 0 seconds"), action, real);
    /// <summary>Calls `action` every `seconds` until cancelled.</summary>
    protected Timer Every(double seconds, Action action, bool real = false) => Every(seconds, () => { action(); return true; }, real);
    /// <summary>`await Wait(1.5)` in an async method (async void hooks too): carries on that much later.</summary>
    protected WaitAwaitable Wait(double seconds, bool real = false) => new(Jobs, seconds, real);

    /// <summary>A tween with something to do when it ends (gameplay foundations, part 4): `onDone` runs in this script,
    /// the frame after the tween finished (or was cancelled).</summary>
    protected Tween Tween(Entity entity, string property, object to, double seconds, string ease = "linear", Action? onDone = null,
                          double delay = 0, int loops = 1, bool yoyo = false, bool real = false)
    {
        var t = entity.Tween(property, to, seconds, ease, delay, loops, yoyo, real);
        if (onDone != null) Jobs.Watch(() => !t.Active, onDone);
        return t;
    }
    /// <summary>`await WaitUntil(() => !tween.Active)`: carries on once the condition holds (checked once a frame).</summary>
    protected WaitAwaitable WaitUntil(Func<bool> condition) => new(Jobs, condition);

    // ---- Messages (gameplay foundations, part 3; Godot's signals) ----
    private readonly Dictionary<long, Action<JsonNode?, Entity?>> _handlers = new();
    private long _nextHandler = 1;

    /// <summary>Listens to `emitter`'s messages called `name`: handler(data, sender). Gone with either entity, or
    /// cancelled with the returned listener.</summary>
    protected Listener On(Entity emitter, string name, Action<JsonNode?, Entity?> handler) => Listen(emitter, name, handler);
    /// <summary>Listens to game-wide messages called `name` (Noor.Emit).</summary>
    protected Listener On(string name, Action<JsonNode?, Entity?> handler) => Listen(null, name, handler);
    /// <summary>Listens to a UI document's events (click, change, submit, focus, blur, mouseover, mouseout), on one
    /// element (its id) or, with null, on any: handler(event), event = {type, element, value}.</summary>
    protected Listener On(UiDocument document, string type, string? element, Action<JsonNode?> handler) =>
        Listen(document.Emitter, element == null ? type : $"{type}#{element.TrimStart('#')}", (data, _) => handler(data));

    private unsafe Listener Listen(Entity? emitter, string name, Action<JsonNode?, Entity?> handler)
    {
        var handle = _nextHandler++;
        _handlers[handle] = handler;
        var from = emitter?.Id ?? default;
        long id;
        fixed (byte* n = Engine.Utf8(name)) id = Engine.A.Listen(emitter is not null ? &from : null, n, Entity.Id, handle);
        return new Listener(id, () => _handlers.Remove(handle));
    }

    internal void Deliver(long handle, JsonNode? data, Entity? sender)
    {
        if (_handlers.TryGetValue(handle, out var h)) h(data, sender);
    }

    public virtual void OnStart() { }
    public virtual void OnUpdate(float dt) { }
    public virtual void OnFixedUpdate(float dt) { }
    public virtual void OnLateUpdate(float dt) { }
    public virtual void OnDestroy() { }
    public virtual void OnCollisionEnter(Entity other) { }
    public virtual void OnCollisionExit(Entity other) { }
    public virtual void OnTriggerEnter(Entity other) { }
    public virtual void OnTriggerExit(Entity other) { }
    /// <summary>A non-looping animation (a sprite's, or a model's clip) this script played (Entity.PlayAnimation) has finished.</summary>
    public virtual void OnAnimationEnd(string animation) { }
    /// <summary>A named moment of the playing animation was passed (a controller state's "events": footsteps...).</summary>
    public virtual void OnAnimationEvent(string name) { }
    /// <summary>A character's state in the water changed: "dry", "wading", "swimming" or "under" (its head under).</summary>
    public virtual void OnWater(string state) { }
    /// <summary>The game is being saved and this entity persists (the persist component, part 7b): return what this
    /// script needs to remember (any object, or a JsonNode), or null for nothing. Data, not running code.</summary>
    public virtual object? OnSave() => null;
    /// <summary>A saved level came back: `state` is what OnSave returned then, `version` the save's data version.
    /// Called after OnStart, with every persisted entity and body already where it was saved.</summary>
    public virtual void OnLoad(JsonNode? state, int version) { }
}

/// <summary>
/// An entity in the running scene. Transforms are local (relative to the parent) unless the name
/// says World; angles are degrees; Euler is the Inspector's (pitch X, yaw Y, roll Z). Calls on an
/// entity that no longer exists do nothing and return defaults.
/// A class (a handle; equal when the ids are), so `Entity.Position = v` and
/// `hit.Entity.Position = v` compile: with a struct, C# refuses to set properties on a copy (CS1612).
/// </summary>
public sealed unsafe class Entity : IEquatable<Entity>
{
    internal readonly RtEntity Id;
    internal Entity(RtEntity id) => Id = id;

    public bool Exists => Engine.A.Exists(Id) != 0;
    public string Name => Engine.Str(Engine.A.Name(Id)) ?? "";

    public Entity? Parent
    {
        get
        {
            RtEntity p;
            return Engine.A.Parent(Id, &p) != 0 ? new Entity(p) : null;
        }
    }

    public Entity? Child(string name)
    {
        RtEntity c;
        fixed (byte* n = Engine.Utf8(name)) return Engine.A.Child(Id, n, &c) != 0 ? new Entity(c) : null;
    }

    /// <summary>The first entity of that name anywhere below this one: a model's bone (parent props to it).</summary>
    public Entity? Bone(string name)
    {
        RtEntity c;
        fixed (byte* n = Engine.Utf8(name)) return Engine.A.Bone(Id, n, &c) != 0 ? new Entity(c) : null;
    }

    public void Destroy() => Engine.A.Destroy(Id);

    private Vector3 Get(int channel)
    {
        RtVec3 v;
        return Engine.A.GetVec(Id, channel, &v) != 0 ? v.ToVector() : Vector3.Zero;
    }
    private void Set(int channel, Vector3 v) => Engine.A.SetVec(Id, channel, new RtVec3(v));

    public Vector3 Position { get => Get(Channel.Position); set => Set(Channel.Position, value); }
    public Vector3 Euler { get => Get(Channel.Euler); set => Set(Channel.Euler, value); }
    public Vector3 Scale { get => Get(Channel.Scale); set => Set(Channel.Scale, value); }
    public Vector3 WorldPosition => Get(Channel.WorldPosition);

    /// <summary>Where it is in the world, in double precision, whatever the world's origin (9A part 2b, ADR-013).
    /// Positions (Vector3) are floats measured from the origin; keep far-away places as Vector3d.</summary>
    public Vector3d AbsolutePosition => World.Op(new JsonObject { ["op"] = "absolute", ["entity"] = IdText }) is JsonArray a ? Vector3d.From(a) : default;
    public Vector3 Forward => Get(Channel.Forward);
    public Vector3 Right => Get(Channel.Right);
    public Vector3 Up => Get(Channel.Up);

    /// <summary>Moves along the parent's axes.</summary>
    public void Translate(Vector3 delta) => Engine.A.Translate(Id, new RtVec3(delta), 0);
    /// <summary>Moves along the entity's own axes.</summary>
    public void TranslateLocal(Vector3 delta) => Engine.A.Translate(Id, new RtVec3(delta), 1);
    /// <summary>Turns about an axis (parent space).</summary>
    public void Rotate(Vector3 axis, float degrees) => Engine.A.Rotate(Id, new RtVec3(axis), degrees);

    /// <summary>A copy of the component's data, or null.</summary>
    public JsonNode? Get(string component)
    {
        fixed (byte* t = Engine.Utf8(component))
        {
            var json = Engine.Str(Engine.A.GetComponent(Id, t));
            return json == null ? null : JsonNode.Parse(json);
        }
    }

    /// <summary>Replaces the component's data (null removes the component).</summary>
    public void Set(string component, JsonNode? value)
    {
        fixed (byte* t = Engine.Utf8(component))
        {
            if (value == null)
            {
                Engine.A.SetComponent(Id, t, null);
                return;
            }
            fixed (byte* j = Engine.Utf8(value.ToJsonString())) Engine.A.SetComponent(Id, t, j);
        }
    }

    // ---- Physics (needs a collider + rigidbody, or a character) ----
    public Vector3 Velocity { get => Get(Channel.Velocity); set => Set(Channel.Velocity, value); }
    public void AddImpulse(Vector3 impulse) => Engine.A.Push(Id, 0, new RtVec3(impulse));
    public void AddForce(Vector3 force) => Engine.A.Push(Id, 1, new RtVec3(force));
    /// <summary>Character controller: walk with this horizontal velocity (m/s, world) this frame.</summary>
    public void CharacterMove(Vector3 velocity) => Engine.A.Push(Id, 2, new RtVec3(velocity));
    /// <summary>Character controller: jump (upward m/s) if standing on ground.</summary>
    public void CharacterJump(float speed = 5) => Engine.A.CharacterJump(Id, speed);
    /// <summary>Character controller: the jump button was let go; a rising jump keeps jump_cut of its speed (shorter jumps).</summary>
    public void CharacterJumpRelease() => Engine.A.Push(Id, 3, default);
    /// <summary>Character controller: fall through the one-way platform it stands on.</summary>
    public void CharacterDrop() => Engine.A.Push(Id, 4, default);
    public bool IsGrounded => Engine.A.IsGrounded(Id) != 0;
    /// <summary>Tilemap (2D part 4): the tile at cell (x, y), (0, 0) the bottom-left; -1 empty; null without a tilemap.</summary>
    public int? Tile(int x, int y) => Engine.A.Tile(Id, x, y) is var t && t >= -1 ? t : null;
    /// <summary>Tilemap: sets cell (x, y) (-1 empties it); false outside the map. Drawing and collision follow.</summary>
    public bool SetTile(int x, int y, int tile) => Engine.A.SetTile(Id, x, y, tile) != 0;
    /// <summary>Tweens a property (gameplay foundations, part 4): "position", "euler", "rotation", "scale",
    /// "world_position", or "component.field" (a number, numbers or a "#RRGGBB" colour), to `to` (a Vector3, a number,
    /// a string colour, an array or a JsonNode) over `seconds`. Easings: linear, ease_in/out/in_out, quad_, cubic_, sine_,
    /// back_, elastic_, bounce_ + in/out/in_out. Replaces a tween of the same property. Throws if it can't be tweened.</summary>
    public unsafe Tween Tween(string property, object to, double seconds, string ease = "linear", double delay = 0, int loops = 1,
                              bool yoyo = false, bool real = false)
    {
        var target = to switch
        {
            Vector3 v => $"[{F(v.X)},{F(v.Y)},{F(v.Z)}]",
            JsonNode n => n.ToJsonString(),
            _ => System.Text.Json.JsonSerializer.Serialize(to, to.GetType()),
        };
        var options = System.Text.Json.JsonSerializer.Serialize(new { delay, loops, yoyo, real });
        long id;
        fixed (byte* p = Engine.Utf8(property))
        fixed (byte* t = Engine.Utf8(target))
        fixed (byte* e = Engine.Utf8(ease))
        fixed (byte* o = Engine.Utf8(options))
            id = Engine.A.Tween(Id, p, t, seconds, e, o);
        if (id == 0) throw new InvalidOperationException($"Tween '{property}' on '{Name}': {Engine.Str(Engine.A.LastError())}");
        return new Tween(id);
    }
    /// <summary>Plays its animation_player's timeline `name` from the start (gameplay foundations, part 5); false if it has
    /// no such timeline. When one that doesn't loop ends, the entity sends "timeline_end" ({"name"}).</summary>
    public unsafe bool PlayTimeline(string name, float speed = 1)
    {
        fixed (byte* n = Engine.Utf8(name)) return Engine.A.Timeline(Id, 0, n, speed) != null;
    }
    public unsafe void StopTimeline() => Engine.A.Timeline(Id, 1, null, 0);
    /// <summary>The timeline it's playing, or null.</summary>
    public unsafe string? Timeline => Engine.Str(Engine.A.Timeline(Id, 2, null, 0));

    private static string F(float f) => f.ToString("R", System.Globalization.CultureInfo.InvariantCulture);

    /// <summary>Sends a message from this entity: whoever listens to it hears it at once (gameplay foundations, part 3).
    /// Returns how many listeners did.</summary>
    public unsafe int Emit(string name, JsonNode? data = null)
    {
        var self = Id;
        fixed (byte* n = Engine.Utf8(name))
        fixed (byte* d = Engine.Utf8(data?.ToJsonString() ?? "null"))
            return Engine.A.Emit(&self, n, d);
    }
    /// <summary>Calls a function of this entity's script (Lua or C#) by name: its result (null if none). Throws if it has
    /// no such function.</summary>
    public unsafe JsonNode? Call(string function, params object?[] args)
    {
        var json = System.Text.Json.JsonSerializer.Serialize(args);
        int found;
        byte* result;
        fixed (byte* f = Engine.Utf8(function))
        fixed (byte* a = Engine.Utf8(json))
            result = Engine.A.Call(Id, f, a, &found);
        if (found == 0) throw new InvalidOperationException($"'{Name}' has no script function '{function}'");
        var text = Engine.Str(result);
        return text is null or "null" ? null : JsonNode.Parse(text);
    }
    /// <summary>Moves it at once (gameplay foundations, part 1): a body or character through physics, its velocity and
    /// jumps reset; `euler` null keeps its rotation. A respawn, a portal.</summary>
    public unsafe bool Teleport(Vector3 position, Vector3? euler = null)
    {
        var e = euler.HasValue ? new RtVec3(euler.Value) : default;
        return Engine.A.Teleport(Id, new RtVec3(position), euler.HasValue ? &e : null) != 0;
    }
    /// <summary>Groups (Godot's): whether it has the tag; add one; remove one.</summary>
    public unsafe bool HasTag(string tag) { fixed (byte* t = Engine.Utf8(tag)) return Engine.A.Tag(Id, 0, t) != 0; }
    public unsafe void AddTag(string tag) { fixed (byte* t = Engine.Utf8(tag)) Engine.A.Tag(Id, 1, t); }
    public unsafe void RemoveTag(string tag) { fixed (byte* t = Engine.Utf8(tag)) Engine.A.Tag(Id, 2, t); }
    /// <summary>Character (2D part 2b, Godot-style): what it touched in its last step.</summary>
    public unsafe bool IsOnFloor => Engine.A.CharacterContacts(Id, null) is var c && c > 0 && (c & 1) != 0;
    public unsafe bool IsOnWall => Engine.A.CharacterContacts(Id, null) is var c && c > 0 && (c & 2) != 0;
    public unsafe bool IsOnCeiling => Engine.A.CharacterContacts(Id, null) is var c && c > 0 && (c & 4) != 0;
    public unsafe Vector3? FloorNormal
    {
        get
        {
            RtVec3 n;
            var c = Engine.A.CharacterContacts(Id, &n);
            return c > 0 && (c & 1) != 0 ? n.ToVector() : null;
        }
    }
    /// <summary>Character controller in the water: "dry", "wading", "swimming" or "under" (null: not a character).</summary>
    public unsafe string? WaterState => Engine.A.CharacterWater(Id, null, null) switch
    {
        0 => "dry", 1 => "wading", 2 => "swimming", 3 => "under", _ => null,
    };
    /// <summary>How deep the water is at the character's feet (metres; negative: above it).</summary>
    public unsafe float FeetDepth { get { float f = 0; Engine.A.CharacterWater(Id, &f, null); return f; } }
    /// <summary>How deep the top of the character's head is under the water (positive: under).</summary>
    public unsafe float HeadDepth { get { float h = 0; Engine.A.CharacterWater(Id, null, &h); return h; } }

    // ---- Sound (needs an audio_source component) ----
    /// <summary>(Re)starts the entity's audio_source.</summary>
    public bool PlaySound() => Engine.A.Sound(Id, 0) != 0;
    public void StopSound() => Engine.A.Sound(Id, 1);
    public bool IsPlaying => Engine.A.Sound(Id, 2) != 0;

    // ---- Animations (needs an animator component, a model's clips, or a sprite component) ----
    /// <summary>Plays an animation from its start; a non-looping one calls OnAnimationEnd when it's done.</summary>
    public bool PlayAnimation(string animation, float speed = 1)
    {
        fixed (byte* a = Engine.Utf8(animation)) return Engine.A.Sprite(Id, 0, a, speed) != 0;
    }
    /// <summary>Freezes it where it is.</summary>
    public void StopAnimation() => Engine.A.Sprite(Id, 1, null, 0);
    /// <summary>Plays on faster or slower from here (0 freezes it).</summary>
    public void SetAnimationSpeed(float speed) => Engine.A.Sprite(Id, 2, null, speed);
    /// <summary>The animation it's playing (or showing), or null.</summary>
    public string? Animation => Engine.Str(Engine.A.SpriteAnimation(Id));
    /// <summary>From what's playing to <paramref name="animation"/> over <paramref name="seconds"/> (with a controller: a state).</summary>
    public bool CrossFade(string animation, float seconds)
    {
        fixed (byte* a = Engine.Utf8(animation)) return Engine.A.Sprite(Id, 3, a, seconds) != 0;
    }
    /// <summary>A parameter of the animator's controller.</summary>
    public bool SetAnimationParameter(string name, float value)
    {
        fixed (byte* n = Engine.Utf8(name)) return Engine.A.AnimationParameter(Id, n, value, 0) != 0;
    }
    /// <summary>A bool parameter of the animator's controller.</summary>
    public bool SetAnimationParameter(string name, bool value)
    {
        fixed (byte* n = Engine.Utf8(name)) return Engine.A.AnimationParameter(Id, n, value ? 1 : 0, 1) != 0;
    }
    /// <summary>Sets a trigger: the controller's next transition that tests it fires, and resets it.</summary>
    public bool SetAnimationTrigger(string name) => SetAnimationParameter(name, true);

    // ---- Effects (needs an emitter component) ----
    /// <summary>Spawns <paramref name="count"/> particles from the entity's emitter at the next fixed step.</summary>
    public bool Burst(int count) => Engine.A.Burst(Id, count) != 0;

    /// <summary>The entity with this id text (IdText's form). It may not exist (any more): check Exists.</summary>
    public static Entity FromIdText(string text)
    {
        var bytes = Convert.FromHexString(text.Replace("-", ""));
        return new Entity(new RtEntity { Lo = BitConverter.ToUInt64(bytes, 0), Hi = BitConverter.ToUInt64(bytes, 8) });
    }

    /// <summary>The entity's id (the same text as in the scene file and the Inspector).</summary>
    public string IdText
    {
        get
        {
            Span<byte> b = stackalloc byte[16];
            BitConverter.TryWriteBytes(b, Id.Lo);
            BitConverter.TryWriteBytes(b[8..], Id.Hi);
            var hex = Convert.ToHexString(b).ToLowerInvariant();
            return $"{hex[..8]}-{hex[8..12]}-{hex[12..16]}-{hex[16..20]}-{hex[20..]}";
        }
    }

    public bool Equals(Entity? other) => other is not null && Id.Lo == other.Id.Lo && Id.Hi == other.Id.Hi;
    public override bool Equals(object? obj) => obj is Entity e && Equals(e);
    public override int GetHashCode() => HashCode.Combine(Id.Lo, Id.Hi);
    public static bool operator ==(Entity? a, Entity? b) => a is null ? b is null : a.Equals(b);
    public static bool operator !=(Entity? a, Entity? b) => !(a == b);
    public override string ToString() => $"Entity({Name})";
}

public readonly record struct RaycastHit(Entity Entity, Vector3 Point, Vector3 Normal, float Distance);

/// <summary>World-level functions: logging, time, finding entities, raycasts.</summary>
/// <summary>A position in double precision (9A part 2b, ADR-013): an absolute place in the world.</summary>
public readonly record struct Vector3d(double X, double Y, double Z)
{
    public static Vector3d operator +(Vector3d a, Vector3d b) => new(a.X + b.X, a.Y + b.Y, a.Z + b.Z);
    public static Vector3d operator -(Vector3d a, Vector3d b) => new(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
    public JsonArray ToJson() => new(X, Y, Z);
    public static Vector3d From(JsonArray a) => new(a[0]!.GetValue<double>(), a[1]!.GetValue<double>(), a[2]!.GetValue<double>());
}

/// <summary>
/// The world's origin (9A part 2b, ADR-013). Entities' positions are floats measured from it: (0, 0, 0) unless the
/// level is far from the world's start (later, it moves with the player). Absolute places are Vector3d.
/// </summary>
public static unsafe class World
{
    /// <summary>Where the floats' (0, 0, 0) is in the world.</summary>
    public static Vector3d Origin => Vector3d.From((JsonArray)Op(new JsonObject { ["op"] = "origin" })!);

    /// <summary>An absolute place as positions measure it.</summary>
    public static Vector3 ToLocal(Vector3d absolute)
    {
        var a = (JsonArray)Op(new JsonObject { ["op"] = "to_local", ["position"] = absolute.ToJson() })!;
        return new Vector3(a[0]!.GetValue<float>(), a[1]!.GetValue<float>(), a[2]!.GetValue<float>());
    }

    /// <summary>A position as an absolute place.</summary>
    public static Vector3d ToAbsolute(Vector3 position) =>
        Vector3d.From((JsonArray)Op(new JsonObject { ["op"] = "to_absolute", ["position"] = new JsonArray(position.X, position.Y, position.Z) })!);

    internal static JsonNode? Op(JsonObject request)
    {
        byte* result;
        fixed (byte* r = Engine.Utf8(request.ToJsonString())) result = Engine.A.WorldOp(r);
        if (result == null) throw new InvalidOperationException(Engine.Str(Engine.A.LastError()));
        return JsonNode.Parse(Engine.Str(result)!);
    }
}

public static unsafe class Noor
{
    public static void Log(string message) => Write(2, message);
    public static void Warn(string message) => Write(3, message);
    public static void Error(string message) => Write(4, message);

    private static void Write(int level, string message)
    {
        fixed (byte* m = Engine.Utf8(message)) Engine.A.Log(level, m);
    }

    /// <summary>Seconds of game time since play started (stops while paused, stretched by the time scale).</summary>
    public static double Time => Engine.A.Time();
    /// <summary>Seconds really passed since play started, paused or not (gameplay foundations, part 2).</summary>
    public static double RealTime => Engine.A.Clock(1);
    /// <summary>Pauses the game: its clock stops (physics, animation, game-time timers); only scripts marked
    /// "pause": "always" keep running.</summary>
    public static bool Paused { get => Engine.A.Clock(3) != 0; set => Engine.A.SetClock(3, value ? 1 : 0); }
    /// <summary>How fast game time runs: 1 normal, 0.25 slow motion (0..10).</summary>
    public static double TimeScale { get => Engine.A.Clock(2); set => Engine.A.SetClock(2, value); }

    /// <summary>Changes the level (gameplay foundations, part 8): over `fade` seconds to black, a frame of the `loading`
    /// UI page, the swap, and back. Entities with a keep component stay (their scripts too); kept entities tagged
    /// "player" arrive at the entity called `spawn`. Throws InvalidOperationException if there's no such scene or a
    /// change is already under way.</summary>
    public static void ChangeScene(string path, double fade = 0, string? loading = null, string? spawn = null) =>
        LevelsOp(new JsonObject { ["op"] = "change", ["path"] = path, ["fade"] = fade, ["loading"] = loading, ["spawn"] = spawn });

    /// <summary>Adds another scene into this level as a room (part 8b): its entities under a new entity at `position`,
    /// turned by `euler` (local to `parent` if given). Returns the room's entity: destroy it to take the room away.
    /// Throws InvalidOperationException if there's no such scene.</summary>
    public static Entity AddScene(string path, Vector3? position = null, Vector3? euler = null, Entity? parent = null)
    {
        var p = position ?? Vector3.Zero;
        var e = euler ?? Vector3.Zero;
        var request = new JsonObject { ["op"] = "add", ["path"] = path, ["position"] = new JsonArray(p.X, p.Y, p.Z),
                                       ["euler"] = new JsonArray(e.X, e.Y, e.Z) };
        if (parent is not null) request["parent"] = parent.IdText;
        return Entity.FromIdText(LevelsOp(request)!["entity"]!.GetValue<string>());
    }

    /// <summary>The level being played ("Scenes/Cave.noorscene").</summary>
    public static string Scene => LevelsOp(new JsonObject { ["op"] = "current" })!["path"]!.GetValue<string>();

    /// <summary>A change of level is under way (fading out, loading).</summary>
    public static bool ChangingScene => LevelsOp(new JsonObject { ["op"] = "current" })!["changing"]!.GetValue<bool>();

    private static JsonNode? LevelsOp(JsonObject request)
    {
        byte* result;
        fixed (byte* r = Engine.Utf8(request.ToJsonString())) result = Engine.A.LevelsOp(r);
        if (result == null) throw new InvalidOperationException(Engine.Str(Engine.A.LastError()));
        return JsonNode.Parse(Engine.Str(result)!);
    }

    public static Entity? Find(string name)
    {
        RtEntity e;
        fixed (byte* n = Engine.Utf8(name)) return Engine.A.Find(n, &e) != 0 ? new Entity(e) : null;
    }

    /// <summary>A new instance of a prefab (its asset id, or a path like "Assets/Bullet.noorprefab") at `position`,
    /// turned by `euler` (degrees), under `parent` if given; null if there's no such prefab. It starts next frame.</summary>
    public static Entity? Spawn(string prefab, Vector3 position, Vector3? euler = null, Entity? parent = null)
    {
        RtEntity e;
        var p = parent?.Id ?? default;
        fixed (byte* s = Engine.Utf8(prefab))
            return Engine.A.Spawn(s, new RtVec3(position), new RtVec3(euler ?? Vector3.Zero), parent is not null ? &p : null, &e) != 0 ? new Entity(e) : null;
    }

    /// <summary>Sends a game-wide message (gameplay foundations, part 3): returns how many listeners heard it.</summary>
    public static int Emit(string name, JsonNode? data = null)
    {
        fixed (byte* n = Engine.Utf8(name))
        fixed (byte* d = Engine.Utf8(data?.ToJsonString() ?? "null"))
            return Engine.A.Emit(null, n, d);
    }

    /// <summary>Every entity with the tag (a group), in scene order.</summary>
    public static Entity[] FindAll(string tag)
    {
        var found = new RtEntity[64];
        int count;
        fixed (byte* t = Engine.Utf8(tag))
        fixed (RtEntity* o = found)
            count = Engine.A.FindAll(t, o, found.Length);
        if (count > found.Length)
        {
            found = new RtEntity[count];
            fixed (byte* t = Engine.Utf8(tag))
            fixed (RtEntity* o = found)
                count = Engine.A.FindAll(t, o, found.Length);
        }
        var result = new Entity[Math.Min(count, found.Length)];
        for (var i = 0; i < result.Length; i++) result[i] = new Entity(found[i]);
        return result;
    }

    /// <summary>
    /// Plays a sound once (an asset id or a path like "Assets/Audio/step.wav"), at a world position
    /// (3D) or everywhere (no position). Bus: master, music, sfx, ui, voice.
    /// </summary>
    public static bool PlaySound(string clip, Vector3? position = null, float volume = 1, string bus = "sfx")
    {
        var at = position.HasValue ? new RtVec3(position.Value) : default;
        fixed (byte* c = Engine.Utf8(clip))
        fixed (byte* b = Engine.Utf8(bus))
            return Engine.A.PlayOneShot(c, position.HasValue ? &at : null, volume, b) != 0;
    }

    /// <summary>Volume of a bus (master, music, sfx, ui, voice), 0..1 (more is louder).</summary>
    public static void SetVolume(string bus, float volume)
    {
        fixed (byte* b = Engine.Utf8(bus)) Engine.A.SetBusVolume(b, volume);
    }

    /// <summary>The first physics body along the ray, or null.</summary>
    public static RaycastHit? Raycast(Vector3 origin, Vector3 direction, float maxDistance = 1000, Entity? ignore = null)
    {
        RtHit hit;
        var ignored = ignore?.Id ?? default;
        Engine.A.Raycast(new RtVec3(origin), new RtVec3(direction), maxDistance, ignore is not null ? &ignored : null, &hit);
        return hit.Hit != 0 ? new RaycastHit(new Entity(hit.Entity), hit.Point.ToVector(), hit.Normal.ToVector(), hit.Distance) : null;
    }

    /// <summary>A shape (collider JSON, e.g. {"shape":"circle","radius":0.3}) swept from `from` to `to`: the first hit, or null.</summary>
    public static RaycastHit? ShapeCast(string shapeJson, Vector3 from, Vector3 to, Entity? ignore = null)
    {
        RtHit hit;
        var ignored = ignore?.Id ?? default;
        fixed (byte* s = Engine.Utf8(shapeJson))
            Engine.A.ShapeCast(s, new RtVec3(from), new RtVec3(to), ignore is not null ? &ignored : null, &hit);
        return hit.Hit != 0 ? new RaycastHit(new Entity(hit.Entity), hit.Point.ToVector(), hit.Normal.ToVector(), hit.Distance) : null;
    }

    /// <summary>Every entity whose body overlaps the shape placed at `at`.</summary>
    public static Entity[] Overlap(string shapeJson, Vector3 at, Entity? ignore = null)
    {
        var ignored = ignore?.Id ?? default;
        var found = new RtEntity[64];
        int count;
        fixed (byte* s = Engine.Utf8(shapeJson))
        fixed (RtEntity* o = found)
            count = Engine.A.Overlap(s, new RtVec3(at), ignore is not null ? &ignored : null, o, found.Length);
        if (count > found.Length)
        {
            found = new RtEntity[count];
            fixed (byte* s = Engine.Utf8(shapeJson))
            fixed (RtEntity* o = found)
                count = Engine.A.Overlap(s, new RtVec3(at), ignore is not null ? &ignored : null, o, found.Length);
        }
        var result = new Entity[Math.Min(count, found.Length)];
        for (var i = 0; i < result.Length; i++) result[i] = new Entity(found[i]);
        return result;
    }
}

/// <summary>Water (Milestone 8D): the surface where gameplay meets it, waves included.</summary>
public static unsafe class Water
{
    /// <summary>The water surface's height (world y) at world (x, z) now, or null where there's no water.</summary>
    public static float? Height(float x, float z)
    {
        float h;
        return Engine.A.Water(x, z, &h, null) != 0 ? h : null;
    }

    /// <summary>The surface's normal at world (x, z) now (up, tilted by the waves), or null where there's no water.</summary>
    public static Vector3? Normal(float x, float z)
    {
        RtVec3 n;
        return Engine.A.Water(x, z, null, &n) != 0 ? n.ToVector() : null;
    }

    /// <summary>The water's own velocity at world (x, z) now (m/s: a river's current; still water: zero), or null where there's no water.</summary>
    public static Vector3? Flow(float x, float z)
    {
        RtVec3 f;
        return Engine.A.WaterFlow(x, z, &f) != 0 ? f.ToVector() : null;
    }
}

/// <summary>
/// Input actions and axes (the project's Settings/input.json, with the player's own changes over it), mouse capture,
/// gamepads and rebinding. `player` is 1 to 4: 1 is the keyboard, mouse and first pad; 2 to 4 the other pads.
/// </summary>
public static unsafe class Input
{
    public static bool Down(string action, int player = 1) => Query(0, action, player);
    public static bool Pressed(string action, int player = 1) => Query(1, action, player);
    public static bool Released(string action, int player = 1) => Query(2, action, player);

    private static bool Query(int q, string action, int player)
    {
        fixed (byte* a = Engine.Utf8(action)) return (player == 1 ? Engine.A.Input(q, a) : Engine.A.InputPlayer(q, a, player)) != 0;
    }

    /// <summary>-1..1: keys whole steps, sticks smooth past their dead zone; mouse movement for look_x / look_y.</summary>
    public static float Axis(string name, int player = 1)
    {
        fixed (byte* n = Engine.Utf8(name)) return player == 1 ? Engine.A.Axis(n) : Engine.A.AxisPlayer(n, player);
    }

    /// <summary>The four players' pads: (player, name, connected).</summary>
    public static (int Player, string Name, bool Connected)[] Pads() =>
        (Op(new JsonObject { ["op"] = "pads" }) as JsonArray ?? [])
            .Select(p => (p!["player"]!.GetValue<int>(), p["name"]!.GetValue<string>(), p["connected"]!.GetValue<bool>())).ToArray();

    /// <summary>What an action (or an axis side: "move_x+", "move_x-") is bound to: "Space", "Pad.South"...</summary>
    public static string[] Bindings(string name) => Names(Op(new JsonObject { ["op"] = "bindings", ["name"] = name }));

    /// <summary>Replaces `old` with `newBinding` (no old: adds it; no new: removes old). A control taken from another
    /// action moves here. Returns the bindings now.</summary>
    public static string[] Rebind(string name, string? old, string? newBinding) =>
        Names(Op(new JsonObject { ["op"] = "rebind", ["name"] = name, ["old"] = old, ["new"] = newBinding }));

    /// <summary>The game's own bindings back, for one name or (null) all.</summary>
    public static void ResetBindings(string? name = null) => Op(new JsonObject { ["op"] = "reset", ["name"] = name });

    /// <summary>The player's changes kept: read again at the next start.</summary>
    public static void SaveBindings() => Op(new JsonObject { ["op"] = "save" });

    /// <summary>What was pressed this frame ("J", "Pad.North"...), or null: a settings menu's "press a key".</summary>
    public static string? LastPressed(int player = 1) => (string?)Op(new JsonObject { ["op"] = "last_pressed", ["player"] = player });

    private static string[] Names(JsonNode? list) => (list as JsonArray ?? []).Select(n => n!.GetValue<string>()).ToArray();

    private static JsonNode? Op(JsonObject request)
    {
        byte* result;
        fixed (byte* r = Engine.Utf8(request.ToJsonString())) result = Engine.A.InputOp(r);
        if (result == null) throw new InvalidOperationException(Engine.Str(Engine.A.LastError()));
        return JsonNode.Parse(Engine.Str(result)!);
    }

    /// <summary>Ask to capture the mouse for looking (works once the player clicked into the game view; Esc releases it).</summary>
    public static void CaptureMouse(bool capture = true) => Engine.A.CaptureMouse(capture ? 1 : 0);
    public static bool MouseCaptured => Engine.A.MouseCaptured() != 0;
}

/// <summary>
/// Paths on the level's navmesh (gameplay foundations, part 9): an entity with a navmesh component makes one. A level
/// without one: InvalidOperationException.
/// </summary>
public static unsafe class Nav
{
    /// <summary>A path: its points from the start (moved onto the navmesh) to the goal, and whether it reaches it
    /// (false: the goal can't be reached; the points end as near as they get).</summary>
    public sealed record Route(Vector3[] Points, bool Complete);

    /// <summary>The way from `from` to `to`, or null if either end is nowhere near the navmesh (within `reach` metres).</summary>
    public static Route? Path(Vector3 from, Vector3 to, float reach = 2)
    {
        var r = Op(new JsonObject { ["op"] = "path", ["from"] = Vec(from), ["to"] = Vec(to), ["reach"] = reach });
        if (r == null) return null;
        var points = (r["points"] as JsonArray ?? []).Select(p => new Vector3(p![0]!.GetValue<float>(), p[1]!.GetValue<float>(), p[2]!.GetValue<float>())).ToArray();
        return new Route(points, r["complete"]!.GetValue<bool>());
    }

    /// <summary>The nearest point on the navmesh, or null if there's none within `reach`.</summary>
    public static Vector3? Closest(Vector3 point, float reach = 2)
    {
        var r = Op(new JsonObject { ["op"] = "closest", ["point"] = Vec(point), ["reach"] = reach }) as JsonArray;
        return r == null ? null : new Vector3(r[0]!.GetValue<float>(), r[1]!.GetValue<float>(), r[2]!.GetValue<float>());
    }

    /// <summary>The level's navmesh: its tiles and polygons, and whether it was read cooked (false: baked as the level
    /// started, taking BakedMs).</summary>
    public static (int Tiles, int Polygons, double BakedMs, bool Cooked) Info()
    {
        var r = Op(new JsonObject { ["op"] = "info" })!;
        return (r["tiles"]!.GetValue<int>(), r["polygons"]!.GetValue<int>(), r["baked_ms"]!.GetValue<double>(), r["cooked"]!.GetValue<bool>());
    }

    /// <summary>Agents (part 9b): `agent` (with a nav_agent component) walks to `destination` by itself. False if it's
    /// nowhere near the navmesh. Its entity sends "arrived", "unreachable", "blocked" and "nav_link" (On(agent, ...)).</summary>
    public static bool Move(Entity agent, Vector3 destination) =>
        Op(new JsonObject { ["op"] = "move", ["entity"] = agent.IdText, ["to"] = Vec(destination) })!.GetValue<bool>();

    /// <summary>Stops where it is.</summary>
    public static void Stop(Entity agent) => Op(new JsonObject { ["op"] = "stop", ["entity"] = agent.IdText });

    /// <summary>What the agent is doing: "idle", "moving", "arrived", "unreachable" or "blocked", its velocity, and the
    /// link it's on (or null).</summary>
    public static (string State, Vector3 Velocity, int? Link) Agent(Entity agent)
    {
        var r = Op(new JsonObject { ["op"] = "agent", ["entity"] = agent.IdText })!;
        var v = r["velocity"]!;
        return (r["state"]!.GetValue<string>(), new Vector3(v[0]!.GetValue<float>(), v[1]!.GetValue<float>(), v[2]!.GetValue<float>()),
                r["link"]?.GetValue<int>());
    }

    /// <summary>A path across a tilemap's cells (part 9c): the cells' centres in the world, the cells, what walking it
    /// costs, and whether it reaches the goal (false: it ends at the cell nearest the goal).</summary>
    public sealed record GridRoute(Vector3[] Points, (int X, int Y)[] Cells, float Cost, bool Complete);

    /// <summary>The cheapest way across a tilemap (`maps`: the ground, then any layers over it), from world point `from`
    /// to `to`, by the tilesets' "solid", "blocked" and "costs". No navmesh needed. Null if `from` can't be walked on.
    /// `diagonal`: square and isometric maps step diagonally too (never cutting a blocked corner).</summary>
    public static GridRoute? GridPath(Entity[] maps, Vector3 from, Vector3 to, bool diagonal = true) =>
        Grid(maps, "from", Vec(from), "to", Vec(to), diagonal);

    /// <summary>The same, from cell to cell.</summary>
    public static GridRoute? GridPath(Entity[] maps, (int X, int Y) from, (int X, int Y) to, bool diagonal = true) =>
        Grid(maps, "from_cell", new JsonArray(from.X, from.Y), "to_cell", new JsonArray(to.X, to.Y), diagonal);

    /// <summary>One map: <see cref="GridPath(Entity[], Vector3, Vector3, bool)"/>.</summary>
    public static GridRoute? GridPath(Entity map, Vector3 from, Vector3 to, bool diagonal = true) => GridPath([map], from, to, diagonal);

    /// <summary>One map, cell to cell.</summary>
    public static GridRoute? GridPath(Entity map, (int X, int Y) from, (int X, int Y) to, bool diagonal = true) => GridPath([map], from, to, diagonal);

    private static GridRoute? Grid(Entity[] maps, string fromKey, JsonArray from, string toKey, JsonArray to, bool diagonal)
    {
        var ids = new JsonArray();
        foreach (var m in maps) ids.Add(m.IdText);
        var r = Op(new JsonObject { ["op"] = "grid_path", ["map"] = ids, [fromKey] = from, [toKey] = to, ["diagonal"] = diagonal });
        if (r == null) return null;
        var points = (r["points"] as JsonArray ?? []).Select(p => new Vector3(p![0]!.GetValue<float>(), p[1]!.GetValue<float>(), p[2]!.GetValue<float>())).ToArray();
        var cells = (r["cells"] as JsonArray ?? []).Select(c => (c![0]!.GetValue<int>(), c[1]!.GetValue<int>())).ToArray();
        return new GridRoute(points, cells, r["cost"]!.GetValue<float>(), r["complete"]!.GetValue<bool>());
    }

    private static JsonArray Vec(Vector3 v) => new(v.X, v.Y, v.Z);

    private static JsonNode? Op(JsonObject request)
    {
        byte* result;
        fixed (byte* r = Engine.Utf8(request.ToJsonString())) result = Engine.A.NavOp(r);
        if (result == null) throw new InvalidOperationException(Engine.Str(Engine.A.LastError()));
        return JsonNode.Parse(Engine.Str(result)!);
    }
}

/// <summary>
/// Saved games and the player's settings (gameplay foundations, part 7a). A save is one file per slot in the player's
/// folder (%APPDATA%\NoorEngine\&lt;game&gt;\saves; the editor's Play: the project's .noor/user), written so that a crash
/// or a power cut never leaves half of one, with the save before it kept as a backup. Settings live apart from saves.
/// Problems (a slot name that isn't allowed, a disk that refuses, a broken save with no backup) throw
/// InvalidOperationException with the reason.
/// </summary>
public static unsafe class Saves
{
    /// <summary>A save's details: when (ISO 8601, UTC), the game's data version, and whether the save itself was
    /// broken so the one before it was read. After a load: whether its level comes back (Restored), why not
    /// (LevelProblem), and the level the game is going to when the save was made in another one (Scene; part 8).</summary>
    public sealed record Info(string Slot, string Game, int Version, string Saved, bool FromBackup, bool Restored = false,
                              string? LevelProblem = null, string? Scene = null);

    /// <summary>A loaded save: its data (As&lt;T&gt;() reads it into your own class) and its details.</summary>
    public sealed record Game(JsonNode? Data, Info Info)
    {
        public T? As<T>() => Data == null ? default : System.Text.Json.JsonSerializer.Deserialize<T>(Data);
    }

    /// <summary>Saves `data` (a JsonNode, or any object: its public properties) to `slot`. `version`: your game's data
    /// version, read back as Info.Version so a newer game can upgrade an older save's data.</summary>
    public static void Save(string slot, object? data, int version = 1) =>
        Op(new JsonObject { ["op"] = "save", ["slot"] = slot, ["data"] = ToNode(data), ["version"] = version });

    /// <summary>The save in `slot`, or null if there is none. The level's persisted entities (the persist component)
    /// come back at the start of the next frame, unless `restore` is false (a save menu only showing what's in a slot);
    /// Info.Restored says whether they will.</summary>
    public static Game? Load(string slot, bool restore = true)
    {
        var r = Op(new JsonObject { ["op"] = "load", ["slot"] = slot, ["restore"] = restore });
        return r == null ? null : new Game(r["data"]?.DeepClone(), ToInfo(r["info"]!));
    }

    /// <summary>Every save, newest first.</summary>
    public static Info[] List() => (Op(new JsonObject { ["op"] = "list" }) as JsonArray ?? []).Select(i => ToInfo(i!)).ToArray();

    /// <summary>Deletes the save in `slot` and its backup: true if there was one.</summary>
    public static bool Delete(string slot) => Op(new JsonObject { ["op"] = "delete", ["slot"] = slot })!.GetValue<bool>();

    /// <summary>The player's settings (empty at first).</summary>
    public static JsonObject Settings() => Op(new JsonObject { ["op"] = "settings" }) as JsonObject ?? new JsonObject();

    /// <summary>Keeps the player's settings (volume, screen, language...), apart from saved games.</summary>
    public static void SaveSettings(JsonObject settings) =>
        Op(new JsonObject { ["op"] = "save_settings", ["settings"] = settings.DeepClone() });

    private static JsonNode? ToNode(object? data) => data switch
    {
        null => null,
        JsonNode n => n.DeepClone(),
        _ => System.Text.Json.JsonSerializer.SerializeToNode(data, data.GetType()),
    };

    private static Info ToInfo(JsonNode i) => new(i["slot"]!.GetValue<string>(), i["game"]!.GetValue<string>(),
                                                  i["version"]!.GetValue<int>(), i["saved"]!.GetValue<string>(),
                                                  i["from_backup"]!.GetValue<bool>(), i["restored"]?.GetValue<bool>() ?? false,
                                                  i["level_problem"]?.GetValue<string>(), i["scene"]?.GetValue<string>());

    private static JsonNode? Op(JsonObject request)
    {
        byte* result;
        fixed (byte* r = Engine.Utf8(request.ToJsonString())) result = Engine.A.SavesOp(r);
        if (result == null) throw new InvalidOperationException(Engine.Str(Engine.A.LastError()));
        return JsonNode.Parse(Engine.Str(result)!);
    }
}

/// <summary>
/// The HUD: text and rectangles drawn over the game this frame (call every frame you want them
/// shown). Positions and sizes in UI units: the screen is 720 tall, as wide as its shape gives.
/// Anchor: top_left, top, top_right, left, center, right, bottom_left, bottom, bottom_right; it is
/// both where the position is measured from and the point of the element placed there.
/// Colors: "#RRGGBB" or "#RRGGBBAA".
/// </summary>
public static unsafe partial class Ui
{
    public static void Text(string text, float x, float y, float size = 24, string color = "#FFFFFF", string anchor = "top_left")
    {
        fixed (byte* t = Engine.Utf8(text))
        fixed (byte* c = Engine.Utf8(color))
        fixed (byte* a = Engine.Utf8(anchor))
            if (Engine.A.UiText(t, x, y, size, c, a) == 0) throw Bad(color, anchor);
    }

    public static void Rect(float x, float y, float width, float height, string color = "#FFFFFF", string anchor = "top_left")
    {
        fixed (byte* c = Engine.Utf8(color))
        fixed (byte* a = Engine.Utf8(anchor))
            if (Engine.A.UiRect(x, y, width, height, c, a) == 0) throw Bad(color, anchor);
    }

    private static ArgumentException Bad(string color, string anchor) =>
        new($"Ui: color \"{color}\" or anchor \"{anchor}\" not understood (colors: \"#RRGGBB\" or \"#RRGGBBAA\"; anchors: top_left … bottom_right)");
}
