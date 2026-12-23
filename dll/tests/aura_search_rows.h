#pragma once
// Written by aura_search_test.cpp (see `Is` in reflection_world.h), read by eye. Not by hand.
static constexpr std::pair<const char*, const char*> kRows[] = {
    { "flags.array.0",
      R"~~(found 4 in 5 objects of 1 classes
    Flagged#20 BP_Flags_C.List[0].First:BoolProperty@48 = false at=<#1> num=2 anchor=2 stride=4 mask=1
    Flagged#20 BP_Flags_C.List[0].Third:BoolProperty@48 = false at=<#1> num=2 anchor=2 stride=4 mask=4
    Flagged#20 BP_Flags_C.List[1].Third:BoolProperty@48 = false at=<#1+4> num=2 anchor=2 stride=4 mask=4
    Flagged#20 BP_Flags_C.List[0].Sixth:BoolProperty@48 = false at=<#1> num=2 anchor=2 stride=4 mask=32)~~" },
    { "flags.array.1",
      R"~~(found 2 in 5 objects of 1 classes
    Flagged#20 BP_Flags_C.List[1].First:BoolProperty@48 = true at=<#1+4> num=2 anchor=2 stride=4 mask=1
    Flagged#20 BP_Flags_C.List[1].Sixth:BoolProperty@48 = true at=<#1+4> num=2 anchor=2 stride=4 mask=32)~~" },
    { "flags.direct.0",
      R"~~(found 1 in 5 objects of 1 classes
    Flagged#20 BP_Flags_C.Third:BoolProperty@48 = false at=<Flagged+30> anchor=1 mask=4)~~" },
    { "flags.direct.1",
      R"~~(found 2 in 5 objects of 1 classes
    Flagged#20 BP_Flags_C.First:BoolProperty@48 = true at=<Flagged+30> anchor=1 mask=1
    Flagged#20 BP_Flags_C.Sixth:BoolProperty@48 = true at=<Flagged+30> anchor=1 mask=32)~~" },
    { "flags.map.0",
      R"~~(found 4 in 5 objects of 1 classes
    Flagged#20 BP_Flags_C.By[0].First:BoolProperty@0 = false at=<#1+4> mask=1
    Flagged#20 BP_Flags_C.By[0].Third:BoolProperty@0 = false at=<#1+4> mask=4
    Flagged#20 BP_Flags_C.By[0].Sixth:BoolProperty@0 = false at=<#1+4> mask=32
    Flagged#20 BP_Flags_C.By[1].Third:BoolProperty@0 = false at=<#1+14> mask=4)~~" },
    { "flags.map.1",
      R"~~(found 2 in 5 objects of 1 classes
    Flagged#20 BP_Flags_C.By[1].First:BoolProperty@0 = true at=<#1+14> mask=1
    Flagged#20 BP_Flags_C.By[1].Sixth:BoolProperty@0 = true at=<#1+14> mask=32)~~" },
    { "flags.set.0",
      R"~~(found 4 in 5 objects of 1 classes
    Flagged#20 BP_Flags_C.Bag[0].First:BoolProperty@0 = false at=<#1> mask=1
    Flagged#20 BP_Flags_C.Bag[0].Third:BoolProperty@0 = false at=<#1> mask=4
    Flagged#20 BP_Flags_C.Bag[0].Sixth:BoolProperty@0 = false at=<#1> mask=32
    Flagged#20 BP_Flags_C.Bag[1].Third:BoolProperty@0 = false at=<#1+C> mask=4)~~" },
    { "flags.set.1",
      R"~~(found 2 in 5 objects of 1 classes
    Flagged#20 BP_Flags_C.Bag[1].First:BoolProperty@0 = true at=<#1+C> mask=1
    Flagged#20 BP_Flags_C.Bag[1].Sixth:BoolProperty@0 = true at=<#1+C> mask=32)~~" },
    { "holes.deep-only.map-from-struct",
      R"~~(found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Known.Key[2].Inner:IntProperty@0 = 4242 at=<#1+48> mask=0)~~" },
    { "holes.deep-only.map-to-struct",
      R"~~(found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Stock[2].Inner:IntProperty@0 = 4242 at=<#1+50> mask=0)~~" },
    { "holes.deep-only.nested",
      R"~~(found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4242 at=<#2+8>)~~" },
    { "holes.deep-only.set-of-struct",
      R"~~(found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Parts[2].Inner:IntProperty@0 = 4242 at=<#1+38> mask=0)~~" },
    { "holes.native-only",
      R"~~(found 1 in 5 objects of 3 classes
    Vault#20 BP_Vault_C.<raw@0x30>:IntProperty@48 = 4242 of='nobody' at=<Vault+30> native guess='Int32')~~" },
    { "holes.native-only.any",
      R"~~(found 6 in 5 objects of 3 classes
    Vault#20 BP_Vault_C.<raw@0x30>:Int16Property@48 = 4242 of='nobody' at=<Vault+30> native guess='Int16'
    Vault#20 BP_Vault_C.<raw@0x30>:UInt16Property@48 = 4242 of='nobody' at=<Vault+30> native guess='UInt16'
    Vault#20 BP_Vault_C.<raw@0x30>:IntProperty@48 = 4242 of='nobody' at=<Vault+30> native guess='Int32'
    Vault#20 BP_Vault_C.<raw@0x30>:UInt32Property@48 = 4242 of='nobody' at=<Vault+30> native guess='UInt32'
    Vault#20 BP_Vault_C.<raw@0x30>:Int64Property@48 = 4242 of='nobody' at=<Vault+30> native guess='Int64'
    Vault#20 BP_Vault_C.<raw@0x30>:UInt64Property@48 = 4242 of='nobody' at=<Vault+30> native guess='UInt64')~~" },
    { "snapshot.everything",
      R"~~(took 21 of 21
    #20 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        Outer.Middle.Other:DoubleProperty@64=0000000000000000
        Outer.Middle.Inner:IntProperty@72=92100000
        Items[0]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Items[1]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=92100000
        Items[2]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Parts[0] Inner=0: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Parts[2] Inner=4242: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=92100000
        Stock[0] Inner=0: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Stock[2] Inner=4242: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=92100000
        Known.Key[0] Inner=0: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Known.Key[2] Inner=4242: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=92100000
        Slots[1].Held[0]: :IntProperty@0=00000000
        Slots[1].Held[1]: :IntProperty@0=00000000
        Slots[1].Held[2]: :IntProperty@0=92100000)~~" },
    { "snapshot.native",
      R"~~(took 21 of 21
    #0 Package /Script/CoreUObject in  //Script/CoreUObject at=</Script/CoreUObject>
        <raw@0x118>:IntProperty@280=08000000
        <raw@0x158>:IntProperty@344=50000000
        <raw@0x15C>:IntProperty@348=08000000
        <raw@0x20C>:IntProperty@524=14000000
        <raw@0x218>:IntProperty@536=09000000
        <raw@0x230>:IntProperty@560=92100000
        <raw@0x234>:IntProperty@564=00000000
        <raw@0x238>:IntProperty@568=92100000
    #20 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        <raw@0x34>:IntProperty@52=00000000
        <raw@0x38>:IntProperty@56=92100000)~~" },
    { "snapshot.native [U]",
      R"~~(took 21 of 21
    #0 Package /Script/CoreUObject in  //Script/CoreUObject at=</Script/CoreUObject>
        <raw@0x118>:IntProperty@280=08000000
        <raw@0x150>:IntProperty@336=50000000
        <raw@0x154>:IntProperty@340=08000000
        <raw@0x20C>:IntProperty@524=14000000
        <raw@0x218>:IntProperty@536=09000000
        <raw@0x230>:IntProperty@560=92100000
        <raw@0x234>:IntProperty@564=00000000
        <raw@0x238>:IntProperty@568=92100000
    #20 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        <raw@0x34>:IntProperty@52=00000000
        <raw@0x38>:IntProperty@56=92100000)~~" },
    { "snapshot.native-only",
      R"~~(took 21 of 21
    #0 Package /Script/CoreUObject in  //Script/CoreUObject at=</Script/CoreUObject>
        <raw@0x118>:IntProperty@280=08000000
        <raw@0x158>:IntProperty@344=40000000
        <raw@0x15C>:IntProperty@348=08000000
        <raw@0x20C>:IntProperty@524=14000000
        <raw@0x218>:IntProperty@536=09000000
        <raw@0x230>:IntProperty@560=92100000
    #20 BP_Bare_C Bare in  /Bare at=<Bare>
        <raw@0x30>:IntProperty@48=92100000)~~" },
    { "values.any.double",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:DoubleProperty@48 = 42.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:DoubleProperty@72 = 42.25 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:DoubleProperty@80 = 42.25 at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:DoubleProperty@112 = 42.25 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:DoubleProperty@128 = 42.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:DoubleProperty@144 = 42.25 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:DoubleProperty@224 = 42.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:DoubleProperty@304 = 42.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:DoubleProperty@0 = 42.25 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:DoubleProperty@0 = 42.25 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:DoubleProperty@0 = 42.25 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:DoubleProperty@0 = 42.25 at=<#10+10>)~~" },
    { "values.any.float",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 42.5 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:FloatProperty@72 = 42.5 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@80 = 42.5 at=<Vault+50> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@96 = 42.5 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@112 = 42.5 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@128 = 42.5 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@208 = 42.5 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@288 = 42.5 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:FloatProperty@0 = 42.5 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:FloatProperty@0 = 42.5 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:FloatProperty@0 = 42.5 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 42.5 at=<#10+8>)~~" },
    { "values.any.int16",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int16Property@48 = -4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int16Property@72 = -4242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int16Property@80 = -4242 at=<Vault+50> anchor=1 flag=2
    Vault#20 BP_Vault_C.List[2]:Int16Property@96 = -4242 at=<#1+4> num=3 anchor=2 stride=2
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int16Property@112 = -4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int16Property@128 = -4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int16Property@208 = -4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int16Property@288 = -4242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:Int16Property@0 = -4242 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Int16Property@0 = -4242 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Int16Property@0 = -4242 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int16Property@0 = -4242 at=<#10+4>)~~" },
    { "values.any.int32",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:IntProperty@72 = 4242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@80 = 4242 at=<Vault+50> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@96 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@112 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@128 = 4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@208 = 4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@288 = 4242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:IntProperty@0 = 4242 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:IntProperty@0 = 4242 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:IntProperty@0 = 4242 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4242 at=<#10+8>)~~" },
    { "values.any.int64",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = 4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int64Property@72 = 4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@80 = 4242424242 at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@112 = 4242424242 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@128 = 4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@144 = 4242424242 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@224 = 4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@304 = 4242424242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:Int64Property@0 = 4242424242 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Int64Property@0 = 4242424242 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Int64Property@0 = 4242424242 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = 4242424242 at=<#10+10>)~~" },
    { "values.any.int8",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int8Property@48 = -42 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int8Property@72 = -42 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int8Property@80 = -42 at=<Vault+50> anchor=1 flag=1
    Vault#20 BP_Vault_C.List[2]:Int8Property@96 = -42 at=<#1+2> num=3 anchor=2 stride=1
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int8Property@112 = -42 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int8Property@128 = -42 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int8Property@208 = -42 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int8Property@288 = -42 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:Int8Property@0 = -42 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Int8Property@0 = -42 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Int8Property@0 = -42 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int8Property@0 = -42 at=<#10+2>)~~" },
    { "values.any.uint16",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt16Property@48 = 42424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt16Property@72 = 42424 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:UInt16Property@80 = 42424 at=<Vault+50> anchor=1 flag=2
    Vault#20 BP_Vault_C.List[2]:UInt16Property@96 = 42424 at=<#1+4> num=3 anchor=2 stride=2
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt16Property@112 = 42424 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt16Property@128 = 42424 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt16Property@208 = 42424 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt16Property@288 = 42424 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:UInt16Property@0 = 42424 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:UInt16Property@0 = 42424 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:UInt16Property@0 = 42424 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:UInt16Property@0 = 42424 at=<#10+4>)~~" },
    { "values.any.uint32",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt32Property@48 = 4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt32Property@72 = 4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:UInt32Property@80 = 4242424242 at=<Vault+50> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:UInt32Property@96 = 4242424242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt32Property@112 = 4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt32Property@128 = 4242424242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt32Property@208 = 4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt32Property@288 = 4242424242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:UInt32Property@0 = 4242424242 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:UInt32Property@0 = 4242424242 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:UInt32Property@0 = 4242424242 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:UInt32Property@0 = 4242424242 at=<#10+8>)~~" },
    { "values.any.uint64",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt64Property@48 = 14242424242424242424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt64Property@72 = 14242424242424242424 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:UInt64Property@80 = 14242424242424242424 at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:UInt64Property@112 = 14242424242424242424 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt64Property@128 = 14242424242424242424 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt64Property@144 = 14242424242424242424 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt64Property@224 = 14242424242424242424 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt64Property@304 = 14242424242424242424 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:UInt64Property@0 = 14242424242424242424 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:UInt64Property@0 = 14242424242424242424 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:UInt64Property@0 = 14242424242424242424 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:UInt64Property@0 = 14242424242424242424 at=<#10+10>)~~" },
    { "values.any.uint8",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:ByteProperty@48 = 242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:ByteProperty@72 = 242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:ByteProperty@80 = 242 at=<Vault+50> anchor=1 flag=1
    Vault#20 BP_Vault_C.List[2]:ByteProperty@96 = 242 at=<#1+2> num=3 anchor=2 stride=1
    Vault#20 BP_Vault_C.Items[1].Part.Inner:ByteProperty@112 = 242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:ByteProperty@128 = 242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:ByteProperty@208 = 242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:ByteProperty@288 = 242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:ByteProperty@0 = 242 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:ByteProperty@0 = 242 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:ByteProperty@0 = 242 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:ByteProperty@0 = 242 at=<#10+2>)~~" },
    { "values.double",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:DoubleProperty@48 = 42.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:DoubleProperty@72 = 42.25 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:DoubleProperty@80 = 42.25 at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:DoubleProperty@112 = 42.25 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:DoubleProperty@128 = 42.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:DoubleProperty@144 = 42.25 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:DoubleProperty@224 = 42.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:DoubleProperty@304 = 42.25 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.double [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:DoubleProperty@48 = 42.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:DoubleProperty@72 = 42.25 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:DoubleProperty@80 = 42.25 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:DoubleProperty@96 = 42.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:DoubleProperty@112 = 42.25 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:DoubleProperty@192 = 42.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:DoubleProperty@272 = 42.25 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.double.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:DoubleProperty@48 = 42.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:DoubleProperty@0 = 42.25 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:DoubleProperty@0 = 42.25 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:DoubleProperty@0 = 42.25 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:DoubleProperty@0 = 42.25 at=<#5+10>)~~" },
    { "values.float",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 42.5 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:FloatProperty@72 = 42.5 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@80 = 42.5 at=<Vault+50> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@96 = 42.5 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@112 = 42.5 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@128 = 42.5 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@208 = 42.5 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@288 = 42.5 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.float [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 42.5 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:FloatProperty@72 = 42.5 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:FloatProperty@80 = 42.5 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@96 = 42.5 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@112 = 42.5 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@192 = 42.5 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@272 = 42.5 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.float.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 42.5 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:FloatProperty@0 = 42.5 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:FloatProperty@0 = 42.5 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:FloatProperty@0 = 42.5 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 42.5 at=<#5+8>)~~" },
    { "values.int16",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int16Property@48 = -4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int16Property@72 = -4242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int16Property@80 = -4242 at=<Vault+50> anchor=1 flag=2
    Vault#20 BP_Vault_C.List[2]:Int16Property@96 = -4242 at=<#1+4> num=3 anchor=2 stride=2
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int16Property@112 = -4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int16Property@128 = -4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int16Property@208 = -4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int16Property@288 = -4242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.int16 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int16Property@48 = -4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int16Property@72 = -4242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:Int16Property@80 = -4242 at=<#1+4> num=3 anchor=2 stride=2
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int16Property@96 = -4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int16Property@112 = -4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int16Property@192 = -4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int16Property@272 = -4242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.int16.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int16Property@48 = -4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:Int16Property@0 = -4242 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Int16Property@0 = -4242 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Int16Property@0 = -4242 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int16Property@0 = -4242 at=<#5+4>)~~" },
    { "values.int32",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:IntProperty@72 = 4242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@80 = 4242 at=<Vault+50> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@96 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@112 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@128 = 4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@208 = 4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@288 = 4242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.int32 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:IntProperty@72 = 4242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:IntProperty@80 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@96 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@112 = 4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@192 = 4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@272 = 4242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.int32.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:IntProperty@0 = 4242 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:IntProperty@0 = 4242 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:IntProperty@0 = 4242 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4242 at=<#5+8>)~~" },
    { "values.int64",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = 4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int64Property@72 = 4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@80 = 4242424242 at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@112 = 4242424242 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@128 = 4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@144 = 4242424242 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@224 = 4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@304 = 4242424242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.int64 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = 4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int64Property@72 = 4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:Int64Property@80 = 4242424242 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@96 = 4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@112 = 4242424242 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@192 = 4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@272 = 4242424242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.int64.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = 4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:Int64Property@0 = 4242424242 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Int64Property@0 = 4242424242 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Int64Property@0 = 4242424242 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = 4242424242 at=<#5+10>)~~" },
    { "values.int8",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int8Property@48 = -42 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int8Property@72 = -42 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int8Property@80 = -42 at=<Vault+50> anchor=1 flag=1
    Vault#20 BP_Vault_C.List[2]:Int8Property@96 = -42 at=<#1+2> num=3 anchor=2 stride=1
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int8Property@112 = -42 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int8Property@128 = -42 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int8Property@208 = -42 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int8Property@288 = -42 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.int8 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int8Property@48 = -42 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int8Property@72 = -42 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:Int8Property@80 = -42 at=<#1+2> num=3 anchor=2 stride=1
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int8Property@96 = -42 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int8Property@112 = -42 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int8Property@192 = -42 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int8Property@272 = -42 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.int8.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int8Property@48 = -42 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:Int8Property@0 = -42 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Int8Property@0 = -42 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Int8Property@0 = -42 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int8Property@0 = -42 at=<#5+2>)~~" },
    { "values.name",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:NameProperty@72 = Sword at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:NameProperty@80 = Sword at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:NameProperty@112 = Sword at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:NameProperty@128 = Sword at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:NameProperty@144 = Sword at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:NameProperty@224 = Sword at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:NameProperty@304 = Sword at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.name [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:NameProperty@72 = Sword at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:NameProperty@80 = Sword at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:NameProperty@96 = Sword at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:NameProperty@112 = Sword at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:NameProperty@192 = Sword at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:NameProperty@272 = Sword at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.name.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:NameProperty@0 = Sword at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:NameProperty@0 = Sword at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:NameProperty@0 = Sword at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:NameProperty@0 = Sword at=<#5+10>)~~" },
    { "values.rotator",
      R"~~(found 6 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 10, 20, 30 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@96 = 10, 20, 30 at=<Vault+60> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@128 = 10, 20, 30 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@160 = 10, 20, 30 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@240 = 10, 20, 30 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@320 = 10, 20, 30 at=<#5+40> num=3 anchor=3 stride=32 width=12)~~" },
    { "values.rotator [U]",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 10, 20, 30 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 10, 20, 30 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 10, 20, 30 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 10, 20, 30 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 10, 20, 30 at=<#5+40> num=3 anchor=3 stride=32 width=12)~~" },
    { "values.rotator.deep",
      R"~~(found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 10, 20, 30 at=<Vault+30> anchor=1 mask=0 width=12)~~" },
    { "values.string",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:StrProperty@80 = A sword at=<Vault+50> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:StrProperty@96 = A sword at=<Vault+60> anchor=1 flag=16
    Vault#20 BP_Vault_C.List[2]:StrProperty@144 = A sword at=<#5+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StrProperty@160 = A sword at=<#7+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:StrProperty@176 = A sword at=<#9+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StrProperty@256 = A sword at=<#12+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StrProperty@336 = A sword at=<#14+40> num=3 anchor=3 stride=32)~~" },
    { "values.string [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:StrProperty@80 = A sword at=<Vault+50> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:StrProperty@96 = A sword at=<#3+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StrProperty@112 = A sword at=<#5+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:StrProperty@128 = A sword at=<#7+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StrProperty@208 = A sword at=<#10+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StrProperty@288 = A sword at=<#12+40> num=3 anchor=3 stride=32)~~" },
    { "values.string.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:StrProperty@0 = A sword at=<#2+48> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:StrProperty@0 = A sword at=<#4+60> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:StrProperty@0 = A sword at=<#6+58> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StrProperty@0 = A sword at=<#9+20>)~~" },
    { "values.text",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:TextProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:TextProperty@88 = A sword at=<Vault+58> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:TextProperty@112 = A sword at=<Vault+70> anchor=1 flag=24
    Vault#20 BP_Vault_C.List[2]:TextProperty@176 = A sword at=<#9+30> num=3 anchor=2 stride=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:TextProperty@192 = A sword at=<#12+38> num=3 anchor=2 stride=40 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:TextProperty@208 = A sword at=<#15+40> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.ByNumber.Value[2]:TextProperty@288 = A sword at=<#20+58> num=3 anchor=3 stride=40 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:TextProperty@368 = A sword at=<#23+50> num=3 anchor=3 stride=40)~~" },
    { "values.text [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:TextProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:TextProperty@88 = A sword at=<Vault+58> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:TextProperty@112 = A sword at=<#5+30> num=3 anchor=2 stride=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:TextProperty@128 = A sword at=<#8+38> num=3 anchor=2 stride=40 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:TextProperty@144 = A sword at=<#11+40> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.ByNumber.Value[2]:TextProperty@224 = A sword at=<#16+58> num=3 anchor=3 stride=40 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:TextProperty@304 = A sword at=<#19+50> num=3 anchor=3 stride=40)~~" },
    { "values.text.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:TextProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:TextProperty@0 = A sword at=<#3+58> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:TextProperty@0 = A sword at=<#6+70> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:TextProperty@0 = A sword at=<#9+68> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:TextProperty@0 = A sword at=<#13+30>)~~" },
    { "values.uint16",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt16Property@48 = 42424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt16Property@72 = 42424 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:UInt16Property@80 = 42424 at=<Vault+50> anchor=1 flag=2
    Vault#20 BP_Vault_C.List[2]:UInt16Property@96 = 42424 at=<#1+4> num=3 anchor=2 stride=2
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt16Property@112 = 42424 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt16Property@128 = 42424 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt16Property@208 = 42424 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt16Property@288 = 42424 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.uint16 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt16Property@48 = 42424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt16Property@72 = 42424 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:UInt16Property@80 = 42424 at=<#1+4> num=3 anchor=2 stride=2
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt16Property@96 = 42424 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt16Property@112 = 42424 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt16Property@192 = 42424 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt16Property@272 = 42424 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.uint16.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt16Property@48 = 42424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:UInt16Property@0 = 42424 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:UInt16Property@0 = 42424 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:UInt16Property@0 = 42424 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:UInt16Property@0 = 42424 at=<#5+4>)~~" },
    { "values.uint32",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt32Property@48 = 4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt32Property@72 = 4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:UInt32Property@80 = 4242424242 at=<Vault+50> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:UInt32Property@96 = 4242424242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt32Property@112 = 4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt32Property@128 = 4242424242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt32Property@208 = 4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt32Property@288 = 4242424242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.uint32 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt32Property@48 = 4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt32Property@72 = 4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:UInt32Property@80 = 4242424242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt32Property@96 = 4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt32Property@112 = 4242424242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt32Property@192 = 4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt32Property@272 = 4242424242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.uint32.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt32Property@48 = 4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:UInt32Property@0 = 4242424242 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:UInt32Property@0 = 4242424242 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:UInt32Property@0 = 4242424242 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:UInt32Property@0 = 4242424242 at=<#5+8>)~~" },
    { "values.uint64",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt64Property@48 = 14242424242424242424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt64Property@72 = 14242424242424242424 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:UInt64Property@80 = 14242424242424242424 at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:UInt64Property@112 = 14242424242424242424 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt64Property@128 = 14242424242424242424 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt64Property@144 = 14242424242424242424 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt64Property@224 = 14242424242424242424 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt64Property@304 = 14242424242424242424 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.uint64 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt64Property@48 = 14242424242424242424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt64Property@72 = 14242424242424242424 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:UInt64Property@80 = 14242424242424242424 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt64Property@96 = 14242424242424242424 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt64Property@112 = 14242424242424242424 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt64Property@192 = 14242424242424242424 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt64Property@272 = 14242424242424242424 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.uint64.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt64Property@48 = 14242424242424242424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:UInt64Property@0 = 14242424242424242424 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:UInt64Property@0 = 14242424242424242424 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:UInt64Property@0 = 14242424242424242424 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:UInt64Property@0 = 14242424242424242424 at=<#5+10>)~~" },
    { "values.uint8",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:ByteProperty@48 = 242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:ByteProperty@72 = 242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:ByteProperty@80 = 242 at=<Vault+50> anchor=1 flag=1
    Vault#20 BP_Vault_C.List[2]:ByteProperty@96 = 242 at=<#1+2> num=3 anchor=2 stride=1
    Vault#20 BP_Vault_C.Items[1].Part.Inner:ByteProperty@112 = 242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:ByteProperty@128 = 242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:ByteProperty@208 = 242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:ByteProperty@288 = 242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.uint8 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:ByteProperty@48 = 242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:ByteProperty@72 = 242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:ByteProperty@80 = 242 at=<#1+2> num=3 anchor=2 stride=1
    Vault#20 BP_Vault_C.Items[1].Part.Inner:ByteProperty@96 = 242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:ByteProperty@112 = 242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:ByteProperty@192 = 242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:ByteProperty@272 = 242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.uint8.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:ByteProperty@48 = 242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:ByteProperty@0 = 242 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:ByteProperty@0 = 242 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:ByteProperty@0 = 242 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:ByteProperty@0 = 242 at=<#5+2>)~~" },
    { "values.utf8",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Utf8StrProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Utf8StrProperty@80 = A sword at=<Vault+50> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Utf8StrProperty@96 = A sword at=<Vault+60> anchor=1 flag=16
    Vault#20 BP_Vault_C.List[2]:Utf8StrProperty@144 = A sword at=<#5+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Utf8StrProperty@160 = A sword at=<#7+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Utf8StrProperty@176 = A sword at=<#9+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Utf8StrProperty@256 = A sword at=<#12+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Utf8StrProperty@336 = A sword at=<#14+40> num=3 anchor=3 stride=32)~~" },
    { "values.utf8 [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Utf8StrProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Utf8StrProperty@80 = A sword at=<Vault+50> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:Utf8StrProperty@96 = A sword at=<#3+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Utf8StrProperty@112 = A sword at=<#5+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Utf8StrProperty@128 = A sword at=<#7+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Utf8StrProperty@208 = A sword at=<#10+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Utf8StrProperty@288 = A sword at=<#12+40> num=3 anchor=3 stride=32)~~" },
    { "values.utf8.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Utf8StrProperty@48 = A sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:Utf8StrProperty@0 = A sword at=<#2+48> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Utf8StrProperty@0 = A sword at=<#4+60> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Utf8StrProperty@0 = A sword at=<#6+58> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Utf8StrProperty@0 = A sword at=<#9+20>)~~" },
    { "values.vector",
      R"~~(found 6 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@96 = 1, 2, 3 at=<Vault+60> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@128 = 1, 2, 3 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@160 = 1, 2, 3 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@240 = 1, 2, 3 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@320 = 1, 2, 3 at=<#5+40> num=3 anchor=3 stride=32 width=12)~~" },
    { "values.vector [U]",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 1, 2, 3 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 1, 2, 3 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 1, 2, 3 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 1, 2, 3 at=<#5+40> num=3 anchor=3 stride=32 width=12)~~" },
    { "values.vector.deep",
      R"~~(found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12)~~" },
    { "values.wide-vector",
      R"~~(found 6 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Maybe:StructProperty@112 = 1, 2, 3 at=<Vault+70> anchor=1 width=24 flag=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@176 = 1, 2, 3 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@208 = 1, 2, 3 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@288 = 1, 2, 3 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@368 = 1, 2, 3 at=<#5+50> num=3 anchor=3 stride=40 width=24)~~" },
    { "values.wide-vector [U]",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@112 = 1, 2, 3 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@144 = 1, 2, 3 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@224 = 1, 2, 3 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@304 = 1, 2, 3 at=<#5+50> num=3 anchor=3 stride=40 width=24)~~" },
    { "values.wide-vector.deep",
      R"~~(found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=24)~~" },
    { "-", "" },
};
