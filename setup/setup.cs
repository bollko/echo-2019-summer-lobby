// The installer window. The mod itself (install.py, a small Python and the data) is a zip behind this program's own code;
// it is unpacked to a temporary folder, does the work, and is deleted again.
//   <game folder> install|remove            starts at once (after the restart as administrator)
//   --silent install|remove <game folder>   no window, for tests       --press install|remove <game folder>   presses the real button, window out of sight
//   --picture <file.png> <game folder> [done]   draws the window to a file
using System; using System.Collections.Generic; using System.Diagnostics; using System.IO; using System.IO.Compression; using System.Reflection;
using System.Security.Principal; using System.Text; using System.Threading; using System.Web.Script.Serialization;
using System.Windows; using System.Windows.Controls; using System.Windows.Markup; using System.Windows.Media; using System.Windows.Media.Imaging;
[assembly: AssemblyTitle("Echo 2019 Summer Lobby Setup")]
[assembly: AssemblyProduct("Echo 2019 Summer Lobby")]

class Tail : Stream {      // the zip behind the program: last 16 bytes of the file = its length and "ECHOLOB1"
    readonly FileStream f; readonly long at, size;
    public Tail(string exe) {
        f = new FileStream(exe, FileMode.Open, FileAccess.Read, FileShare.Read); var b = new byte[16]; f.Seek(-16, SeekOrigin.End);
        if (f.Read(b, 0, 16) != 16 || Encoding.ASCII.GetString(b, 8, 8) != "ECHOLOB1") throw new Exception("This download is incomplete. Download it again.");
        size = BitConverter.ToInt64(b, 0); at = f.Length - 16 - size; if (size <= 0 || at <= 0) throw new Exception("This download is damaged. Download it again."); f.Position = at; }
    public override bool CanRead { get { return true; } } public override bool CanSeek { get { return true; } } public override bool CanWrite { get { return false; } }
    public override long Length { get { return size; } } public override long Position { get { return f.Position - at; } set { f.Position = at + value; } }
    public override int Read(byte[] b, int o, int n) { return f.Read(b, o, (int)Math.Max(0, Math.Min(n, size - Position))); }
    public override long Seek(long o, SeekOrigin w) { return Position = w == SeekOrigin.Begin ? o : w == SeekOrigin.End ? size + o : Position + o; }
    public override void Flush() { } public override void SetLength(long v) { throw new NotSupportedException(); } public override void Write(byte[] b, int o, int n) { throw new NotSupportedException(); }
    protected override void Dispose(bool d) { if (d) f.Dispose(); base.Dispose(d); }
}

static class Program {
    const string Manifest = @"_data\5932408047\rad15\win10\manifests\48037dc70b0ecab2";
    static string Exe { get { return Assembly.GetExecutingAssembly().Location; } }

    public static string Game(string t) {      // the game folder at or below a picked folder
        if (string.IsNullOrEmpty(t)) return null;
        foreach (var g in new[] { "", "ready-at-dawn-echo-arena", @"Software\ready-at-dawn-echo-arena", @"..\.." })
            try { var p = Path.GetFullPath(Path.Combine(t, g)); if (File.Exists(Path.Combine(p, @"bin\win10\echovr.exe"))) return p; } catch (ArgumentException) { } catch (NotSupportedException) { }
        return null; }
    static string Find() {      // the Echo VR launcher's own list of installs, the selected one first
        try {
            var file = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"EchoVR_Launcher\launcher.json");
            var d = (Dictionary<string, object>)new JavaScriptSerializer { MaxJsonLength = int.MaxValue }.DeserializeObject(File.ReadAllText(file)); string first = null; object chosen; d.TryGetValue("selected", out chosen);
            foreach (Dictionary<string, object> v in (object[])d["versions"]) { var g = Game(v["root"] as string); if (g == null) continue; if (Equals(v["id"], chosen)) return g; if (first == null) first = g; }
            return first;
        } catch (Exception) { return null; } }
    static bool Ours(string g) { return File.Exists(Path.Combine(g, Manifest + ".2019-summer-lobby")); }
    static bool Foreign(string g) { try { var t = Path.Combine(g, @"bin\win10\plugins\EchoLobbies.txt"); return !Ours(g) && File.Exists(t) && File.ReadAllText(t).Contains(" summer"); } catch (IOException) { return false; } }
    static bool MayWrite(string g) { try { var p = Path.Combine(g, Path.GetDirectoryName(Manifest), "write-test-" + Guid.NewGuid().ToString("N")); File.WriteAllText(p, ""); File.Delete(p); return true; } catch (UnauthorizedAccessException) { return false; } catch (IOException) { return true; } }

    static string Note = "";      // what is left to do, from a line "!text" of install.py
    // Returns null when it worked, else what to tell the user.
    static string Work(bool remove, string game, Action<int, string> step) {
        var dir = Path.Combine(Path.GetTempPath(), "Echo2019SummerLobby-" + Guid.NewGuid().ToString("N"));
        try {
            step(1, "Unpacking"); Directory.CreateDirectory(dir);
            using (var zip = new ZipArchive(new Tail(Exe), ZipArchiveMode.Read)) {
                long all = 1, done = 0; foreach (var e in zip.Entries) all += e.Length;
                if (!remove && new DriveInfo(Path.GetPathRoot(dir)).AvailableFreeSpace < all + (100L << 20)) return "Not enough free space on drive " + Path.GetPathRoot(dir) + " You need about 2 GB.";
                var b = new byte[1 << 20];
                foreach (var e in zip.Entries) {
                    if (remove && e.FullName.StartsWith("data/")) continue;      // not needed to take it out
                    var p = Path.Combine(dir, e.FullName.Replace('/', '\\')); Directory.CreateDirectory(Path.GetDirectoryName(p)); int n;
                    using (var i = e.Open()) using (var o = File.Create(p)) while ((n = i.Read(b, 0, b.Length)) > 0) { o.Write(b, 0, n); done += n; if (!remove) step((int)(done * 45 / all), "Unpacking"); }
                } }
            var s = new ProcessStartInfo(Path.Combine(dir, @"python\python.exe"), "-u \"" + Path.Combine(dir, "install.py") + "\" \"" + game.TrimEnd('\\') + "\"" + (remove ? " --remove" : "")) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true, WorkingDirectory = dir };
            s.EnvironmentVariables["PYTHONIOENCODING"] = "utf-8"; s.StandardErrorEncoding = s.StandardOutputEncoding = Encoding.UTF8;
            using (var p = Process.Start(s)) {
                var err = new StringBuilder(); Note = ""; p.ErrorDataReceived += (_, e) => { if (e.Data != null) err.AppendLine(e.Data); }; p.BeginErrorReadLine(); string l;
                while ((l = p.StandardOutput.ReadLine()) != null) { int k, v; if (l.StartsWith("!")) Note = " " + l.Substring(1); if (l.StartsWith("@") && (k = l.IndexOf(' ')) > 0 && int.TryParse(l.Substring(1, k - 1), out v)) step(remove ? v : 45 + v * 55 / 100, l.Substring(k + 1)); }
                p.WaitForExit(); if (p.ExitCode == 0) return null; var t = err.ToString().Trim();
                if (t.Contains("PermissionError")) return "Windows did not allow a change in the game folder. Close Echo VR and its launcher, then try again.";
                if (t.Contains("Traceback")) { var q = t.Split('\n'); return "Something went wrong: " + q[q.Length - 1].Trim(); } return t.Replace("\r\n", " "); }
        } catch (Exception e) { return e.Message; }
        finally { for (int i = 0; i < 5 && Directory.Exists(dir); i++) try { Directory.Delete(dir, true); } catch (Exception) { Thread.Sleep(300); } } }

    static T Get<T>(FrameworkElement r, string n) where T : class { return (T)r.FindName(n); }

    [STAThread] static int Main(string[] a) {
        if (a.Length == 3 && a[0] == "--silent") { var r = Work(a[1] == "remove", a[2], (p, t) => Console.WriteLine(p + " " + t)); Console.WriteLine(r ?? "OK" + Note); return r == null ? 0 : 1; }
        bool press = a.Length == 3 && a[0] == "--press"; if (press) a = new[] { a[2], a[1] };
        bool picture = a.Length > 2 && a[0] == "--picture", busy = false; var app = new Application();
        FrameworkElement ui; using (var x = Assembly.GetExecutingAssembly().GetManifestResourceStream("window.xaml")) ui = (FrameworkElement)XamlReader.Load(x);
        var status = Get<TextBlock>(ui, "Status"); var folder = Get<TextBlock>(ui, "Folder"); var change = Get<Button>(ui, "Change"); var install = Get<Button>(ui, "Install"); var remove = Get<Button>(ui, "Remove"); var bar = Get<ProgressBar>(ui, "Bar"); var next = Get<Border>(ui, "Next"); var launcher = Get<Button>(ui, "Launcher");
        string game = picture ? Game(a[2]) : a.Length > 0 ? Game(a[0]) : Find();
        Action<string> show = text => {
            bool ours = game != null && Ours(game), foreign = game != null && Foreign(game);
            folder.Text = game ?? "Echo VR not found"; folder.ToolTip = game; install.IsEnabled = !busy && game != null && !foreign; remove.IsEnabled = !busy && ours; change.IsEnabled = !busy; install.Content = ours ? "Install again" : "Install";
            status.Text = text ?? (game == null ? "Echo VR was not found. Click Change and pick your Echo VR folder." : foreign ? "This Echo VR already has a summer lobby from a test build or another mod. Pick another Echo VR, or take that one out first." : ours ? "The summer lobby is installed." : "Brings back the summer 2019 lobby. Close Echo VR, then click Install."); };
        Action<bool> finished = removed => { bar.Visibility = Visibility.Hidden; if (!removed) { bar.Visibility = Visibility.Collapsed; next.Visibility = Visibility.Visible; next.Margin = new Thickness(0, 20, 0, 0); } show(removed ? "The summer lobby is out." + Note : "Installed." + Note); };
        show(null);
        if (picture) {
            if (a.Length > 3 && a[3] == "done") finished(false); if (a.Length > 3 && a[3] == "busy") { busy = true; show("Copying files"); bar.Visibility = Visibility.Visible; bar.Value = 62; }
            ui.Measure(new Size(720, 480)); ui.Arrange(new Rect(0, 0, 720, 480)); ui.UpdateLayout(); var m = new RenderTargetBitmap(1440, 960, 192, 192, PixelFormats.Pbgra32); m.Render(ui);
            var png = new PngBitmapEncoder(); png.Frames.Add(BitmapFrame.Create(m)); using (var f = File.Create(a[1])) png.Save(f); return 0; }
        var w = new Window { Title = "Echo 2019 Summer Lobby", Content = ui, SizeToContent = SizeToContent.WidthAndHeight, ResizeMode = ResizeMode.CanMinimize, WindowStartupLocation = WindowStartupLocation.CenterScreen };
        Action<bool> go = rem => {
            if (!MayWrite(game)) {      // a game under Program Files: start again as administrator, Windows asks
                try { Process.Start(new ProcessStartInfo(Exe, "\"" + game.TrimEnd('\\') + "\" " + (rem ? "remove" : "install")) { UseShellExecute = true, Verb = "runas" }); w.Close(); } catch (System.ComponentModel.Win32Exception) { show("Windows needs your permission to change this game folder."); } return; }
            busy = true; next.Visibility = Visibility.Collapsed; bar.Value = 0; bar.Visibility = Visibility.Visible; bar.Margin = new Thickness(0, 20, 0, 0); show("Starting"); var g = game;
            new Thread(() => { var r = Work(rem, g, (p, t) => w.Dispatcher.BeginInvoke(new Action(() => { if (!busy) return; bar.Value = p; status.Text = t + "..."; })));
                w.Dispatcher.Invoke(new Action(() => { busy = false; if (r == null) finished(rem); else { bar.Visibility = Visibility.Hidden; show(r); } if (press) { Console.WriteLine(status.Text + "|" + install.IsEnabled + "|" + remove.IsEnabled + "|" + next.Visibility); app.Shutdown(r == null ? 0 : 1); } })); }) { IsBackground = false }.Start(); };
        install.Click += (s, e) => go(false); remove.Click += (s, e) => go(true);
        change.Click += (s, e) => { var d = new Microsoft.Win32.OpenFileDialog { Title = "Pick echovr.exe (in bin\\win10 of your Echo VR folder)", Filter = "Echo VR|echovr.exe" }; if (d.ShowDialog(w) == true) { game = Game(Path.GetDirectoryName(d.FileName)); next.Visibility = Visibility.Collapsed; show(null); } };
        launcher.Click += (s, e) => { var p = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Programs\EchoVR_Launcher\EchoVR_Launcher.exe"); try { Process.Start(p); } catch (Exception) { show("Installed. Open the Echo VR launcher yourself: it is not in its usual place."); } };
        w.Closing += (s, e) => { if (busy) { e.Cancel = true; status.Text = "Please wait, it is still working..."; } };
        if (press) { w.WindowStartupLocation = WindowStartupLocation.Manual; w.Left = w.Top = -9000; w.ShowActivated = w.ShowInTaskbar = false; }
        if (!picture && a.Length == 2 && game != null) w.Loaded += (s, e) => { var b = a[1] == "remove" ? remove : install; if (b.IsEnabled) b.RaiseEvent(new RoutedEventArgs(System.Windows.Controls.Primitives.ButtonBase.ClickEvent)); else if (press) { Console.WriteLine("button off: " + status.Text); app.Shutdown(2); } };
        return app.Run(w); }
}
