using System.Numerics;
using NoorEngine;

// The C# twin of NavWalk.luau: the way round the wall from the level's navmesh, followed.
public class CsNavWalk : NoorScript
{
    private const float Speed = 8;
    private readonly Vector3 _goal = new(5, 0, 0);
    private Vector3[] _points = [];
    private bool _complete, _around, _cooked;
    private int _next = 1;

    public override void OnStart()
    {
        var route = Nav.Path(Entity.Position, _goal);
        _points = route?.Points ?? [];
        _complete = route?.Complete == true;
        foreach (var p in _points) _around |= p.Z > 6;
        _cooked = Nav.Info().Cooked;
    }

    private static string B(bool b) => b ? "true" : "false";

    public override void OnUpdate(float dt)
    {
        if (_next < _points.Length)
        {
            var target = _points[_next];
            var to = target - Entity.Position;
            var distance = to.Length();
            var step = Speed * dt;
            if (distance <= step)
            {
                Entity.Position = target;
                _next++;
            }
            else
            {
                Entity.Position += to * (step / distance);
            }
        }
        var arrived = _next >= _points.Length && (Entity.Position - _goal).Length() < 0.3f;
        Ui.Text($"complete {B(_complete)}, corners {_points.Length - 2}, round the wall {B(_around)}, arrived {B(arrived)}, cooked {B(_cooked)}", 20, 20);
    }
}
