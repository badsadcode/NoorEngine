using System;
using System.Text.Json.Nodes;
using NoorEngine;

// The C# twin of SaveV2.luau: the next version ("coins") loads the journey whichever version (or language) saved it,
// upgrades version 1's data and saves it as version 2.
public class CsSaveV2 : NoorScript
{
    private string _text = "?";

    // A save read into a class of your own (Saves.Game.As<T>).
    public sealed class Journey
    {
        public double third { get; set; }
        public double[] pos { get; set; } = [];
    }

    public override void OnStart()
    {
        var missing = Saves.Load("never saved");
        var badSlot = false;
        try { Saves.Save("con", null); }
        catch (InvalidOperationException) { badSlot = true; }
        var game = Saves.Load("journey");
        if (game == null)
        {
            _text = "no save";
            return;
        }
        var data = game.Data!.AsObject();
        var from = game.Info.Version;
        if (from < 2)
        {
            data["coins"] = data["gold"]!.DeepClone(); // version 2 renamed gold to coins
            data.Remove("gold");
        }
        var journey = game.As<Journey>()!;
        var exact = journey.third == 1.0 / 3.0 && journey.pos[2] == -0.125;
        var volume = Saves.Settings()["volume"]?.GetValue<double>() == 0.7;
        _text = $"loaded v{from}: coins {data["coins"]!.GetValue<int>()}, exact {B(exact)}, volume {B(volume)}, " +
                $"missing {B(missing == null)}, bad slot {B(badSlot)}, saves {Saves.List().Length}";
        Saves.Save("journey", data, version: 2);
    }

    private static string B(bool b) => b ? "true" : "false";

    public override void OnUpdate(float dt) => Ui.Text(_text, 20, 20);
}
