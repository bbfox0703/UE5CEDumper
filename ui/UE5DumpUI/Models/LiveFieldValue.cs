using CommunityToolkit.Mvvm.ComponentModel;
using System;
using System.Linq;
using UE5DumpUI.Core;

namespace UE5DumpUI.Models;

/// <summary>
/// A sub-field value within a struct array element.
/// </summary>
public sealed class StructSubFieldValue
{
    public string Name { get; init; } = "";
    public string TypeName { get; init; } = "";
    public int Offset { get; init; }
    public int Size { get; init; }
    public string Value { get; init; } = "";
    // Pointer resolution for ObjectProperty/ClassProperty sub-fields
    public string PtrAddress { get; init; } = "";
    public string PtrName { get; init; } = "";
    public string PtrClassName { get; init; } = "";
    public string PtrClassAddr { get; init; } = "";
    /// <summary>The member's UEnum, or "" when it is not an enum.</summary>
    public string EnumAddr { get; init; } = "";
    /// <summary>That enum's names, one list for every member of the array that holds it; null when not read.</summary>
    public List<EnumEntryValue>? EnumEntries { get; init; }
}

/// <summary>
/// A single element value from an array (scalar / pointer / struct).
/// </summary>
public sealed class ArrayElementValue
{
    public int Index { get; init; }
    public string Value { get; init; } = "";
    public string Hex { get; init; } = "";
    public string EnumName { get; init; } = "";
    /// <summary>Raw integer value for CE DropDownList (enum value or FName ComparisonIndex).</summary>
    public long RawIntValue { get; init; }
    // Pointer array fields
    public string PtrAddress { get; init; } = "";
    public string PtrName { get; init; } = "";
    public string PtrClassName { get; init; } = "";
    // Struct sub-fields
    public List<StructSubFieldValue>? StructFields { get; init; }
}

/// <summary>
/// A single element from a Map or Set container.
/// </summary>
public sealed class ContainerElementValue
{
    public int Index { get; init; }
    /// <summary>Map: formatted key; Set: formatted element.</summary>
    public string Key { get; init; } = "";
    /// <summary>Map: formatted value; Set: unused.</summary>
    public string Value { get; init; } = "";
    public string KeyHex { get; init; } = "";
    public string ValueHex { get; init; } = "";
    /// <summary>For pointer keys: resolved name.</summary>
    public string KeyPtrName { get; init; } = "";
    /// <summary>For pointer keys: UObject* address (hex string).</summary>
    public string KeyPtrAddress { get; init; } = "";
    /// <summary>For pointer keys: class name of the pointed-to object.</summary>
    public string KeyPtrClassName { get; init; } = "";
    /// <summary>For pointer values: resolved name.</summary>
    public string ValuePtrName { get; init; } = "";
    /// <summary>For pointer values: UObject* address (hex string).</summary>
    public string ValuePtrAddress { get; init; } = "";
    /// <summary>For pointer values: class name of the pointed-to object.</summary>
    public string ValuePtrClassName { get; init; } = "";
}

/// <summary>
/// A single enum entry (value + name) for CE DropDownList.
/// </summary>
public sealed class EnumEntryValue
{
    public long Value { get; init; }
    public string Name { get; init; } = "";
}

/// <summary>
/// Result of reading array elements via read_array_elements command.
/// </summary>
public sealed class ArrayElementsResult
{
    public int TotalCount { get; init; }
    public int ReadCount { get; init; }
    public string InnerType { get; init; } = "";
    public int ElemSize { get; init; }
    public List<ArrayElementValue> Elements { get; init; } = new();
}

/// <summary>
/// A single field value read from a live UObject instance.
/// </summary>
/// <remarks>
/// ⚠ <b>Row objects SURVIVE a refresh.</b> [LWREFRESH-2026-08-21]
///
/// <para>Live Walker's refresh must not assign <c>Fields[i] = newFields[i]</c>: the
/// <c>DataGridCollectionView</c> splits each indexer assignment into Remove+Add, so the grid ends
/// up <b>exactly one row higher</b> per Refresh, cumulatively; a single Clear+Add jumps it to the
/// top.</para>
///
/// <para>So the refresh copies values onto the EXISTING row via
/// <see cref="CopyLiveValuesFrom"/>, and the members that can differ between two walks of the same
/// object are observable so the cells still repaint. The structural ones stay <c>init</c> on
/// purpose. That is sound only because the in-place branch reuses the rows solely for the SAME
/// object (address AND class) with the SAME row layout (<c>Name</c>, <c>Offset</c>,
/// <c>TypeName</c>, <c>Size</c> and guessed-ness, row by row; a guessed row's <c>TypeName</c> is
/// compared without its value-driven <c>?</c>). A looser check would let another instance of the
/// same class — or moved Guess? rows — keep this row's <c>init</c> members, the absolute
/// <c>StructDataAddr</c> among them. [P4-OTHER-INSTANCE] [P4-GUESS-SHIFT]</para>
///
/// <para>⚠ A few members CAN change on the same object with the same layout — the map/set element
/// lists, the container data addresses with the map/set geometry published beside them,
/// <c>PtrClassAddr</c> and the names of an enum. They are <c>init</c> to the outside but backed by plain fields that
/// <see cref="CopyLiveValuesFrom"/> refreshes, so a same-object refresh takes them too.
/// <c>ArrayElements</c> is publicly settable (the array drill persists fetched elements onto it)
/// and is refreshed there as well. [W1-CONTAINER-STALE] [P4-CONTAINER-BASE] [P4-PTRCLASS]</para>
/// </remarks>
public sealed partial class LiveFieldValue : ObservableObject
{
    public string Name { get; init; } = "";
    public string TypeName { get; init; } = "";
    public int Offset { get; init; }
    public int Size { get; init; }

    /// <summary>
    /// True when this row is NOT reachable from the current object by a byte offset —
    /// it was derived from a back-reference, not read out of a reflected field. The
    /// GWorld actor list is the only producer today: <c>ULevel::Actors</c> carries no
    /// UPROPERTY, so the actors under "Start from GWorld" are
    /// reconstructed from each actor's <c>Outer</c> and there is no offset — and no
    /// element index — that walks UWorld to them.
    ///
    /// <para><b>Offset stays 0 on such a row and MUST NOT be treated as one.</b> A
    /// pointer chain built through it emits <c>[UWorld + 0]</c>, which is the world's
    /// vtable pointer — that is the whole defect this flag exists to stop. Navigation
    /// stamps <c>BreadcrumbItem.FieldOffset = -1</c> for these (the marker
    /// <see cref="ViewModels.LiveWalkerViewModel.PathStepToBreadcrumbs"/> already uses
    /// for the same hop), and every CE export re-roots the spine there.</para>
    /// </summary>
    public bool HasNoParentOffset { get; init; }

    /// <summary>
    /// Offset column text: hex, or an em dash when the row has no parent offset at all
    /// (<see cref="HasNoParentOffset"/>). Displaying those as "0x0" is what made a
    /// derived actor look like a field at offset zero. Sorting still uses
    /// <see cref="Offset"/>.
    /// </summary>
    public string OffsetDisplay => HasNoParentOffset ? "—" : $"0x{Offset:X}";

    /// <summary>True if this field was heuristically guessed (not from UE reflection).</summary>
    public bool IsGuessed { get; init; }

    /// <summary>
    /// True for a row the DLL lays out from memory it recognised by shape, not from reflection: an owner's
    /// subsystem map. Its offset and layout are real, so it navigates and exports to CE like a reflected
    /// field; it is not a declared member, so the exporters that rebuild the class's declaration leave it out.
    /// </summary>
    public bool IsSynthetic { get; init; }

    /// <summary>Raw hex value (always populated for readable fields).</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    [ObservableProperty] private string _hexValue = "";

    /// <summary>Human-readable typed value (for Float, Int, Bool, etc.).</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    [ObservableProperty] private string _typedValue = "";

    /// <summary>For ObjectProperty: address of the referenced object.</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    // [A3-PTR-NAV-REPAINT] The → button and the Ptr copy column bind to IsPointerNavigation, the {}
    // button to IsStructNavigation (derived from it). A pointer null at the first walk that gains a
    // target on a same-object refresh repainted its name but stayed undrillable.
    [NotifyPropertyChangedFor(nameof(IsPointerNavigation))]
    [NotifyPropertyChangedFor(nameof(IsStructNavigation))]
    [NotifyPropertyChangedFor(nameof(IsNavigable))]
    [ObservableProperty] private string _ptrAddress = "";

    /// <summary>For ObjectProperty: name of the pointed-to object.</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    [ObservableProperty] private string _ptrName = "";

    /// <summary>For ObjectProperty: class name of the pointed-to object.</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    [ObservableProperty] private string _ptrClassName = "";

    /// <summary>For ObjectProperty: UClass* address of the pointed-to object (for CSX drilldown).</summary>
    /// <remarks>A VALUE, not layout: a retargeted pointer (the Pawn going from hero to car) changes
    /// it, and both exporters pass it to <c>walk_instance</c> as the class override — so a stale one
    /// walked the car with the hero's class. Init-only to the outside, refreshed by
    /// <see cref="CopyLiveValuesFrom"/>. [P4-PTRCLASS]</remarks>
    public string PtrClassAddr { get => _ptrClassAddr; init => _ptrClassAddr = value; }
    private string _ptrClassAddr = "";

    /// <summary>[CEXML-HANDLE-HOP] <see cref="PtrAddress"/> was resolved from a handle (an object index and serial)
    /// where <see cref="TypeName"/> does not show it -- an OptionalProperty wrapping a weak / soft / lazy pointer.
    /// A row typed as a handle is known by its type (<c>CeXmlExportService.IsHandleSlotType</c>). Sent by the DLL as
    /// <c>ptr_via_handle</c>; an older DLL never sends it.</summary>
    /// <remarks>A VALUE, like <see cref="PtrClassAddr"/>: an optional unset at one walk and set at the next gains
    /// it, so <see cref="CopyLiveValuesFrom"/> refreshes it with the pointer.</remarks>
    public bool PtrViaHandle { get => _ptrViaHandle; init => _ptrViaHandle = value; }
    private bool _ptrViaHandle;

    /// <summary>For BoolProperty: bit index (0-7) within the byte; -1 = not a bool.</summary>
    public int BoolBitIndex { get; init; } = -1;

    /// <summary>For BoolProperty: raw FieldMask byte.</summary>
    public int BoolFieldMask { get; init; }

    /// <summary>For BoolProperty: the DLL recognised the NATIVE layout (FieldSize 1, FieldMask
    /// 0xFF) — a whole-byte bool (every Blueprint bool, a plain <c>bool bFoo;</c>, every
    /// container element) that is written as 0x01 / 0x00. False with <see cref="BoolFieldMask"/>
    /// 0 means UNRESOLVED, not native: the probe missed, and the byte may hold up to 8 packed
    /// bools. [A3-BOOL-NATIVE-NOWRITE]</summary>
    public bool BoolNative { get; init; }

    /// <summary>For BoolProperty: byte offset within the field for bitfield reads/writes.</summary>
    public int BoolByteOffset { get; init; }

    /// <summary>For ArrayProperty: element count (-1 = not an array).</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    [NotifyPropertyChangedFor(nameof(IsContainerNavigable))]   // [P4-CONTAINER-BASE]: 0 -> N must show []
    [ObservableProperty] private int _arrayCount = -1;

    /// <summary>For ArrayProperty: inner element type name (e.g., "FloatProperty", "StructProperty").</summary>
    public string ArrayInnerType { get; init; } = "";

    /// <summary>For ArrayProperty (struct arrays): UScriptStruct name (e.g., "FVector").</summary>
    public string ArrayStructType { get; init; } = "";

    /// <summary>For ArrayProperty: element size in bytes.</summary>
    public int ArrayElemSize { get; init; }

    /// <summary>For ArrayProperty: Inner FProperty* address (for read_array_elements command).</summary>
    public string ArrayInnerAddr { get; init; } = "";

    /// <summary>For ArrayProperty: TArray::Data base address (for computing element addresses in container view).</summary>
    /// <remarks>Moves when the array reallocates, so it is refreshed by
    /// <see cref="CopyLiveValuesFrom"/> together with <see cref="ArrayElements"/>. [P4-CONTAINER-BASE]</remarks>
    public string ArrayDataAddr { get => _arrayDataAddr; init => _arrayDataAddr = value; }
    private string _arrayDataAddr = "";

    /// <summary>For ArrayProperty (struct arrays): UScriptStruct* address for struct element navigation.</summary>
    public string ArrayStructClassAddr { get; init; } = "";

    /// <summary>UE 5.3+ access-detector pad in front of a delegate payload: 8 on a CHECKED
    /// build (Debug/Development/DebugGame), 0 on Shipping/Test and every UE &lt;= 5.2.
    /// ⛔ Exporters MUST add this to <see cref="Offset"/> before emitting a deref or a leaf
    /// for a delegate field — otherwise <c>Offsets=[0]</c> derefs the detector rather than
    /// <c>InvocationList::Data</c> and the CE record points at address 0.
    /// Derived by the DLL from the engine's own ElementSize and sent on the wire; do NOT
    /// re-derive it here.</summary>
    public int DelegatePad { get; init; }

    /// <summary>[A4-DELEGATE-ARRAY-PAD] The same pad, per ELEMENT of a <c>TArray&lt;FScriptDelegate&gt;</c>
    /// (<c>array_elem_delegate_pad</c>): its elements are the standalone unicast delegate, which carries the
    /// detector on a checked build. ⛔ Never part of <see cref="DelegatePad"/>, which moves the FIELD, whose own
    /// bytes are the TArray header. Exporters add it to each element's offset, and only for an ArrayProperty:
    /// a multicast's invocation-list elements are never padded.</summary>
    public int ArrayElemDelegatePad { get; init; }

    /// <summary>For ArrayProperty (soft arrays): sizeof(FName) in bytes (8 normal, 12 with CasePreservingName). 0 = not a soft array.</summary>
    public int SoftArrayFNameSize { get; init; }

    /// <summary>For ArrayProperty (soft arrays): true when FSoftObjectPath uses FTopLevelAssetPath (UE >= 5.1) — two FNames at PathOffset / PathOffset+fnameSize. False = single FName AssetPathName at PathOffset (UE4 / UE5.0).</summary>
    public bool SoftArrayIsTopLevelAssetPath { get; init; }

    /// <summary>For ArrayProperty (soft arrays): byte offset of FSoftObjectPath inside the TSoftObjectPtr element.
    /// 0x10 up to UE 5.2, 0x08 from UE 5.3 — which deleted TPersistentObjectPtr::TagAtLastTest.
    /// Derived DLL-side from the property's ElementSize; 0 = not a soft array, or a DLL that does not send it,
    /// where 0x10 is the only safe assumption.
    /// ⚠ Do not bake 0x10: on any UE 5.3+ title that reads AssetName where PackageName should be.</summary>
    public int SoftArrayPathOffset { get; init; }

    /// <summary>For ArrayProperty: inline scalar element values (up to 64).
    /// Settable so an array container view can persist the elements it fetched on demand
    /// (struct arrays whose inner struct reflects 0 fields get no inline walk preview)
    /// onto the cached container field, so Back-navigation re-renders the same rows.</summary>
    public List<ArrayElementValue>? ArrayElements { get; set; }

    /// <summary>For ArrayProperty (enum/byte-with-enum): UEnum* address for CE DropDownList sharing.</summary>
    public string ArrayEnumAddr { get => _arrayEnumAddr; init => _arrayEnumAddr = value; }
    private string _arrayEnumAddr = "";

    /// <summary>For ArrayProperty (enum/byte-with-enum): full UEnum entries for CE DropDownList.</summary>
    public List<EnumEntryValue>? ArrayEnumEntries { get => _arrayEnumEntries; init => _arrayEnumEntries = value; }
    private List<EnumEntryValue>? _arrayEnumEntries;

    /// <summary>For MapProperty: entry count (-1 = not a map).</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    [NotifyPropertyChangedFor(nameof(IsContainerNavigable))]   // [P4-CONTAINER-BASE]: 0 -> N must show []
    [ObservableProperty] private int _mapCount = -1;

    /// <summary>For MapProperty: key type name (e.g. "StrProperty").</summary>
    public string MapKeyType { get; init; } = "";

    /// <summary>For MapProperty: value type name (e.g. "IntProperty").</summary>
    public string MapValueType { get; init; } = "";

    /// <summary>For MapProperty: key element size in bytes.</summary>
    public int MapKeySize { get; init; }

    /// <summary>For MapProperty: value element size in bytes.</summary>
    public int MapValueSize { get; init; }

    /// <summary>For MapProperty: TSparseArray::Data base address.</summary>
    /// <remarks>Refreshed by <see cref="CopyLiveValuesFrom"/> ONLY together with
    /// <see cref="MapElements"/>, <see cref="MapStride"/> and <see cref="MapValueOffset"/>: a fresh
    /// base under first-walk elements would pair old sparse indices with the live buffer, and edits
    /// would then corrupt a live entry. [P4-CONTAINER-BASE]</remarks>
    public string MapDataAddr { get => _mapDataAddr; init => _mapDataAddr = value; }
    private string _mapDataAddr = "";

    /// <summary>For MapProperty: UScriptStruct* if key is StructProperty.</summary>
    public string MapKeyStructAddr { get; init; } = "";

    /// <summary>For MapProperty: struct name for key (e.g. "FVector").</summary>
    public string MapKeyStructType { get; init; } = "";

    /// <summary>For MapProperty: UScriptStruct* if value is StructProperty.</summary>
    public string MapValueStructAddr { get; init; } = "";

    /// <summary>For MapProperty: struct name for value.</summary>
    public string MapValueStructType { get; init; } = "";

    /// <summary>For MapProperty: aligned byte offset of value within TPair (may differ from MapKeySize due to alignment).</summary>
    /// <remarks>Published only when the map had elements, so it travels with them. [W1-CONTAINER-STALE]</remarks>
    public int MapValueOffset { get => _mapValueOffset; init => _mapValueOffset = value; }
    private int _mapValueOffset;

    /// <summary>
    /// For MapProperty: the TSparseArray slot stride the DLL read these elements with.
    /// 0 = the DLL did not supply one (a DLL that does not send it, or element data was not read).
    /// <para>
    /// Never recompute this client-side. The real formula is
    /// <c>Align(Align(pairSize, alignof(TPair)) + 8, alignof(TPair))</c> and the alignments do not
    /// cross the wire, so a client-side copy can only guess, and goes stale silently whenever the
    /// DLL's formula changes. Go through <see cref="ContainerGeometry.MapStrideOf"/>.
    /// </para>
    /// <para>Published only when the map had elements, so <see cref="CopyLiveValuesFrom"/> takes it
    /// WITH the element list: fresh elements under a first-walk zero stride would fall back to the
    /// very client-side guess this comment forbids. [W1-CONTAINER-STALE]</para>
    /// </summary>
    public int MapStride { get => _mapStride; init => _mapStride = value; }
    private int _mapStride;

    /// <summary>For MapProperty: inline element preview.</summary>
    /// <remarks>Re-emitted by the DLL on every walk and read straight off the row by both
    /// exporters, so a same-object refresh must take it. [W1-CONTAINER-STALE]</remarks>
    public List<ContainerElementValue>? MapElements { get => _mapElements; init => _mapElements = value; }
    private List<ContainerElementValue>? _mapElements;

    /// <summary>For SetProperty: entry count (-1 = not a set).</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    [NotifyPropertyChangedFor(nameof(IsContainerNavigable))]   // [P4-CONTAINER-BASE]: 0 -> N must show []
    [ObservableProperty] private int _setCount = -1;

    /// <summary>For SetProperty: element type name.</summary>
    public string SetElemType { get; init; } = "";

    /// <summary>For SetProperty: element size in bytes.</summary>
    public int SetElemSize { get; init; }

    /// <summary>
    /// For SetProperty: the TSparseArray slot stride the DLL actually used. 0 = not supplied.
    /// Same rule as <see cref="MapStride"/> — go through <see cref="ContainerGeometry.SetStrideOf"/>.
    /// Travels with <see cref="SetElements"/> for the same reason. [W1-CONTAINER-STALE]
    /// </summary>
    public int SetStride { get => _setStride; init => _setStride = value; }
    private int _setStride;

    /// <summary>For SetProperty: TSparseArray::Data base address.</summary>
    /// <remarks>Same rule as <see cref="MapDataAddr"/>. [P4-CONTAINER-BASE]</remarks>
    public string SetDataAddr { get => _setDataAddr; init => _setDataAddr = value; }
    private string _setDataAddr = "";

    /// <summary>For SetProperty: UScriptStruct* if element is StructProperty.</summary>
    public string SetElemStructAddr { get; init; } = "";

    /// <summary>For SetProperty: struct name for element.</summary>
    public string SetElemStructType { get; init; } = "";

    /// <summary>For SetProperty: inline element preview.</summary>
    /// <remarks>Same rule as <see cref="MapElements"/>. [W1-CONTAINER-STALE]</remarks>
    public List<ContainerElementValue>? SetElements { get => _setElements; init => _setElements = value; }
    private List<ContainerElementValue>? _setElements;

    /// <summary>[FIXED-ARRAY-PAST-FIRST-2026-12-23] How many values a property declared as an array
    /// (<c>int Stats[3]</c>) has; 1 for every other row. Above 1 the row stands for the property and not for a value:
    /// it carries no value, pointer or container of its own, so that nothing can take the first value for the whole,
    /// and <see cref="FixedElements"/> has a row for each.</summary>
    public int FixedCount { get; init; } = 1;

    /// <summary>The values of a fixed array, as ordinary rows of the same owner named <c>Stats[0]</c>,
    /// <c>Stats[1]</c>...; fewer than <see cref="FixedCount"/> when the Array Limit cut them.</summary>
    public List<LiveFieldValue>? FixedElements { get => _fixedElements; init => _fixedElements = value; }
    private List<LiveFieldValue>? _fixedElements;

    /// <summary>This row stands for a whole fixed array.</summary>
    public bool IsFixedArray => FixedCount > 1;

    /// <summary>This row is one value of a fixed array.</summary>
    public bool IsFixedElement { get; init; }

    /// <summary>On the FIRST value of a fixed array the Array Limit cut: which array, and how much of it is here, for an
    /// export that has the values and no longer the array's own row. Null on every other row.</summary>
    public (string Name, int Loaded, int Total)? FixedArrayCut { get; init; }

    /// <summary>The values of this fixed array are listed under its row.</summary>
    [NotifyPropertyChangedFor(nameof(FixedArrayGlyph))]
    [ObservableProperty] private bool _isFixedArrayOpen;

    /// <summary>The open / close button's face.</summary>
    public string FixedArrayGlyph => IsFixedArrayOpen ? "\u25BE" : "\u25B8";

    /// <summary>For StructProperty: absolute address of struct data (instance + offset).</summary>
    public string StructDataAddr { get; init; } = "";

    /// <summary>For StructProperty: UScriptStruct* address for the struct type.</summary>
    public string StructClassAddr { get; init; } = "";

    /// <summary>For StructProperty: struct type name (e.g. "FGameplayAttributeData").</summary>
    public string StructTypeName { get; init; } = "";

    /// <summary>For EnumProperty: resolved enum name (e.g., "ROLE_Authority").</summary>
    [NotifyPropertyChangedFor(nameof(DisplayValue))]
    [NotifyPropertyChangedFor(nameof(ValueTooltip))]
    [NotifyPropertyChangedFor(nameof(EditableValue))]
    [ObservableProperty] private string _enumName = "";

    /// <summary>For EnumProperty: raw enum integer value.</summary>
    public long EnumValue { get; init; }

    /// <summary>For non-array EnumProperty/ByteProperty: UEnum* address for CE DropDownList sharing.</summary>
    public string EnumAddr { get => _enumAddr; init => _enumAddr = value; }
    private string _enumAddr = "";

    /// <summary>For non-array EnumProperty/ByteProperty: full UEnum entries for CE DropDownList.</summary>
    public List<EnumEntryValue>? EnumEntries { get => _enumEntries; init => _enumEntries = value; }
    private List<EnumEntryValue>? _enumEntries;

    /// <summary>For StrProperty: decoded UTF-8 string value.</summary>
    public string StrValue { get; init; } = "";

    /// <summary>For DataTable RowMap: number of rows (-1 = not a DataTable).</summary>
    public int DataTableRowCount { get => _dataTableRowCount; init => _dataTableRowCount = value; }
    private int _dataTableRowCount = -1;

    /// <summary>For DataTable RowMap: row struct name (e.g., "JackDataTableRecipeBook").</summary>
    public string DataTableStructName { get => _dataTableStructName; init => _dataTableStructName = value; }
    private string _dataTableStructName = "";

    /// <summary>For DataTable RowMap: the FName's PADDED SLOT inside the TPair (8, or 16 with CasePreservingName).
    /// ⚠ NOT sizeof(FName), which is 12 under CasePreservingName — RowMap is TMap&lt;FName, uint8*&gt; and the
    /// pointer makes the pair alignof 8, so the 12-byte key pads up to 16. Deliberately different from
    /// SoftArrayFNameSize above, which IS a sizeof. Do not "make them consistent".</summary>
    public int DataTableFNameSize { get => _dataTableFNameSize; init => _dataTableFNameSize = value; }
    private int _dataTableFNameSize;

    /// <summary>For DataTable RowMap: TSparseArray element stride (for CE XML offset calculation).</summary>
    public int DataTableStride { get => _dataTableStride; init => _dataTableStride = value; }
    private int _dataTableStride;

    /// <summary>For DataTable RowMap: UScriptStruct* address for row struct definition.</summary>
    public string DataTableRowStructAddr { get => _dataTableRowStructAddr; init => _dataTableRowStructAddr = value; }
    private string _dataTableRowStructAddr = "";

    /// <summary>For DataTable RowMap: row data for CE XML / CSX export (from WalkDataTableRowsAsync).</summary>
    public List<DataTableRowInfo>? DataTableRowData { get => _dataTableRowData; init => _dataTableRowData = value; }
    private List<DataTableRowInfo>? _dataTableRowData;

    /// <summary>
    /// Take the freshly-walked values from <paramref name="src"/> without replacing this object.
    /// [LWREFRESH-2026-08-21]
    ///
    /// <para>Only the members that can differ between two walks of the SAME object are copied.
    /// The caller has already established that it IS the same object (address and class) with the
    /// same row layout (<c>Name</c>/<c>Offset</c>/<c>TypeName</c>/<c>Size</c>, row by row), so
    /// those are identical by construction and copying them would be noise — and they are
    /// <c>init</c> precisely so that stays true. ⚠ Calling this across two DIFFERENT objects is
    /// <c>[P4-OTHER-INSTANCE]</c>: every member not copied here, the absolute
    /// <c>StructDataAddr</c> among them, would stay the first object's.</para>
    ///
    /// <para>⚠ <c>IsSearchMatch</c> is deliberately NOT copied. The refresh path re-runs
    /// <c>MarkSearchMatches</c> over the NEW rows before this is called, so taking the flag from
    /// <paramref name="src"/> would be right by luck; but callers that copy outside that path would
    /// silently clear a highlight. The marker owns that flag.</para>
    /// </summary>
    public void CopyLiveValuesFrom(LiveFieldValue src)
    {
        // [W1-CONTAINER-STALE] [P4-CONTAINER-BASE] [P4-PTRCLASS] The container data and the
        // pointer's class go in FIRST, and silently (plain fields), so every notification below
        // repaints from the NEW data. ArrayElements assigned after ArrayCount would let ArrayCount's
        // repaint render the new count over the old list, and the list itself raises nothing.
        // The geometry and the data address travel WITH the element lists, never alone: the DLL
        // publishes the map/set stride and value offset only when the container had elements, and
        // the data address whenever the allocation exists (Data != 0, even at count 0). A fresh
        // base or stride under old elements would pair old sparse indices with the live buffer.
        bool listsChanged = !ReferenceEquals(ArrayElements, src.ArrayElements)
                         || !ReferenceEquals(_mapElements, src.MapElements)
                         || !ReferenceEquals(_setElements, src.SetElements)
                         || !ReferenceEquals(_fixedElements, src.FixedElements);
        // [DATATABLE-REFRESH-REBUILD] A RowMap row's reading is one: the rows and the layout they were read with.
        bool tableRowsChanged = !ReferenceEquals(_dataTableRowData, src.DataTableRowData);
        _dataTableRowCount      = src.DataTableRowCount;
        _dataTableStructName    = src.DataTableStructName;
        _dataTableFNameSize     = src.DataTableFNameSize;
        _dataTableStride        = src.DataTableStride;
        _dataTableRowStructAddr = src.DataTableRowStructAddr;
        _dataTableRowData       = src.DataTableRowData;
        _fixedElements  = src.FixedElements;
        ArrayElements   = src.ArrayElements;
        _arrayDataAddr  = src.ArrayDataAddr;
        _mapElements    = src.MapElements;
        _mapDataAddr    = src.MapDataAddr;
        _mapStride      = src.MapStride;
        _mapValueOffset = src.MapValueOffset;
        _setElements    = src.SetElements;
        _setDataAddr    = src.SetDataAddr;
        _setStride      = src.SetStride;
        _ptrClassAddr   = src.PtrClassAddr;
        _ptrViaHandle   = src.PtrViaHandle;   // [CEXML-HANDLE-HOP]
        // [AOBM-PLUSCE-DROPDOWN] An enum belongs to the type, so a walk that names it is right for good, and one that
        // does not (the DLL sends an array's only with elements in it) says nothing about it.
        if (src.EnumAddr.Length > 0) _enumAddr = src.EnumAddr;
        if (src.EnumEntries != null) _enumEntries = src.EnumEntries;
        if (src.ArrayEnumAddr.Length > 0) _arrayEnumAddr = src.ArrayEnumAddr;
        if (src.ArrayEnumEntries != null) _arrayEnumEntries = src.ArrayEnumEntries;

        HexValue     = src.HexValue;
        TypedValue   = src.TypedValue;
        PtrAddress   = src.PtrAddress;
        PtrName      = src.PtrName;
        PtrClassName = src.PtrClassName;
        ArrayCount   = src.ArrayCount;
        MapCount     = src.MapCount;
        SetCount     = src.SetCount;
        EnumName     = src.EnumName;
        FieldAddress = src.FieldAddress;

        // A list whose CONTENT changed at an unchanged count raised nothing above. Repaint the cell
        // AND its hover: ValueTooltip is the 200 px cell's overflow, so both or neither.
        if (listsChanged || tableRowsChanged)
        {
            OnPropertyChanged(nameof(DisplayValue));
            OnPropertyChanged(nameof(ValueTooltip));
        }
        if (tableRowsChanged) OnPropertyChanged(nameof(IsContainerNavigable));   // a table can empty, or fill
    }

    /// <summary>Display-friendly value string.</summary>
    public string DisplayValue =>
        // Intrinsic FDateTime / FTimespan structs carry no readable preview (a single
        // raw int64 Ticks). Format them human-readable here, display-only — TypedValue
        // stays empty so edit (raw ticks via the synthesized child) and CE/CSX export
        // are unaffected.
        DecodeDateTimeStruct(StructTypeName, HexValue) ??
        (IsFixedArray ? FormatFixedArrayDisplay() :
        !string.IsNullOrEmpty(TypedValue) ? TypedValue :
        !string.IsNullOrEmpty(PtrName) ? $"{PtrName} ({PtrClassName})" :
        !string.IsNullOrEmpty(StructTypeName) ? $"{{{StructTypeName}}}" :
        ArrayCount >= 0 && !string.IsNullOrEmpty(ArrayInnerType)
            ? FormatArrayDisplay()
            : ArrayCount >= 0 ? $"[{ArrayCount} elements]" :
        MapCount >= 0 ? FormatMapDisplay() :
        SetCount >= 0 ? FormatSetDisplay() :
        DataTableRowCount >= 0 ? $"{{DataTable: {DataTableRowCount} rows, {DataTableStructName}}}" :
        !string.IsNullOrEmpty(StrValue) ? $"\"{StrValue}\"" :
        DecodeHexAsNumeric(TypeName, HexValue) ??
        (!string.IsNullOrEmpty(HexValue) ? HexValue :
        ""));

    /// <summary>
    /// The full <see cref="DisplayValue"/>, for the Value column's hover tooltip — or
    /// <c>null</c> when there is nothing to show.
    /// </summary>
    /// <remarks>
    /// <para>
    /// The Value cell is a fixed 200 px <c>TextBlock</c>
    /// (<c>Views/LiveWalkerPanel.axaml</c>), so anything longer is simply invisible —
    /// there is not even a trimming ellipsis to hint that text was cut.
    /// <c>[V8PREVIEWCLIP-2026-08-23]</c> is what that costs: a DataTable's pre-drill
    /// preview reads
    /// <c>{DataTable: 100 rows, DumperTestTableRow}  ⚠ showing 64 of 100</c>, the badge
    /// is appended LAST, and the prefix alone overflows the column — so without the
    /// tooltip the one disclosure that warns you the grid holds 64 of 100 rows is
    /// unreachable at the default width, on every table, at every N, while the ViewModel
    /// string and its test are correct. Same shape as
    /// <c>[PARAMSSORT-2026-08-22]</c> in another panel.
    /// </para>
    /// <para>
    /// ⚠ Returns <c>null</c>, not <c>""</c>, and that is the point of having a separate
    /// property instead of binding <c>DisplayValue</c> straight to <c>ToolTip.Tip</c>:
    /// Avalonia shows a tooltip whenever <c>Tip</c> is non-null, so an empty string
    /// would pop an empty box on every blank cell. This matches how the other bound
    /// tooltips in this UI behave (<c>XrefInfo</c>, <c>ScoreTooltip</c>).
    /// </para>
    /// <para>
    /// ⚠ Every <c>[NotifyPropertyChangedFor(nameof(DisplayValue))]</c> in this file
    /// carries a matching one for this property. They must stay in lockstep or a live
    /// field's tooltip goes stale while its visible text updates — which is a worse
    /// failure than the clipping, because a stale tooltip looks authoritative.
    /// <c>LiveFieldValueTooltipTests</c> pins the pairing at source level.
    /// </para>
    /// </remarks>
    public string? ValueTooltip => string.IsNullOrEmpty(DisplayValue) ? null : DisplayValue;

    /// <summary>
    /// The full <see cref="TypeName"/>, for the Type column's hover tooltip — or
    /// <c>null</c> when empty.
    /// </summary>
    /// <remarks>
    /// Sibling of <see cref="ValueTooltip"/>, same clipping, one column left. The Type
    /// cell is 115 px and UE type names run long by nature — <c>DataTableRows</c>
    /// renders as <c>DataTableRo</c>, and <c>SoftObjectProperty</c> /
    /// <c>MulticastInlineDelegateProperty</c> are worse, with no ellipsis either.
    ///
    /// <para>⚠ No <c>[NotifyPropertyChangedFor]</c> needed, and that is a fact about
    /// <see cref="TypeName"/>, not an omission: it is <c>init</c>-only and structural —
    /// the same-layout branch of a refresh checks it before reusing rows at all, so it
    /// cannot change under a live row. <see cref="DisplayValue"/> is the opposite and
    /// that is why its twin needs nine notifications. One exception, deliberate: that check
    /// ignores a GUESSED row's value-driven confidence suffix ("Float" vs "Float?"), so a
    /// reused guessed row keeps the first walk's label. [P4-GUESS-SHIFT]</para>
    /// </remarks>
    public string? TypeTooltip => string.IsNullOrEmpty(TypeName) ? null : TypeName;

    /// <summary>Whether this field is a container that can be drilled into (Array/Map/Set/DataTable with data).</summary>
    public bool IsContainerNavigable =>
        !IsGuessed &&
        ((ArrayCount > 0 && !string.IsNullOrEmpty(ArrayInnerType)) ||
        (MapCount > 0 && !string.IsNullOrEmpty(MapKeyType)) ||
        (SetCount > 0 && !string.IsNullOrEmpty(SetElemType)) ||
        DataTableRowCount > 0);

    /// <summary>Whether this field is a clickable pointer to another object.</summary>
    public bool IsNavigable =>
        !IsGuessed &&
        ((!string.IsNullOrEmpty(PtrAddress) && PtrAddress != "0x0") ||
        (!string.IsNullOrEmpty(StructDataAddr) && StructDataAddr != "0x0"));

    /// <summary>Whether this field is a pointer navigation (true) or struct navigation (false).</summary>
    public bool IsPointerNavigation =>
        !string.IsNullOrEmpty(PtrAddress) && PtrAddress != "0x0";

    /// <summary>Whether this field is a struct-inline navigation.</summary>
    public bool IsStructNavigation =>
        !IsPointerNavigation && !string.IsNullOrEmpty(StructDataAddr) && StructDataAddr != "0x0";

    /// <summary>Absolute memory address of this field (instance base + offset). Set by ViewModel.</summary>
    [ObservableProperty] private string _fieldAddress = "";
    /// <summary>[W4-HEXSORT] <see cref="FieldAddress"/> as a ulong, for the AOT-safe numeric column sort (0 when
    /// empty or unparseable, so those rows sort first) -- the InstanceResult / RelatedObject.AddressValue idiom.</summary>
    public ulong FieldAddressValue =>
        ulong.TryParse(FieldAddress.Replace("0x", "", System.StringComparison.OrdinalIgnoreCase),
            System.Globalization.NumberStyles.HexNumber, null, out var v) ? v : 0UL;
    /// <summary>[W4-HEXSORT] <see cref="PtrAddress"/> as a ulong, for the AOT-safe numeric column sort (0 when
    /// empty or unparseable, so those rows sort first) -- the InstanceResult / RelatedObject.AddressValue idiom.</summary>
    public ulong PtrAddressValue =>
        ulong.TryParse(PtrAddress.Replace("0x", "", System.StringComparison.OrdinalIgnoreCase),
            System.Globalization.NumberStyles.HexNumber, null, out var v) ? v : 0UL;

    /// <summary>
    /// Where this field's PAYLOAD starts — <see cref="FieldAddress"/> plus
    /// <see cref="DelegatePad"/>. Identical to <c>FieldAddress</c> for everything except a
    /// delegate on a checked build.
    /// </summary>
    /// <remarks>
    /// ⛔ THE TWO ARE NOT INTERCHANGEABLE. UE 5.3+ puts an 8-byte
    /// <c>FMRSWRecursiveAccessDetector</c> in front of every delegate payload when <c>DO_CHECK</c>
    /// is on, so on a Development build the field STARTS at <c>FieldAddress</c> but its
    /// <c>InvocationList</c> starts 8 bytes later.
    /// <para>
    /// <c>CeXmlExportService.CeOffset</c> follows the same split — the exported record for
    /// <c>Multicast_Inline (980)</c> carries <c>&lt;Address&gt;+988&lt;/Address&gt;</c>, i.e.
    /// the description names the FIELD offset while the address names the PAYLOAD. The one-click
    /// buttons beside each row go through this property for the same reason: the unpadded address
    /// is the access detector, which reads 0. [CEPATHS-UNPADDED-2026-09-09]
    /// </para>
    /// ⚠ <see cref="FieldAddress"/> stays UNPADDED and is what the Address column shows,
    /// deliberately: it is the address of the FIELD, which is what a reader comparing against
    /// an offset table expects. This property is for the CE-facing paths, which want the bytes.
    /// </remarks>
    public string PayloadAddress
    {
        get
        {
            if (DelegatePad <= 0 || string.IsNullOrEmpty(FieldAddress)) return FieldAddress;
            var s = FieldAddress.StartsWith("0x", StringComparison.OrdinalIgnoreCase)
                ? FieldAddress[2..] : FieldAddress;
            return ulong.TryParse(s, System.Globalization.NumberStyles.HexNumber,
                                  System.Globalization.CultureInfo.InvariantCulture, out var a)
                ? "0x" + (a + (ulong)DelegatePad).ToString("X")
                : FieldAddress;   // unparseable — better the field address than nothing
        }
    }

    /// <summary>Whether this field matches the current search query (set by ViewModel).</summary>
    [ObservableProperty] private bool _isSearchMatch ;

    /// <summary>Whether this field's value can be edited inline (scalar numeric/bool/enum types only).</summary>
    public bool IsEditable =>
        !IsGuessed &&
        !IsFixedArray &&
        !string.IsNullOrEmpty(FieldAddress) &&
        FieldValueConverter.IsEditableType(TypeName);

    /// <summary>Whether this field is a BoolProperty (for dropdown editing vs TextBox).</summary>
    public bool IsBoolProperty => TypeName == "BoolProperty";

    /// <summary>Static options for BoolProperty dropdown.</summary>
    public static string[] BoolOptions { get; } = ["true", "false"];

    /// <summary>Mutable value for DataGrid edit binding. Set stores the pending value; once the
    /// editor has written in this edit, get returns exactly that (even ""), else the editable
    /// string form of the live value.</summary>
    public string EditableValue
    {
        get
        {
            // [LW-EDIT-RETYPE-DROP] The pending text first. The editor's TwoWay binding re-reads
            // this getter after every value it writes, and skips a keystroke whose text equals
            // what it last read. Returning the LIVE value here would make retyping the value on
            // screen lose its final keystroke, and let a refresh repaint the box under the user's
            // typing.
            // Keyed on "the editor has written", not on the text being non-empty: falling back to
            // the live value for "" would refill the box the moment the user deletes its last
            // character. ResetPendingEdit at edit begin clears the flag, so the editor still opens
            // on the live value.
            if (_editTouched)
                return _editableValue;
            if (TypeName == "BoolProperty")
            {
                // Extract just "true" or "false" from TypedValue like "true (bit 2, mask 0x04)"
                if (!string.IsNullOrEmpty(TypedValue))
                    return TypedValue.StartsWith("true", System.StringComparison.OrdinalIgnoreCase) ? "true" : "false";
                return "false";
            }
            if (TypeName == "EnumProperty" && !string.IsNullOrEmpty(EnumName))
                return EnumName;
            // For numeric types, return TypedValue (already a clean number string).
            // Fallback: if DLL didn't send a typed value, try decoding hex bytes.
            if (string.IsNullOrEmpty(TypedValue))
                return DecodeHexAsNumeric(TypeName, HexValue) ?? TypedValue;
            return TypedValue;
        }
        set
        {
            // A null can only come from the editing template's hidden ComboBox failing to match a
            // non-bool value; it is not something the user entered, so it must not claim the edit.
            if (value is null) return;
            _editableValue = value;
            _editTouched = true;
        }
    }
    private string _editableValue = "";
    // The editor has written since this edit began -- an empty string included, which is the user
    // clearing the box and must read back as empty.
    private bool _editTouched;

    /// <summary>The pending edit value: the editor's last write since the edit began, or "" when
    /// nothing was entered (<see cref="ResetPendingEdit"/> runs at edit begin). It does NOT fall
    /// back to the <see cref="EditableValue"/> getter — "" is the write-nothing signal
    /// <c>FieldGrid_CellEditEnded</c> relies on (it commits only a non-empty value).</summary>
    internal string GetPendingEditValue() => _editableValue;

    /// <summary>
    /// Forget the pending edit text. Called when an edit BEGINS. [A4-EDIT-STALE-PENDING]
    /// </summary>
    /// <remarks>
    /// <para><c>_editableValue</c> is written only by the editing template's TwoWay bindings — the
    /// TextBox as the user types, the bool ComboBox when the user picks. Opening the editor does not
    /// push the current value into it (Avalonia's
    /// <c>BindingExpression.StartCore</c> publishes to the target before subscribing), and the
    /// template column's commit does not push the TextBox either. The row object survives the
    /// post-commit refresh ([LWREFRESH-2026-08-21]), so without a reset the LAST typed text survives
    /// with it: reopen the cell, press Enter without typing, and the previous edit is written into
    /// the game again over whatever value the game has moved on to. Escape, reopen, Enter does the
    /// same with no refresh at all.</para>
    /// <para>Reset at edit BEGIN, not in <see cref="CopyLiveValuesFrom"/>: a copy-time reset misses
    /// the Escape variant and would drop text typed while a refresh lands mid-edit. And not by
    /// comparing against the current value, which would silently drop a deliberate re-type.</para>
    /// </remarks>
    internal void ResetPendingEdit()
    {
        _editableValue = "";
        _editTouched = false;
    }

    private string FormatFixedArrayDisplay()
    {
        var header = $"[{FixedCount} x {TypeName} ({Size}B), fixed]";
        if (FixedElements is not { Count: > 0 }) return header;

        const int previewCount = 5;
        var joined = string.Join(", ", FixedElements.Take(previewCount).Select(e => e.DisplayValue));
        return $"{header} = [{joined}{(FixedCount > previewCount ? ", ..." : "")}]";
    }

    private string FormatArrayDisplay()
    {
        var typeLabel = !string.IsNullOrEmpty(ArrayStructType) ? ArrayStructType : ArrayInnerType;
        var header = $"[{ArrayCount} x {typeLabel} ({ArrayElemSize}B)]";

        if (ArrayElements == null || ArrayElements.Count == 0)
            return header;

        const int previewCount = 5;
        var preview = ArrayElements
            .Take(previewCount)
            .Select(e =>
                !string.IsNullOrEmpty(e.EnumName) ? e.EnumName :
                !string.IsNullOrEmpty(e.PtrName) ? (
                    !string.IsNullOrEmpty(e.PtrClassName)
                        ? $"{e.PtrName} ({e.PtrClassName})"
                        : e.PtrName
                ) :
                e.Value);
        var joined = string.Join(", ", preview);

        if (ArrayCount > previewCount)
            joined += ", ...";

        return $"{header} = [{joined}]";
    }

    private string FormatMapDisplay()
    {
        var keyLabel = !string.IsNullOrEmpty(MapKeyType) ? MapKeyType : "?";
        var valLabel = !string.IsNullOrEmpty(MapValueType) ? MapValueType : "?";
        var header = $"{{Map: {MapCount}, {keyLabel} \u2192 {valLabel}}}";

        if (MapElements == null || MapElements.Count == 0)
            return header;

        const int previewCount = 3;
        var preview = MapElements
            .Take(previewCount)
            .Select(e =>
            {
                var k = !string.IsNullOrEmpty(e.KeyPtrName) ? e.KeyPtrName
                    : !string.IsNullOrEmpty(e.Key) ? e.Key : e.KeyHex;
                var v = !string.IsNullOrEmpty(e.ValuePtrName) ? e.ValuePtrName
                    : !string.IsNullOrEmpty(e.Value) ? e.Value : e.ValueHex;
                return $"{k}: {v}";
            });
        var joined = string.Join(", ", preview);

        if (MapCount > previewCount)
            joined += ", ...";

        return $"{header} = {{{joined}}}";
    }

    private string FormatSetDisplay()
    {
        var elemLabel = !string.IsNullOrEmpty(SetElemType) ? SetElemType : "?";
        var header = $"{{Set: {SetCount}, {elemLabel}}}";

        if (SetElements == null || SetElements.Count == 0)
            return header;

        const int previewCount = 5;
        var preview = SetElements
            .Take(previewCount)
            .Select(e => !string.IsNullOrEmpty(e.KeyPtrName) ? e.KeyPtrName
                : !string.IsNullOrEmpty(e.Key) ? e.Key : e.KeyHex);
        var joined = string.Join(", ", preview);

        if (SetCount > previewCount)
            joined += ", ...";

        return $"{header} = {{{joined}}}";
    }

    /// <summary>
    /// Decode hex bytes into a numeric display string for known scalar property types.
    /// Returns null if the type is not a known numeric type or if hex is empty/malformed.
    /// Used as a defensive fallback when the DLL doesn't populate TypedValue (e.g., memory read edge cases).
    /// </summary>
    internal static string? DecodeHexAsNumeric(string typeName, string hexValue)
    {
        if (string.IsNullOrEmpty(hexValue) || string.IsNullOrEmpty(typeName))
            return null;

        try
        {
            var bytes = Convert.FromHexString(hexValue.Replace("...", "").TrimEnd());
            return typeName switch
            {
                "FloatProperty" when bytes.Length >= 4 =>
                    FormatFloat(BitConverter.ToSingle(bytes, 0)),
                "DoubleProperty" when bytes.Length >= 8 =>
                    FormatDouble(BitConverter.ToDouble(bytes, 0)),
                "IntProperty" when bytes.Length >= 4 =>
                    BitConverter.ToInt32(bytes, 0).ToString(),
                "UInt32Property" when bytes.Length >= 4 =>
                    BitConverter.ToUInt32(bytes, 0).ToString(),
                "Int64Property" when bytes.Length >= 8 =>
                    BitConverter.ToInt64(bytes, 0).ToString(),
                "UInt64Property" when bytes.Length >= 8 =>
                    BitConverter.ToUInt64(bytes, 0).ToString(),
                "Int16Property" when bytes.Length >= 2 =>
                    BitConverter.ToInt16(bytes, 0).ToString(),
                "UInt16Property" when bytes.Length >= 2 =>
                    BitConverter.ToUInt16(bytes, 0).ToString(),
                "ByteProperty" when bytes.Length >= 1 =>
                    bytes[0].ToString(),
                "Int8Property" when bytes.Length >= 1 =>
                    ((sbyte)bytes[0]).ToString(),
                _ => null,
            };
        }
        catch
        {
            return null;
        }
    }

    /// <summary>
    /// Format an intrinsic FDateTime / FTimespan struct from its raw 8-byte value as a
    /// human-readable date / duration, keeping the raw ticks alongside in parentheses
    /// (e.g. "2026-06-11 14:30:00 (638..)" / "01:17:53 (467..)"). Display-only: the raw
    /// int64 ticks remain the value used for in-place edit (via the synthesized Ticks
    /// child) and for CE XML / CE Field / CSX export.
    ///
    /// Ticks are .NET-compatible (100ns since 0001-01-01). The value is shown verbatim as
    /// wall-clock time — no UTC/local conversion is applied, so what you see matches the
    /// stored bytes. Returns null for any non-matching type or unparseable data so
    /// DisplayValue falls through to its default ("{DateTime}").
    /// </summary>
    internal static string? DecodeDateTimeStruct(string structType, string hexValue)
    {
        if (string.IsNullOrEmpty(hexValue))
            return null;
        if (structType is not ("DateTime" or "Timespan"))
            return null;

        try
        {
            var bytes = Convert.FromHexString(hexValue.Replace("...", "").TrimEnd());
            if (bytes.Length < 8)
                return null;
            long ticks = BitConverter.ToInt64(bytes, 0);

            if (structType == "DateTime")
            {
                // new DateTime(long) rejects ticks outside [0, DateTime.MaxValue.Ticks];
                // guard so uninitialized / garbage values fall back to the raw display.
                if (ticks < DateTime.MinValue.Ticks || ticks > DateTime.MaxValue.Ticks)
                    return null;
                var dt = new DateTime(ticks);
                return $"{dt:yyyy-MM-dd HH:mm:ss} ({ticks})";
            }
            else // Timespan
            {
                var ts = new TimeSpan(ticks);
                var mag = ts.Duration();
                string sign = ts < TimeSpan.Zero ? "-" : "";
                string body = mag.Days > 0
                    ? $"{mag.Days}d {mag.Hours:00}:{mag.Minutes:00}:{mag.Seconds:00}"
                    : $"{mag.Hours:00}:{mag.Minutes:00}:{mag.Seconds:00}";
                return $"{sign}{body} ({ticks})";
            }
        }
        catch
        {
            return null;
        }
    }

    private static string FormatFloat(float v)
    {
        // Match DLL format: integer display when fractional part is zero
        if (v == (int)v && !float.IsInfinity(v) && !float.IsNaN(v))
            return ((int)v).ToString();
        return v.ToString("G10");
    }

    private static string FormatDouble(double v)
    {
        if (v == (long)v && !double.IsInfinity(v) && !double.IsNaN(v))
            return ((long)v).ToString();
        return v.ToString("G15");
    }
}
