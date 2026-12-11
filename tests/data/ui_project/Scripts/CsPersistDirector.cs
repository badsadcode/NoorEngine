using NoorEngine;

// The C# twin of PersistDirector.luau (the same story, the same lines).
public class CsPersistDirector : NoorScript
{
    private int _n;
    private string _mode = "fresh";
    private int _stop = 50;
    private bool _restored;
    private string _text = "?";

    private static string Describe()
    {
        static string Here(string name) => Noor.Find(name) != null ? "here" : "gone";
        var opens = Noor.Find("Door")!.Call("Count")!.GetValue<int>();
        return $"coin A {Here("Coin A")}, coin B {Here("Coin B")}, door opened {opens}";
    }

    public override void OnStart()
    {
        var game = Saves.Load("level");
        if (game != null)
        {
            _mode = "loaded";
            _stop = 22;
            _restored = game.Info.Restored;
        }
    }

    public override void OnUpdate(float dt)
    {
        _n++;
        if (_mode == "fresh")
        {
            if (_n == 10) Noor.Find("Coin A")!.Destroy();
            if (_n == 12) for (var i = 0; i < 3; i++) Noor.Find("Door")!.Call("Open");
            if (_n == 30)
            {
                _text = "saved: " + Describe();
                Saves.Save("level", new { note = "hello" });
            }
            if (_n == 35)
            {
                Noor.Find("Coin B")!.Destroy();
                Noor.Find("Door")!.Call("Open");
            }
        }
        else if (_n == 2)
        {
            _text = $"loaded ({(_restored ? "true" : "false")}): {Describe()}";
        }
        if (_n == _stop) Noor.Paused = true;
        Ui.Text(_text, 20, 20);
    }
}
