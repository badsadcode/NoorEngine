using System.Collections.Concurrent;
using System.Globalization;
using System.Xml.Linq;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Layout;
using Avalonia.Media;

namespace NoorEditor.Shell;

/// <summary>
/// Sparky's icons (art/icons, docs/ui/ICON_SPEC.md), drawn from their SVGs as vector shapes, so they're sharp at any size
/// and in the theme's colours: the line parts (stroke="currentColor") take the text colour, the one accent shape keeps
/// its own. The SVGs are flat (paths, circles and rects, no transforms), which is what lets this stay small.
/// An unknown id gives nothing (null): callers keep their text, so a missing icon never hides a button.
/// </summary>
public static class Icons
{
    private sealed record Part(Geometry Geometry, string? Fill, string? Stroke, double StrokeWidth, PenLineCap Cap, PenLineJoin Join, double[]? Dashes);

    private static readonly ConcurrentDictionary<string, Part[]?> Parsed = new();

    /// <summary>The editor's own icon for a window's title bar and the taskbar (Sparky's app-editor), or null.</summary>
    public static WindowIcon? Window()
    {
        using var stream = typeof(Icons).Assembly.GetManifestResourceStream("NoorEditor.AppIcon.ico");
        return stream == null ? null : new WindowIcon(stream);
    }

    /// <summary>Whether there's an icon with this id.</summary>
    public static bool Has(string id) => Load(id) != null;

    /// <summary>The icon as an image control `size` pixels square, or null. `lines`: the line colour (the theme's text
    /// colour by default). Images with class "icon" dim when their control is disabled (NoorTheme).</summary>
    public static Image? Image(string id, double size = 16, IBrush? lines = null)
    {
        var drawing = Drawing(id, lines);
        if (drawing == null) return null;
        return new Image
        {
            Source = new DrawingImage(drawing), Width = size, Height = size, Classes = { "icon" },
            VerticalAlignment = VerticalAlignment.Center,
        };
    }

    /// <summary>The icon for a menu item's Icon, or null.</summary>
    public static Image? Menu(string id) => Image(id, 16);

    /// <summary>A button's content: the icon (and the label beside it, if given), or just the label if there's no icon.</summary>
    public static object Content(string id, string? label = null, double size = 16)
    {
        var image = Image(id, size);
        if (image == null) return label ?? id;
        if (string.IsNullOrEmpty(label)) return image;
        return new StackPanel
        {
            Orientation = Orientation.Horizontal, Spacing = 6,
            Children = { image, new TextBlock { Text = label, VerticalAlignment = VerticalAlignment.Center } },
        };
    }

    /// <summary>The icon alone, or `fallback` (the text the button had) if there's no such icon.</summary>
    public static object Or(string id, string fallback, double size = 16) => (object?)Image(id, size) ?? fallback;

    /// <summary>The drawing itself (for places that draw rather than place a control).</summary>
    public static DrawingGroup? Drawing(string id, IBrush? lines = null)
    {
        var parts = Load(id);
        if (parts == null) return null;
        lines ??= NoorTheme.Brush(NoorTheme.Text);
        var group = new DrawingGroup();
        // The 24 x 24 frame, so every icon keeps its padding (an icon's own bounds would make small ones grow).
        group.Children.Add(new GeometryDrawing { Geometry = new RectangleGeometry(new Rect(0, 0, 24, 24)), Brush = Brushes.Transparent });
        foreach (var p in parts)
        {
            var drawing = new GeometryDrawing { Geometry = p.Geometry, Brush = Paint(p.Fill, lines) };
            if (Paint(p.Stroke, lines) is { } stroke)
                drawing.Pen = new Pen(stroke, p.StrokeWidth, p.Dashes is { Length: > 0 } d ? new DashStyle(d, 0) : null, p.Cap, p.Join);
            group.Children.Add(drawing);
        }
        return group;
    }

    private static IBrush? Paint(string? value, IBrush lines) => value switch
    {
        null or "" or "none" => null,
        "currentColor" => lines,
        _ => Color.TryParse(value, out var c) ? new SolidColorBrush(c) : null,
    };

    private static Part[]? Load(string id) => Parsed.GetOrAdd(id, key =>
    {
        using var stream = typeof(Icons).Assembly.GetManifestResourceStream($"NoorEditor.Icons.{key}.svg");
        if (stream == null) return null;
        try
        {
            var svg = XDocument.Load(stream).Root!;
            var parts = new List<Part>();
            foreach (var e in svg.Elements())
            {
                Geometry? g = e.Name.LocalName switch
                {
                    "path" => Geometry.Parse(Attr(e, "d") ?? ""),
                    "circle" => new EllipseGeometry(new Rect(Num(e, "cx") - Num(e, "r"), Num(e, "cy") - Num(e, "r"), 2 * Num(e, "r"), 2 * Num(e, "r"))),
                    "rect" => new RectangleGeometry(new Rect(Num(e, "x"), Num(e, "y"), Num(e, "width"), Num(e, "height")), Num(e, "rx"), Num(e, "ry", Num(e, "rx"))),
                    _ => null,
                };
                if (g == null) continue;
                var dashes = Attr(e, "stroke-dasharray")?.Split([' ', ','], StringSplitOptions.RemoveEmptyEntries)
                    .Select(s => double.Parse(s, CultureInfo.InvariantCulture) / Math.Max(0.01, Num(e, "stroke-width", 1))).ToArray();
                parts.Add(new Part(g, Attr(e, "fill") ?? "#000000", Attr(e, "stroke"), Num(e, "stroke-width", 1),
                                   Attr(e, "stroke-linecap") switch { "round" => PenLineCap.Round, "square" => PenLineCap.Square, _ => PenLineCap.Flat },
                                   Attr(e, "stroke-linejoin") switch { "round" => PenLineJoin.Round, "bevel" => PenLineJoin.Bevel, _ => PenLineJoin.Miter },
                                   dashes));
            }
            return parts.ToArray();
        }
        catch (Exception ex) when (ex is System.Xml.XmlException or FormatException)
        {
            Interop.EngineLog.Warn("Editor", $"Icon {key}: {ex.Message}");
            return null;
        }
    });

    private static string? Attr(XElement e, string name) => e.Attribute(name)?.Value;

    private static double Num(XElement e, string name, double fallback = 0) =>
        double.TryParse(Attr(e, name), NumberStyles.Float, CultureInfo.InvariantCulture, out var v) ? v : fallback;
}

/// <summary>Which icon goes with what: components, entities, assets, Create menu templates and log lines.</summary>
public static class IconFor
{
    /// <summary>An Inspector card's icon (by component type; a script by its language).</summary>
    public static string Component(string type, System.Text.Json.Nodes.JsonNode? value = null) => type switch
    {
        "transform" => "comp-transform",
        "model" => "comp-model",
        "primitive" => "comp-primitive",
        "rigidbody" => "comp-rigidbody",
        "collider" => "comp-collider",
        "character" or "character_controller" => "comp-character",
        "script" => (value?["file"]?.GetValue<string>() ?? "").EndsWith(".cs", StringComparison.OrdinalIgnoreCase) ? "comp-script-csharp" : "comp-script-lua",
        "light" => "comp-light",
        "camera" => "comp-camera",
        "audio_source" => "comp-audio-source",
        "audio_listener" => "comp-audio-listener",
        "animator" or "animation_player" => "comp-animator",
        "sprite" => "comp-sprite",
        "emitter" => "comp-emitter",
        "ui_document" => "comp-ui-document",
        "marker" => "comp-marker",
        "persist" => "comp-persist",
        "navmesh" => "panel-navigation",
        "nav_agent" => "comp-nav-agent",
        "nav_link" => "create-spawn",
        "keep" => "comp-keep",
        "room" => "create-room",
        "tilemap" => "create-tilemap",
        "terrain" => "create-terrain",
        "water" => "create-water",
        "scatter" => "create-scatter",
        "weather" or "weather_zone" => "create-weather",
        "environment" => "panel-environment",
        "brush" or "csg_model" => "create-brush",
        "prefab" => "mark-prefab-link",
        _ => "create-empty",
    };

    /// <summary>A Scene tree row's icon: what the entity mostly is, by its components (the first that says much).</summary>
    public static string Entity(IEnumerable<string> components)
    {
        var set = components.ToHashSet();
        foreach (var type in new[] { "room", "prefab", "camera", "light", "terrain", "water", "scatter", "weather", "environment",
                                     "character", "brush", "csg_model", "tilemap", "sprite", "emitter", "model", "primitive",
                                     "audio_source", "ui_document", "marker", "script" })
            if (set.Contains(type)) return type == "script" ? "comp-script-lua" : Component(type);
        return "create-empty";
    }

    /// <summary>A Content Browser row's icon, by the file's kind.</summary>
    public static string Asset(string path)
    {
        var ext = System.IO.Path.GetExtension(path).ToLowerInvariant();
        return ext switch
        {
            ".noorscene" => "asset-scene",
            ".noorprefab" => "asset-prefab",
            ".glb" or ".gltf" or ".fbx" or ".obj" => "asset-model",
            ".png" or ".jpg" or ".jpeg" or ".tga" or ".bmp" or ".ktx2" => "asset-texture",
            ".noormat" => "asset-material",
            ".luau" or ".lua" => "asset-lua",
            ".cs" => "asset-csharp",
            ".wav" or ".ogg" or ".mp3" or ".flac" => "asset-audio",
            ".nooranim" => "asset-animation",
            ".noorsprite" => "asset-sprite",
            ".noortileset" => "asset-tileset",
            ".noorui" => "asset-ui",
            ".noorenv" or ".hdr" or ".exr" => "asset-environment",
            ".noorgraph" => "asset-graph",
            ".noorfx" => "asset-effect",
            ".noortimeline" => "asset-timeline",
            ".noorwater" => "asset-water",
            ".ttf" or ".otf" => "asset-font",
            _ => "asset-unknown",
        };
    }

    /// <summary>A Create menu entry's icon, by its template's name.</summary>
    public static string Template(string name) => name switch
    {
        "Empty" => "create-empty",
        "Box" or "Physics crate" => "create-box",
        "Sphere" or "Physics ball" => "create-sphere",
        "Capsule" => "create-capsule",
        "Floor" => "create-plane",
        "Camera (2D)" => "create-camera",
        "Point light" => "create-light-point",
        "Spot light" => "create-light-spot",
        _ when name == Model.EntityTemplates.SunTemplateName => "create-sun",
        _ when name == Model.EntityTemplates.TerrainTemplateName => "create-terrain",
        _ when name == Model.EntityTemplates.ScatterTemplateName => "create-scatter",
        _ when name == Model.EntityTemplates.WeatherZoneTemplateName => "create-weather",
        _ when name == Model.EntityTemplates.WaterTemplateName => "create-water",
        _ when name == Model.EntityTemplates.PlayerTemplateName => "create-player-first",
        _ when name == Model.EntityTemplates.ThirdPersonTemplateName => "create-player-third",
        _ => "create-empty",
    };

    /// <summary>A Console line's icon, by its level (2 info, 3 warning, 4+ error; below 2 nothing).</summary>
    public static string? Log(int level) => level switch { >= 4 => "status-error", 3 => "status-warning", 2 => "status-info", _ => null };
}
