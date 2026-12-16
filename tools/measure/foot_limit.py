"""foot_limit.py OUT: the runs of foot_limit.sh, one folder a limit of the ankle in OUT, each against the smallest.
Falls after a push, run by run and seed by seed against the smallest limit (sign test over the runs that differ), the
push windows by how far a foot went past a cone of 25 degrees in the 2 s after the push, and the same push from the same
state: both limits compute the same bits until a foot first goes where only the wider lets it, so the pushes before
that, and the first after, start alike in both."""
import glob, math, os, re, sys
O = sys.argv[1]
VARIANTS = sorted((d for d in os.listdir(O) if os.path.isdir(os.path.join(O, d)) and d.replace(".", "").isdigit()), key=float)
BASE = VARIANTS[0]
SEEDS = sorted({int(re.match(r"[pr](\d+)_", os.path.basename(f)).group(1)) for f in glob.glob(f"{O}/{BASE}/*.out")})
OLD, NEW = SEEDS[: len(SEEDS) // 2], SEEDS[len(SEEDS) // 2 :]

def load(v):
    runs = {}
    for f in glob.glob(f"{O}/{v}/*.out"):
        txt = open(f).read()
        if "bones at the end" not in txt:
            continue
        name = os.path.basename(f)[:-4]
        seed = int(re.match(r"[pr](\d+)_", name).group(1))
        a = [l for l in txt.splitlines() if l.startswith("all ")][0]
        num = lambda k: int(re.search(k + r" (\d+)", a).group(1))
        flt = lambda k: float(re.search(k + r" +([0-9.]+)", a).group(1))
        recs = []
        for l in txt.splitlines():
            if l.startswith("pushrec "):
                _, i, h, foot, fell = l.split()
                recs.append((int(i), h, float(foot), int(fell)))
        fr = [l for l in txt.splitlines() if l.startswith("footrun ")]
        fp, fu = (int(x) for x in fr[0].split()[1:]) if fr else (0, 0)
        runs[name] = dict(seed=seed, after=num("falls after a push"), pushes=num("pushes"), catches=num("catches"),
                          fell=num("fell"), past=flt("past"), error=flt("error"), recs=recs, footpast=fp, footupd=fu)
    return runs

def binom_two_sided(k, n):
    if n == 0:
        return 1.0
    k = min(k, n - k)
    p = sum(math.comb(n, i) for i in range(0, k + 1)) / 2.0 ** n
    return min(1.0, 2 * p)

R = {v: load(v) for v in VARIANTS}
print("runs done:", {v: len(R[v]) for v in VARIANTS})
print()
print("falls after a push / pushes (rate), per seed set")
for v in VARIANTS:
    line = f"  {v:>2} deg:"
    for label, seeds in (("first half of the seeds", OLD), ("second half", NEW), ("all", OLD + NEW)):
        rs = [r for r in R[v].values() if r["seed"] in seeds]
        a = sum(r["after"] for r in rs); p = sum(r["pushes"] for r in rs)
        line += f"  {label}: {a} / {p} ({100.0 * a / p if p else 0:.2f} %, {len(rs)} runs)"
    print(line)
print()
for v in VARIANTS:
    rs = list(R[v].values())
    n = len(rs) or 1
    fp = sum(r["footpast"] for r in rs); fu = sum(r["footupd"] for r in rs)
    print(f"  {v:>2} deg: catches {sum(r['catches'] for r in rs)}, fell (updates lying) {sum(r['fell'] for r in rs)}, "
          f"past {sum(r['past'] for r in rs) / n:.2f} %, error {sum(r['error'] for r in rs) / n:.4f} m, "
          f"tracked updates with a foot past 25: {fp} of {fu} ({100.0 * fp / fu if fu else 0:.2f} %)")
print()
print(f"paired against {BASE}, run by run and seed by seed")
for v in VARIANTS[1:]:
    common = sorted(set(R[BASE]) & set(R[v]))
    up = sum(1 for k in common if R[v][k]["after"] > R[BASE][k]["after"])
    down = sum(1 for k in common if R[v][k]["after"] < R[BASE][k]["after"])
    same = len(common) - up - down
    seeds = sorted(set(R[BASE][k]["seed"] for k in common))
    su = sd = 0
    for s in seeds:
        a = sum(R[BASE][k]["after"] for k in common if R[BASE][k]["seed"] == s)
        b = sum(R[v][k]["after"] for k in common if R[v][k]["seed"] == s)
        su += b > a; sd += b < a
    print(f"  {v} vs {BASE}: {len(common)} runs, more falls in {up}, fewer in {down}, same {same}, sign test p = "
          f"{binom_two_sided(up, up + down):.3f}; seeds more {su}, fewer {sd}, p = {binom_two_sided(su, su + sd):.3f}")
print()
print("push windows by how far a foot went past 25 degrees in the 2 s after the push (or until the fall): windows, falls, rate")
bins = [(-1e9, 0.0, "within 25"), (0.0, 2.0, "0-2 past"), (2.0, 5.0, "2-5 past"), (5.0, 10.0, "5-10 past"), (10.0, 1e9, ">10 past")]
for v in VARIANTS:
    recs = [r for run in R[v].values() for r in run["recs"]]
    line = f"  {v:>2} deg:"
    for lo, hi, label in bins:
        sel = [r for r in recs if lo < r[2] <= hi] if lo > -1e8 else [r for r in recs if r[2] <= hi]
        f = sum(r[3] for r in sel)
        line += f"  {label}: {len(sel)} / {f} ({100.0 * f / len(sel) if sel else 0:.2f} %)"
    print(line)
print()
print("the same push from the same state (hash before the push alike in both), up to the first that is not alike")
for v in VARIANTS[1:]:
    table = {(0, 0): 0, (0, 1): 0, (1, 0): 0, (1, 1): 0}
    differ_window = 0; diverged_runs = 0; first_falls = []
    for k in sorted(set(R[BASE]) & set(R[v])):
        a, b = R[BASE][k]["recs"], R[v][k]["recs"]
        for ra, rb in zip(a, b):
            if ra[1] != rb[1]:
                diverged_runs += 1
                break
            table[(ra[3], rb[3])] += 1
            if ra[2] != rb[2]:
                differ_window += 1
                if ra[3] != rb[3]:
                    first_falls.append((k, ra[0], ra[2], rb[2], ra[3], rb[3]))
    print(f"  {v} vs {BASE}: same-start windows {sum(table.values())}, of them the foot went elsewhere in {differ_window}; "
          f"fell in neither {table[(0, 0)]}, only at {BASE} {table[(1, 0)]}, only at {v} {table[(0, 1)]}, in both {table[(1, 1)]}; "
          f"runs that came apart {diverged_runs}")
    for x in first_falls[:20]:
        print("     ", x)
