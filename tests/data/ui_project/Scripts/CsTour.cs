using System;
using System.Collections.Generic;
using System.Text.Json.Nodes;
using NoorEngine;

// The C# twin of Tour.luau: the same walk through the levels, the same line at the end.
public class CsTour : NoorScript
{
    private static readonly (string Path, double Fade, string? Loading)[] Steps =
    [
        ("Scenes/Level1.noorscene", 0, null),
        ("Scenes/Level2.noorscene", 0.1, "UI/loading.noorui"),
        ("Scenes/Level3.noorscene", 0, null),
        ("Scenes/Level1.noorscene", 0, null),
        ("Scenes/Level2.noorscene", 0, null),
    ];

    private readonly List<string> _visited = [];
    private int _coins, _players = 1, _step, _wait = 3;
    private bool? _remembered, _page, _levelRoom, _rooms;
    private string? _shop;
    private bool _saved;
    private string? _loaded, _text;

    private static string Short(string path)
    {
        var name = path[(path.LastIndexOf('/') + 1)..];
        return name.EndsWith(".noorscene") ? name[..^".noorscene".Length] : name;
    }

    private static string B(bool? b) => b == true ? "true" : b == false ? "false" : "nil";

    public override void OnStart()
    {
        _visited.Add(Short(Noor.Scene));
        On("scene_changed", (data, _) => Arrived(data!));
    }

    private void Arrived(JsonNode d)
    {
        var here = Short(d["path"]!.GetValue<string>());
        _visited.Add(here);
        _players = Math.Max(_players, Noor.FindAll("player").Length);
        if (here == "Level1" && _coins == 0)
        {
            Noor.Find("Coin")!.Destroy();
            _coins = 1;
            _levelRoom = Noor.Find("Counter") != null;
        }
        else if (here == "Level1") _remembered = Noor.Find("Coin") == null;
        else if (here == "Level2" && _page == null) _page = Ui.Find("UI/level.noorui") != null;
        else if (here == "Level3" && !_saved)
        {
            var shop = Noor.AddScene("Scenes/Shop.noorscene", new System.Numerics.Vector3(0, 0, -4));
            Noor.Find("Gem")!.Destroy();
            _shop = shop.Name;
            Saves.Save("tour", new JsonObject { ["coins"] = _coins });
            _saved = true;
        }
        else if (here == "Level3") _rooms = _levelRoom == true && Noor.Find(_shop!) != null && Noor.Find("Gem") == null;
        _wait = 3;
    }

    private void Next()
    {
        _step++;
        if (_step <= Steps.Length)
        {
            var (path, fade, loading) = Steps[_step - 1];
            Noor.ChangeScene(path, fade, loading, spawn: "Entry");
        }
        else if (_loaded == null)
        {
            var game = Saves.Load("tour")!;
            _coins = game.Data!["coins"]!.GetValue<int>();
            _loaded = game.Info.Scene ?? "here";
        }
        else
        {
            _text = $"{string.Join(">", _visited)}; coins {_coins}; level 1 remembered {B(_remembered)}; level page {B(_page)}; " +
                    $"players {_players}; loaded into {Short(_loaded)}; rooms {B(_rooms)}";
        }
    }

    public override void OnUpdate(float dt)
    {
        if (_wait > 0 && --_wait == 0) Next();
        Ui.Text(_text ?? "touring", 20, 20);
    }
}
