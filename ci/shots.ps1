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
New-Item -Force 'HKCU:\Software\woyd\Sandgram' | Out-Null
# Four threads would be a weak computer, the pictures are made as on a usual one.
New-ItemProperty -Force 'HKCU:\Software\woyd\Sandgram' -Name weak -Value 'false' -PropertyType String | Out-Null
New-Item -ItemType Directory -Force "$env:RUNNER_TEMP\sgdemo" | Out-Null
$chats = Start-Process $ff -NoNewWindow -PassThru -ArgumentList '-y', '-loglevel', 'error', '-f', 'gdigrab', '-framerate', '30', '-draw_mouse', '1', '-offset_x', '8', '-offset_y', '2', '-video_size', '984x690', '-i', 'desktop', '-t', '135', '-c:v', 'libx264', '-preset', 'ultrafast', '-crf', '14', '-pix_fmt', 'yuv420p', (Join-Path $Out 'chats.mp4')
$p = Start-Process $Exe -ArgumentList '-workdir', "$env:RUNNER_TEMP\sgdemo\" -PassThru
foreach ($i in 1..40) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { "demo exited with code $($p.ExitCode)"; break }; if ($p.MainWindowHandle -ne 0) { break } }
if (-not $p.HasExited) {
  [void][W]::MoveWindow($p.MainWindowHandle, 0, 0, 1000, 700, $true)
  [void][W]::SetForegroundWindow($p.MainWindowHandle)
  Start-Sleep 5; Shot 'chat'
  foreach ($i in 0..60) { [void][W]::SetCursorPos(480 + $i * 7, 420 - $i * 4); Start-Sleep -Milliseconds 16 }
  Shot 'chat_mouse'
  # The capsule of pinned messages grows into the list.
  Tap 671 172; Start-Sleep -Milliseconds 90; Shot 'pinned_open'
  Start-Sleep 1; Shot 'pinned_list'
  Tap 671 264; Start-Sleep -Milliseconds 60; Shot 'pinned_jump'
  Start-Sleep 2; Shot 'pinned_after'
  Tap 220 288; Start-Sleep -Milliseconds 90; Shot 'chat_change'
  Start-Sleep 2; Shot 'chat_second'
  Tap 220 352; Start-Sleep 3; Tap 220 416; Start-Sleep 3; Shot 'chat_fifth'
  Tap 220 352; Start-Sleep 2; Tap 671 56; Start-Sleep 3; Shot 'profile_gift'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  Tap 220 160; Start-Sleep 2; Tap 640 660
  foreach ($c in 'sandgram'.ToCharArray()) { [System.Windows.Forms.SendKeys]::SendWait([string]$c); Start-Sleep -Milliseconds 110 }
  Shot 'typing'
  [System.Windows.Forms.SendKeys]::SendWait('{ENTER}'); Start-Sleep -Milliseconds 500; Shot 'sent'
  Start-Sleep 6; Shot 'sent_later'
  foreach ($c in 'ghbdtn rfr ltkf'.ToCharArray()) { [System.Windows.Forms.SendKeys]::SendWait([string]$c); Start-Sleep -Milliseconds 60 }
  Start-Sleep 1; Shot 'layout'
  [System.Windows.Forms.SendKeys]::SendWait('^a'); [System.Windows.Forms.SendKeys]::SendWait('{BACKSPACE}'); Start-Sleep 1
  Tap 220 224; Start-Sleep 3; Shot 'chat_mark'
  Tap 39 212; Start-Sleep -Milliseconds 80; Shot 'folder_change'; Start-Sleep 2; Shot 'folder'
  Tap 39 112; Start-Sleep 1
  # The profile: the photo falls into sand and opens over the header.
  Tap 671 56; Start-Sleep -Milliseconds 700; Shot 'profile_in'; Start-Sleep 2; Shot 'profile'
  [void][W]::SetCursorPos(646, 136); Start-Sleep 1; Shot 'profile_turn'
  # A gift is taken, thrown into the others and comes back.
  [W]::mouse_event(2, 0, 0, 0, 0)
  foreach ($i in 1..12) { [void][W]::SetCursorPos(646 - 12 * $i, 136 + 5 * $i); Start-Sleep -Milliseconds 16 }
  Shot 'gift_held'
  foreach ($i in 1..6) { [void][W]::SetCursorPos(502 + 22 * $i, 196 - 12 * $i); Start-Sleep -Milliseconds 12 }
  [W]::mouse_event(4, 0, 0, 0, 0); Start-Sleep -Milliseconds 90; Shot 'gift_thrown'; Start-Sleep 3; Shot 'gift_home'
  Tap 500 132; Start-Sleep -Milliseconds 260; Shot 'profile_sand'
  Start-Sleep 2; Shot 'profile_open'
  Tap 500 180; Start-Sleep 2; Shot 'profile_closed'
  [void][W]::SetCursorPos(500, 500); Wheel 3; Start-Sleep 1; Shot 'profile_down'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  Tap 220 288; Start-Sleep 3; Tap 671 56; Start-Sleep 2; Shot 'profile_color'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  Tap 220 224; Start-Sleep 2; Tap 671 56; Start-Sleep 2
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  # The menu grows from the photo, its white button opens the settings.
  Tap 39 57; Start-Sleep 1; Shot 'menu'
  Tap 137 278; Start-Sleep 2; Shot 'player_mine'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  Tap 39 57; Start-Sleep 1
  Tap 137 376; Start-Sleep 1; Shot 'menu_winter'
  Tap 235 65; Start-Sleep 2; Shot 'main_settings'
  Tap 300 208; Start-Sleep 2; Shot 'chat_settings'
  Tap 300 249; Start-Sleep 2; Shot 'notifications'
  Tap 300 167; Start-Sleep 2; Shot 'account'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  # Sandgram has its own button below the folders.
  Tap 39 647; Start-Sleep 2; Shot 'sandgram_settings'
  foreach ($i in 1..5) { Tap 300 (167 + 41 * $i); Start-Sleep 2; Shot "sandgram_$i" }
  Tap 300 331; Start-Sleep 1; Tap 650 190; Start-Sleep 2; Shot 'clean'; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 4; Shot 'winter'
  # A message is chosen and becomes a picture.
  function Menu($x, $y) { [void][W]::SetCursorPos($x, $y); Start-Sleep -Milliseconds 300; [W]::mouse_event(8, 0, 0, 0, 0); [W]::mouse_event(16, 0, 0, 0, 0); Start-Sleep 1 }
  Menu 460 554; [System.Windows.Forms.SendKeys]::SendWait('{UP}{ENTER}'); Start-Sleep 1
  Tap 440 591; Start-Sleep 1; Shot 'chosen'
  Menu 460 554
  Start-Sleep 1; Shot 'chosen_menu'
  [System.Windows.Forms.SendKeys]::SendWait('{UP}{UP}{ENTER}'); Start-Sleep 2; Shot 'picture'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  # The section of music and the player with a cover.
  Tap 39 262; Start-Sleep -Milliseconds 80; Shot 'music_move'
  Start-Sleep 1; Shot 'music'
  Tap 220 322; Start-Sleep 2; Shot 'music_play'
  Tap 39 112; Start-Sleep -Milliseconds 80; Shot 'music_back'; Start-Sleep 1
  Tap 39 57; Start-Sleep 1; Tap 137 278; Start-Sleep 2; Shot 'player_cover'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  $p.Refresh(); "demo alive: $(-not $p.HasExited), $([int]($p.WorkingSet64 / 1MB)) MB, processor $([int]$p.TotalProcessorTime.TotalSeconds) s"
}
# The mode of glass above a desktop picture that is drawn here.
if (-not $p.HasExited) { Stop-Process $p; $p.WaitForExit() }
function Wall($file, $a, $b, $c) {
  $m = New-Object System.Drawing.Bitmap 1920, 1080
  $g = [System.Drawing.Graphics]::FromImage($m)
  $f = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.Rectangle 0, 0, 1920, 1080), $a, $b, 55.0
  $g.FillRectangle($f, 0, 0, 1920, 1080)
  $s = New-Object System.Drawing.SolidBrush $c
  $g.FillEllipse($s, 520, 160, 620, 520)
  $m.Save($file, [System.Drawing.Imaging.ImageFormat]::Jpeg)
}
Wall "$env:RUNNER_TEMP\wall1.jpg" ([System.Drawing.Color]::FromArgb(30, 60, 200)) ([System.Drawing.Color]::FromArgb(230, 60, 130)) ([System.Drawing.Color]::FromArgb(255, 170, 90))
Wall "$env:RUNNER_TEMP\wall2.jpg" ([System.Drawing.Color]::FromArgb(10, 120, 130)) ([System.Drawing.Color]::FromArgb(20, 60, 40)) ([System.Drawing.Color]::FromArgb(190, 230, 120))
New-ItemProperty -Force 'HKCU:\Software\woyd\Sandgram' -Name liquid -Value 'true' -PropertyType String | Out-Null
foreach ($try in 1, 2) {
  $env:SANDGRAM_WALL = "$env:RUNNER_TEMP\wall$try.jpg"
  New-Item -ItemType Directory -Force "$env:RUNNER_TEMP\sgliquid$try" | Out-Null
  $p = Start-Process $Exe -ArgumentList '-workdir', "$env:RUNNER_TEMP\sgliquid$try\" -PassThru
  foreach ($i in 1..40) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { "liquid exited with code $($p.ExitCode)"; break }; if ($p.MainWindowHandle -ne 0) { break } }
  if ($p.HasExited) { break }
  [void][W]::MoveWindow($p.MainWindowHandle, 0, 0, 1000, 700, $true)
  [void][W]::SetForegroundWindow($p.MainWindowHandle)
  Start-Sleep 5; Shot "liquid${try}_chat"
  Tap 220 288; Start-Sleep -Milliseconds 150; Shot "liquid${try}_press"; Start-Sleep 2; Shot "liquid${try}_second"
  Tap 220 352; Start-Sleep 3; Shot "liquid${try}_song"
  Tap 220 160; Start-Sleep 2; Menu 460 554; Shot "liquid${try}_menu"; [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  Tap 671 56; Start-Sleep -Milliseconds 120; Shot "liquid${try}_profile_in"; Start-Sleep 2; Shot "liquid${try}_profile"
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep -Milliseconds 120; Shot "liquid${try}_profile_out"; Start-Sleep 1
  Tap 39 57; Start-Sleep 1; Shot "liquid${try}_mine"
  Tap 235 65; Start-Sleep 2; Shot "liquid${try}_settings"
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  Tap 39 647; Start-Sleep 2; Shot "liquid${try}_sandgram"
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  [void][W]::SetCursorPos(905, 660); Start-Sleep 2; Shot "liquid${try}_emoji"
  [void][W]::SetCursorPos(600, 300); Start-Sleep 1
  Tap 39 262; Start-Sleep 2; Shot "liquid${try}_music"
  [void][W]::MoveWindow($p.MainWindowHandle, 20, 10, 860, 640, $true); Start-Sleep 1; Shot "liquid${try}_moved"
  $p.Refresh(); "liquid alive: $(-not $p.HasExited), $([int]($p.WorkingSet64 / 1MB)) MB"
  Stop-Process $p; $p.WaitForExit()
}
$env:SANDGRAM_WALLET = '1'
New-Item -ItemType Directory -Force "$env:RUNNER_TEMP\sgliquid3" | Out-Null
$p = Start-Process $Exe -ArgumentList '-workdir', "$env:RUNNER_TEMP\sgliquid3\" -PassThru
foreach ($i in 1..40) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { break }; if ($p.MainWindowHandle -ne 0) { break } }
if (-not $p.HasExited) {
  [void][W]::MoveWindow($p.MainWindowHandle, 0, 0, 1000, 700, $true)
  [void][W]::SetForegroundWindow($p.MainWindowHandle)
  Start-Sleep 13; Shot 'liquid3_wallet'
  Tap 500 262; Start-Sleep 2; Shot 'liquid3_card'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 13; Shot 'liquid3_section'; Start-Sleep 4; Shot 'liquid3_section_2'
  Stop-Process $p; $p.WaitForExit()
}
$env:SANDGRAM_WALLET = ''
New-ItemProperty -Force 'HKCU:\Software\woyd\Sandgram' -Name liquid -Value 'false' -PropertyType String | Out-Null
# The windows of the wallet with a made up address and words.
if (-not $p.HasExited) { Stop-Process $p; $p.WaitForExit() }
$env:SANDGRAM_WALLET = '1'
New-Item -ItemType Directory -Force "$env:RUNNER_TEMP\sgwallet" | Out-Null
$p = Start-Process $Exe -ArgumentList '-workdir', "$env:RUNNER_TEMP\sgwallet\" -PassThru
foreach ($i in 1..40) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { "wallet demo exited with code $($p.ExitCode)"; break }; if ($p.MainWindowHandle -ne 0) { break } }
if (-not $p.HasExited) {
  $script:main = $p.MainWindowHandle
  [void][W]::MoveWindow($main, 0, 0, 1000, 700, $true)
  [void][W]::SetForegroundWindow($main)
  foreach ($i in 1..15) { Start-Sleep -Milliseconds 850; Shot "wallet_$i" }
  Tap 500 262
  foreach ($i in 1..9) { Shot "card_$i"; Start-Sleep -Milliseconds 90 }
  Start-Sleep 1; Shot 'card_ready'
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}')
  foreach ($i in 1..5) { Shot "card_back_$i"; Start-Sleep -Milliseconds 60 }
  foreach ($i in 1..12) { Start-Sleep -Milliseconds 900; Shot "section_$i" }
  Tap 39 160; Start-Sleep 1; Shot 'section_closed'
}
$env:SANDGRAM_WALLET = ''

# How much of one processor core an open profile takes, before and now.
function Load($name, $file) {
  $env:SANDGRAM_TRACKS = '200'
  $env:SANDGRAM_COST = $(if ($name -like 'cost*') { "$env:RUNNER_TEMP\$name.log" } else { '' })
  New-Item -ItemType Directory -Force "$env:RUNNER_TEMP\load_$name" | Out-Null
  $q = Start-Process $file -ArgumentList '-workdir', "$env:RUNNER_TEMP\load_$name\" -PassThru
  $script:p = $q
  foreach ($i in 1..40) { Start-Sleep 1; $q.Refresh(); if ($q.HasExited) { "$name exited"; return }; if ($q.MainWindowHandle -ne 0) { break } }
  [void][W]::MoveWindow($q.MainWindowHandle, 0, 0, 1000, 700, $true)
  [void][W]::SetForegroundWindow($q.MainWindowHandle)
  Start-Sleep 6; Tap 220 288; Start-Sleep 12
  $q.Refresh(); $a = $q.TotalProcessorTime.TotalMilliseconds; Start-Sleep 5; $q.Refresh(); $b = $q.TotalProcessorTime.TotalMilliseconds
  Tap 671 56; Start-Sleep 1
  $q.Refresh(); $c = $q.TotalProcessorTime.TotalMilliseconds; Start-Sleep 3; $q.Refresh(); $d = $q.TotalProcessorTime.TotalMilliseconds
  "LOAD $name chat $([int](($b - $a) / 50))% profile $([int](($d - $c) / 30))%"
  Shot "load_$name"; Start-Sleep 1; Shot "load_${name}_2"
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  # Up and down with the wheel, forty steps.
  function Turn($what) {
    $q.Refresh(); $a = $q.TotalProcessorTime.TotalMilliseconds; $t = [Diagnostics.Stopwatch]::StartNew()
    foreach ($i in 1..40) { [W]::mouse_event(0x800, 0, 0, $(if (($i % 20) -lt 10) { -120 } else { 120 }), 0); Start-Sleep -Milliseconds 60 }
    $q.Refresh(); "LOAD $name $what $([int](($q.TotalProcessorTime.TotalMilliseconds - $a) / $t.ElapsedMilliseconds * 100))%"
  }
  Tap 220 160; Start-Sleep 2; [void][W]::SetCursorPos(671, 420); Start-Sleep 1; Turn 'chat scroll'
  Tap 39 57; Start-Sleep 1; Tap 137 278; Start-Sleep 2; [void][W]::SetCursorPos(675, 420); Start-Sleep 1; Turn 'player scroll'
  Shot "load_${name}_player"
  $env:SANDGRAM_TRACKS = ''
  Stop-Process $q; $q.WaitForExit()
}
try {
  if (-not $p.HasExited) { Stop-Process $p; $p.WaitForExit() }
  Invoke-WebRequest 'https://github.com/sandgram-official/sandgram-desktop/releases/download/v0.13/Sandgram-Windows-v0.13.zip' -OutFile "$env:RUNNER_TEMP\old.zip"
  Expand-Archive "$env:RUNNER_TEMP\old.zip" "$env:RUNNER_TEMP\old" -Force
  New-NetFirewallRule -DisplayName sgold -Direction Outbound -Program "$env:RUNNER_TEMP\old\Sandgram.exe" -Action Block | Out-Null
  # Twice in turn, one try jumps by ten percent.
  Load 'old' "$env:RUNNER_TEMP\old\Sandgram.exe"
  Load 'new' $Exe
  Load 'old' "$env:RUNNER_TEMP\old\Sandgram.exe"
  Load 'new' $Exe
  Load 'cost' $Exe
  Set-ItemProperty 'HKCU:\Software\woyd\Sandgram' liquid 'true'
  Load 'liquid' $Exe
  Set-ItemProperty 'HKCU:\Software\woyd\Sandgram' liquid 'false'
  Get-Content "$env:RUNNER_TEMP\cost.log"
  # The same with the heaviest snow and the garland.
  New-Item 'HKCU:\Software\woyd\Sandgram' -Force -ErrorAction SilentlyContinue | Out-Null
  Set-ItemProperty 'HKCU:\Software\woyd\Sandgram' winter 3
  Load 'old_snow' "$env:RUNNER_TEMP\old\Sandgram.exe"
  Load 'new_snow' $Exe
  Load 'cost_snow' $Exe
  Get-Content "$env:RUNNER_TEMP\cost_snow.log"
  $env:SANDGRAM_COST = ''
} catch { "LOAD failed: $_" }
# The panel of the author, the numbers there are invented.
if (-not $p.HasExited) { Stop-Process $p; $p.WaitForExit() }
$env:SANDGRAM_DESK = '1'
New-Item -ItemType Directory -Force "$env:RUNNER_TEMP\sgdesk" | Out-Null
$p = Start-Process $Exe -ArgumentList '-workdir', "$env:RUNNER_TEMP\sgdesk\" -PassThru
foreach ($i in 1..40) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { "desk exited with code $($p.ExitCode)"; break }; if ($p.MainWindowHandle -ne 0) { break } }
if (-not $p.HasExited) {
  [void][W]::MoveWindow($p.MainWindowHandle, 0, 0, 1000, 700, $true)
  [void][W]::SetForegroundWindow($p.MainWindowHandle)
  Start-Sleep 7; Shot 'desk_main'
  Tap 165 217; Start-Sleep 1; Shot 'desk_marks'
  Tap 400 226; Start-Sleep 1; Shot 'desk_person'
  Tap 400 330; Start-Sleep 1; Shot 'desk_channel'
  Tap 400 175; foreach ($c in '555'.ToCharArray()) { [System.Windows.Forms.SendKeys]::SendWait([string]$c); Start-Sleep -Milliseconds 60 }
  Start-Sleep 1; Shot 'desk_search'
  Tap 165 259; Start-Sleep 1; Shot 'desk_everyone'
  Tap 165 301; Start-Sleep 1; Shot 'desk_bugs'
  Tap 165 343; Start-Sleep 1; Shot 'desk_versions'
  Tap 165 385; Start-Sleep 1; Shot 'desk_team'
  Tap 165 427; Start-Sleep 1; Shot 'desk_journal'
  [void][W]::MoveWindow($p.MainWindowHandle, 0, 0, 620, 640, $true); Start-Sleep 2; Shot 'desk_narrow'
  $p.Refresh(); "desk alive: $(-not $p.HasExited), processor $([int]$p.TotalProcessorTime.TotalSeconds) s"
}
$env:SANDGRAM_DESK = ''
# The same chats in the other themes, with a turning galaxy in the profile.
if (-not $p.HasExited) { Stop-Process $p; $p.WaitForExit() }
New-Item -Force 'HKCU:\Software\woyd\Sandgram' | Out-Null
$figure = 3
foreach ($theme in 'day-blue', 'night', 'night-green') {
  $env:SANDGRAM_DEMO = $theme
  New-ItemProperty -Force 'HKCU:\Software\woyd\Sandgram' -Name profileSand -Value $figure -PropertyType DWord | Out-Null
  $figure++
  $data = "$env:RUNNER_TEMP\sg-$theme"
  New-Item -ItemType Directory -Force $data | Out-Null
  $p = Start-Process $Exe -ArgumentList '-workdir', "$data\" -PassThru
  foreach ($i in 1..40) { Start-Sleep 1; $p.Refresh(); if ($p.HasExited) { "$theme exited with code $($p.ExitCode)"; break }; if ($p.MainWindowHandle -ne 0) { break } }
  if ($p.HasExited) { continue }
  [void][W]::MoveWindow($p.MainWindowHandle, 0, 0, 1000, 700, $true)
  [void][W]::SetForegroundWindow($p.MainWindowHandle)
  Start-Sleep 6; Tap 220 224; Start-Sleep 3; Shot "theme_$theme"
  Tap 671 56; Start-Sleep 2; Shot "theme_${theme}_profile"
  [System.Windows.Forms.SendKeys]::SendWait('{ESC}'); Start-Sleep 1
  Tap 39 57; Start-Sleep 1; Shot "theme_${theme}_menu"; Tap 235 65; Start-Sleep 2; Shot "theme_${theme}_settings"
  Stop-Process $p; $p.WaitForExit()
}
Get-ChildItem "$env:RUNNER_TEMP\sgdata", "$env:RUNNER_TEMP\sgdemo" -Filter *.txt | ForEach-Object { "--- $($_.Name)"; Get-Content $_.FullName -Tail 40 }
[void]$film.WaitForExit(60000)
[void]$chats.WaitForExit(90000)
if (-not $p.HasExited) { Stop-Process $p }
exit 0
