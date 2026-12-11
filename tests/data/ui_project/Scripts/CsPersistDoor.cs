using System.Text.Json.Nodes;
using NoorEngine;

// The C# twin of PersistDoor.luau: OnSave hands the engine what to keep, OnLoad gets it back.
public class CsPersistDoor : NoorScript
{
    private int _opens;

    public void Open() => _opens++;
    public int Count() => _opens;

    public override object? OnSave() => new { opens = _opens };
    public override void OnLoad(JsonNode? state, int version) => _opens = state!["opens"]!.GetValue<int>();
}
