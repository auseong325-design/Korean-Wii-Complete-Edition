using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Markup;

namespace Kwce {
    public sealed class Channel {
        public string Name { get; set; }
        public int Blocks { get; set; }
        public double Original { get; set; }
        public double Patched { get; set; }
        public double Change { get { return Patched - Original; } }
    }
    public sealed class Mode {
        public long bytes { get; set; }
        public string folder { get; set; }
    }
    public sealed class Storage {
        public Channel[] channels { get; set; }
        public Dictionary<string, Mode> modes { get; set; }
        public int blocks { get; set; }
        public long additional_content { get; set; }
        public long observed_data { get; set; }
    }
    public sealed class Target {
        public string Root;
        public string Label;
        public override string ToString() { return Label; }
    }
    public sealed class Patcher {
        static readonly string Root = AppDomain.CurrentDomain.BaseDirectory;
        readonly Window window;
        readonly Storage storage;
        readonly StringBuilder history = new StringBuilder();
        bool running;
        T Item<T>(string name) where T : FrameworkElement { return (T)window.FindName(name); }
        Button Button(string name) { return Item<Button>(name); }
        string ModeName { get { return Item<RadioButton>("Disc").IsChecked == true ? "gc" :
            Item<CheckBox>("Editions").IsChecked == true ? "full" : "standard"; } }
        Target Selected { get { return (Target)Item<ComboBox>("Targets").SelectedItem; } }
        string Output { get { return Path.Combine(Root, storage.modes[ModeName].folder); } }
        string ModeText { get { return ModeName == "gc" ? "게임큐브 · DVD" : ModeName == "full" ? "한국어 채널 · 지역판 포함" : "기본 한국어 채널"; } }

        [STAThread]
        public static int Main() {
            try {
                var app = new Application();
                var gui = new Patcher();
                return app.Run(gui.window);
            } catch (Exception ex) {
                MessageBox.Show("설치 도우미를 열 수 없습니다. 압축을 모두 풀었는지 확인하세요.\n\n" + ex.Message, "KWCE");
                return 1;
            }
        }
        Patcher() {
            using (var xaml = Assembly.GetExecutingAssembly().GetManifestResourceStream("Window.xaml"))
                window = (Window)XamlReader.Load(xaml);
            storage = new JavaScriptSerializer().Deserialize<Storage>(File.ReadAllText(Path.Combine(Root, "app", "desktop.json")));
            foreach (Channel row in storage.channels) { row.Original /= 1e6; row.Patched /= 1e6; }
            Item<DataGrid>("Table").ItemsSource = storage.channels;
            Item<RadioButton>("Disc").Checked += (s,e) => Update();
            Item<RadioButton>("Channels").Checked += (s,e) => Update();
            Item<CheckBox>("Editions").Click += (s,e) => Update();
            Item<ComboBox>("Targets").SelectionChanged += (s,e) => Update();
            Button("Refresh").Click += (s,e) => Detect();
            Button("SetupTab").Click += (s,e) => SwitchPage(false);
            Button("ManageTab").Click += (s,e) => SwitchPage(true);
            Button("Start").Click += async (s,e) => await Run("build");
            Button("Verify").Click += async (s,e) => await Run("verify");
            Button("Restore").Click += async (s,e) => await Run("revert");
            Button("Folder").Click += (s,e) => {
                if (Directory.Exists(Output)) Process.Start(new ProcessStartInfo(Output) { UseShellExecute = true });
                else MessageBox.Show(window, "이 구성으로 준비한 폴더가 없습니다.", "결과 폴더");
            };
            Button("ShowLog").Click += (s,e) => ShowText("작업 기록", history.Length == 0 ? "아직 실행한 작업이 없습니다." : history.ToString());
            window.Closing += (s,e) => {
                if (running) { e.Cancel = true; MessageBox.Show(window, "파일 작업이 끝나면 닫을 수 있습니다.", "작업 중"); }
            };
            Detect();
            SwitchPage(false);
        }
        void Detect() {
            var list = Item<ComboBox>("Targets");
            string previous = Selected == null ? null : Selected.Root;
            list.Items.Clear();
            list.Items.Add(new Target { Label = "이 PC에 저장", Root = "none" });
            foreach (var drive in DriveInfo.GetDrives()) {
                try {
                    if (!drive.IsReady || drive.Name == Path.GetPathRoot(Environment.SystemDirectory)) continue;
                    if (drive.DriveType != DriveType.Removable && !(drive.DriveType == DriveType.Fixed &&
                        (Directory.Exists(Path.Combine(drive.Name, "apps")) || drive.VolumeLabel.IndexOf("Wii", StringComparison.OrdinalIgnoreCase) >= 0))) continue;
                    list.Items.Add(new Target { Root = drive.Name, Label = drive.Name + "  " + drive.VolumeLabel + "  ·  " + drive.DriveFormat });
                } catch (IOException) { } catch (UnauthorizedAccessException) { }
            }
            list.SelectedItem = list.Items.Cast<Target>().FirstOrDefault(t => t.Root == previous) ?? list.Items[0];
            Update();
        }
        void SwitchPage(bool manage) {
            Item<ScrollViewer>("Setup").Visibility = manage ? Visibility.Collapsed : Visibility.Visible;
            Item<DockPanel>("Manage").Visibility = manage ? Visibility.Visible : Visibility.Collapsed;
            Button("SetupTab").Tag = manage ? null : "active";
            Button("ManageTab").Tag = manage ? "active" : null;
            Button("SetupTab").FontWeight = manage ? FontWeights.Normal : FontWeights.Bold;
            Button("ManageTab").FontWeight = manage ? FontWeights.Bold : FontWeights.Normal;
        }
        void Update() {
            bool disc = ModeName == "gc";
            Item<CheckBox>("Editions").IsEnabled = !disc;
            Item<TextBlock>("Size").Text = (storage.modes[ModeName].bytes / 1e6).ToString("N1") + " MB";
            Item<TextBlock>("Blocks").Text = disc ? "채널 설치 없음" : (storage.additional_content / 1e6).ToString("N1") + " MB";
            Item<TextBlock>("Estimate").Text = disc ? "디스크 모드 파일은 SD 카드에 저장합니다." :
                "기본 채널 13개를 처음 설치하고 4.3K 공유 파일이 있는 경우입니다. 채널 데이터는 별도이며 Dolphin 관측 합계는 " +
                (storage.observed_data / 1e6).ToString("N1") + " MB입니다.";
            bool card = Selected != null && Selected.Root != "none";
            Item<TextBlock>("Destination").Text = card ? "PC에서 파일을 확인한 뒤 선택한 카드에 복사합니다." : "결과 폴더  ·  " + storage.modes[ModeName].folder;
            Button("Start").Content = card ? "준비하고 SD에 복사" : "파일 준비하기";
            Item<TextBlock>("ManageMode").Text = "검사할 PC 구성  ·  " + ModeText + "     /     복원 기록  ·  " + (card ? Selected.Label : "SD 미선택");
        }
        void ShowText(string title, string text) {
            var box = new TextBox { Text = text, IsReadOnly = true, TextWrapping = TextWrapping.Wrap,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(16), FontSize = 14 };
            box.Background = (System.Windows.Media.Brush)window.FindResource("Display");
            box.BorderBrush = (System.Windows.Media.Brush)window.FindResource("Socket");
            box.BorderThickness = new Thickness(2, 3, 2, 2);
            new Window { Title = title, Owner = window, Width = 680, Height = 480, Content = box,
                WindowStartupLocation = WindowStartupLocation.CenterOwner }.ShowDialog();
        }
        async Task Run(string action) {
            if (running || Selected == null) return;
            string mode = action == "revert" ? "revert" : ModeName;
            string target = action == "verify" ? "none" : Selected.Root;
            if (action == "build" && target != "none" &&
                MessageBox.Show(window, Selected.Label + "\n이 카드에 선택한 구성을 복사합니다. 같은 이름의 설치 파일은 새 판으로 갱신합니다.",
                    "SD 카드 확인", MessageBoxButton.OKCancel, MessageBoxImage.Question, MessageBoxResult.Cancel) != MessageBoxResult.OK) return;
            // Pass a drive letter without the trailing slash (the CLI normalizes it).
            string args = "-I -u -X utf8 app/run.py --yes --mode " + mode + " --sd " + target.TrimEnd('\\') + (action == "verify" ? " --verify" : "");
            var start = new ProcessStartInfo(Path.Combine(Root, "runtime", "python.exe"), args) {
                WorkingDirectory = Root, UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true,
                RedirectStandardError = true, StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8 };
            running = true;
            Item<DockPanel>("Manage").IsEnabled = Item<ScrollViewer>("Setup").IsEnabled = false;
            var progress = Item<ProgressBar>("Progress");
            progress.Visibility = Visibility.Visible; progress.IsIndeterminate = true;
            var status = Item<TextBlock>("Status");
            status.Text = action == "build" ? "파일 확인 중…" : action == "verify" ? "PC 파일 검사 중…" : "복원 기록 읽는 중…";
            history.Clear();
            try {
                using (var proc = Process.Start(start)) {
                    var errors = proc.StandardError.ReadToEndAsync();
                    string line;
                    while ((line = await proc.StandardOutput.ReadLineAsync()) != null) {
                        line = line.Trim(); if (line.Length == 0) continue;
                        history.AppendLine(line);
                        var match = Regex.Match(line, @"^\[[# ]+\]\s*(\d+)%\s*(.*)");
                        if (match.Success) {
                            progress.IsIndeterminate = false; progress.Value = int.Parse(match.Groups[1].Value);
                            status.Text = match.Groups[1].Value + "%  " + match.Groups[2].Value;
                        } else status.Text = line;
                    }
                    history.Append(await errors);
                    await Task.Run(() => proc.WaitForExit());
                    bool ok = proc.ExitCode == 0;
                    status.Text = action == "verify" ? (ok ? "검사 완료 · 모든 파일 일치" : "검사 결과를 확인하세요.") :
                        action == "revert" && ok ? "복원 안내를 열었습니다." : ok ? "파일 준비 완료 · 작업 기록에서 Wii 설치 방법을 확인하세요." : "작업을 마치지 못했습니다.";
                    if (!ok || action == "revert") ShowText(action == "revert" ? "복원 기록 · 안내" : "작업 결과", history.ToString());
                }
            } catch (Exception ex) {
                history.AppendLine(ex.Message); status.Text = "실행 오류 · " + ex.Message;
            } finally {
                running = false;
                Item<DockPanel>("Manage").IsEnabled = Item<ScrollViewer>("Setup").IsEnabled = true;
                progress.Visibility = Visibility.Collapsed;
            }
        }
    }
}
