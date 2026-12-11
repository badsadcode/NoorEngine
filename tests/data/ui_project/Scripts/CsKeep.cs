using System.Linq;
using System.Numerics;
using NoorEngine;

// The C# twin of Keep.luau: the cleric's way to the spider in The Flooded Keep, gate shut and then open, and the
// isometric yard and hexagonal patch; the same line.
public class CsKeep : NoorScript
{
    private static readonly (int X, int Y) Gate = (12, 5);
    private const int DoorOpen = 81, Ladder = 89;
    private const float Speed = 6; // cells a second

    private Entity _cleric = null!;
    private Vector3[] _route = [];
    private int _leg;
    private float _t;
    private string _line = "";

    public override void OnStart()
    {
        var ground = Noor.Find("Ground")!;
        var props = Noor.Find("Props")!;
        _cleric = Noor.Find("Cleric")!;
        Entity[] maps = [ground, props];
        var spider = Noor.Find("Spider")!.Position;

        var shut = Nav.GridPath(maps, _cleric.Position, spider)!;
        var ladder = shut.Cells.Any(c => props.Tile(c.X, c.Y) == Ladder);
        var dry = shut.Cells.All(c =>
        {
            var t = ground.Tile(c.X, c.Y) ?? -1;
            return !(t >= 40 && t <= 79 && t != 57 && t != 59); // water and lava (not shallows or the bridge)
        });

        props.SetTile(Gate.X, Gate.Y, DoorOpen);
        var open = Nav.GridPath(maps, _cleric.Position, spider)!;

        static string B(bool b) => b ? "true" : "false";
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        _line = $"gate shut: complete {B(shut.Complete)}, {shut.Cells.Length - 1} steps, cost {shut.Cost.ToString("F2", inv)}, " +
                $"by a ladder {B(ladder)}, dry {B(dry)}; gate open: {open.Cells.Length - 1} steps, cost {open.Cost.ToString("F2", inv)}, " +
                $"through the gate {B(open.Cells.Contains(Gate))}";
        // The isometric yard and the hexagonal patch (off to the side): round their walls, from marker to marker.
        foreach (var name in new[] { "Yard", "Hexes" })
        {
            var goal = Noor.Find(name + "Goal")!.Position;
            var r = Nav.GridPath(Noor.Find(name)!, Noor.Find(name + "Start")!.Position, goal)!;
            var last = r.Points[^1];
            var on = System.Math.Abs(last.X - goal.X) < 0.01f && System.Math.Abs(last.Y - goal.Y) < 0.01f;
            _line += $"; {name.ToLowerInvariant()} cost {r.Cost.ToString("F2", inv)}, on the goal {B(on)}";
        }
        _route = open.Points;
    }

    public override void OnUpdate(float dt)
    {
        // Along the route, a cell at a time.
        _t += dt * Speed;
        while (_t >= 1 && _leg < _route.Length - 1)
        {
            _t -= 1;
            _leg++;
        }
        var there = _leg >= _route.Length - 1;
        var p = there ? _route[_leg] : Vector3.Lerp(_route[_leg], _route[_leg + 1], _t);
        _cleric.Position = new Vector3(p.X, p.Y, 0.1f);
        Ui.Text($"{_line}; there {(there ? "true" : "false")}", 20, 20);
    }
}
