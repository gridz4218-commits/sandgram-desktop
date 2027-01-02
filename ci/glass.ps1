# Records the mode of glass: example chats, no account, the network is closed.
param([string]$Exe, [string]$Out)
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class W {
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(int f, int x, int y, int d, int e);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern bool SystemParametersInfo(int a, int b, string c, int d);
}
'@
New-Item -ItemType Directory -Force $Out, "$env:RUNNER_TEMP\sgglass" | Out-Null
try { Set-DisplayResolution -Width 1280 -Height 800 -Force | Out-Null } catch { "resolution: $_" }
Start-Sleep 2
[void][W]::SetProcessDPIAware()
$screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
"screen $screen"
python -m pip install -q imageio-ffmpeg pillow
$ff = python -c "import imageio_ffmpeg; print(imageio_ffmpeg.get_ffmpeg_exe())"
python ci/walls.py "$env:RUNNER_TEMP"
function Wall($n) { [void][W]::SystemParametersInfo(20, 0, "$env:RUNNER_TEMP\glass$n.jpg", 3) }
$keys = 'HKCU:\Software\woyd\Sandgram'
New-Item -Force $keys | Out-Null
New-ItemProperty -Force $keys -Name weak -Value 'false' -PropertyType String | Out-Null
New-ItemProperty -Force $keys -Name liquid -Value 'false' -PropertyType String | Out-Null
New-NetFirewallRule -DisplayName sgglass -Direction Outbound -Program (Resolve-Path $Exe).Path -Action Block | Out-Null
$env:SANDGRAM_DEMO = '1'
New-ItemProperty -Force 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\Advanced' -Name HideIcons -Value 1 -PropertyType DWord | Out-Null
Stop-Process -Name explorer -Force -ErrorAction SilentlyContinue
Start-Sleep 5
Wall 1
Start-Sleep 2
(New-Object -ComObject Shell.Application).MinimizeAll()
Start-Sleep 1
$ox = [int][Math]::Max(0, ($screen.Width - 1000) / 2); $oy = [int][Math]::Max(0, ($screen.Height - 748) / 2)
$mx = $ox + 700; $my = $oy + 400
function Go($x, $y) {
  $x += $ox; $y += $oy
  foreach ($i in 1..18) { $k = $i / 18; $k = $k * $k * (3 - 2 * $k); [void][W]::SetCursorPos([int]($script:mx + ($x - $script:mx) * $k), [int]($script:my + ($y - $script:my) * $k)); Start-Sleep -Milliseconds 14 }
  $script:mx = $x; $script:my = $y
}
function Tap($x, $y) { Go $x $y; Start-Sleep -Milliseconds 120; [W]::mouse_event(2, 0, 0, 0, 0); Start-Sleep -Milliseconds 40; [W]::mouse_event(4, 0, 0, 0, 0) }
function Menu($x, $y) { Go $x $y; Start-Sleep -Milliseconds 120; [W]::mouse_event(8, 0, 0, 0, 0); Start-Sleep -Milliseconds 40; [W]::mouse_event(16, 0, 0, 0, 0) }
function Wheel($n, $d) { foreach ($i in 1..$n) { [W]::mouse_event(0x800, 0, 0, $d, 0); Start-Sleep -Milliseconds 70 } }
function Key($k) { [System.Windows.Forms.SendKeys]::SendWait($k) }
$n = 0
function Mark($label) {
  $script:n++
  "MARK $label $([Math]::Round($clock.Elapsed.TotalSeconds, 2))" | Tee-Object -Append (Join-Path $Out 'marks.txt')
}
function Shot($label) {
  $b = New-Object System.Drawing.Bitmap $screen.Width, $screen.Height
  [System.Drawing.Graphics]::FromImage($b).CopyFromScreen(0, 0, 0, 0, $b.Size)
  $b.Save((Join-Path $Out "$label.png"))
}
function Find() {
  foreach ($i in 1..60) { $q = Get-Process Sandgram -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1; if ($q) { return $q }; Start-Sleep -Milliseconds 150 }
}
function Place($q) { [void][W]::MoveWindow($q.MainWindowHandle, $ox, $oy, 1000, 700, $true); [void][W]::SetForegroundWindow($q.MainWindowHandle) }

Start-Process $Exe -ArgumentList '-workdir', "$env:RUNNER_TEMP\sgglass\"
$p = Find; Place $p; Start-Sleep 6
$film = Start-Process $ff -NoNewWindow -PassThru -ArgumentList '-y', '-loglevel', 'error', '-f', 'lavfi', '-i', 'ddagrab=framerate=30:draw_mouse=1,hwdownload,format=bgra', '-t', '110', '-c:v', 'libx264', '-preset', 'ultrafast', '-crf', '12', '-pix_fmt', 'yuv420p', (Join-Path $Out 'glass.mp4')
Start-Sleep 2
"capture: $(if ($film.HasExited) { 'gdigrab' } else { 'ddagrab' })" | Tee-Object (Join-Path $Out 'capture.txt')
if ($film.HasExited) { $film = Start-Process $ff -NoNewWindow -PassThru -ArgumentList '-y', '-loglevel', 'error', '-f', 'gdigrab', '-framerate', '30', '-draw_mouse', '1', '-i', 'desktop', '-t', '110', '-c:v', 'libx264', '-preset', 'ultrafast', '-crf', '12', '-pix_fmt', 'yuv420p', (Join-Path $Out 'glass.mp4') }
$clock = [System.Diagnostics.Stopwatch]::StartNew()
Start-Sleep 2
Mark 'usual'; Start-Sleep 2
Tap 39 647; Start-Sleep 2; Shot 'a_settings'
Mark 'switch'; Tap 753 291; Start-Sleep 2; Shot 'b_confirm'
$old = $p.Id
Key '{ENTER}'
Mark 'restart'
foreach ($i in 1..80) { if (-not (Get-Process -Id $old -ErrorAction SilentlyContinue)) { break }; Start-Sleep -Milliseconds 100 }
$p = Find; if ($p) { Place $p }
Mark 'glass'; Start-Sleep 4; Shot 'c_glass'
"liquid is $((Get-ItemProperty $keys).liquid)"
Mark 'press'; Tap 200 292; Start-Sleep 2; Tap 200 356; Start-Sleep 2; Tap 200 228; Start-Sleep 2; Tap 200 164; Start-Sleep 2
Mark 'menu'; Menu 460 554; Start-Sleep 1; Shot 'd_menu'; Go 500 590; Go 500 660; Start-Sleep 1; Key '{ESC}'; Start-Sleep 1
Mark 'profile'; Tap 671 56; Start-Sleep 3; Shot 'e_profile'; Key '{ESC}'; Start-Sleep 1
Mark 'long'; Tap 200 356; Start-Sleep 2; Tap 671 56; Start-Sleep 2; Go 500 480; Wheel 6 -120; Start-Sleep 1; Wheel 6 120; Start-Sleep 1; Key '{ESC}'; Start-Sleep 1; Tap 200 164; Start-Sleep 1
Mark 'emoji'; Go 905 660; Start-Sleep 2; Go 850 500; Wheel 5 -120; Start-Sleep 1; Shot 'f_emoji'; Go 600 300; Start-Sleep 1
Mark 'music'; Tap 39 262; Start-Sleep 2; Shot 'g_music'; Tap 39 112; Start-Sleep 1
Mark 'settings'; Tap 39 647; Start-Sleep 2; Tap 290 190; Start-Sleep 1; Tap 290 231; Start-Sleep 1; Key '{ESC}'; Start-Sleep 1
Mark 'wall'; [void][W]::ShowWindow($p.MainWindowHandle, 6); Start-Sleep 1; Wall 2; Start-Sleep 2
[void][W]::ShowWindow($p.MainWindowHandle, 9); [void][W]::SetForegroundWindow($p.MainWindowHandle); Start-Sleep 3; Shot 'h_wall2'
Mark 'press2'; Tap 200 228; Start-Sleep 2; Tap 200 164; Start-Sleep 2
Mark 'move'; $x0 = $ox
foreach ($i in 0..60) { $x = [int]($ox * (1 - [Math]::Sin($i / 60 * 2 * [Math]::PI))); [void][W]::MoveWindow($p.MainWindowHandle, $x, $oy, 1000, 700, $true); Start-Sleep -Milliseconds 30 }
Start-Sleep 2
Mark 'end'; Shot 'i_end'
$p.Refresh(); "alive: $(-not $p.HasExited)"
Start-Sleep 2
$film.WaitForExit()
Get-ChildItem $Out | ForEach-Object { "$($_.Name) $($_.Length)" }
