# (by PID: two copies) A sequence of inputs to the game window (only while it is in front), for exploring a game mechanic by hand.
# Steps: kd:KEY / ku:KEY (key down / up; names as keys.ps1 or a letter), k:KEY:MS (press for MS), md:L|R|M / mu:L|R|M
# (mouse button down / up), click:L|R:MS, wheel:N:COUNT (N = +120 up / -120 down, COUNT times, 60 ms apart),
# move:DX:DY:STEPS, circle:R:TURNS:MS (move the mouse in circles of radius R px, clockwise, TURNS in MS each),
# w:MS (wait), shot:PATH (half-size screenshot).
param([int]$GamePid, [string]$Seq)
$Steps = $Seq -split ' ' | Where-Object { $_ }
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class A {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint type);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int dx, int dy, int d, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
  [DllImport("user32.dll")] public static extern bool BringWindowToTop(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsZoomed(IntPtr h);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, System.Text.StringBuilder s, int n);
}
'@
$p = Get-Process -Id $GamePid -ErrorAction Stop | Where-Object { $_.MainWindowHandle -ne 0 }
$h = $p.MainWindowHandle
# Up to 24 tries (another window may take the focus for a moment): Alt tap, restore, bring to top, focus.
# 2026-11-09 (tcB244 / 246 / 247): while the game loads, the window in front can be ANOTHER window of the same
# game process than MainWindowHandle; in front = the foreground window belongs to this pid.
Add-Type -Namespace Fg -Name W -MemberDefinition '[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);'
function FrontPid { $fp = 0; [void][Fg.W]::GetWindowThreadProcessId([A]::GetForegroundWindow(), [ref]$fp); [int]$fp }
# 2026-11-22 (chain_k: cs94, cs79c): the front can also be lost in the MIDDLE of a sequence (the Windows Update
# toast came back between two steps). The ways to take it back are one function now, used at the start and again
# before any step that finds the game not in front.
Add-Type -Namespace Fg -Name R -MemberDefinition @'
[StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
[StructLayout(LayoutKind.Sequential)] public struct PT { public int X, Y; }
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
[DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(PT p);
[DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint f);
'@
# 2026-11-22 (cs98b: the host's window came out of maximised and the lobby's keys missed): SW_RESTORE (9) on a
# MAXIMISED window un-maximises it. Restore only a minimised window; otherwise just show it (SW_SHOW, 5).
function Show-Game { if ([A]::IsIconic($h)) { [A]::ShowWindow($h, 9) | Out-Null } else { [A]::ShowWindow($h, 5) | Out-Null } }
function TakeFront {
  for ($try = 0; $try -lt 24 -and (FrontPid) -ne $GamePid; $try++) {
    [A]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero); [A]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
    Show-Game; [A]::BringWindowToTop($h) | Out-Null
    [A]::SetForegroundWindow($h) | Out-Null; Start-Sleep -Milliseconds 500
  }
  if ((FrontPid) -ne $GamePid) {
    # 2026-11-10 (tcB296): the other copy at its title lobby kept the front. Minimise it and try again.
    [A]::ShowWindow([A]::GetForegroundWindow(), 6) | Out-Null; Start-Sleep -Milliseconds 700
    for ($try = 0; $try -lt 8 -and (FrontPid) -ne $GamePid; $try++) {
      [A]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero); [A]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
      Show-Game; [A]::BringWindowToTop($h) | Out-Null
      [A]::SetForegroundWindow($h) | Out-Null; Start-Sleep -Milliseconds 500
    }
  }
  if ((FrontPid) -ne $GamePid) {
    # 2026-11-22 (pp44b fresh / solostart / loot): a Windows Update toast's window (ShellExperienceHost, "New
    # notification") kept the front even minimised, and no SetForegroundWindow from here can take it back. A real click
    # takes it: one left click on the game window's OWN title bar (no input reaches the game), only when the point under
    # it belongs to this game.
    # 2026-11-22 (chain_j: cs93b .. cs99 lost): both copies are maximised at the same place, so the OTHER copy's window
    # can cover this one's title bar. Lift this window to the top of the z-order first (topmost on, then off; no
    # activation: allowed from the background), then click.
    [void][Fg.R]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 0x13); Start-Sleep -Milliseconds 150
    [void][Fg.R]::SetWindowPos($h, [IntPtr](-2), 0, 0, 0, 0, 0x13); Start-Sleep -Milliseconds 250
    $r = New-Object Fg.R+RECT; [void][Fg.R]::GetWindowRect($h, [ref]$r)
    $pt = New-Object Fg.R+PT; $pt.X = $r.L + 120; $pt.Y = $r.T + 12
    $wp = 0; [void][Fg.W]::GetWindowThreadProcessId([Fg.R]::WindowFromPoint($pt), [ref]$wp)
    if ($wp -eq $GamePid) {
      [A]::SetCursorPos($pt.X, $pt.Y) | Out-Null; Start-Sleep -Milliseconds 100
      [A]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 60; [A]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero)
      Start-Sleep -Milliseconds 600
      # 2026-11-23 (pp47 / pp48a / ab46: no player blow landed in crime or farfight, the posted build included): the
      # cursor stayed on the title bar, and every later click:L (an attack) went to the title bar, not the game. Back
      # to the middle of the window, where the steps' clicks belong.
      [A]::SetCursorPos([int](($r.L + $r.R) / 2), [int](($r.T + $r.B) / 2)) | Out-Null; Start-Sleep -Milliseconds 100
      if ((FrontPid) -eq $GamePid) { "actpid: the front was taken back with a click on the game's title bar (cursor back to the window's middle)" | Add-Content (Join-Path $PSScriptRoot 'scan\steps.log') }
    } else {
      $wq = Get-Process -Id $wp -ErrorAction SilentlyContinue
      "actpid: no title-bar click: the point ($($pt.X), $($pt.Y)) is pid $wp $($wq.Name)'s, not the game's" | Add-Content (Join-Path $PSScriptRoot 'scan\steps.log')
    }
  }
}
TakeFront
if ((FrontPid) -ne $GamePid) {
  $q = Get-Process -Id (FrontPid) -ErrorAction SilentlyContinue
  throw "game window is not in front (in front: pid $(FrontPid) $($q.Name) '$($q.MainWindowTitle)')"
}
# 2026-11-23 (pp48-crime 13:02, cs105b 17:34): at Start Co-op Discord's overlay came up ("Use Discord from the overlay
# while playing"); its own window ("Discord Overlay Input Trap") lives in the GAME's process, so FrontPid passed while
# the keys went to it, not to the game's menu. When the window in front is this pid's but not its main window and its
# title names Discord, the main window is put in front (same process: allowed).
$fw = [A]::GetForegroundWindow()
if ($fw -ne $h) {
  $sb = New-Object System.Text.StringBuilder 256; [void][A]::GetWindowText($fw, $sb, 256)
  if ($sb.ToString() -match 'Discord') {
    for ($try = 0; $try -lt 6 -and [A]::GetForegroundWindow() -ne $h; $try++) { [A]::SetForegroundWindow($h) | Out-Null; Start-Sleep -Milliseconds 300 }
    "actpid: Discord's window '$($sb.ToString())' was in front; the game's main window $(if ([A]::GetForegroundWindow() -eq $h) { 'is in front now' } else { 'could NOT be put in front' })" | Add-Content (Join-Path $PSScriptRoot 'scan\steps.log')
  }
}
# 2026-11-23 (pp48b: E-hold blows landed, click:L blows never did): the cursor had stayed on a title bar since an
# earlier fallback click, and a mouse button goes to the window part under the cursor. Every key sequence starts with
# the cursor in the middle of this game's window (its own 'at' / 'move' steps change it from there).
$rc0 = New-Object Fg.R+RECT
if ([Fg.R]::GetWindowRect($h, [ref]$rc0)) { [A]::SetCursorPos([int](($rc0.L + $rc0.R) / 2), [int](($rc0.T + $rc0.B) / 2)) | Out-Null; Start-Sleep -Milliseconds 80 }
$vk = @{ ENTER=0x0D; ESC=0x1B; SPACE=0x20; UP=0x26; DOWN=0x28; LEFT=0x25; RIGHT=0x27; CTRL=0x11; TAB=0x09; ALT=0x12;
         SHIFT=0x10; F1=0x70; F2=0x71; F3=0x72; F4=0x73; F5=0x74; F6=0x75; F7=0x76; F8=0x77; F9=0x78; F10=0x79 }
function code($n) { if ($vk.ContainsKey($n)) { [byte]$vk[$n] } else { [byte][char]$n } }
function key($c, $up) { [A]::keybd_event($c, [byte][A]::MapVirtualKey($c, 0), $(if ($up) { 2 } else { 0 }), [UIntPtr]::Zero) }
$btn = @{ L = @(2, 4); R = @(8, 16); M = @(32, 64) }
function shot($out) {
  $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
  [System.Drawing.Graphics]::FromImage($bmp).CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
  (New-Object System.Drawing.Bitmap $bmp, ([int]($b.Width / 2)), ([int]($b.Height / 2))).Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
}
foreach ($s in $Steps) {
  if ((FrontPid) -ne $GamePid) {
    TakeFront
    if ((FrontPid) -ne $GamePid) { throw "game lost focus before $s" }
    "actpid: the front was lost before $s and taken back" | Add-Content (Join-Path $PSScriptRoot 'scan\steps.log')
  }
  $a = $s.Split(':')
  switch ($a[0]) {
    'kd' { key (code $a[1]) $false }
    'ku' { key (code $a[1]) $true }
    'k' { $c = code $a[1]; key $c $false; Start-Sleep -Milliseconds ([int]$a[2]); key $c $true }
    'md' { [A]::mouse_event($btn[$a[1]][0], 0, 0, 0, [UIntPtr]::Zero) }
    'mu' { [A]::mouse_event($btn[$a[1]][1], 0, 0, 0, [UIntPtr]::Zero) }
    'click' { [A]::mouse_event($btn[$a[1]][0], 0, 0, 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds ([int]$a[2]); [A]::mouse_event($btn[$a[1]][1], 0, 0, 0, [UIntPtr]::Zero) }
    'wheel' { for ($i = 0; $i -lt [int]$a[2]; $i++) { [A]::mouse_event(0x800, 0, 0, [int]$a[1], [UIntPtr]::Zero); Start-Sleep -Milliseconds 60 } }
    'move' { $n = [int]$a[3]; for ($i = 0; $i -lt $n; $i++) { [A]::mouse_event(1, [int]([int]$a[1] / $n), [int]([int]$a[2] / $n), 0, [UIntPtr]::Zero); Start-Sleep -Milliseconds 15 } }
    'circle' {
      $r = [double]$a[1]; $turns = [int]$a[2]; $ms = [int]$a[3]; $seg = 24
      for ($t = 0; $t -lt $turns; $t++) { for ($i = 0; $i -lt $seg; $i++) {
        $a0 = 2 * [Math]::PI * $i / $seg; $a1 = 2 * [Math]::PI * ($i + 1) / $seg
        [A]::mouse_event(1, [int]($r * ([Math]::Cos($a1) - [Math]::Cos($a0))), [int]($r * ([Math]::Sin($a1) - [Math]::Sin($a0))), 0, [UIntPtr]::Zero)
        Start-Sleep -Milliseconds ([int]($ms / $seg)) } }
    }
    'at' { [A]::SetCursorPos([int]$a[1], [int]$a[2]) | Out-Null; Start-Sleep -Milliseconds 80 }
    'w' { Start-Sleep -Milliseconds ([int]$a[1]) }
    # maxmain: the game's MAIN window maximised again when it is not (pp48-crime, cs105b: with Discord's overlay up the
    # host's window came out of maximised, moved right and down, and the lobby's keys missed its menu).
    'maxmain' { if (-not [A]::IsZoomed($h) -and -not [A]::IsIconic($h)) { [A]::ShowWindow($h, 3) | Out-Null; Start-Sleep -Milliseconds 600; "actpid: the game's main window was not maximised: maximised again" | Add-Content (Join-Path $PSScriptRoot 'scan\steps.log') } }
    'pad' { Set-Content (Join-Path $PSScriptRoot 'scan\pad.txt') "pad $($a[1]) $($a[2])" -Encoding ascii; key 0x11 $false; key 0x10 $false; key 0x75 $false; Start-Sleep -Milliseconds 90; key 0x75 $true; key 0x10 $true; key 0x11 $true; Start-Sleep -Milliseconds ([int]$a[2] + 250) }  # pad:HEX:MS -> a simulated pad press ([dev] pad_sim=1, script=scan\pad.txt)
    'py' { "== $s $(Get-Date -Format HH:mm:ss.fff)" | Add-Content (Join-Path $PSScriptRoot 'scan\steps.log'); & python (Join-Path $PSScriptRoot ($a[1] + '.py')) $GamePid $a[2] 2>&1 | Add-Content (Join-Path $PSScriptRoot 'scan\steps.log') }  # py:SCRIPT:ARG -> python SCRIPT.py PID ARG, output to scan/steps.log
    'shot' { shot (Join-Path (Join-Path $PSScriptRoot 'shots') ($a[1] + '.png')) }  # shot:NAME -> shots/NAME.png (no drive letters: steps split on ':')
  }
}
"done"
