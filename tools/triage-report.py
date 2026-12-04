"""First look at a tester's Diagnose zip (2026-12-04, for the Sunday session). Reads the zip IN MEMORY (nothing is
extracted, no path inside it is used) and prints, per zip: the package and game version, the settings that matter,
each log's build / role / time span, then the problems first (crash-log exceptions, FAULTED / access violations,
ERR kinds, WRN kinds that tools/known-warnings.txt does not list) and the last line of every "summary" kind.
A zip from a tester is untrusted: keep it in its own new folder and run this with python -I:
    python -I tools/triage-report.py <report.zip> [<report2.zip> ...] [--grep REGEX]
--grep REGEX also prints every log line that matches (cut to 220 characters, at most 60 per log).
--sunday adds, per log, the evidence for each question of the Sunday list (docs/release/shared-world-playtest/
sunday-test-list-draft.txt): how many lines of that item's kinds, the first and the last. Items 2 and 3 are the
players' ears and eyes only; a zero count elsewhere means the log has nothing on it, not that it failed."""
import os, re, sys, zipfile
from collections import Counter, OrderedDict

HERE = os.path.dirname(os.path.abspath(__file__))
MAX_MEMBER = 300 * 1024 * 1024
TS = re.compile(r'^\[(\d\d:\d\d:\d\d\.\d{3})\] (INF|WRN|ERR|DBG) \[T\d+\] (.*)$')
SETTINGS = ('role=', 'transport=', 'join=', 'story_', 'quest_', 'lootr', 'knowledge', 'anti_grief', 'pvp',
            'friendly_fire', 'enemy_health', 'experimental', 'vanilla')
# The Sunday list's questions -> the log kinds that bear on each (matched against a line's text after its prefix).
SUNDAY = (
    (1, 'objects (break / lever / gate)', r'^(InteractionShare|GimmickEventDedup|GimmickUse)\b(?!: on \(| ON \()'),
    (2, "partner's voice", None),
    (3, 'fire / freeze / knock-down', None),
    (4, 'story step opens a place', r'^(LevelStateShare|StoryGate)\b(?! ON \()'),
    (5, 'arm wrestling after the friend left', r'arm wrestl|^Leave\b'),
    (6, 'voice chat', r'^Voice\b'),
    (7, 'fort retaken / battle', r'(?i)siege|blockade|reinforcement'),
    (8, 'protected person', r'^AntiGrief: (NPC 0x\w+ is (no longer )?protected|the guest.s hit on NPC .* dropped'
                            r'|on \|.*(protected NPCs [1-9]|dropped [1-9]))'),
    (9, 'Wait moves the clock', r'^Session2 clock push \[[^\]]*\] T2|^ClockProbe\b|SetFieldTime|TimeWrap'),
    # not on the list, but never seen on two games yet (B07): a boss met in normal play
    (10, 'a boss fight (B07, not on the list)', r'^Boss: (enemy|stage|dropping)'),
)
SUNDAY_RE = tuple((n, label, re.compile(rx) if rx else None) for n, label, rx in SUNDAY)
# A feature's start-up line ("LevelStateShare ON (level_state_share=1): ...", "Session2 clock push ON (...)") says
# only that it is on, not that its event happened: never counted as Sunday evidence.
SETTING_LINE = re.compile(r'^[\w ]{1,40}? (ON|on|off|OFF) \([a-z0-9_]+=')


def kind(text):
    """tools/wrn-kinds.sh's kind of a line's text: quoted names, hex and numbers taken out, 60 characters."""
    t = re.sub(r"(^| )'[^']*'", r"\1Q", text)
    t = re.sub(r'0x[0-9A-Fa-f]+', 'X', t)
    t = re.sub(r'[0-9]+(\.[0-9]+)?', 'N', t)
    return t[:60].rstrip()


def zero_counter(body, fm):
    """True when the fault word at fm is a counter reading 0: the first number within 24 characters after it is 0,
    or a 0 stands right before it."""
    after = re.search(r'(?<![\w.])\d+(?![\w.])', body[fm.end():fm.end() + 24])  # a plain count, not 0x12 / 1.5
    if after and after.group() == '0' and not re.search(r'[|;]', body[fm.end():fm.end() + after.start()]):
        return True
    return bool(re.search(r'(^|\D)0 $', body[:fm.start()]))


def known_kinds():
    p = os.path.join(HERE, 'known-warnings.txt')
    out = set()
    try:
        for line in open(p, encoding='utf-8'):
            line = line.rstrip('\r\n')
            if line and not line.startswith('#'):
                out.add(line.split(' ## ')[0].rstrip())
    except OSError:
        pass
    return out


def text_of(z, info):
    if info.file_size > MAX_MEMBER:
        return None
    return z.read(info).decode('utf-8-sig', 'replace')


def triage_log(name, text, known, grep, sunday=False):
    lines = text.splitlines()
    sun = {n: [0, None, None] for n, _, _ in SUNDAY_RE}  # count, first, last
    first = last = None
    build = role = version = None
    wrn, err = Counter(), Counter()
    wrn_ex, err_ex = {}, {}
    crashes, faults = Counter(), []
    crash_ex = {}
    summaries = OrderedDict()
    hits = []
    runs = 0
    for raw in lines:
        m = TS.match(raw)
        if not m:
            continue
        t, lvl, body = m.groups()
        first = first or t
        last = t
        if body.startswith('=== Crimson Desert Multiplayer') or body.startswith('=== Crimson Desert Seamless'):
            runs += 1
            build = body[:110]
        elif body.startswith('Role:'):
            role = body[:90]
        elif body.startswith('Host version:'):
            version = body[:60]
        if lvl == 'WRN' and '[dev]' not in body:
            k = kind(body)
            wrn[k] += 1
            wrn_ex.setdefault(k, '%s %s' % (t, body[:200]))
        elif lvl == 'ERR':
            k = kind(body)
            err[k] += 1
            err_ex.setdefault(k, '%s %s' % (t, body[:200]))
        if 'Crash log: exception' in body or (lvl == 'WRN' and re.match(r'GuestS3 crash capture.*exception 0x', body)):
            am = re.search(r'exception (0x[0-9A-F]+) at (\S+)', body)
            a = '%s at %s' % am.groups() if am else body[:60]
            crashes[a] += 1
            crash_ex.setdefault(a, '%s %s' % (t, body[:200]))
        # a fault word counts unless it is a zero counter: "FAULTED 0", "game faults passed on 0", "0 faulted", or the
        # crash recorder's own INF start-up lines ("GuestS3 crash capture ON: access violations ... are recorded"; its
        # real captures are WRN lines and stay in)
        if 'Crash log:' not in body and not (lvl == 'INF' and 'crash capture' in body) and any(
                not zero_counter(body, fm)
                for fm in re.finditer(r'FAULTED|faulted|access violations?|game faults?', body)):
            faults.append('%s %s' % (t, body[:200]))
        sm = re.match(r'([A-Z][\w]*(?: [\w\[\]]+)?) summary\b', body) or re.match(r'([A-Z][\w]*): on \|', body)
        if sm:
            summaries[sm.group(1)] = '%s %s' % (t, body[:260])
        if grep and grep.search(raw) and len(hits) < 60:
            hits.append(raw[:220])
        if sunday and not SETTING_LINE.match(body):
            for n, _, rx in SUNDAY_RE:
                if rx and rx.search(body):
                    s = sun[n]
                    s[0] += 1
                    s[1] = s[1] or '%s %s' % (t, body[:200])
                    s[2] = '%s %s' % (t, body[:200])
    print('  -- %s: %d lines, %s .. %s, %d run(s)' % (name, len(lines), first, last, runs))
    for x in (build, role, version):
        if x:
            print('     ' + x)
    if crashes:
        print("     crash-log exceptions (%d, by address; the mod's own guarded reads log these too: name each with the"
              " package's symbols before calling it a bug):" % sum(crashes.values()))
        for a, n in crashes.most_common(8):
            print('       %5d x %s' % (n, crash_ex[a]))
    if faults:
        print('     FAULTS / ACCESS VIOLATIONS (%d):' % len(faults))
        for f in faults[:6]:
            print('       ' + f)
    if err:
        print('     ERR kinds (%d lines):' % sum(err.values()))
        for k, n in err.most_common(8):
            print('       %5d x %s' % (n, err_ex[k]))
    new = [(k, n) for k, n in wrn.most_common() if k not in known]
    print('     WRN: %d lines, %d kinds, %d NOT in known-warnings.txt' % (sum(wrn.values()), len(wrn), len(new)))
    for k, n in new[:12]:
        print('       %5d x %s' % (n, wrn_ex[k]))
    if summaries:
        print('     last summary of each kind (%d):' % len(summaries))
        for s in summaries.values():
            print('       ' + s)
    if hits:
        print('     --grep matches (%d shown):' % len(hits))
        for h in hits:
            print('       ' + h)
    if sunday:
        print('     Sunday list, the log lines on each question:')
        for n, label, rx in SUNDAY_RE:
            c, first, last = sun[n]
            if not rx:
                print("       %d. %s: the players' own ears / eyes (nothing in the logs)" % (n, label))
                continue
            print('       %d. %s: %d line(s)' % (n, label, c))
            if c:
                print('          first ' + first)
                if c > 1:
                    print('          last  ' + last)


def triage(path, grep, sunday=False):
    print('== %s' % path)
    try:
        z = zipfile.ZipFile(path)
    except (OSError, zipfile.BadZipFile) as e:
        print('  not a readable zip: %s' % e)
        return
    infos = [i for i in z.infolist() if not i.is_dir()]
    print('  members: ' + ', '.join('%s (%d B)' % (i.filename, i.file_size) for i in infos))
    rep = next((i for i in infos if i.filename.lower().endswith('report.txt')), None)
    if rep:
        text = text_of(z, rep) or ''
        for line in text.splitlines()[:8]:
            if line.startswith(('Package:', 'Game exe version:', 'Windows:', 'Crimson Desert Seamless')):
                print('  ' + line[:150])
        sets = [l.strip() for l in text.splitlines() if l.strip().startswith(SETTINGS)]
        if sets:
            print('  settings: ' + ' | '.join(OrderedDict.fromkeys(sets)))
    known = known_kinds()
    for i in infos:
        if i.filename.lower().endswith('.log'):
            text = text_of(z, i)
            if text is None:
                print('  -- %s: over %d MB, skipped' % (i.filename, MAX_MEMBER >> 20))
                continue
            triage_log(i.filename, text, known, grep, sunday)


if __name__ == '__main__':
    args = sys.argv[1:]
    grep = None
    if '--grep' in args:
        k = args.index('--grep')
        grep = re.compile(args[k + 1])
        del args[k:k + 2]
    sunday = '--sunday' in args
    args = [a for a in args if a != '--sunday']
    if not args:
        print(__doc__)
        sys.exit(1)
    for a in args:
        triage(a, grep, sunday)
