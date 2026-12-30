using System.Text;

namespace UE5DumpUI.Services;

/// <summary>
/// [CEXML-FIND-ENTRY] 2026-12-18 The Find entry a CE XML export puts first inside an array, map or set group: an Auto
/// Assembler record whose <c>[ENABLE]</c> asks for text, then selects the first record after it in its group, nested
/// ones included, whose name or value holds that text, ticking and opening every group on the way so the record shows.
/// It is a momentary action: it unticks itself, so the next tick searches again.
///
/// <para>The group is <c>memrec.Parent</c>, never an address or ID baked in at export time, so the same script works in
/// any group a user copies it into. It reads nothing from the game and writes nothing to it, so it carries no mailbox
/// or contract check.</para>
///
/// <para>Why a name matches as well as a value: an FName map key is a 4-byte number in CE, and the name it stands for
/// is only in the entry's Description. A leading <c>[N]</c> index label is not part of the name: a search for "15"
/// means a value, not the 16th element. Nor is an offset label the export's Options add, <c>(1C)</c> or
/// <c>(1C, FItem)</c>, wherever it sits: a flattened row carries one inside its name. A type-only label,
/// <c>(FItem)</c>, cannot be told from a name and stays searchable; a name's own all-hex part in parentheses, such
/// as <c>(10)</c>, is dropped with the labels.</para>
///
/// <para>Nor is the number an export adds to keep two records' names apart, <c>.001</c> or <c>(padded 1)</c>: in a
/// container it follows the item's index. It is searched only when the text typed ends the same way, and it stays in
/// an index-labelled name such as <c>[3] Quest.001</c>, where it is the map key's own. Nor is a linked list's mark,
/// <c>#4F1C</c>, by the same rule.</para>
///
/// <para>A record at <c>+X</c> is read through its parent's address as CE last computed it, and CE recomputes a
/// group's address only when it draws the row or on its periodic pass. A collapsed or off-screen group of a list the
/// game has just reallocated would be read at the old buffer, so the script reads <c>CurrentAddress</c> (which
/// recomputes it) on every group from the top of the table down before reading a value below it.</para>
///
/// <para>Opening the way to a hit ticks only group headers. Any other record with children, a pointer record for
/// one, is opened but not ticked: ticking a value record freezes it.</para>
///
/// <para>The hit is selected from a timer. CE runs the script inside the checkbox's mouse-down handler, and the tree
/// view selects the clicked row once that handler returns, so a selection made in the script is overwritten.</para>
///
/// <para>Every helper is a local of the chunk, so two exports with different versions of this script cannot overwrite
/// each other's functions. The one global, <c>UE5_FIND_LAST</c>, is the text the dialog offers next time.</para>
///
/// <para>The CE API it uses (celua.txt): MemoryRecord <c>Parent</c>, <c>Count</c>, <c>Child[]</c>, <c>Description</c>,
/// <c>Value</c>, <c>Type</c>, <c>IsGroupHeader</c>, <c>DropDownCount</c> / <c>DropDownValue[]</c> /
/// <c>DropDownDescription[]</c> (a linked list resolves to its owner's), <c>Active</c>, <c>Collapsed</c>; AddressList
/// <c>setSelectedRecord</c> and <c>List.Selected.makeVisible()</c>; <c>inputQuery</c> (nil on cancel),
/// <c>showMessage</c>, <c>createTimer</c>, <c>userDataToInteger</c>, <c>vtAutoAssembler</c>. CeFindScriptTests runs it on CE's Lua VM.</para>
/// </summary>
public static class CeFindScriptGenerator
{
    /// <summary>The entry's Description in CE's address list.</summary>
    public const string Description = "Find (tick, then type part of a name or value)";

    /// <summary>The whole Auto Assembler script, LF line endings, not XML-escaped.</summary>
    public static string Build()
    {
        var sb = new StringBuilder();
        sb.Append("[ENABLE]\n{$lua}\nif syntaxcheck then return end\n");
        CeLuaHygiene.AppendDebugPreamble(sb);
        CeLuaHygiene.AppendAttribution(sb);
        sb.Append(Body);
        CeLuaHygiene.AppendDeferredUntick(sb);
        CeLuaHygiene.AppendCloseOnSuccess(sb, "not hadError");
        sb.Append("\n[DISABLE]\n{$lua}\n-- Nothing to undo: the search changes no game memory.\n");
        return sb.ToString();
    }

    private const string Body = """
        -- Find: searches the records after this entry in the group it sits in, by name and by value.
        local hadError = false
        local root = memrec and memrec.Parent
        if root == nil then
          hadError = true
          print('[UE5CEDumper] Find: this entry searches the group it sits in, and it is in none. Move it into an array, map or set group.')
        else
          local function same(a, b)
            local x, y = userDataToInteger(a), userDataToInteger(b)
            return x ~= nil and x == y
          end
          -- The value as CE shows it, plus the drop-down item's name when it has one; nil when there is nothing to read.
          local function shown(r)
            local ok, v = pcall(function() return r.Value end)
            if not ok or type(v) ~= 'string' or v == '' or v:match('^%?+$') then return nil end
            local n = r.DropDownCount or 0
            for i = 0, n - 1 do
              if r.DropDownValue[i] == v then return v .. ' ' .. tostring(r.DropDownDescription[i]) end
            end
            return v
          end
          -- The name without CE's quotes, a leading [N] index label, any offset label, or (unless whole) a linked list's
          -- mark (#4F1C) and the number that keeps two names apart. In "[3] Quest.001" that number is the map key's own; after a UTF-8 triangle
          -- it is a field's.
          local function name(r, whole)
            local d = tostring(r.Description or '')
            d = d:gsub('^"', ''):gsub('"$', '')
            if not whole then d = d:gsub('%s#%x%x%x%x$', '') end
            if not whole and (not d:match('^%[%d+%]') or d:find('\xE2\x96\xB8', 1, true)) then
              d = d:gsub('%.%d%d%d+$', ''):gsub('%s*%(padded %d+%)$', '')
            end
            d = d:gsub('^%[%d+%]%s*', '')
            d = d:gsub('%s*%([0-9A-F]+%)', ''):gsub('%s*%([0-9A-F]+, [^()]*%)', '')
            return d
          end
          -- Reading CurrentAddress makes CE recompute the record's address from its parent's.
          local function refresh(r) pcall(function() return r.CurrentAddress end) end
          local function holds(s, needle) return s ~= nil and string.find(string.lower(s), needle, 1, true) ~= nil end
          local started = false
          -- The first record after this entry, in list order, whose name or value holds the needle.
          local function first(rec, needle)
            local whole = needle:match('%.%d%d%d+$') ~= nil or needle:match('%(padded %d+%)$') ~= nil
              or needle:match('#%x%x%x%x$') ~= nil
            for i = 0, (rec.Count or 0) - 1 do
              local c = rec.Child[i]
              if c ~= nil and c.Type ~= vtAutoAssembler then
                if started then
                  if holds(name(c, whole), needle) then return c end
                  if not c.IsGroupHeader and holds(shown(c), needle) then return c end
                end
                if (c.Count or 0) > 0 then
                  refresh(c)
                  local hit = first(c, needle)
                  if hit then return hit end
                end
              elseif c ~= nil and same(c, memrec) then
                started = true
              end
            end
            return nil
          end
          local text = inputQuery('Find in ' .. name(root), 'Part of a name or value (any case):', UE5_FIND_LAST or '')
          if text ~= nil and text ~= '' then
            UE5_FIND_LAST = text
            local chain, a = {}, root
            while a ~= nil do chain[#chain + 1] = a a = a.Parent end
            for i = #chain, 1, -1 do refresh(chain[i]) end
            local hit = first(root, string.lower(text))
            if hit then
              -- Open every record from this entry's group down to the hit, and tick the group headers among them, so
              -- a hidden record shows. A value record is never ticked: that freezes it.
              local path, r = {}, hit
              if (hit.Count or 0) > 0 then path[1] = hit end
              r = hit.Parent
              while r ~= nil do
                path[#path + 1] = r
                if same(r, root) then break end
                r = r.Parent
              end
              for i = #path, 1, -1 do
                if path[i].IsGroupHeader then path[i].Active = true end
                path[i].Collapsed = false
              end
              -- After the click: the tree view selects the clicked row once this handler returns.
              local sel = createTimer(nil, false)
              sel.Interval = 50
              sel.OnTimer = function(t)
                t.destroy()
                local list = getAddressList()
                list.setSelectedRecord(hit)
                local node = list.List.Selected
                if node then node.makeVisible() end
              end
              sel.Enabled = true
              dbg('[UE5CEDumper] Find: "' .. text .. '" -> ' .. tostring(hit.Description))
            else
              showMessage('No record after the Find entry in ' .. name(root) .. ' has "' .. text .. '" in its name or value.')
            end
          end
        end

        """;
}
