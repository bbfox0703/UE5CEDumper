"""[FTEXT-DISPLAYED-2026-12-23] Is a text read as the game shows it? The engine itself is asked.

    uv run python tools/verify/text_displayed_live.py [--seconds 50] [--culture ja]
    uv run python tools/verify/text_displayed_live.py --string-tables

Headless, through the pipe. Every live object that has a TextProperty is walked; each text field's own bytes are handed to
KismetTextLibrary::Conv_TextToString, which returns what the engine displays, and that is compared with what walk_instance
said. Where the engine has TextIsFromStringTable, the texts that come from a string table are counted too. The run prints the game's language and how many of the texts are not plain ASCII: in English a translated text and
its source can be the same string, so a pass there proves less. --culture changes the language of the running game first
(SetCurrentLanguageAndLocale, not saved to its settings) and back at the end.

--string-tables asks for texts from the game's own string tables instead, where no object happens to hold one: the engine
makes each (TextFromStringTable), its bytes go into the text field of the engine's own test object for the length of one
walk, and the bytes that were there are written back.
"""
import argparse
import pathlib
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
sys.stdout.reconfigure(encoding="utf-8", errors="replace")
from pipe_client import PipeClient  # noqa: E402

KI, KT = "KismetInternationalizationLibrary", "KismetTextLibrary"


def data(reply):
    return reply.get("data", reply)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--seconds", type=float, default=50)
    ap.add_argument("--culture")
    ap.add_argument("--string-tables", action="store_true")
    ap.add_argument("--per-class", type=int, default=500, help="objects walked of one class")
    a = ap.parse_args()
    with PipeClient() as c:
        print("build", c.assert_build())
        c.ensure_scanned()

        def call(cls, func, **kw):
            r = c.request("invoke_function", class_name=cls, func_name=func, **kw)
            if not r.get("ok"):
                raise SystemExit("%s failed: %s" % (func, r.get("error")))
            if r.get("result") != 0:
                raise SystemExit("%s did not run: %s" % (func, r.get("error")))
            return r

        def text_of(reply):
            got = [x for x in reply.get("str_results", []) if x["name"] == "ReturnValue"]
            if not got or not (got[0]["read"] or got[0]["text"] == ""):
                raise SystemExit("the engine's own answer did not read: %s" % reply)
            return got[0]["text"]

        if a.string_tables:
            return string_tables(c, call, text_of)
        # An engine as old as 4.15 has no internationalization library to ask.
        known = data(c.request("find_object", path="/Script/Engine." + KI)).get("addr", "0x0") not in ("", "0x0")
        if a.culture and not known:
            raise SystemExit("this engine has no %s: its language cannot be changed from here" % KI)
        before = text_of(call(KI, "GetCurrentLanguage")) if known else "not known"
        print("UE %s, language %r" % (data(c.request("get_pointers")).get("ue_version"), before))
        if a.culture:
            call(KI, "SetCurrentLanguageAndLocale", str_params=[{"off": 0, "text": a.culture}])
            time.sleep(2)
            print("now", repr(text_of(call(KI, "GetCurrentLanguage"))))
        try:
            return compare(c, call, text_of, a)
        finally:
            if a.culture:
                call(KI, "SetCurrentLanguageAndLocale", str_params=[{"off": 0, "text": before}])
                print("put back", repr(text_of(call(KI, "GetCurrentLanguage"))))


def string_tables(c, call, text_of) -> int:
    lib = "KismetStringTableLibrary"

    def params(cls, func):
        at = data(c.request("find_object", path="/Script/Engine." + cls)).get("addr")
        for f in data(c.request("walk_functions", addr=at))["functions"] if at else []:
            if f["name"] == func:
                return {p["name"]: p for p in f["params"]}
        raise SystemExit("this engine has no %s.%s" % (cls, func))

    def mem(at, size):
        return bytes.fromhex(data(c.request("read_mem", addr="0x%X" % at, size=size))["bytes"]) if size else b""

    def array(reply, off):
        raw = bytes.fromhex(reply["result_hex"])
        return int.from_bytes(raw[off:off + 8], "little"), int.from_bytes(raw[off + 8:off + 12], "little")

    at, n = array(call(lib, "GetRegisteredStringTables"), 0)
    make = params(KT, "TextFromStringTable")
    keys_of = params(lib, "GetKeysFromStringTable")
    name = make["TableId"]["size"]
    names = [mem(at + i * name, name) for i in range(n)]
    print("%d string tables registered" % n)
    home = [o for o in data(c.request("find_instances", class_name="TextPropertyTestObject", limit=4))["instances"]
            if o["class"] == "TextPropertyTestObject"][0]

    def field():
        return next(f for f in data(c.request("walk_instance", addr=home["addr"]))["fields"] if f["name"] == "DefaultedText")

    here = field()
    spot, size = int(home["addr"], 16) + here["offset"], here["size"]
    was = mem(spot, size)
    good, wide, bad = 0, 0, []
    try:
        for table in names:
            kat, kn = array(call(lib, "GetKeysFromStringTable", params_hex=table.hex()), keys_of["ReturnValue"]["offset"])
            for i in range(min(kn, 12)):
                head = mem(kat + i * 16, 16)
                key = mem(int.from_bytes(head[:8], "little"), 2 * (int.from_bytes(head[8:12], "little") - 1)).decode("utf-16-le")
                made = bytes.fromhex(call(KT, "TextFromStringTable", params_hex=table.hex(),
                                          str_params=[{"off": make["Key"]["offset"], "text": key}])["result_hex"])
                text = made[make["ReturnValue"]["offset"]:][:size]
                shown = text_of(call(KT, "Conv_TextToString", params_hex=text.hex()))
                c.request("write_mem", addr="0x%X" % spot, bytes=text.hex())
                read = field()
                read = read.get("str_value", read.get("value", ""))
                c.request("write_mem", addr="0x%X" % spot, bytes=was.hex())
                if read == shown or (read == "(empty)" and not shown):
                    good += 1
                    wide += not shown.isascii()
                else:
                    bad.append((key, read, shown))
    finally:
        c.request("write_mem", addr="0x%X" % spot, bytes=was.hex())
        print("the test object holds its own text again:", mem(spot, size) == was)
    print("%d string-table texts read as shown (%d not ASCII), %d differ" % (good, wide, len(bad)))
    for b in bad[:12]:
        print("  key %r\n     read  %r\n     shown %r" % b)
    return 1 if bad or not good else 0


def compare(c, call, text_of, a) -> int:
    end, tabled = time.time() + a.seconds, 0
    lib = data(c.request("find_object", path="/Script/Engine." + KT))
    asks_table = any(f["name"] == "TextIsFromStringTable"
                     for f in data(c.request("walk_functions", addr=lib["addr"]))["functions"])
    props = data(c.request("search_properties", query="", types=["TextProperty"], limit=5000, game_only=False))["results"]
    classes = {p["defining_class_name"] for p in props}
    seen, same, wide, empty, bad, objects, refused = set(), 0, 0, 0, [], set(), []
    for cls in sorted(classes):
        if time.time() > end:
            print("time is up; classes are read in name order")
            break
        for o in data(c.request("find_instances", class_name=cls, limit=a.per_class))["instances"]:
            if o["addr"] in objects or time.time() > end:
                continue
            objects.add(o["addr"])
            walk = data(c.request("walk_instance", addr=o["addr"]))
            if walk.get("is_definition"):
                continue            # a class object: its fields are declarations, there is no text behind them
            for f in walk.get("fields", []):
                if f.get("type") != "TextProperty":
                    continue
                at = int(o["addr"], 16) + f["offset"]
                raw = data(c.request("read_mem", addr="0x%X" % at, size=f["size"])).get("bytes", "")
                if at in seen or not raw or not int(raw[:16], 16):
                    continue
                seen.add(at)
                reply = c.request("invoke_function", class_name=KT, func_name="Conv_TextToString", params_hex=raw)
                if reply.get("result") != 0:
                    # The engine cannot read it either; what we make of it is printed, and one is enough of them.
                    refused.append((o["class"], o["name"], f["name"], raw, f.get("str_value", f.get("value", "")), reply.get("error")))
                    if len(refused) > 2:
                        raise SystemExit("the engine refuses these texts: %s" % refused)
                    continue
                shown = text_of(reply)
                read = f.get("str_value", f.get("value", ""))
                if shown and asks_table:
                    r = c.request("invoke_function", class_name=KT, func_name="TextIsFromStringTable", params_hex=raw)
                    tabled += r.get("result") == 0 and int(r["result_hex"][f["size"] * 2:][:2] or "0", 16) & 1
                if read in ("(empty)", "") and shown == "":
                    empty += 1
                elif read == shown:
                    same += 1
                    wide += not shown.isascii()
                else:
                    bad.append((o["class"], o["name"], f["name"], read, shown))
    print("%d objects, %d texts: %d read as shown (%d of them not ASCII), %d empty in both, %d differ"
          % (len(objects), len(seen), same, wide, empty, len(bad)))
    print("from a string table: %s" % (tabled if asks_table else "this engine cannot be asked"))
    for r in refused:
        print("  the engine faults on %s %s.%s  bytes %s  we read %r  (%s)" % r)
    for b in bad[:12]:
        print("  %s %s.%s\n     read  %r\n     shown %r" % b)
    return 1 if bad or not same else 0


if __name__ == "__main__":
    sys.exit(main())
