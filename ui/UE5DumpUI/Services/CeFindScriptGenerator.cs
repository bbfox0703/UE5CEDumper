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
/// means a value, not the 16th element.</para>
///
/// <para>Every helper is a local of the chunk, so two exports with different versions of this script cannot overwrite
/// each other's functions. The one global, <c>UE5_FIND_LAST</c>, is the text the dialog offers next time.</para>
///
/// <para>The CE API it uses (celua.txt): MemoryRecord <c>Parent</c>, <c>Count</c>, <c>Child[]</c>, <c>Description</c>,
/// <c>Value</c>, <c>Type</c>, <c>IsGroupHeader</c>, <c>DropDownCount</c> / <c>DropDownValue[]</c> /
/// <c>DropDownDescription[]</c> (a linked list resolves to its owner's), <c>Active</c>, <c>Collapsed</c>; AddressList
/// <c>setSelectedRecord</c> and <c>List.Selected.makeVisible()</c>; <c>inputQuery</c> (nil on cancel),
/// <c>showMessage</c>, <c>userDataToInteger</c>, <c>vtAutoAssembler</c>. CeFindScriptTests runs it on CE's Lua VM.</para>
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
          -- The name without CE's quotes or a leading [N] index label.
          local function name(r)
            local d = tostring(r.Description or '')
            d = d:gsub('^"', ''):gsub('"$', ''):gsub('^%[%d+%]%s*', '')
            return d
          end
          local function holds(s, needle) return s ~= nil and string.find(string.lower(s), needle, 1, true) ~= nil end
          local started = false
          -- The first record after this entry, in list order, whose name or value holds the needle.
          local function first(rec, needle)
            for i = 0, (rec.Count or 0) - 1 do
              local c = rec.Child[i]
              if c ~= nil and c.Type ~= vtAutoAssembler then
                if started then
                  if holds(name(c), needle) then return c end
                  if not c.IsGroupHeader and holds(shown(c), needle) then return c end
                end
                local hit = first(c, needle)
                if hit then return hit end
              elseif c ~= nil and same(c, memrec) then
                started = true
              end
            end
            return nil
          end
          local text = inputQuery('Find in ' .. name(root), 'Part of a name or value (any case):', UE5_FIND_LAST or '')
          if text ~= nil and text ~= '' then
            UE5_FIND_LAST = text
            local hit = first(root, string.lower(text))
            if hit then
              -- Tick and open every group from this entry's group down to the hit, so a hidden record shows. A leaf
              -- hit is selected, never ticked: ticking a value freezes it.
              local path, r = {}, hit
              if (hit.Count or 0) > 0 then path[1] = hit end
              r = hit.Parent
              while r ~= nil do
                path[#path + 1] = r
                if same(r, root) then break end
                r = r.Parent
              end
              for i = #path, 1, -1 do path[i].Active = true path[i].Collapsed = false end
              local list = getAddressList()
              list.setSelectedRecord(hit)
              local node = list.List.Selected
              if node then node.makeVisible() end
              dbg('[UE5CEDumper] Find: "' .. text .. '" -> ' .. tostring(hit.Description))
            else
              showMessage('No record after the Find entry in ' .. name(root) .. ' has "' .. text .. '" in its name or value.')
            end
          end
        end

        """;
}
