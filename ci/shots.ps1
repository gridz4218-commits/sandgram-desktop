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
  Start-Sleep 4; Shot 'start'
  Start-Sleep 3; Shot 'start_later'
  foreach ($y in 0.72, 0.76, 0.80) {
    [void][W]::SetCursorPos([int]($w / 2), [int]($h * $y)); Start-Sleep -Milliseconds 300
    [W]::mouse_event(2, 0, 0, 0, 0); [W]::mouse_event(4, 0, 0, 0, 0); Start-Sleep 3
    Shot ('click_' + [int]($y * 100))
  }
  $p.Refresh(); "alive: $(-not $p.HasExited), $([int]($p.WorkingSet64 / 1MB)) MB, processor $([int]$p.TotalProcessorTime.TotalSeconds) s"
}
Get-ChildItem "$env:RUNNER_TEMP\sgdata" -Filter *.txt | ForEach-Object { "--- $($_.Name)"; Get-Content $_.FullName -Tail 40 }
if (-not $p.HasExited) { Stop-Process $p }
exit 0
