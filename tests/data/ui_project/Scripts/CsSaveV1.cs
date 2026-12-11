using System.Text.Json.Nodes;
using NoorEngine;

// The C# twin of SaveV1.luau: the game's first version saves the journey (data version 1: "gold") and the volume.
public class CsSaveV1 : NoorScript
{
    private string _text = "?";

    public override void OnStart()
    {
        Saves.Save("journey", new JsonObject
        {
            ["gold"] = 12,
            ["name"] = "Alden",
            ["pos"] = new JsonArray(1.5, 2.25, -0.125),
            ["third"] = 1.0 / 3.0,
        }, version: 1);
        var settings = Saves.Settings();
        settings["volume"] = 0.7;
        Saves.SaveSettings(settings);
        _text = "saved v1";
    }

    public override void OnUpdate(float dt) => Ui.Text(_text, 20, 20);
}
