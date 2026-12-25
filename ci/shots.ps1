# Starts Sandgram and saves pictures of the real window.
param([string]$Exe, [string]$Out)
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class W {
  public struct R { public int L, T, X, B; }
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(int f, int x, int y, int d, int e);
}
'@
[void][W]::SetProcessDPIAware()
New-Item -ItemType Directory -Force $Out, "$env:RUNNER_TEMP\sgdata" | Out-Null
$screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
"screen $screen"
python -m pip install -q imageio-ffmpeg
$ff = python -c "import imageio_ffmpeg; print(imageio_ffmpeg.get_ffmpeg_exe())"
$film = Start-Process $ff -NoNewWindow -PassThru -ArgumentList '-y', '-loglevel', 'error', '-f', 'gdigrab', '-framerate', '30', '-draw_mouse', '1', '-offset_x', '8', '-offset_y', '2', '-video_size', '984x690', '-i', 'desktop', '-t', '44', '-c:v', 'libx264', '-preset', 'ultrafast', '-crf', '14', '-pix_fmt', 'yuv420p', (Join-Path $Out 'film.mp4')
Start-Sleep 2
$p = Start-Process $Exe -ArgumentList '-workdir', "$env:RUNNER_TEMP\sgdata\" -PassThru
$n = 0
function Shot($label) {
  $script:n++
  $r = New-Object W+R
  $ok = $p.MainWindowHandle -ne 0 -and [W]::GetWindowRect($p.MainWindowHandle, [ref]$r) -and ($r.X -gt $r.L)
  if (-not $ok) { $r.L = 0; $r.T = 0; $r.X = $screen.Width; $r.B = $screen.Height }
  $l = [Math]::Max(0, $r.L); $t = [Math]::Max(0, $r.T)
  $w = [Math]::Min($screen.Width, $r.X) - $l; $h = [Math]::Min($screen.Height, $r.B) - $t
  $b = New-Object System.Drawing.Bitmap $w, $h
  $g = [System.Drawing.Graphics]::FromImage($b)
  $g.CopyFromScreen($l, $t, 0, 0, $b.Size)
  $b.Save((Join-Path $Out ('{0:D2}_{1}.png' -f $script:n, $label)))
  "$label ${w}x${h}"
}
foreach ($i in 1..40) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { "exited with code $($p.ExitCode)"; break }; if ($p.MainWindowHandle -ne 0) { break } }
if (-not $p.HasExited) {
  "window '$($p.MainWindowTitle)', version $((Get-Item $Exe).VersionInfo.ProductVersion)"
  $w = [Math]::Min(1000, $screen.Width); $h = [Math]::Min(700, $screen.Height - 40)
  [void][W]::MoveWindow($p.MainWindowHandle, 0, 0, $w, $h, $true)
  [void][W]::SetForegroundWindow($p.MainWindowHandle)
  Start-Sleep -Milliseconds 300; Shot 'first'
  Start-Sleep 4; Shot 'start'
  function Tap($x, $y) { [void][W]::SetCursorPos($x, $y); Start-Sleep -Milliseconds 400; [W]::mouse_event(2, 0, 0, 0, 0); [W]::mouse_event(4, 0, 0, 0, 0) }
  function Wheel($n) { foreach ($i in 1..$n) { [W]::mouse_event(0x800, 0, 0, -120, 0); Start-Sleep -Milliseconds 60 } }
  Tap 500 472
  Start-Sleep -Milliseconds 60; Shot 'press_1'
  Start-Sleep -Milliseconds 60; Shot 'press_2'
  Start-Sleep -Milliseconds 120; Shot 'press_3'
  Start-Sleep 5; Shot 'login'
  Tap 34 52; Start-Sleep 3; Shot 'back'
  Tap 500 472; Start-Sleep 3
  Tap 940 52; Start-Sleep 3; Shot 'settings'
  [void][W]::SetCursorPos(500, 400); Wheel 6; Start-Sleep 2; Shot 'settings_down'
  Tap 500 595; Start-Sleep 2; Shot 'phone'
  $p.Refresh(); "alive: $(-not $p.HasExited), $([int]($p.WorkingSet64 / 1MB)) MB, processor $([int]$p.TotalProcessorTime.TotalSeconds) s"
}
# Example chats without any account, the network is closed for this run.
if (-not $p.HasExited) { Stop-Process $p; $p.WaitForExit() }
New-NetFirewallRule -DisplayName sgdemo -Direction Outbound -Program (Resolve-Path $Exe).Path -Action Block | Out-Null
$env:SANDGRAM_DEMO = '1'
New-Item -ItemType Directory -Force "$env:RUNNER_TEMP\sgdemo" | Out-Null
$chats = Start-Process $ff -NoNewWindow -PassThru -ArgumentList '-y', '-loglevel', 'error', '-f', 'gdigrab', '-framerate', '30', '-draw_mouse', '1', '-offset_x', '8', '-offset_y', '2', '-video_size', '984x690', '-i', 'desktop', '-t', '46', '-c:v', 'libx264', '-preset', 'ultrafast', '-crf', '14', '-pix_fmt', 'yuv420p', (Join-Path $Out 'chats.mp4')
$p = Start-Process $Exe -ArgumentList '-workdir', "$env:RUNNER_TEMP\sgdemo\" -PassThru
foreach ($i in 1..40) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { "demo exited with code $($p.ExitCode)"; break }; if ($p.MainWindowHandle -ne 0) { break } }
if (-not $p.HasExited) {
  [void][W]::MoveWindow($p.MainWindowHandle, 0, 0, 1000, 700, $true)
  [void][W]::SetForegroundWindow($p.MainWindowHandle)
  Start-Sleep 5; Shot 'chat'
  foreach ($i in 0..60) { [void][W]::SetCursorPos(480 + $i * 7, 420 - $i * 4); Start-Sleep -Milliseconds 16 }
  Shot 'chat_mouse'
  Tap 180 290; Start-Sleep -Milliseconds 500; Shot 'chat_change'
  Start-Sleep 2; Shot 'chat_second'
  Tap 180 350; Start-Sleep 3; Tap 180 412; Start-Sleep 3; Shot 'chat_fifth'
  Tap 180 160; Start-Sleep 2; Tap 640 660
  foreach ($c in 'sandgram'.ToCharArray()) { [System.Windows.Forms.SendKeys]::SendWait([string]$c); Start-Sleep -Milliseconds 110 }
  Shot 'typing'
  [System.Windows.Forms.SendKeys]::SendWait('{ENTER}'); Start-Sleep -Milliseconds 500; Shot 'sent'
  Start-Sleep 2; Tap 180 228; Start-Sleep 3; Shot 'chat_mark'
  Tap 180 107; Start-Sleep 2; Shot 'folder'
  Tap 112 60; Start-Sleep 2; Shot 'menu'
  $p.Refresh(); "demo alive: $(-not $p.HasExited), $([int]($p.WorkingSet64 / 1MB)) MB, processor $([int]$p.TotalProcessorTime.TotalSeconds) s"
}
Get-ChildItem "$env:RUNNER_TEMP\sgdata", "$env:RUNNER_TEMP\sgdemo" -Filter *.txt | ForEach-Object { "--- $($_.Name)"; Get-Content $_.FullName -Tail 40 }
[void]$film.WaitForExit(60000)
[void]$chats.WaitForExit(60000)
if (-not $p.HasExited) { Stop-Process $p }
exit 0
