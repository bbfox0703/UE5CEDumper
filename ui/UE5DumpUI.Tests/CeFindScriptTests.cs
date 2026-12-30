using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [CEXML-FIND-ENTRY] 2026-12-18 The Find entry a CE XML export can put in each array, map and set, run on Cheat
/// Engine's own Lua VM against a model of CE's address list. Ticked, it asks for text and selects the first record
/// after it in its group, nested ones included, whose name or value holds the text; it opens the groups down to it,
/// then unticks itself. It finds its group through <c>memrec.Parent</c>, so a copy pasted into any other group searches
/// that group. The model has what the script touches: a record's Description, Value, Type, Count, Child[], Parent,
/// IsGroupHeader, drop-down list, Active and Collapsed, and the address list's selection and tree view.
/// </summary>
public class CeFindScriptTests
{
    /// <summary>Run <paramref name="cases"/> after the model, with UE5_DEBUG at <paramref name="debug"/>. The cases
    /// call <c>run(answer, self, syntaxcheck)</c>, then <c>check</c> / <c>eq</c>.</summary>
    private static void RunCases(string cases, int debug = 0)
    {
        string script = CeFindScriptGenerator.Build();
        Assert.DoesNotContain("]=====]", script);
        string lua = $$$"""
            UE5_DEBUG = {{{debug}}}
            local realprint = print
            local passed = 0
            function check(cond, msg)
              if not cond then error("FAIL: " .. tostring(msg), 2) end
              passed = passed + 1
            end
            function eq(got, want, msg)
              check(got == want, string.format("%s: got %s, want %s", msg, tostring(got), tostring(want)))
            end

            local SCRIPT = [=====[
            {{{script}}}
            ]=====]

            -- The [ENABLE] {$lua} block, as CE hands it over.
            local function enableBlock(s)
              local lines, inEnable, inLua = {}, false, false
              for line in (s .. "\n"):gmatch("(.-)\r?\n") do
                local l = line:match("^%s*(.-)%s*$")
                if l:upper() == "[ENABLE]" then inEnable = true
                elseif l:upper() == "[DISABLE]" then inEnable = false
                elseif inEnable and l:lower() == "{$lua}" then inLua = true
                elseif inEnable and l:lower() == "{$asm}" then inLua = false
                elseif inEnable and inLua then lines[#lines + 1] = line end
              end
              return "local syntaxcheck,memrec=...\n" .. table.concat(lines, "\n")
            end
            local chunk = assert(load(enableBlock(SCRIPT), "=find"))

            -- ---------------------------------------------------------------- CE
            printed, engineClosed, messages, answers, queried, offered = {}, 0, {}, {}, 0, nil
            print = function(...)
              local t = {}
              for i = 1, select("#", ...) do t[i] = tostring((select(i, ...))) end
              printed[#printed + 1] = table.concat(t, "\t")
            end
            getLuaEngine = function() return { Close = function() engineClosed = engineClosed + 1 end } end
            synchronize = function(fn) return fn() end
            showMessage = function(m) messages[#messages + 1] = m end
            inputQuery = function(caption, prompt, initial)
              queried = queried + 1
              offered = initial
              return table.remove(answers, 1)
            end
            vtAutoAssembler = 11

            local ids, nextId = {}, 0x1000
            userDataToInteger = function(u) return ids[u] end

            timers = {}
            createTimer = function(_, enabled)
              local t = { Enabled = enabled ~= false, Interval = 1000 }
              t.destroy = function() t.dead = true end
              timers[#timers + 1] = t
              return t
            end
            function pump()
              for _, t in ipairs({ table.unpack(timers) }) do
                if not t.dead and t.Enabled and t.OnTimer then t.OnTimer(t) end
              end
            end

            local all = {}
            seq = 0
            selected, shownNode = nil, nil
            local function record(desc, props)
              local r = props or {}
              r.Description, r.Type = desc, r.Type or 0
              r.Active, r.Collapsed, r.IsGroupHeader = false, true, r.IsGroupHeader or false
              r.kids = {}
              r.Child = setmetatable({}, { __index = function(_, i) return r.kids[i + 1] end })
              ids[r] = nextId; nextId = nextId + 0x10
              all[#all + 1] = r
              return setmetatable(r, { __index = function(t, k)
                if k == "Count" then return #rawget(t, "kids") end
                -- CE recomputes a record's address when CurrentAddress is read; a child at "+X" reads through its
                -- parent's last computed address, so the order of these reads is recorded.
                if k == "CurrentAddress" then seq = seq + 1 rawset(t, "fresh", seq) return ids[t] end
                if k == "Value" and rawget(t, "valueFn") then return rawget(t, "valueFn")(t) end
                return nil
              end })
            end
            local function add(parent, child) child.Parent = parent; parent.kids[#parent.kids + 1] = child; return child end
            local function group(desc) return record(desc, { IsGroupHeader = true }) end
            local function leaf(desc, value) local r = record(desc); r.Value = value; return r end
            local function dropDown(r, items)
              local values, names = {}, {}
              for i, p in ipairs(items) do values[i - 1], names[i - 1] = p[1], p[2] end
              r.DropDownCount, r.DropDownValue, r.DropDownDescription = #items, values, names
              return r
            end

            local list = { setSelectedRecord = function(r) selected = r end, List = {} }
            setmetatable(list.List, { __index = function(_, k)
              if k == "Selected" and selected ~= nil then
                return { makeVisible = function() shownNode = selected end }
              end
            end })
            getAddressList = function() return list end

            -- ---------------------------------------------------------------- the table
            outer = group("Player")
            root = add(outer, group("Inventory"))
            before = add(root, leaf("Before", "bone before"))
            find = add(root, record("Find", { Type = vtAutoAssembler }))
            e0 = add(root, group("[0] Recipe_Sword"))          -- a map entry: an FName key's name is in the Description
            k0 = add(e0, leaf("Key", "1234"))
            v0 = add(e0, leaf("Value", "7"))
            e1 = add(root, group("[1]"))
            inner = add(e1, record("Bonetown script", { Type = vtAutoAssembler, Value = "Bonetown" }))
            n1 = add(e1, leaf("Name", "Bonetown"))
            kind1 = add(e1, dropDown(leaf("Kind", "0"), { { "0", "HeartPiece" }, { "1", "Silk" } }))
            e2 = add(root, group("[2]"))
            j2 = add(e2, leaf("Town", "テスト村"))
            c2 = add(e2, leaf("Memo", "漢字 Note"))
            empty2 = add(e2, group("empty group"))
            e15 = add(root, group("[15]"))
            add(e15, leaf("Label", "??"))
            v15 = add(e15, leaf("Count", "150"))
            -- Its value is right only when every record above it had its address recomputed, top down.
            moved = add(e15, record("Where"))
            moved.valueFn = function(t)
              local p, last = t.Parent, math.huge
              while p ~= nil do
                local f = rawget(p, "fresh")
                if f == nil or f >= last then return "stale" end
                last, p = f, p.Parent
              end
              return "Moved here"
            end
            -- The exporter's offset and type labels, as the Options switches add them.
            e4 = add(root, group("[4] (10)"))
            add(e4, leaf("Amount", "3"))
            e5 = add(root, group("[5] (14, FItem)"))
            ten = add(e5, leaf("Amount", "10"))
            -- A flattened row and a pointer leaf carry the labels inside the name, not only at its end.
            add(root, leaf("[6] (30) ▸ Damage (8)", "2"))
            add(root, leaf("Owner (100, AActor) (shared)", "x"))
            gold = add(root, leaf("Gold", "30"))
            -- A value record with children, as a pointer record is: ticking it would freeze it.
            ptr = add(root, record("Pointer", { Value = "7FF6A0001000" }))
            ptrFind = add(ptr, record("Find", { Type = vtAutoAssembler }))
            deep = add(ptr, leaf("Inside", "deep"))

            function run(answer, self, syntax)
              printed, engineClosed, messages, selected, shownNode, queried = {}, 0, {}, nil, nil, 0
              for _, r in ipairs(all) do r.Active, r.Collapsed, r.fresh = false, true, nil end
              timers = {}
              answers = { answer }
              local ok, why = pcall(chunk, syntax or false, self or find)
              check(ok, "the script raised: " .. tostring(why))
              -- As CE does once the block returns: the record is ticked, the tree view selects the row that was
              -- clicked (the script runs inside the checkbox's mouse-down handler), and only then do timers fire.
              clicked = self or find
              clicked.Active = true
              selected = clicked
              pump()
            end

            {{{cases}}}

            realprint("OK: " .. passed .. " checks")
            """;
        var (exit, output) = CeLua53Host.Run(lua);
        Assert.True(exit == 0 && output.Contains("OK: ", StringComparison.Ordinal), output);
    }

    [Fact]
    public void The_entry_has_the_description_CE_shows_and_an_enable_and_a_disable()
    {
        Assert.Equal("Find (tick, then type part of a name or value)", CeFindScriptGenerator.Description);
        string s = CeFindScriptGenerator.Build();
        Assert.StartsWith("[ENABLE]\n{$lua}\nif syntaxcheck then return end\n", s);
        Assert.Contains("\n[DISABLE]\n{$lua}\n", s);
        Assert.DoesNotContain("\r", s);
        Assert.Contains(CeLuaHygiene.Attribution, s);
    }

    [Fact]
    public void A_part_of_a_value_selects_the_first_record_holding_it_and_opens_the_groups_down_to_it() => RunCases("""
        run("bone")
        eq(selected, n1, "the first record after the entry whose value holds the text")
        eq(shownNode, n1, "the list scrolls to it")
        check(not n1.Active, "a value found is selected, not ticked: ticking it would freeze it")
        check(root.Active and e1.Active, "every group from the entry's group down to it is ticked")
        check(not root.Collapsed and not e1.Collapsed, "and open")
        check(not e2.Active and e2.Collapsed, "a group not on the way stays as it was")
        check(not outer.Active and outer.Collapsed, "nothing above the entry's group is touched")
        eq(queried, 1, "the text is asked for once")
        eq(#messages, 0, "a hit shows no message")
        eq(#printed, 0, "and prints nothing")
        eq(engineClosed, 1, "a clean run closes the Lua Engine")
        """);

    [Fact]
    public void Case_drop_down_names_and_CJK_text_match() => RunCases("""
        run("BONETOWN")
        eq(selected, n1, "case does not matter")
        run("heartpiece")
        eq(selected, kind1, "a drop-down item's name is part of the value")
        run("テスト")
        eq(selected, j2, "Japanese text matches as typed")
        run("漢字")
        eq(selected, c2, "Chinese text matches as typed")
        run("note")
        eq(selected, c2, "the ASCII part of mixed text matches without case")
        """);

    [Fact]
    public void A_name_matches_too_and_a_group_found_by_it_is_opened() => RunCases("""
        run("sword")
        eq(selected, e0, "a map entry is found by the key name its Description holds")
        check(e0.Active and not e0.Collapsed, "and opened, so its key and value show")
        run("town")
        eq(selected, n1, "a value is found before a later record's name")
        run("memo")
        eq(selected, c2, "a record is found by its own name")
        """);

    [Fact]
    public void An_index_label_is_not_a_value() => RunCases("""
        run("15")
        eq(selected, v15, "'15' finds the value 150, not the element labelled [15]")
        run("0")
        eq(selected, kind1, "'0' finds Kind's value, not [0]'s label")
        """);

    [Fact]
    public void The_number_that_keeps_two_records_names_apart_is_not_a_name() => RunCases("""
        -- The export's ".NNN" and "(padded N)": the 915th item's State is no answer to a search for 915.
        numbered = add(root, leaf("State.915", "1"))
        add(root, leaf("[8] Quest ▸ State.915", "1"))
        add(root, leaf("[9] (30) ▸ State (8).915", "1"))
        add(root, leaf("State (padded 915)", "1"))
        level = add(root, leaf("Level", "9150"))
        run("915")
        eq(selected, level, "the value is found, not a numbered name")
        run("state.915")
        eq(selected, numbered, "typed whole, as CE shows it, the name is found")
        run("(padded 915)")
        eq(selected.Description, "State (padded 915)", "and so is a padded row's")
        local marked = add(root, leaf("Armor #915A", "2"))
        run("915a")
        eq(selected == marked, false, "a linked list's mark is no part of its name")
        run("#915a")
        eq(selected, marked, "...unless the text typed ends with one")
        quest = add(root, group("[10] Quest.823"))
        run("823")
        eq(selected, quest, "a map key's own number is part of its name")
        """);

    [Fact]
    public void An_offset_or_type_label_the_export_adds_is_not_a_name() => RunCases("""
        run("10")
        eq(selected, ten, "'10' finds the value 10, not the element labelled (10)")
        run("14")
        eq(selected, clicked, "an element's offset label is not searched")
        run("fitem")
        eq(selected, clicked, "nor its type label")
        run("30")
        eq(selected, gold, "a label inside a flattened row's name is not a name either")
        run("aactor")
        eq(selected, clicked, "nor a pointer leaf's offset-and-type label")
        run("shared")
        check(selected ~= nil and selected.Description:find("Owner", 1, true), "the words around the labels still are")
        """);

    [Fact]
    public void Every_address_on_the_way_is_recomputed_top_down_before_a_value_is_read() => RunCases("""
        run("moved")
        eq(selected, moved, "a value read through groups CE has not redrawn is read at their current address")
        """);

    [Fact]
    public void A_value_record_with_children_is_opened_never_ticked() => RunCases("""
        run("deep")
        eq(selected, deep, "a record under a pointer record is found")
        check(not ptr.Active, "the pointer record on the way is not ticked: that would freeze it")
        check(not ptr.Collapsed, "but it is opened")
        check(root.Active, "a group on the way is still ticked")
        run("pointer")
        eq(selected, ptr, "a pointer record found by name")
        check(not ptr.Active and not ptr.Collapsed, "is opened, not ticked")
        run("deep", ptrFind)
        eq(selected, deep, "a copy of the entry under a pointer record searches it")
        check(not ptr.Active, "without ticking it")
        """);

    [Fact]
    public void Records_before_the_entry_scripts_and_unreadable_values_are_not_searched() => RunCases("""
        run("before")
        eq(selected, clicked, "a record before the entry is not searched")
        eq(#messages, 1, "a miss says so")
        check(messages[1]:find("Inventory", 1, true) and messages[1]:find('"before"', 1, true),
              "naming the group and the text")
        eq(engineClosed, 1, "a miss is no error")
        run("script")
        eq(selected, clicked, "a script entry is not searched, by name or value")
        run("?")
        eq(selected, clicked, "an unreadable value is not searched")
        run("inventory")
        eq(selected, clicked, "nor is the group's own name")
        """);

    [Fact]
    public void A_cancelled_or_empty_query_searches_nothing() => RunCases("""
        run(nil)
        eq(selected, clicked, "a cancelled dialog searches nothing")
        eq(#messages, 0, "and says nothing")
        eq(engineClosed, 1, "and is no error")
        run("")
        eq(selected, clicked, "nor does an empty text")
        eq(#messages, 0, "silently")
        """);

    [Fact]
    public void The_last_text_is_offered_again() => RunCases("""
        run("bone")
        run("x")
        eq(offered, "bone", "the previous search's text is the dialog's starting text")
        """);

    [Fact]
    public void A_copy_in_another_group_searches_that_group() => RunCases("""
        run("bone", inner)
        eq(selected, n1, "a copy of the entry searches the group it sits in")
        run("sword", inner)
        eq(selected, clicked, "and nothing outside it")
        """);

    [Fact]
    public void Outside_every_group_it_fails_keeping_the_window_open() => RunCases("""
        local loose = setmetatable({ Type = vtAutoAssembler, Description = "Find", kids = {} },
                                   { __index = function(t, k) if k == "Count" then return 0 end end })
        run("bone", loose)
        eq(queried, 0, "an entry with nothing to search asks for nothing")
        check(printed[1] and printed[1]:find("Find", 1, true), "it prints why")
        eq(engineClosed, 0, "and keeps the Lua Engine open")
        eq(loose.Active, false, "it still unticks itself")
        """);

    [Fact]
    public void It_unticks_itself_after_a_hit_and_after_a_miss() => RunCases("""
        run("bone")
        eq(find.Active, false, "a hit unticks the entry, so it can be ticked again")
        run("nothing like this")
        eq(find.Active, false, "so does a miss")
        """);

    [Fact]
    public void A_syntax_check_asks_for_nothing() => RunCases("""
        run("bone", nil, true)
        eq(queried, 0, "CE's syntax check runs the block without asking")
        eq(#timers, 0, "and arms nothing")
        """);

    [Fact]
    public void With_UE5_DEBUG_on_the_window_stays_open() => RunCases("""
        run("bone")
        eq(selected, n1, "the search still runs")
        eq(engineClosed, 0, "but the Lua Engine stays open")
        """, debug: 1);
}
