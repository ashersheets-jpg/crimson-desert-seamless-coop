"""Window states for the background-stall test (csbg), from actpid: py:winsize:ARG (actpid passes this copy's pid).
  half         this copy's window restored and moved to the right half of the screen (the other copy stays visible)
  max          this copy's window maximised again
  minother     the OTHER CrimsonDesert.exe copy's window minimised
  restoreother the other copy's window restored (SW_RESTORE) and maximised
Prints what it did (actpid appends it to scan/steps.log). Never clicks, never types."""
import ctypes
import ctypes.wintypes as wt
import subprocess
import sys
import time

u32 = ctypes.windll.user32
SW_MAXIMIZE, SW_MINIMIZE, SW_RESTORE = 3, 6, 9


def windows_of(pid):
    found = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def cb(h, _):
        p = wt.DWORD()
        u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h):
            r = wt.RECT()
            u32.GetWindowRect(h, ctypes.byref(r))
            found.append(((r.right - r.left) * (r.bottom - r.top), h))
        return True

    u32.EnumWindows(cb, 0)
    found.sort(reverse=True)
    return [h for _, h in found]


def game_pids():
    out = subprocess.run(['tasklist', '/FI', 'IMAGENAME eq CrimsonDesert.exe', '/FO', 'CSV', '/NH'],
                         capture_output=True, text=True).stdout
    pids = []
    for line in out.splitlines():
        parts = [p.strip('"') for p in line.split('","')]
        if len(parts) > 1 and parts[1].isdigit():
            pids.append(int(parts[1]))
    return pids


def titled_windows(pid):
    """(hwnd, title, rect) of this pid's visible top-level windows."""
    out = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def cb(h, _):
        p = wt.DWORD()
        u32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u32.IsWindowVisible(h):
            buf = ctypes.create_unicode_buffer(256)
            u32.GetWindowTextW(h, buf, 256)
            r = wt.RECT()
            u32.GetWindowRect(h, ctypes.byref(r))
            out.append((h, buf.value, (r.left, r.top, r.right, r.bottom)))
        return True

    u32.EnumWindows(cb, 0)
    return out


def fixmain(pid, stamp):
    """2026-11-23 (pp48-crime, cs105b, cs106b, pp49-xess, pp51-farfight / newsavec): with Discord's overlay popup up
    at Start Co-op the host's 'Crimson Desert' window sits away from the screen's corner (1696, 1019) and the lobby
    keys miss its menu; put back once, it was away again in the next shot. So: up to 12 s, every 0.5 s, a 'Crimson
    Desert' window of this pid away from the corner is moved to it and maximised, until none has been away for 3 s in
    a row. Prints each fix and the outcome; nothing in the usual case (no window away at the first look)."""
    t0 = time.time()
    calm_since = None
    fixes = 0
    while time.time() - t0 < 12.0:
        away = [(h, t, rc) for h, t, rc in titled_windows(pid) if t == 'Crimson Desert' and (rc[0] > 64 or rc[1] > 64)]
        if not away:
            if fixes == 0:
                return  # the usual case
            calm_since = calm_since or time.time()
            if time.time() - calm_since >= 3.0:
                break
        else:
            calm_since = None
            for h, title, rc in away:
                u32.ShowWindow(h, SW_RESTORE)
                time.sleep(0.2)
                u32.SetWindowPos(h, 0, 0, 0, u32.GetSystemMetrics(0), u32.GetSystemMetrics(1), 0x0004 | 0x0040)
                time.sleep(0.2)
                u32.ShowWindow(h, SW_MAXIMIZE)
                fixes += 1
                print('winsize fixmain at %s: pid %d window 0x%X %r was at %r: moved and maximised (fix %d, %.1f s)'
                      % (stamp, pid, h, title, rc, fixes, time.time() - t0))
        time.sleep(0.5)
    left = [(t, rc) for h, t, rc in titled_windows(pid) if t == 'Crimson Desert' and (rc[0] > 64 or rc[1] > 64)]
    print('winsize fixmain at %s: pid %d: %d fix(es) in %.1f s; %s' % (
        stamp, pid, fixes, time.time() - t0, 'the window stays at the corner' if not left else 'STILL AWAY: %r' % left))

def main():
    pid, arg = int(sys.argv[1]), sys.argv[2]
    stamp = time.strftime('%H:%M:%S')
    if arg == 'fixmain':
        fixmain(pid, stamp)
        return
    if arg == 'list':
        for h, title, rc in titled_windows(pid):
            print('winsize list at %s: pid %d window 0x%X %r %r' % (stamp, pid, h, title, rc))
        return
    if arg in ('half', 'max'):
        ws = windows_of(pid)
        if not ws:
            print('winsize %s: no window for pid %d' % (arg, pid))
            return
        h = ws[0]
        if arg == 'half':
            sw, sh = u32.GetSystemMetrics(0), u32.GetSystemMetrics(1)
            u32.ShowWindow(h, SW_RESTORE)
            time.sleep(0.5)
            u32.SetWindowPos(h, 0, sw // 2, 0, sw // 2, sh // 2, 0x0004 | 0x0010)  # NOZORDER | NOACTIVATE
        else:
            u32.ShowWindow(h, SW_MAXIMIZE)
        time.sleep(1.0)
        r = wt.RECT()
        u32.GetWindowRect(h, ctypes.byref(r))
        print('winsize %s at %s: pid %d window now (%d, %d)-(%d, %d)' % (arg, stamp, pid, r.left, r.top, r.right, r.bottom))
        return
    others = [p for p in game_pids() if p != pid]
    if not others:
        print('winsize %s: no other copy' % arg)
        return
    ws = windows_of(others[0])
    if not ws:
        print('winsize %s: no window for the other copy (pid %d)' % (arg, others[0]))
        return
    if arg == 'minother':
        u32.ShowWindow(ws[0], SW_MINIMIZE)
    elif arg == 'restoreother':
        u32.ShowWindow(ws[0], SW_RESTORE)
        time.sleep(0.5)
        u32.ShowWindow(ws[0], SW_MAXIMIZE)
    time.sleep(1.0)
    print('winsize %s at %s: the other copy (pid %d) iconic %d' % (arg, stamp, others[0], u32.IsIconic(ws[0])))


if __name__ == '__main__':
    main()
