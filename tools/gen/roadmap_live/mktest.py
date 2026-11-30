# Builds test.html: the roadmap page under a small stand-in for the dashboard runtime (dash + d3.timeFormat).
import json, os, glob

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
tasks = [json.load(open(p, encoding="utf-8")) for p in sorted(glob.glob(os.path.join(OUT, "task-*.json")))]
logs = [json.load(open(p, encoding="utf-8")) for p in sorted(glob.glob(os.path.join(OUT, "log-*.json")))]
status = json.load(open(os.path.join(OUT, "status.json"), encoding="utf-8"))
page = open(os.path.join(HERE, "index.html"), encoding="utf-8").read()

STUB = """
<style>:root{--color-fg:#eee;--color-fg-muted:#aaa;--color-bg:#1e1f24;--color-panel:#26272d;--color-border-line:#3a3b42;
--color-ok:#5c5;--color-warn:#db5;--color-bad:#d55;--cds-font-size-caption:12px;--cds-font-size-body:15px;
--cds-font-size-heading:18px;--cds-font-size-title:28px;--cds-font-weight-medium:600;--cds-gap-xs:4px;--cds-gap-sm:8px;
--cds-gap-md:12px;--cds-gap-lg:20px;--cds-pad-sm:8px;--cds-pad-lg:16px;--cds-radius:8px;}
body{background:var(--color-bg);margin:0;padding:16px;font-family:sans-serif}
.dash-skeleton{outline:2px dashed red}</style>
<script>
window.__errors = [];
window.addEventListener('error', (e) => window.__errors.push(String(e.message)));
const SRC = { tasks: %TASKS%, status: [%STATUS%], log: %LOGS% };
const CALCS = {}; const DRAWS = {};
window.d3 = { timeFormat: () => (d) => d.toISOString().slice(0, 16).replace('T', ' ') };
window.dash = {
  colors: ['#5b9bd5'],
  calc(id, o) { CALCS[id] = o; },
  data(id) {
    if (SRC[id]) { const rows = SRC[id].map((r, i) => Object.assign({ id: 'r' + i }, r)); return { status: 'ok', data: rows }; }
    if (CALCS[id]) { const c = CALCS[id]; return { status: 'ok', data: c.fn(...c.inputs.map((i) => dash.data(i).data)) }; }
    return { status: 'missing', data: [] };
  },
  draw(name, f) {
    if (f === undefined) { return runDraw(name); }
    DRAWS[name] = { f, made: new Map() };
  },
};
function runDraw(name) {
  const d = DRAWS[name]; if (!d) return;
  document.querySelectorAll('[data-draw="' + name + '"]').forEach((el) => {
    try {
      if (typeof d.f === 'function') d.f(el);
      else { if (!d.made.has(el)) d.made.set(el, d.f.mount(el)); d.f.update(el, d.made.get(el)); }
    } catch (e) { window.__errors.push(name + ': ' + e.message); }
  });
}
window.addEventListener('load', () => { Object.keys(DRAWS).forEach(runDraw); window.__done = true; });
</script>
"""
stub = (STUB.replace("%TASKS%", json.dumps(tasks, ensure_ascii=False))
        .replace("%STATUS%", json.dumps(status, ensure_ascii=False))
        .replace("%LOGS%", json.dumps(logs, ensure_ascii=False)))
with open(os.path.join(HERE, "test.html"), "w", encoding="utf-8") as f:
    f.write("<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>" + stub + "<div id=dash-root>" + page + "</div>")
print("ok", len(tasks), len(logs))
