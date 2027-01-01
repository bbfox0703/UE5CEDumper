"""[INVOKE-CLASS-PATH-2027-01-01] [BOOKMARK-DT-RESTART-2027-01-01] Two lookups that must survive a live game.

    uv run python tools/verify/invoke_class_path_live.py --out out/tables1.json                     # first run of the game
    uv run python tools/verify/invoke_class_path_live.py --against out/tables1.json                 # after a game restart

Headless, through the pipe. Run one (either form): invoke_function with `class_path` -- every path list_all_functions
gives for a class that has the function is accepted, and the object it picks is of the class at that path or below it; a
path with no class there is refused and nothing is called; class names that several loaded classes share are tried by
each path. The function only reads (K2_GetActorLocation).
`--out` records every DataTable by name; `--against` finds each again the way a bookmark does (class and name, exact),
and says how many moved, so a pass on an unmoved address is not taken for one.
"""
import argparse
import collections
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from pipe_client import PipeClient  # noqa: E402

FUNC = "K2_GetActorLocation"


def data(reply):
    return reply.get("data", reply)


def supers(c, addr, memo):
    """The class at addr and every class above it."""
    if addr not in memo:
        d = data(c.request("walk_class", addr=addr))
        up = d.get("super_addr") or d.get("class", {}).get("super_addr") or "0x0"
        memo[addr] = {addr} | (supers(c, up, memo) if int(up, 16) else set())
    return memo[addr]


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out")
    ap.add_argument("--against")
    ap.add_argument("--max-classes", type=int, default=60, help="how many Actor classes to invoke by path")
    a = ap.parse_args()
    bad = []

    def check(name, ok, got=""):
        print(("  PASS  " if ok else "  FAIL  ") + name + ("" if ok else "   got: %s" % got))
        if not ok:
            bad.append(name)

    with PipeClient() as c:
        print("build", c.assert_build())
        c.ensure_scanned()
        rows = data(c.request("list_all_functions", game_only=False, limit=100000))["functions"]
        classes = {r["class_addr"]: (r["class_name"], r["class_path"]) for r in rows}
        actor = next(ad for ad, (n, p) in classes.items() if n == "Actor")
        memo = {}
        actors = [ad for ad in classes if actor in supers(c, ad, memo)]
        names = collections.defaultdict(list)
        for ad, (n, _) in classes.items():
            names[n.lower()].append(ad)
        twins = [ad for g in names.values() if len(g) > 1 for ad in g]
        print("%d classes with functions, %d of them actors, %d share a name" % (len(classes), len(actors), len(twins)))

        picked = wrong = none = 0
        for ad in ([t for t in twins if t in actors] + actors)[:a.max_classes]:
            n, p = classes[ad]
            r = c.request("invoke_function", class_name=n, class_path=p, func_name=FUNC)
            if not r.get("ok"):
                none += "No instance found" in r.get("error", "")
                wrong += "No instance found" not in r.get("error", "")
                continue
            picked += 1
            if ad not in supers(c, data(r)["instance_class_addr"], memo):
                wrong += 1
                print("    %s picked %s" % (p, data(r).get("instance_class_name")))
        check("each object is of the class at its path (%d picked, %d classes with no object)" % (picked, none),
              wrong == 0 and picked > 0, "%d wrong" % wrong)
        r = c.request("invoke_function", class_name="Actor", class_path="/Script/Nowhere.Actor", func_name=FUNC)
        check("a path with no class is refused, though the name has one",
              not r.get("ok") and "No class is loaded at" in r.get("error", ""), r)

        def tables(**kw):
            return data(c.request("find_instances", class_name="DataTable", exact_match=True, limit=5000, **kw))["instances"]

        if a.out:
            keep = []
            for t in tables():
                w = c.request("walk_datatable_rows", addr=t["addr"])
                if w.get("ok"):
                    d = data(w)
                    keep.append({"name": t["name"], "addr": t["addr"], "struct": d["row_struct_name"],
                                 "rows": [x["row_name"] for x in d["rows"]]})
            pathlib.Path(a.out).write_text(json.dumps(keep), encoding="utf-8")
            print("recorded %d table(s)" % len(keep))
        if a.against:
            old = json.loads(pathlib.Path(a.against).read_text(encoding="utf-8"))
            moved = found = 0
            for t in old:
                hit = [x for x in tables(name_filter=t["name"]) if x["name"] == t["name"]]
                if len(hit) != 1:
                    print("    %s: %d of the name" % (t["name"], len(hit)))
                    continue
                d = data(c.request("walk_datatable_rows", addr=hit[0]["addr"]))
                same = d["row_struct_name"] == t["struct"] and set(t["rows"]) <= {x["row_name"] for x in d["rows"]}
                found += same
                moved += hit[0]["addr"] != t["addr"]
            check("every table is found again by its name, with its rows (%d of %d, %d moved)" % (found, len(old), moved),
                  found == len(old) > 0 and moved > 0)
    print("FAILED: %s" % ", ".join(bad) if bad else "all passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
