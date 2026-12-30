-- ============================================================
-- ue5_dissect.lua — CE Structure Dissect builder via DLL
--
-- Creates Cheat Engine Structure Dissect entries from UE class
-- reflection data. Uses the injected UE5Dumper.dll exports for
-- object enumeration and property walking.
--
-- Features:
--   * Manual creation   — user inputs class address / UE path
--   * Auto callback     — registerStructureDissectOverride; while it is on,
--                         CE 7.7's own UE dissector (UETools) is suspended so
--                         ours is the one CE asks -- again whenever UETools
--                         re-registers after a new scan -- and disable puts
--                         it back. Handed the CE record that enabled it, auto
--                         mode also turns itself off once that record is
--                         unticked or deleted without running its [DISABLE]
--                         (the first watch interval aside: see "The CE
--                         record that turned auto mode on")
--   * Full type mapping — 20+ UE property types
--   * StructProperty    — recursive flattening via UE5_GetFieldStructClass
--   * BoolProperty      — ChildStructStart bitmask via UE5_GetFieldBoolMask
--   * Array/Map/Set     — pointer child stubs
--   * Fixed-size arrays — a row for each value (`int32 Stats[4]`), via UE5_GetFieldArrayDim
-- ============================================================

-- ----------------------------------------------------------------
-- Module state
--
-- Kept in a CE-GLOBAL table, not chunk-locals. CE keeps ONE Lua state for the
-- whole session and never rebuilds it (docs/CE-Bugs-Minesweeper.md 5), and this
-- file is loaded via Table -> Add File, so a second load would otherwise start
-- with fresh empty caches -- re-creating every structure already in CE's global
-- list and re-registering the dissect override while the previous
-- registration still stands, leaving disableAutoCallback able to unregister only
-- the newest. One shared global table makes a re-load idempotent:
-- the caches and the single pair of callback ids survive it. So does the rest of
-- the auto-mode state: a re-loaded module has to be able to undo what the
-- previous load did, and to follow what it was following.
-- ----------------------------------------------------------------
_ue5_dissect_state = _ue5_dissect_state or {
  structList  = {},   -- saved CE structure references
  structCache = {},   -- process, class address, depth and name -> CE structure (avoids duplicates)
  structNames = {},   -- the name each of them was given (see isListed)
  -- auto-mode state is added on demand and is nil while auto mode is off
}
local ST = _ue5_dissect_state
ST.structNames = ST.structNames or {}   -- a table an older copy of this file made has none
local dissect = {}            -- public API table (re-created per load; state is global)
local MAX_STRUCT_DEPTH = 6    -- prevent infinite StructProperty recursion
local UOBJECT_VTABLE_SIZE = 8 -- 64-bit pointer

-- ----------------------------------------------------------------
-- Logging helpers
-- ----------------------------------------------------------------
-- Debug gate: log() stays quiet unless UE5_DEBUG ~= 0 (set it in CE's Lua
-- console) so the Lua Engine window does not pop over Cheat Engine. warn()
-- always prints -- it flags a real problem the user needs to see.
local function log(fmt, ...)  if (UE5_DEBUG or 0) ~= 0 then print(string.format("[UE5Dissect] " .. fmt, ...)) end end
local function warn(fmt, ...) print(string.format("[UE5Dissect WARN] " .. fmt, ...)) end

-- ----------------------------------------------------------------
-- DLL call helper
-- ----------------------------------------------------------------
-- executeCodeEx blocks the CALLING thread in a WaitForSingleObject with nothing on
-- that path pumping messages (CE 7.5-195, LuaHandler.pas:11861), and the calling
-- thread here is CE's GUI thread -- so this timeout is the ceiling on how long CE
-- can sit frozen, and a Lua-side processMessagesPaintOnly() cannot reach it.
--
-- It must never be nil. A nil timeout is INFINITE, not "use a default"
-- (LuaHandler.pas:11504-11505), so a suspended target or a faulting stub would
-- freeze CE permanently with no UI-level recovery -- and a class walk calls this
-- once per FIELD, so the exposure multiplies. See docs/ce-plugin-sdk-notes.md 13.2-13.3.
local DLL_CALL_TIMEOUT_MS = 5000   -- keep in step with CeLuaHygiene.DllCallTimeoutMs

-- CONTRACT: callDLL either returns the DLL's value or RAISES. It never returns
-- nil, and no caller needs a nil check.
--
-- Why not pass CE's nil through after a warn(): the call sites do not handle
-- nil, and the two ways Lua treats nil are both wrong here and
-- in opposite directions: `count <= 0` RAISES ("attempt to compare nil with
-- number", naming a line rather than the DLL call that failed), while
-- `success ~= 0` is TRUE for nil, so a failed field read would count as a SUCCESS.
-- Since UE5_WalkClassGetField leaves its out-params untouched when it fails
-- (Frieren.cpp), that success would re-read the PREVIOUS field's buffers
-- and record it twice -- and with the DLL failing outright, the walk would build
-- a full-size structure of empty-named, offset-0 rows, register it with CE,
-- cache it and log "Struct created": a total failure reported to the
-- user as a successfully built structure.
--
-- Raising is only safe because the two CE-REGISTERED callbacks barrier it --
-- see dissectOverrideCallback. Do not remove one without the other.
local function callDLL(name, ...)
    -- Under CE's DEFAULT configuration getAddress RETURNS 0 for an unresolved
    -- symbol -- it does not raise. getAddressFromNameL gates its raise on
    -- ExceptionOnLuaLookup (symbolhandler.pas:5076-5087) and TSymhandler.create
    -- sets that FALSE (:6688); nothing in CE's Pascal ever sets it true, only the
    -- Lua-facing errorOnLookupFailure(). So this guard is LIVE, and it is the only
    -- thing that turns "the DLL was never injected" into a message naming the
    -- export instead of a call to address 0. Keep it.
    -- (CE's own celua.txt claims the default is true. The source disagrees; a
    -- user script CAN flip it, and then getAddress raises first with CE's message,
    -- which is equally fine -- both paths fail loudly. Do not "simplify" to one.)
    local fn = getAddress(name)
    if fn == nil or fn == 0 then error("[UE5Dissect] DLL function not found: " .. name) end
    -- On failure CE returns nil PLUS a reason string, and the six reasons point at
    -- six different problems ('Execution timeout', 'Failure launching thread',
    -- 'Failure reading the result address', ...). Report what CE already worked out
    -- instead of guessing -- docs/ce-plugin-sdk-notes.md 13.5.
    local ret, why = executeCodeEx(1, DLL_CALL_TIMEOUT_MS, fn, ...)
    if ret == nil then
        -- Level 0: no "file:line:" prefix. The useful coordinates are the export
        -- name and CE's reason, not a line of this script. Raising here also
        -- replaces the old per-call warn(), which fired once per FIELD -- 40
        -- fields meant 40 ungated lines over CE's Lua Engine window.
        error(string.format("[UE5Dissect] %s failed: %s", name, tostring(why)), 0)
    end
    return ret
end

-- ----------------------------------------------------------------
-- Allocate helper — allocates target-process buffer for DLL out-params
-- ----------------------------------------------------------------
local function withBuf(size, func)
    local buf = allocateMemory(size)
    if buf == nil or buf == 0 then error("[UE5Dissect] allocateMemory failed") end
    local ok, result = pcall(func, buf)
    deAlloc(buf)
    if not ok then error(result) end
    return result
end

-- ----------------------------------------------------------------
-- UE type → CE Vartype mapping
--
-- CE Lua constants (CE's defines.lua; this file reads CE's globals, never these numbers):
--   vtByte=0, vtWord=1, vtDword=2, vtQword=3, vtSingle=4, vtDouble=5,
--   vtBinary=9, vtPointer=12
--
-- dm, when present, is the element's DisplayMethod. Without it CE shows an integer
-- row as UNSIGNED DECIMAL (TStructelement.create's default). The value names a
-- TdisplayMethod member: CE sets it through RTTI inside a bare try/except, so a name
-- the enum does not have (the CSX file's "hexadecimal", say) is dropped without a word
-- and the row stays decimal.
-- ----------------------------------------------------------------
local TYPE_MAP = {
    -- Integer types
    BoolProperty     = { vt = vtByte,    size = 1 },
    ByteProperty     = { vt = vtByte,    size = 1 },
    Int8Property     = { vt = vtByte,    size = 1, dm = "dtSignedInteger" },
    Int16Property    = { vt = vtWord,    size = 2, dm = "dtSignedInteger" },
    UInt16Property   = { vt = vtWord,    size = 2 },
    IntProperty      = { vt = vtDword,   size = 4, dm = "dtSignedInteger" },
    UInt32Property   = { vt = vtDword,   size = 4 },
    Int64Property    = { vt = vtQword,   size = 8, dm = "dtSignedInteger" },
    UInt64Property   = { vt = vtQword,   size = 8 },

    -- Float types
    FloatProperty    = { vt = vtSingle,  size = 4 },
    DoubleProperty   = { vt = vtDouble,  size = 8 },

    -- Name / Enum
    NameProperty     = { vt = vtQword,   size = 8 },
    EnumProperty     = { vt = vtByte,    size = 1 },  -- actual size from field

    -- Pointer types (dereferenceable in CE dissect)
    ObjectProperty   = { vt = vtPointer, size = 8 },
    ClassProperty    = { vt = vtPointer, size = 8 },
    StrProperty      = { vt = vtPointer, size = 8 },
    -- UE 5.5+: the narrow strings share FString's { Data, Num, Max } template, so the same row.
    -- From 5.6 every inline FSoftObjectPath's SubPathString is one.
    Utf8StrProperty  = { vt = vtPointer, size = 8 },
    AnsiStrProperty  = { vt = vtPointer, size = 8 },
    TextProperty     = { vt = vtPointer, size = 8 },
    ArrayProperty    = { vt = vtPointer, size = 8 },
    MapProperty      = { vt = vtPointer, size = 8 },
    SetProperty      = { vt = vtPointer, size = 8 },

    -- Soft / Lazy lead with an FWeakObjectPtr { int32 ObjectIndex, int32 SerialNumber }, not an
    -- address: as a pointer, CE expanded that pair into garbage. 8 hex bytes, like Weak below and
    -- like the CE-XML / CSX exports -- hex so the two int32 halves can be read apart; in decimal
    -- they are one meaningless number. An interface's first 8 bytes ARE its UObject*.
    SoftObjectProperty    = { vt = vtQword,   size = 8, dm = "dtHexadecimal" },
    SoftClassProperty     = { vt = vtQword,   size = 8, dm = "dtHexadecimal" },
    -- UE <= 4.17 names the soft pointer TAssetPtr; same leading weak pair, same row.
    AssetObjectProperty   = { vt = vtQword,   size = 8, dm = "dtHexadecimal" },
    AssetClassProperty    = { vt = vtQword,   size = 8, dm = "dtHexadecimal" },
    LazyObjectProperty    = { vt = vtQword,   size = 8, dm = "dtHexadecimal" },
    InterfaceProperty     = { vt = vtPointer, size = 8 },
    WeakObjectProperty    = { vt = vtQword,   size = 8, dm = "dtHexadecimal" },

    -- Delegates (unicast and multicast; the sparse one below is a single byte): ONE 8-byte
    -- row each, whatever `size` says (addFieldsToStruct gives them no
    -- Bytesize). A DelegateProperty row is its bound object's FWeakObjectPtr, so 8 hex bytes
    -- like Weak; a multicast row is its InvocationList.Data pointer. UE 5.3+ puts an 8-byte
    -- access detector in front of a delegate payload in a CHECKED build (Debug/Development/
    -- DebugGame) and none in Shipping/Test, so the row's PLACE comes from the engine's
    -- ElementSize (delegatePayloadPad), never from this table. UE4 <= 4.22 spells the
    -- multicast type without "Inline".
    DelegateProperty                  = { vt = vtQword,   size = 8, dm = "dtHexadecimal" },
    MulticastInlineDelegateProperty   = { vt = vtPointer, size = 16 },
    MulticastDelegateProperty         = { vt = vtPointer, size = 16 },
    -- An FSparseDelegate is ONE byte, bIsBound: its bindings live outside the object, in the
    -- engine's sparse-delegate storage. A 16-byte pointer row here overran the fields after
    -- it. The CSX export takes the engine's ElementSize, 1. [DISSECT-SPARSE-DELEGATE-WIDTH]
    MulticastSparseDelegateProperty   = { vt = vtByte,    size = 1 },
}

-- Fallback for unknown property types
local function getTypeInfo(typeName, fieldSize)
    -- The value is at the front of an optional, and the walk does not say which type it is: one hex row, 8 bytes
    -- where there are 8 (it may be a pointer), as the CE XML export writes it. CE takes a dword row's width from its
    -- type and not from Bytesize. [DISSECT-OPTIONAL-WIDTH-2026-12-30]
    if typeName == "OptionalProperty" and fieldSize > 0 then
        if     fieldSize >= 8 then return vtQword, 8, "dtHexadecimal"
        elseif fieldSize >= 4 then return vtDword, 4, "dtHexadecimal"
        elseif fieldSize >= 2 then return vtWord,  2, "dtHexadecimal"
        else                       return vtByte,  1, "dtHexadecimal" end
    end
    local entry = TYPE_MAP[typeName]
    if entry then
        -- For EnumProperty, prefer the actual field size
        if typeName == "EnumProperty" and fieldSize > 0 then
            if     fieldSize == 1 then return vtByte,   1
            elseif fieldSize == 2 then return vtWord,   2
            elseif fieldSize == 8 then return vtQword,  8
            else                       return vtDword,  4 end
        end
        return entry.vt, entry.size, entry.dm
    end
    -- Unknown type: show as raw dword block
    return vtDword, (fieldSize > 0 and fieldSize or 4)
end

-- ----------------------------------------------------------------
-- Where a delegate field's payload starts: 0, 8 (behind the access detector a UE 5.3+
-- CHECKED build puts in front of it), or nil when the ElementSize fits no build. It is the
-- DLL's rule (DynOff::DelegatePadFromElementSize against the payload's own size), the pad the
-- CE-XML / CSX exports add as DelegatePad. A standalone FScriptDelegate's payload holds an
-- FName, and this script cannot ask which width the build has, so all three are tried. The
-- detector is an 8-aligned std::atomic<uint64>, so a padded struct's size rounds UP to 8
-- (DynOff::DelegatePaddedSize): 12 / 16 / 20 are pad 0, 24 / 24 / 32 pad 8, and the two sets
-- cannot collide. A multicast's payload is a bare TArray header, the same 16 bytes whatever the
-- FName. The DLL refuses any other size, and so the caller must not guess one.
-- ----------------------------------------------------------------
local DELEGATE_DETECTOR_PAD = 8
local DELEGATE_PAYLOAD_SIZES = {
    DelegateProperty                = { 12, 16, 20 },   -- the weak pair + a 4-, 8- or 12-byte FName
    MulticastInlineDelegateProperty = { 16 },
    MulticastDelegateProperty       = { 16 },
}
local function delegatePaddedSize(base)
    local n = base + DELEGATE_DETECTOR_PAD
    return n + (8 - n % 8) % 8
end
local function delegatePayloadPad(typeName, elementSize)
    for _, base in ipairs(DELEGATE_PAYLOAD_SIZES[typeName]) do
        if elementSize == base then return 0 end
        if elementSize == delegatePaddedSize(base) then return DELEGATE_DETECTOR_PAD end
    end
    return nil
end

-- ----------------------------------------------------------------
-- Packed-bool bitmask helpers (shared shape with ue5_freeze_helper.lua's
-- writeBool / Solitar::ApplyBoolBit / FieldValueConverter.ApplyBoolMask -- one
-- rule in four tiers). A UE bool is either a NATIVE bool (its own whole byte) or
-- a PACKED bitfield (`uint8 bFoo:1`, up to eight sharing a byte, each owning one
-- bit named by a power-of-two FieldMask). Only the eight single-bit masks are
-- packed; 0xFF (UE's native-bool marker, FieldMask=255 when bIsNativeBool) and 0
-- (no mask reported) are shown as the whole byte. ⚠ Only a native bool truly owns
-- it: 0 is ALSO an unresolved layout whose byte may hold 8 packed bools, so an edit
-- of that element in CE can flip its neighbours. [BOOL-NATIVE-SEARCH]
-- ----------------------------------------------------------------
local BOOL_BIT_MASKS = {
    [1] = true, [2] = true, [4] = true, [8] = true,
    [16] = true, [32] = true, [64] = true, [128] = true,
}
local function isPackedBoolMask(mask)
    return type(mask) == "number" and BOOL_BIT_MASKS[mask] == true
end
local function maskToBitIndex(mask)
    local bitIdx, m = 0, mask
    while m > 1 do m = math.floor(m / 2); bitIdx = bitIdx + 1 end
    return bitIdx
end

-- ----------------------------------------------------------------
-- How many values each field holds: `int32 Stats[4]` is ONE field, and its values lie side by
-- side from its offset. Each question is a remote thread in the game, so a field is asked about
-- only where a second value would fit before the next field starts; the last one always is, since
-- what follows it is not known here. A DLL without the export says nothing: one row each.
-- ----------------------------------------------------------------
local function readArrayDims(fields)
    local known, fn = pcall(getAddress, "UE5_GetFieldArrayDim")
    if not known or fn == nil or fn == 0 then return end
    local starts = {}
    for _, f in ipairs(fields) do starts[#starts + 1] = f.offset end
    table.sort(starts)
    for _, f in ipairs(fields) do
        local nextStart = nil
        for _, at in ipairs(starts) do
            if at > f.offset then nextStart = at; break end
        end
        if f.size > 0 and (nextStart == nil or nextStart - f.offset >= 2 * f.size) then
            local dim = callDLL("UE5_GetFieldArrayDim", f.faddr)
            -- A count that runs into the next field is no count, nor is one out of the export's range: a copy of
            -- the DLL that hands its calls on to one without the export answers -1.
            if dim >= 1 and dim <= 0x10000 and (nextStart == nil or f.offset + dim * f.size <= nextStart) then
                f.dim = dim
            end
        end
    end
end

-- ----------------------------------------------------------------
-- Walk a UClass via DLL and return a Lua field table
-- ----------------------------------------------------------------
local function walkClassFields(classAddr)
    -- Allocate buffers for output parameters (in target process memory)
    local NAME_BUF_SIZE = 256
    local TYPE_BUF_SIZE = 128
    local nameBuf   = allocateMemory(NAME_BUF_SIZE)
    local typeBuf   = allocateMemory(TYPE_BUF_SIZE)
    local addrBuf   = allocateMemory(8)
    local offsetBuf = allocateMemory(4)
    local sizeBuf   = allocateMemory(4)

    local function cleanup()
        deAlloc(nameBuf); deAlloc(typeBuf)
        deAlloc(addrBuf); deAlloc(offsetBuf); deAlloc(sizeBuf)
    end

    local ok, result = pcall(function()
        local count = callDLL("UE5_WalkClassBegin", classAddr)
        if count <= 0 then
            callDLL("UE5_WalkClassEnd")
            return {}
        end

        local fields = {}
        for i = 0, count - 1 do
            local success = callDLL("UE5_WalkClassGetField",
                i, addrBuf, nameBuf, NAME_BUF_SIZE, typeBuf, TYPE_BUF_SIZE, offsetBuf, sizeBuf)
            if success ~= 0 then
                local name     = readString(nameBuf, NAME_BUF_SIZE, false)
                local typeName = readString(typeBuf, TYPE_BUF_SIZE, false)
                local offset   = readInteger(offsetBuf)
                local size     = readInteger(sizeBuf)
                local faddr    = readQword(addrBuf)
                fields[#fields + 1] = {
                    name     = name or "",
                    typeName = typeName or "",
                    offset   = offset or 0,
                    size     = size or 0,
                    faddr    = faddr or 0,
                }
            end
        end
        callDLL("UE5_WalkClassEnd")
        readArrayDims(fields)
        return fields
    end)

    cleanup()
    if not ok then error(result) end
    return result
end

local addFieldsToStruct   -- a struct's row is its fields' rows

-- The rows of one value of the field `f`: the field itself, or one place of a fixed-size array.
local function addValue(ceStruct, f, absOffset, displayName, depth, maxDepth, walks)
    -- StructProperty: recurse into inner struct fields
    if f.typeName == "StructProperty" then
        f.inner = f.inner or callDLL("UE5_GetFieldStructClass", f.faddr)
        if f.inner ~= 0 then
            -- Recurse into the inner struct. The prefix is displayName, not the
            -- struct's TYPE name, so no target buffer and no CreateRemoteThread
            -- round-trip (UE5_GetObjectName) per StructProperty field is spent
            -- reading a type name the recursion would not use.
            addFieldsToStruct(ceStruct, f.inner, absOffset,
                displayName .. "." , depth + 1, maxDepth, walks)
        else
            -- Unresolved struct: emit as raw bytes
            local e = ceStruct.addElement()
            e.Offset  = absOffset
            e.Name    = displayName
            e.Vartype = vtDword
            if f.size > 4 then e.Bytesize = f.size end
        end

    -- BoolProperty: a packed bitfield bool is shown as its single bit.
    elseif f.typeName == "BoolProperty" then
        local e = ceStruct.addElement()
        e.Offset  = absOffset
        e.Name    = displayName
        e.Vartype = vtByte
        f.mask = f.mask or callDLL("UE5_GetFieldBoolMask", f.faddr)
        local mask = f.mask
        -- CE renders a single bit via vtBinary + BitStart + BitSize (celua.txt,
        -- StructureElement). Not ChildStructStart: that means "byte offset inside
        -- a child struct", NOT a bitmask, so CE ignores a mask stored there and
        -- the row shows the whole byte. Only a genuine single-bit packed mask
        -- (0x01..0x80) gets the bit treatment; 0 / 0xFF (a native bool, which a
        -- bit-index loop would mis-label "(bit 7, mask 0xFF)") keep the
        -- whole-byte vtByte.
        if isPackedBoolMask(mask) then
            local bitIdx = maskToBitIndex(mask)
            e.Vartype  = vtBinary
            e.BitStart = bitIdx
            e.BitSize  = 1
            e.Name = string.format("%s (bit %d, mask 0x%02X)", displayName, bitIdx, mask)
        end

    -- Array/Map/Set: pointer + size helpers
    elseif f.typeName == "ArrayProperty" or f.typeName == "MapProperty"
        or f.typeName == "SetProperty" then
        local e = ceStruct.addElement()
        e.Offset  = absOffset
        e.Name    = displayName
        e.Vartype = vtPointer
        -- Emit _count field (TArray::Num at pointer + 8)
        local e2 = ceStruct.addElement()
        e2.Offset  = absOffset + 8
        e2.Name    = displayName .. "_count"
        e2.Vartype = vtDword
        -- For Map: extra _capacity at +12
        if f.typeName == "MapProperty" or f.typeName == "SetProperty" then
            local e3 = ceStruct.addElement()
            e3.Offset  = absOffset + 12
            e3.Name    = displayName .. "_capacity"
            e3.Vartype = vtDword
        end

    -- Delegates: one row on the payload -- a unicast's bound object, a multicast's
    -- InvocationList.Data. A size no build has keeps the field offset and says so, since
    -- the first 8 bytes may then be the detector.
    elseif DELEGATE_PAYLOAD_SIZES[f.typeName] then
        local vt, _, dm = getTypeInfo(f.typeName, f.size)
        local pad = delegatePayloadPad(f.typeName, f.size)
        local e = ceStruct.addElement()
        e.Offset  = absOffset + (pad or 0)
        e.Name    = pad and displayName
            or string.format("%s (ElementSize %d: payload start unknown)", displayName, f.size)
        e.Vartype = vt
        if dm then e.DisplayMethod = dm end

    -- Standard scalar / pointer types
    else
        local vt, vtSize, dm = getTypeInfo(f.typeName, f.size)
        local e = ceStruct.addElement()
        e.Offset  = absOffset
        e.Name    = displayName
        e.Vartype = vt
        -- After Vartype: CE's setVartype resets the display method of a float row.
        if dm then e.DisplayMethod = dm end
        if vtSize ~= nil and vtSize > 8 then
            e.Bytesize = vtSize
        end
    end
end

-- Values of one fixed-size array that get rows; a note stands for the rest.
local MAX_ARRAY_ROWS = 64

-- ----------------------------------------------------------------
-- Add fields to a CE Structure, with optional name prefix and
-- offset base (for StructProperty flattening).
-- depth: current recursion depth (guards infinite loops).
-- walks: the fields of each class already walked for this structure, by address.
-- ----------------------------------------------------------------
function addFieldsToStruct(ceStruct, classAddr, offsetBase, namePrefix, depth, maxDepth, walks)
    depth = depth or 0
    offsetBase = offsetBase or 0
    namePrefix = namePrefix or ""
    maxDepth = maxDepth or MAX_STRUCT_DEPTH

    if depth > maxDepth then
        -- Do NOT drop a too-deep nested struct silently: leave a visible marker so the
        -- dissect shows something was omitted rather than just ending short.
        -- offsetBase is this struct's base; namePrefix is the accumulated path
        -- (it already ends in ".", so the note reads e.g. "Foo.Bar.<omitted>").
        local e = ceStruct.addElement()
        e.Offset  = offsetBase
        e.Name    = namePrefix ..
            string.format("(nested structs beyond depth %d omitted)", maxDepth)
        e.Vartype = vtByte
        return
    end

    walks = walks or {}
    local fields = walks[classAddr]
    if fields == nil then
        fields = walkClassFields(classAddr)
        walks[classAddr] = fields
    end

    for _, f in ipairs(fields) do
        local dim = f.dim or 1
        for i = 0, math.min(dim, MAX_ARRAY_ROWS) - 1 do
            addValue(ceStruct, f, offsetBase + f.offset + i * f.size,
                namePrefix .. f.name .. (dim > 1 and string.format("[%d]", i) or ""), depth, maxDepth, walks)
        end
        if dim > MAX_ARRAY_ROWS then
            local e = ceStruct.addElement()
            e.Offset  = offsetBase + f.offset + MAX_ARRAY_ROWS * f.size
            e.Name    = string.format("%s%s (%d more values)", namePrefix, f.name, dim - MAX_ARRAY_ROWS)
            e.Vartype = vtByte
        end
    end
end

-- ----------------------------------------------------------------
-- No fillGaps ("unused bytes shown as vtPointer"), deliberately.
--
-- CE's own autoGuessStruct already covers the no-override case, and a correct
-- gap filler would have to track each field's real byte span while elements
-- are added. One that builds its coverage set from element START offsets only
-- (`existing[Element[i].Offset] = true`) and then tests four consecutive
-- offsets marks an 8-byte field at 0x10 as covering only 0x10 — 0x14 reads as
-- uncovered and the loop emits a vtPointer OVERLAPPING it. On a real class
-- that adds hundreds of unnamed rows, some of them overlaps.
--
-- If one is ever added, that is the shape to build: the DLL already hands us
-- f.size per field, so the coverage set must never be re-derived from CE's
-- element list.
-- ----------------------------------------------------------------

-- ----------------------------------------------------------------
-- Where UObject::OuterPrivate sits.
--
-- Every other header offset below is fixed across the UE versions we support,
-- but this one is NOT: on a WITH_CASE_PRESERVING_NAME build FName is 12 bytes
-- instead of 8, so OuterPrivate pads out to +0x28. The DLL already detects that
-- (DynOff::UOBJECT_OUTER, Genau); a flat 0x20 here would label the FName's
-- DisplayIndex/Number pair as an 8-byte "Outer" pointer and omit the real one.
--
-- Rather than mirror the DLL's detection (a second copy that can drift), ASK it
-- for the answer on this object and find which slot agrees:
--   * a null Outer proves nothing -- a root package legitimately has none, so
--     fall back rather than guess,
--   * and if BOTH slots happen to hold it, prefer 0x20: the common layout, and
--     an ambiguous read is not evidence for the rarer one.
--
-- Deliberately NOT memoised. CE keeps ONE Lua state for the whole session and
-- never rebuilds it (docs/CE-Bugs-Minesweeper.md 5), so a cached 0x28 would
-- follow the user onto the next, non-case-preserving game and corrupt every
-- structure built there. The probe is two reads and one export call.
--
-- No pcall: callDLL raises loudly by design (its CONTRACT), UE5_GetObjectOuter
-- predates the module-naming scheme so no DLL a user could plausibly pair with
-- this script lacks it, and swallowing here would bring back exactly the silent
-- failure that contract exists to prevent.
-- ----------------------------------------------------------------
local function detectOuterOffset(probeAddr)
    if not probeAddr or probeAddr == 0 then return 0x20 end
    local outer = callDLL("UE5_GetObjectOuter", probeAddr)
    if not outer or outer == 0 then return 0x20 end   -- root package: no evidence
    if readQword(probeAddr + 0x20) == outer then return 0x20 end
    if readQword(probeAddr + 0x28) == outer then return 0x28 end
    return 0x20
end

-- ----------------------------------------------------------------
-- Is `addr` a UClass (so instances of it are UObjects that carry the header)?
--
-- addUObjectHeader staples the UObject base layout (VTable/Class/Outer/...) onto a
-- structure. That is right for an instance of a UClass and WRONG for a plain struct
-- value: dissect.createFromPath -> UE5_FindObject resolves ANY UObject by path, a
-- UScriptStruct included (e.g. /Script/CoreUObject.Vector, X/Y/Z doubles at
-- 0x00/0x08/0x10), and a Vector value has no UObject header -- stapling one lands
-- ObjectIndex/FNameIndex/Outer rows over real members.
--
-- A UScriptStruct is ITSELF a UObject, so UE5_GetObjectClass(addr) ~= 0 does NOT
-- tell a class from a struct. Its META-class name does: every UClass-family meta
-- ends in "Class" (Class, BlueprintGeneratedClass, WidgetBlueprintGeneratedClass,
-- ...) while the non-class UStructs are "ScriptStruct" / "Function" / "Enum". The
-- DLL uses the same "Class"-name idiom in UE5_FindClass. Only createFromClass's
-- site needs this (its probe is a CLASS); the override callback's probe is an
-- INSTANCE already gated by GetObjectClass ~= 0 -- see there.
-- ----------------------------------------------------------------
local function probeIsUClass(addr)
    if not addr or addr == 0 then return false end
    local meta = callDLL("UE5_GetObjectClass", addr)
    if meta == 0 then return false end
    local name = withBuf(256, function(buf)
        callDLL("UE5_GetObjectName", meta, buf, 256)
        return readString(buf, 256, false) or ""
    end)
    return #name >= 5 and name:sub(-5) == "Class"
end

-- ----------------------------------------------------------------
-- Add standard UObject header fields (VTable, index, class, name, outer)
-- ----------------------------------------------------------------
local function addUObjectHeader(ceStruct, probeAddr)
    -- Build a set of offsets already covered by existing elements
    local covered = {}
    for i = 0, ceStruct.Count - 1 do
        covered[ceStruct.Element[i].Offset] = true
    end
    local function addIfMissing(offset, name, vt)
        if not covered[offset] then
            local e = ceStruct.addElement()
            e.Offset  = offset
            e.Name    = name
            e.Vartype = vt
            covered[offset] = true
        end
    end
    addIfMissing(0x00, "VTable",      vtPointer)
    addIfMissing(0x08, "ObjectFlags", vtDword)
    addIfMissing(0x0C, "ObjectIndex", vtDword)
    addIfMissing(0x10, "Class",       vtPointer)
    addIfMissing(0x18, "FNameIndex",  vtDword)
    addIfMissing(detectOuterOffset(probeAddr), "Outer", vtPointer)
end

-- True while CE still has the structure under the name we gave it. CE frees one the user deletes, and all of them when
-- a table is loaded over them; our reference to it then points at freed memory, or at a structure of the user's that
-- got the same address. Nothing may be read from it before this. [DISSECT-FREED-STRUCTURE-2026-12-30]
local function isListed(s)
    local name = ST.structNames[s]
    for i = 0, getStructureCount() - 1 do
        local listed = getStructure(i)
        if listed == s then return name == nil or listed.Name == name end
    end
    return false
end

-- ----------------------------------------------------------------
-- PUBLIC: Create a CE Structure from a UClass address or object instance
--
-- Accepts either a UClass pointer or a UObject instance.
-- If the given address has no FField chain (i.e. it's an instance),
-- the function auto-resolves via UE5_GetObjectClass.
-- ----------------------------------------------------------------
function dissect.createFromClass(classAddr, structName, maxDepth)
    maxDepth = maxDepth or MAX_STRUCT_DEPTH  -- backward compatible default
    if not classAddr or classAddr == 0 then
        warn("createFromClass: invalid classAddr")
        return nil
    end

    -- [W5-OFFSETS-UNMEASURED] Every row below sits at a DLL-derived offset. When detection could not MEASURE those
    -- offsets, say so -- once per distinct reason, not once per structure. The build still runs (the version defaults
    -- are often right), but the user has to know it may be misaligned. A DLL without the export stays silent.
    local okV, verdict = pcall(withBuf, 128, function(buf)
        local v = callDLL("UE5_GetOffsetsVerdict", buf, 128)
        return { measured = (v == 1), reason = readString(buf, 128, false) or "" }
    end)
    if okV and verdict then
        if verdict.measured then
            ST.offsetsWarned = nil
        elseif verdict.reason ~= ST.offsetsWarned then
            ST.offsetsWarned = verdict.reason
            warn("UE property offsets were NOT measured (%s): this structure uses version defaults and may be misaligned. Re-scan from the UI, then rebuild it.", verdict.reason)
        end
    end

    -- Auto-detect: if no fields on this address, treat it as an instance
    -- and resolve its UClass instead.
    local testCount = callDLL("UE5_WalkClassBegin", classAddr)
    callDLL("UE5_WalkClassEnd")
    if testCount <= 0 then
        local realClass = callDLL("UE5_GetObjectClass", classAddr)
        if realClass ~= 0 and realClass ~= classAddr then
            log("0x%X is an instance (0 fields), using UClass 0x%X", classAddr, realClass)
            classAddr = realClass
        end
    end

    -- Resolve class name if not provided
    if not structName or structName == "" then
        structName = withBuf(256, function(buf)
            callDLL("UE5_GetObjectName", classAddr, buf, 256)
            return readString(buf, 256, false) or "Unknown"
        end)
    end

    -- Check cache — reuse if already built. The name alone does not identify a structure: this table outlives the
    -- process CE is attached to, two packages can hold a class of one name, and the depth decides the rows.
    local cacheKey = string.format("%d|%X|%d|%s", getOpenedProcessID(), classAddr, maxDepth, structName)
    local cached = ST.structCache[cacheKey]
    if cached then
        if isListed(cached) then
            log("Reusing cached struct: %s", structName)
            return cached
        end
        ST.structCache[cacheKey] = nil
        ST.structNames[cached] = false     -- no structure has this name: clearAll must leave it alone
    end

    log("Creating struct: %s (class=0x%X)", structName, classAddr)

    local ceStruct = createStructure(structName)
    ceStruct.beginUpdate()

    -- The walk raises on any DLL failure (see callDLL), so the build has to be
    -- unwound rather than left where it stopped. Without this, beginUpdate() has
    -- no matching endUpdate() and a half-walked structure is orphaned: never in
    -- structList, so clearAll() could never free it either. Since callDLL raises,
    -- this is the NORMAL failure path, not a rare one.
    local built, buildErr = pcall(function()
        addFieldsToStruct(ceStruct, classAddr, 0, "", 0, maxDepth)   -- walk class fields recursively
        -- The UObject header belongs only when instances of classAddr are UObjects,
        -- i.e. classAddr is a UClass. createFromPath can land a UScriptStruct here
        -- (Vector/Rotator/...), whose values have no header.
        if probeIsUClass(classAddr) then
            addUObjectHeader(ceStruct, classAddr)                    -- add UObject base fields
        end
    end)

    ceStruct.endUpdate()

    if not built then
        -- Never register or cache a partial structure. A garbage structure
        -- presented as a success is worse than no structure: the user cannot
        -- tell it apart from a real one.
        pcall(function() ceStruct:Destroy() end)
        error(buildErr, 0)
    end

    -- Struct size, for the log line only -- a class whose PropertiesSize cannot be
    -- read is still a perfectly good dissect, so this must not undo the build.
    local okSize, propsSize = pcall(callDLL, "UE5_GetClassPropsSize", classAddr)
    if not okSize then propsSize = -1 end

    -- Register globally
    ceStruct.addToGlobalStructureList()
    ST.structList[#ST.structList + 1] = ceStruct
    ST.structNames[ceStruct] = structName
    -- Not kept when the offsets were unmeasured: the warning above tells the user to re-scan and build it again, and
    -- a kept one would come back with the old rows.
    if not (okV and verdict and not verdict.measured) then ST.structCache[cacheKey] = ceStruct end

    log("Struct created: %s (%d elements, %d bytes)", structName, ceStruct.Count, propsSize)
    return ceStruct
end

-- ----------------------------------------------------------------
-- PUBLIC: Create struct by full UE object path (e.g., "/Script/Engine.Actor")
-- ----------------------------------------------------------------
function dissect.createFromPath(fullPath)
    local addr = callDLL("UE5_FindObject", fullPath)
    if addr == 0 then
        warn("Object not found: %s", fullPath)
        return nil
    end
    return dissect.createFromClass(addr)
end

-- Opens the dissect window on THIS structure. createStructureForm takes a name and selects the first structure that
-- has it, which can be another game's or another package's class.
local function showStructure(ceStruct)
    local form = createStructureForm(nil, nil, ceStruct.Name)
    if form then form.MainStruct = ceStruct end
end

-- ----------------------------------------------------------------
-- PUBLIC: Interactive creation — prompt user for class address/path
-- ----------------------------------------------------------------
function dissect.createInteractive()
    local input = inputQuery("UE5 Structure Dissect",
        "Enter UClass address (hex) or full UE path:",
        "/Script/Engine.Actor")
    if not input or input == "" then return nil end

    -- Try as hex address first
    local addr = getAddressSafe(input)
    if addr and addr ~= 0 then
        local ceStruct = dissect.createFromClass(addr)
        if ceStruct then
            showStructure(ceStruct)
        end
        return ceStruct
    end

    -- Try as UE full path
    addr = callDLL("UE5_FindObject", input)
    if addr ~= 0 then
        local ceStruct = dissect.createFromClass(addr)
        if ceStruct then
            showStructure(ceStruct)
        end
        return ceStruct
    end

    -- Try finding as a class name
    addr = callDLL("UE5_FindClass", input)
    if addr ~= 0 then
        local ceStruct = dissect.createFromClass(addr)
        if ceStruct then
            showStructure(ceStruct)
        end
        return ceStruct
    end

    warn("Cannot resolve input: %s", input)
    return nil
end

-- ----------------------------------------------------------------
-- Callback: auto-fill Structure Dissect when CE opens it on an address
-- ----------------------------------------------------------------
local function dissectOverrideBody(ceStruct, instanceAddr)
    if not instanceAddr or instanceAddr == 0 then return nil end

    -- Get the UClass of this instance
    local classAddr = callDLL("UE5_GetObjectClass", instanceAddr)
    if classAddr == 0 then return nil end  -- not a UObject, let CE default

    -- Get class name
    local className = withBuf(256, function(buf)
        callDLL("UE5_GetObjectName", classAddr, buf, 256)
        return readString(buf, 256, false) or ""
    end)
    if className == "" then return nil end

    log("Auto dissect: 0x%X -> %s", instanceAddr, className)

    -- Populate the provided structure
    -- callDLL raises on any failure, so the fill is unwound here: CE's structure must not stay in its update state,
    -- and its own guesser, which runs once this declines, must not find our rows in it.
    local before = ceStruct.Count
    ceStruct.beginUpdate()
    local filled, fillErr = pcall(function()
        addFieldsToStruct(ceStruct, classAddr, 0, "", 0)
        -- Probe the INSTANCE, not the class: both are UObjects, but the instance is
        -- the object this structure actually describes. This site is ALREADY gated
        -- against a struct value -- instanceAddr reaches here only past the
        -- GetObjectClass ~= 0 check above, so it is a UObject and the header is
        -- valid. probeIsUClass is NOT used
        -- here: its meta-name test is for a CLASS probe, and an instance's class name
        -- (e.g. "PlayerCharacter") does not end in "Class", so it would wrongly suppress
        -- the header for ordinary instances.
        addUObjectHeader(ceStruct, instanceAddr)
    end)
    if not filled then
        -- Last first: destroying an element moves the ones after it down.
        pcall(function()
            for i = ceStruct.Count - 1, before, -1 do ceStruct.Element[i].destroy() end
        end)
    end
    ceStruct.endUpdate()
    if not filled then error(fillErr, 0) end

    if ceStruct.Count > 1 then
        return true   -- override accepted
    end
    return false      -- empty struct, rejected
end

-- Barrier for the two callbacks CE itself invokes.
--
-- A Lua error raised inside one of these does NOT stay in Lua.
-- TLuaCaller.StructureDissectEvent pcalls our function, and then re-raises the
-- failure as a PASCAL exception (LuaCaller.pas:1229-1232) into a dispatch loop
-- that has no handler at all (StructuresFrm2.pas:1451-1458). That skips the very
-- next line -- `if not UsedOverride then c.autoGuessStruct(...)` (:1460) -- so
-- CE's OWN structure guessing never runs either.
--
-- The blast radius is the whole session and every address: CE calls these for
-- ANY address the user opens Structure Dissect on, nothing auto-unregisters the
-- callback, and CE never rebuilds its Lua state. So an un-injected DLL (or a game
-- that exits) turns Structure Dissect into an error dialog for UObjects and plain
-- allocations alike until the user remembers dissect.disableAutoCallback().
--
-- Declining (false / nil) is the contract for "not mine" -- it is what lets CE
-- fall through -- so that is what a failure reports. Warned ONCE per session:
-- these fire per expanded node, and the hygiene rule exists so the Lua Engine
-- window never covers Cheat Engine.
local warnedCallbackFailure = false
local callbackFailStreak = 0
-- After this many CONSECUTIVE failures the DLL is treated as gone and the callbacks
-- unregister THEMSELVES, so CE returns to its own dissect for the rest of the session --
-- autoGuessStruct, or UETools again where auto mode had suspended it -- instead of
-- routing every dissect through a dead barrier. callbackBarrier already makes each
-- failure DECLINE cleanly rather than break CE's dissect;
-- this additionally sheds the per-node pcall overhead and the stale override once the DLL
-- is clearly gone (unloaded / game exited). One later success resets the streak.
local CALLBACK_MAX_FAIL_STREAK = 3
local function callbackBarrier(what, fn, ...)
    local ok, a, b = pcall(fn, ...)
    if ok then
        callbackFailStreak = 0   -- a working call clears a transient failure run
        return a, b
    end
    if not warnedCallbackFailure then
        warnedCallbackFailure = true
        warn("auto-dissect %s failed, letting CE handle it: %s\n" ..
             "         (reported once; auto-unregisters after %d consecutive failures, " ..
             "or run dissect.disableAutoCallback())",
             what, tostring(a), CALLBACK_MAX_FAIL_STREAK)
    end
    callbackFailStreak = callbackFailStreak + 1
    if callbackFailStreak >= CALLBACK_MAX_FAIL_STREAK and ST.callbackIdOverride then
        local ownerId = ST.ownerRecordId   -- read first: the disable below lets the record go
        -- The DLL is gone: stop intercepting CE's dissect. disableAutoCallback is a
        -- dissect.* method resolved at call time, so the forward reference is fine.
        dissect.disableAutoCallback()
        -- The record that turned auto mode on still shows ticked. Its untick and tick
        -- hand it in again through [ENABLE]; an enable from the Lua console follows no
        -- record, so a later CE untick without [DISABLE] would leave auto mode on under it.
        -- Looked up by ID, as the watch does: a deleted record's userdata is freed.
        local okDesc, desc = false, nil
        if ownerId ~= nil then
            okDesc, desc = pcall(function() return getAddressList().getMemoryRecordByID(ownerId).Description end)
        end
        if okDesc and type(desc) == "string" and desc ~= "" then
            warn("auto-dissect disabled after %d consecutive failures -- CE's own structure " ..
                 "dissect is back. Once UE5Dumper.dll is injected again, untick and tick '%s' " ..
                 "to turn it back on (an enableAutoCallback() from the Lua console would not " ..
                 "follow that record).", callbackFailStreak, desc)
        else
            -- No record to name, and no name for the module either: a record keeps it
            -- in a global of its own, a console user in whatever variable they chose.
            warn("auto-dissect disabled after %d consecutive failures -- CE's own structure " ..
                 "dissect is back. Once UE5Dumper.dll is injected again, call " ..
                 "enableAutoCallback() again, or untick and tick the record that turned it on.",
                 callbackFailStreak)
        end
    end
    return nil
end

local function dissectOverrideCallback(ceStruct, instanceAddr)
    -- false, not nil: both make CE fall through, and false is what the success
    -- path already returns for "empty struct, rejected".
    return callbackBarrier("override", dissectOverrideBody, ceStruct, instanceAddr) or false
end

-- ----------------------------------------------------------------
-- Callback: resolve address to a UObject name for dissect title bar
-- ----------------------------------------------------------------
local function nameLookupBody(address)
    if not address or address == 0 then return nil end

    local classAddr = callDLL("UE5_GetObjectClass", address)
    if classAddr == 0 then return nil end

    local name = withBuf(256, function(buf)
        callDLL("UE5_GetObjectName", address, buf, 256)
        return readString(buf, 256, false)
    end)
    if name and name ~= "" then
        return name, address
    end
    return nil
end

local function nameLookupCallback(address)
    -- Same barrier, same reason -- see callbackBarrier. nil = "no name from me".
    return callbackBarrier("name lookup", nameLookupBody, address)
end

-- ----------------------------------------------------------------
-- CE 7.7's own UE dissector (Extensions\UETools). [AOBM-DISSECT-UETOOLS]
--
-- Once its background scan recognizes the game, UETools registers a structure
-- name lookup and a registerStructureDissectOverride2 and adds "Unreal Engine ->
-- Use when dissecting structures", checked. CE asks those before our override,
-- so with them on, ticking auto dissect would change nothing (CE 7.7). While
-- auto mode is on they are suspended, and disable puts back
-- exactly what was taken.
--
-- A suspension is spent per UETools REGISTRATION, not per enable. UETools starts
-- over on every process open (a restarted game, or CE re-opening the same one),
-- and each scan that finishes registers again under a NEW menu item, while a
-- user's click re-uses the item it is on. So a registration under an item this
-- enable has not dealt with yet is UETools' own, and is suspended; one under an
-- item it has dealt with -- suspended already, or found with its hooks off -- is
-- the user's, and is left alone.
--
-- Always through UETools' OWN functions and globals, never CE's callback lists:
-- 7.7 hands out callback ids by a rule the older CE source does not explain, so
-- an id is not a slot to reason about. Every UETools name is read at call time:
-- its functions exist only where the extension is installed, its registration
-- only once its scan has finished.
-- ----------------------------------------------------------------
-- Its functions are globals the extension defines; an older CE, or a CE without
-- the extension loaded, has none, and then nothing here is touched.
local function uetoolsPresent()
    return type(unregisterUEngineStructureLookupCallbacks) == "function"
end

local function uetoolsMenuItem()
    local ue = UEngine
    local gui = type(ue) == "table" and ue.GUI or nil
    if type(gui) ~= "table" then return nil end
    return gui.miStructureDissectCallbackStatus
end

-- Live = its hooks registered AND its menu item present. UETools creates the item
-- in the same synchronize() call that registers the hooks, so the item marks a
-- finished registration for the CURRENT engine; the hooks alone do not. On a
-- process change UEInfoScanner rebuilds UEngine and drops its dissect override
-- but not its name lookup, and creates the item again only when the new scan
-- ends. Suspending that leftover would record a suspension with no item, and
-- restoring it would register UETools' callbacks against an engine it has not
-- scanned.
local function uetoolsLive()
    return (UEngineStructNameLookup ~= nil or UEngineStructDissect ~= nil)
        and uetoolsMenuItem() ~= nil
end

-- Has this enable already dealt with the UETools item that is current now?
-- ST.uetoolsSeen names the engine and item it dealt with last; a different
-- engine or item is UETools starting over, not the user.
local function uetoolsIsSeen()
    local seen = ST.uetoolsSeen
    return seen ~= nil and seen.engine == UEngine and seen.item == uetoolsMenuItem()
end

-- Returns true, or false plus the reason. A failure is warned ungated here AND
-- returned: the CE record closes the Lua Engine window after a clean enable, and
-- has to know not to close it over the warning.
local function suspendUETools()
    local item = uetoolsMenuItem()
    -- Recorded BEFORE the call: an unregister that raises halfway still leaves
    -- something for disable to put back. It replaces any earlier record, which
    -- names a registration UETools has since started over from.
    local rec = { engine = UEngine, item = item, unchecked = false }
    ST.suspendedUETools = rec
    -- Seen even when the call fails, or the watch would retry it -- and warn --
    -- on every tick.
    ST.uetoolsSeen = { engine = rec.engine, item = item }
    local ok, err = pcall(unregisterUEngineStructureLookupCallbacks)
    if not ok then
        -- Its hooks may still be registered, so the item keeps its tick: an
        -- unchecked item over live hooks would misreport UETools' state.
        local msg = "could not suspend CE's own UE dissector (UETools), so it may still answer " ..
                    "Define new structure instead of UE5Dumper: " .. tostring(err)
        warn("%s", msg)
        return false, msg
    end
    -- Assigning Checked does not fire the item's OnClick (LCL's TMenuItem.SetChecked
    -- never calls Click; only a user's click does), so this cannot re-enter UETools'
    -- own register / unregister handler. An item that was already unchecked stays
    -- that way on restore: disable puts back what it found.
    local okC, errC = pcall(function()
        if item.Checked then
            item.Checked = false
            rec.unchecked = true
        end
    end)
    if not okC then
        local msg = "CE's own UE dissector (UETools) is suspended, but its 'Use when dissecting " ..
                    "structures' item could not be unchecked: " .. tostring(errC)
        warn("%s", msg)
        return false, msg
    end
    log("CE's own UE dissector (UETools) suspended while auto dissect is on")
    return true
end

-- Returns true, or false plus the reason, warned ungated for the same reason as
-- suspendUETools -- and because a failed restore leaves the user's CE setting
-- changed.
local function restoreUETools()
    local rec = ST.suspendedUETools
    ST.suspendedUETools = nil   -- cleared on every path: a stale record must not outlive this disable
    if not rec then return true end
    -- A rebuilt UEngine or a new item means UETools started over after the last
    -- suspension recorded here: its scan has not finished, or finished after the
    -- watch's last tick. Either way it registers itself when the scan finishes,
    -- and what was suspended belonged to a registration that is gone.
    if UEngine ~= rec.engine or uetoolsMenuItem() ~= rec.item then
        log("UETools started over while auto dissect was on; left to register itself")
        return true
    end
    -- Back on already: the user re-checked the item while auto mode was on.
    -- There is nothing to restore, and re-registering would only churn its ids.
    -- Both hooks, not either: UETools' unregister clears its name lookup before
    -- touching the dissect override, so a suspension that raised halfway leaves
    -- the override alone set -- and its register unregisters first, so calling
    -- it over that half state cannot register anything twice.
    if UEngineStructNameLookup ~= nil and UEngineStructDissect ~= nil then
        log("CE's own UE dissector (UETools) is already back on; left as it is")
        return true
    end
    local ok, err = pcall(registerUEngineStructureLookupCallbacks)
    if not ok then
        -- The item keeps the unchecked state that matches its unregistered hooks,
        -- so a click on it is the user's way back.
        local msg = "could not put CE's own UE dissector (UETools) back on: " .. tostring(err) ..
                    " -- turn it on again from Unreal Engine -> Use when dissecting structures"
        warn("%s", msg)
        return false, msg
    end
    if rec.unchecked then
        local okC, errC = pcall(function() rec.item.Checked = true end)
        if not okC then
            local msg = "CE's own UE dissector (UETools) is back on, but its 'Use when dissecting " ..
                        "structures' item could not be re-checked: " .. tostring(errC)
            warn("%s", msg)
            return false, msg
        end
    end
    log("CE's own UE dissector (UETools) restored")
    return true
end

-- Deals with the UETools item that is current now, once: a live registration
-- under it is suspended, and one found with its hooks off is left to the user.
-- Either way a later re-check of that item is the user's: they can turn UETools
-- on again from its menu, and fighting that would take the choice away from them.
-- Returns as suspendUETools does.
local function dealWithUETools()
    if uetoolsIsSeen() then return true end
    local item = uetoolsMenuItem()
    if item == nil then return true end   -- no finished scan for this engine yet
    if uetoolsLive() then return suspendUETools() end
    -- A finished scan with its hooks off: the user turned UETools off, or a
    -- restore of ours failed and said so. Nothing to suspend, nothing to put back.
    ST.uetoolsSeen = { engine = UEngine, item = item }
    return true
end

-- ----------------------------------------------------------------
-- The CE record that turned auto mode on. [AOBM-DISSECT-UETOOLS]
--
-- CE can take a record's tick away without running its [DISABLE]: on opening
-- another process, when the user agrees to disable the table's entries
-- (addresslist.disableAllWithoutExecute only clears Active), and when a ticked
-- record is deleted (it is freed, not deactivated). Ours would then stay registered
-- -- and UETools suspended -- under a record showing auto mode off. So the record
-- hands enableAutoCallback its memrec, and the watch turns auto mode off once
-- that record is gone, or unticked after the watch has seen it ticked: CE sets
-- Active only after [ENABLE] returns, so a tick can land before that.
--
-- The record's ID is kept, never the record: the userdata of a deleted record
-- points at a freed object. In the CE source we have (older than 7.7) a new
-- record is numbered one past the highest ID in the list, and a pasted one keeps
-- its ID when no record holds it, so a deleted owner's ID can come back on the
-- next record added. That record starts unticked. Once a tick has seen the owner
-- ticked, the watch reads it as the owner unticked and turns auto mode off; an ID
-- taken over before then is followed as the owner -- the same first-interval
-- window as an untick that lands before any tick has seen the record ticked.
--
-- The latest enable names the record followed. A re-tick after CE's untick lands
-- on the already-registered path and is followed from then on; an enable with
-- no record (an older record, CE's Lua console) is followed by nobody, and auto
-- mode then stays on until something disables it.
-- ----------------------------------------------------------------
local AUTO_WATCH_MS = 2000   -- UETools can finish a scan or start over, and CE can untick the record, at any time

local function adoptOwner(rec)
    ST.ownerRecordId, ST.ownerSeenActive = nil, false
    if rec == nil then return end
    local ok, id = pcall(function() return rec.ID end)
    if ok and type(id) == "number" then
        ST.ownerRecordId = id
    else
        log("the enabling record's ID could not be read (%s); auto dissect follows no record", tostring(id))
    end
end

-- "gone", "off" or "on"; nil when no record is followed, or when the address
-- list could not be read -- nothing is decided from what could not be seen.
local function ownerState()
    local id = ST.ownerRecordId
    if id == nil then return nil end
    local ok, state = pcall(function()
        local mr = getAddressList().getMemoryRecordByID(id)
        if mr == nil then return "gone" end
        return mr.Active and "on" or "off"
    end)
    if not ok then
        log("the Auto Structure Dissect record could not be looked up: %s", tostring(state))
        return nil
    end
    return state
end

-- One watch however many times the module is loaded: ST holds it, so disable --
-- or a re-loaded module's disable -- can destroy it.
local function stopAutoWatch()
    local t = ST.autoWatch
    ST.autoWatch = nil
    if t then pcall(function() t.Enabled = false; t.destroy() end) end
end

-- One tick of the watch that runs while ours are registered: it follows the
-- record, catches a UETools scan finishing after our enable, and UETools
-- starting over on a process open. The record comes first: turning auto mode
-- off restores UETools, so suspending a new registration first would be undone
-- at once.
local function autoWatchTick()
    if not ST.callbackIdOverride then
        stopAutoWatch()   -- ours are gone: nothing to follow, nothing to stand in for
        return
    end
    local owner = ownerState()
    if owner == "on" then
        ST.ownerSeenActive = true
    elseif owner == "gone" or (owner == "off" and ST.ownerSeenActive) then
        log("the Auto Structure Dissect record was %s without its [DISABLE]; turning auto dissect off",
            owner == "gone" and "deleted" or "unticked")
        -- A restore that fails warns ungated inside; a timer has no caller to tell.
        dissect.disableAutoCallback()
        return
    end
    if uetoolsPresent() then
        dealWithUETools()   -- reports its own failure, for the same reason
    end
end

-- A re-load re-points the running watch at this load's tick.
local function ensureAutoWatch()
    local t = ST.autoWatch
    if not t then
        t = createTimer(nil, false)   -- no owner: ST holds it
        t.Interval = AUTO_WATCH_MS
        ST.autoWatch = t
    end
    t.OnTimer = function() autoWatchTick() end
    t.Enabled = true
end

-- Called with ours registered: a registration of ours that raises must not leave
-- the user with neither dissector. Starts or stops the watch for what there is
-- to watch now, and deals with UETools. Returns as suspendUETools does.
local function watchAutoMode()
    if ST.ownerRecordId == nil and not uetoolsPresent() then
        stopAutoWatch()   -- no record to follow, and no UETools to stand in for
        return true
    end
    -- From here the watch runs until ours are unregistered, or a later enable
    -- finds nothing to watch: the record it follows can change with each enable,
    -- and UETools can re-register after any scan.
    ensureAutoWatch()
    if not uetoolsPresent() then return true end
    return dealWithUETools()
end

-- ----------------------------------------------------------------
-- PUBLIC: Enable/disable auto-dissect callbacks
--
-- enableAutoCallback takes the CE memory record that turned auto mode on -- the
-- record's [ENABLE] passes its memrec -- or nothing; see "The CE record that
-- turned auto mode on" above for what it is used for.
--
-- Each returns true, or false plus a reason when CE's own UE dissector could not
-- be suspended (enable) or put back (disable). That is RETURNED, not raised: our
-- callbacks are registered or unregistered either way, so a raise would make the
-- CE record untick over live callbacks or claim they are still registered.
-- ----------------------------------------------------------------
function dissect.enableAutoCallback(ownerRecord)
    if ST.callbackIdOverride then
        -- Still adopts the record and stands in for UETools below: a re-tick
        -- after CE's process-change untick lands here, with UETools registered
        -- again for the new game.
        log("Auto callback already registered")
    else
        ST.callbackIdOverride    = registerStructureDissectOverride(dissectOverrideCallback)
        ST.callbackIdNameLookup  = registerStructureNameLookup(nameLookupCallback)
        warnedCallbackFailure = false   -- fresh registration: allow the one-time warning again
        callbackFailStreak    = 0
        log("Auto dissect callbacks registered")
    end
    -- Adopted only once ours are registered: an enable that raised above follows
    -- nothing.
    adoptOwner(ownerRecord)
    return watchAutoMode()
end

function dissect.disableAutoCallback()
    stopAutoWatch()
    ST.ownerRecordId, ST.ownerSeenActive = nil, nil   -- the next enable names its own
    if ST.callbackIdOverride then
        unregisterStructureDissectOverride(ST.callbackIdOverride)
        ST.callbackIdOverride = nil
    end
    if ST.callbackIdNameLookup then
        unregisterStructureNameLookup(ST.callbackIdNameLookup)
        ST.callbackIdNameLookup = nil
    end
    ST.uetoolsSeen = nil   -- the next enable deals with whatever UETools has then
    log("Auto dissect callbacks unregistered")
    return restoreUETools()
end

-- ----------------------------------------------------------------
-- PUBLIC: Clear all created structures
-- ----------------------------------------------------------------
function dissect.clearAll()
    for _, s in ipairs(ST.structList) do
        if isListed(s) then
            pcall(function() s:removeFromGlobalStructureList() end)
            pcall(function() s:Destroy() end)
        end
    end
    ST.structList = {}
    ST.structCache = {}
    ST.structNames = {}
    log("All structures cleared")
end

-- ----------------------------------------------------------------
-- Exposed for tests only. getTypeInfo maps a property type to a row's CE type, width and display
-- method; reaching it pins that mapping without building a structure through the stubbed CE. Where
-- a delegate row sits is delegatePayloadPad's answer, and that one IS reachable through the public
-- API: it is the row's offset.
-- ----------------------------------------------------------------
dissect._getTypeInfo = getTypeInfo

-- ----------------------------------------------------------------
-- Module return
-- ----------------------------------------------------------------
return dissect
