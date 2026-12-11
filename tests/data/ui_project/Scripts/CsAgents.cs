using System.Collections.Generic;
using System.Linq;
using System.Numerics;
using NoorEngine;

// The C# twin of Agents.luau: three nav_agents, the same goals, the same line.
public class CsAgents : NoorScript
{
    private static readonly (string Name, Vector3 Goal)[] Goals =
    [
        ("Ann", new Vector3(-2, 0.9f, -6)),
        ("Ben", new Vector3(8, 0.9f, 6)),
        ("Cy", new Vector3(8, 0.9f, -6)),
    ];
    private readonly List<string> _arrived = [];
    private readonly List<string> _links = [];

    public override void OnStart()
    {
        foreach (var (name, goal) in Goals)
        {
            var agent = Noor.Find(name)!;
            On(agent, "arrived", (_, _) => _arrived.Add(name));
            On(agent, "nav_link", (d, _) => _links.Add(name + ":" + d!["kind"]!.GetValue<string>()));
            Nav.Move(agent, goal);
        }
    }

    public override void OnUpdate(float dt)
    {
        var atGoals = Goals.All(g =>
        {
            var p = Noor.Find(g.Name)!.Position;
            return System.Math.Abs(p.X - g.Goal.X) <= 0.3f && System.Math.Abs(p.Z - g.Goal.Z) <= 0.3f;
        });
        var arrived = _arrived.OrderBy(n => n, System.StringComparer.Ordinal);
        Ui.Text($"arrived {string.Join(" ", arrived)}; links {string.Join(" ", _links)}; at their goals {(atGoals ? "true" : "false")}", 20, 20);
    }
}
