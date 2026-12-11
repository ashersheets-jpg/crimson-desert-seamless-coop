"""Apply only after cs150d passes (B13 versus arm wrestling): the checklist step "versus" from
build/scratch-keep/versus_step.txt into tools/prepost.sh (before `summary)`, its name in the header list, 31 -> 32) and
docs/tests/RELEASE-CHECKLIST.md (the step list and the table row after the door row). Keeps each file's line endings."""
import pathlib
R = pathlib.Path(r"C:\Users\asher\CrimsonDesert-SeamlessCoop")


def edit(path, pairs):
    raw = path.read_bytes().decode("utf-8")
    crlf = "\r\n" in raw
    s = raw.replace("\r\n", "\n")
    for old, new in pairs:
        assert s.count(old) == 1, (path.name, old[:60])
        s = s.replace(old, new)
    if crlf:
        s = s.replace("\n", "\r\n")
    path.write_bytes(s.encode("utf-8"))


V = (R / "build/scratch-keep/versus_step.txt").read_text(encoding="utf-8").replace("\r\n", "\n")
lines = V.split("\n")
start = next(i for i, l in enumerate(lines) if l.startswith("versus)"))
block = "\n".join(lines[start:]).rstrip("\n") + "\n"
row = " ".join(l[1:].strip() for l in lines[3:start] if l.startswith("#")).strip()
assert row.startswith("| versus |") and row.endswith("|"), row[:80]

edit(R / "tools/prepost.sh", [
    ("door | armwrest |\n", "door | armwrest | versus |\n"),
    ("summary)\n  cat \"$R\";", block + "summary)\n  cat \"$R\";"),
    ("(31 in the list)", "(32 in the list)"),
])

C = R / "docs/tests/RELEASE-CHECKLIST.md"
s = C.read_bytes().decode("utf-8").replace("\r\n", "\n")
door = next(l for l in s.split("\n") if l.startswith("| door |"))
edit(C, [
    ("shop armwrest door farfight", "shop armwrest versus door farfight"),
    ("then `summary` (31 steps;", "then `summary` (32 steps;"),
    (door + "\n", door + "\n" + row + "\n"),
])
print("ok")
