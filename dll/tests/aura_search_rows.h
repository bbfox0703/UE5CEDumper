#pragma once
// Written by aura_search_test.cpp (see `Is` in reflection_world.h), read by eye. Not by hand.
static constexpr std::pair<const char*, const char*> kRows[] = {
    { "addresses.cancelled",
      R"~~(
    <Hero>: nobody's)~~" },
    { "addresses.crowd",
      R"~~(
    <Row+9C5>: contains Item#37 BP_Row_C+5 at <Row+9C0>
    <Row+505>: contains Item#40 BP_Row_C+5 at <Row+500>
    <Row+5>: contains Item#20 BP_Row_C+5 at <Row>)~~" },
    { "addresses.far",
      R"~~(
    <Room+3FEFF>: nearest Last#20 BP_Last_C+262143
    <Room+3FF00>: nobody's
    <Room+4FFFF>: nobody's)~~" },
    { "addresses.object",
      R"~~(
    <Hero>: exact! Hero#7 BP_Hero_C+0 in </Game/Map>
    <Hero+1>: contains Hero#7 BP_Hero_C+1 in </Game/Map>
    <Hero+FF>: contains Hero#7 BP_Hero_C+255 in </Game/Map>
    <Dying>: exact! Dying#8 BP_Hero_C+0
    0x0: nobody's
    0x10: nobody's)~~" },
    { "addresses.size.-1",
      R"~~(
    <Hero+4>: nearest Hero#7 BP_Hero_C+4 in </Game/Map>)~~" },
    { "addresses.size.0",
      R"~~(
    <Hero+4>: nearest Hero#7 BP_Hero_C+4 in </Game/Map>)~~" },
    { "addresses.size.1048577",
      R"~~(
    <Hero+4>: nearest Hero#7 BP_Hero_C+4 in </Game/Map>)~~" },
    { "addresses.unlisted.class-gone",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.class-no-code",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.class-no-name",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.class-no-size",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.class-too-small",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.code-beyond",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.code-elsewhere",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.index-huge",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.index-negative",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.name-bad",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.name-none",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.no-class",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.no-code",
      R"~~(
    <New+24>: nearest /Script/CoreUObject#0 Package+131620)~~" },
    { "addresses.unlisted.whole",
      R"~~(
    <New+24>: backward New#-1 BP_New_C+36 in <Hero>)~~" },
    { "addresses.within",
      R"~~(
    <Big+108>: contains Small#20 BP_Small_C+8 at <Big+100>
    <Big+13F>: contains Small#20 BP_Small_C+63 at <Big+100>
    <Big+140>: contains Big#21 BP_Big_C+320 in <Hero>
    <Big+3FF>: contains Big#21 BP_Big_C+1023 in <Hero>)~~" },
    { "asked.between.any",
      R"~~(found 3 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[1]:IntProperty@48 = 20 at=<#1+4> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[2]:IntProperty@48 = 30 at=<#1+8> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[3]:IntProperty@48 = 40 at=<#1+C> num=5 anchor=2 stride=4)~~" },
    { "asked.between.int32",
      R"~~(found 3 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[1]:IntProperty@48 = 20 at=<#1+4> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[2]:IntProperty@48 = 30 at=<#1+8> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[3]:IntProperty@48 = 40 at=<#1+C> num=5 anchor=2 stride=4)~~" },
    { "asked.between.vector",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[2]:StructProperty@48 = 20, 20, 30 at=<#1+18> num=5 anchor=2 stride=12 width=12
    Ladder#20 BP_Ladder_C.Steps[3]:StructProperty@48 = 30, 20, 30 at=<#1+24> num=5 anchor=2 stride=12 width=12)~~" },
    { "asked.bigger.any",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[3]:IntProperty@48 = 40 at=<#1+C> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[4]:IntProperty@48 = 50 at=<#1+10> num=5 anchor=2 stride=4)~~" },
    { "asked.bigger.int32",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[3]:IntProperty@48 = 40 at=<#1+C> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[4]:IntProperty@48 = 50 at=<#1+10> num=5 anchor=2 stride=4)~~" },
    { "asked.bigger.negative",
      R"~~(found 7 in 6 objects of 2 classes
    Ladder#20 BP_Ladder_C.Steps[0]:UInt32Property@48 = 0 at=<#1> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[1]:UInt32Property@48 = 1 at=<#1+4> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[2]:UInt32Property@48 = 2 at=<#1+8> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[3]:UInt32Property@48 = 3 at=<#1+C> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[4]:UInt32Property@48 = 4 at=<#1+10> num=5 anchor=2 stride=4
    Ladder#21 BP_Signed_C.Steps[0]:IntProperty@48 = 0 at=<#2> num=5 anchor=2 stride=4
    Ladder#21 BP_Signed_C.Steps[1]:IntProperty@48 = -3 at=<#2+4> num=5 anchor=2 stride=4)~~" },
    { "asked.bigger.string",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "asked.bigger.string.case",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "asked.bigger.vector",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[3]:StructProperty@48 = 30, 20, 30 at=<#1+24> num=5 anchor=2 stride=12 width=12
    Ladder#20 BP_Ladder_C.Steps[4]:StructProperty@48 = 40, 20, 30 at=<#1+30> num=5 anchor=2 stride=12 width=12)~~" },
    { "asked.body.by-field",
      R"~~(found 17 in 5 objects of 1 classes
    Wide#20 BP_Wide_C.F0:FloatProperty@48 = 7 at=<Wide+30> anchor=1 mask=0
    Wide#20 BP_Wide_C.F1:IntProperty@52 = 7 at=<Wide+34> anchor=1 mask=0
    Wide#20 BP_Wide_C.F3:FloatProperty@60 = 7 at=<Wide+3C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F5:IntProperty@68 = 7 at=<Wide+44> anchor=1 mask=0
    Wide#20 BP_Wide_C.F6:FloatProperty@72 = 7 at=<Wide+48> anchor=1 mask=0
    Wide#20 BP_Wide_C.F7:IntProperty@76 = 7 at=<Wide+4C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F9:FloatProperty@84 = 7 at=<Wide+54> anchor=1 mask=0
    Wide#20 BP_Wide_C.F11:IntProperty@92 = 7 at=<Wide+5C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F12:FloatProperty@96 = 7 at=<Wide+60> anchor=1 mask=0
    Wide#20 BP_Wide_C.F13:IntProperty@100 = 7 at=<Wide+64> anchor=1 mask=0
    Wide#20 BP_Wide_C.F15:FloatProperty@108 = 7 at=<Wide+6C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F17:IntProperty@116 = 7 at=<Wide+74> anchor=1 mask=0
    Wide#20 BP_Wide_C.F18:FloatProperty@120 = 7 at=<Wide+78> anchor=1 mask=0
    Wide#20 BP_Wide_C.F19:IntProperty@124 = 7 at=<Wide+7C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F21:FloatProperty@132 = 7 at=<Wide+84> anchor=1 mask=0
    Wide#20 BP_Wide_C.F23:IntProperty@140 = 7 at=<Wide+8C> anchor=1 mask=0
    Wide#20 BP_Wide_C.Maybe:IntProperty@144 = 7 at=<Wide+90> anchor=1 flag=4)~~" },
    { "asked.body.once",
      R"~~(found 17 in 5 objects of 1 classes
    Wide#20 BP_Wide_C.F0:FloatProperty@48 = 7 at=<Wide+30> anchor=1 mask=0
    Wide#20 BP_Wide_C.F1:IntProperty@52 = 7 at=<Wide+34> anchor=1 mask=0
    Wide#20 BP_Wide_C.F3:FloatProperty@60 = 7 at=<Wide+3C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F5:IntProperty@68 = 7 at=<Wide+44> anchor=1 mask=0
    Wide#20 BP_Wide_C.F6:FloatProperty@72 = 7 at=<Wide+48> anchor=1 mask=0
    Wide#20 BP_Wide_C.F7:IntProperty@76 = 7 at=<Wide+4C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F9:FloatProperty@84 = 7 at=<Wide+54> anchor=1 mask=0
    Wide#20 BP_Wide_C.F11:IntProperty@92 = 7 at=<Wide+5C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F12:FloatProperty@96 = 7 at=<Wide+60> anchor=1 mask=0
    Wide#20 BP_Wide_C.F13:IntProperty@100 = 7 at=<Wide+64> anchor=1 mask=0
    Wide#20 BP_Wide_C.F15:FloatProperty@108 = 7 at=<Wide+6C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F17:IntProperty@116 = 7 at=<Wide+74> anchor=1 mask=0
    Wide#20 BP_Wide_C.F18:FloatProperty@120 = 7 at=<Wide+78> anchor=1 mask=0
    Wide#20 BP_Wide_C.F19:IntProperty@124 = 7 at=<Wide+7C> anchor=1 mask=0
    Wide#20 BP_Wide_C.F21:FloatProperty@132 = 7 at=<Wide+84> anchor=1 mask=0
    Wide#20 BP_Wide_C.F23:IntProperty@140 = 7 at=<Wide+8C> anchor=1 mask=0
    Wide#20 BP_Wide_C.Maybe:IntProperty@144 = 7 at=<Wide+90> anchor=1 flag=4)~~" },
    { "asked.body.torn.by-field",
      R"~~(found 4 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:IntProperty@48 = 7 at=<Torn+30> anchor=1 mask=0
    Torn#20 BP_Torn_C.F1:IntProperty@52 = 7 at=<Torn+34> anchor=1 mask=0
    Torn#20 BP_Torn_C.F2:IntProperty@56 = 7 at=<Torn+38> anchor=1 mask=0
    Torn#20 BP_Torn_C.F3:IntProperty@60 = 7 at=<Torn+3C> anchor=1 mask=0)~~" },
    { "asked.body.torn.once",
      R"~~(found 4 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:IntProperty@48 = 7 at=<Torn+30> anchor=1 mask=0
    Torn#20 BP_Torn_C.F1:IntProperty@52 = 7 at=<Torn+34> anchor=1 mask=0
    Torn#20 BP_Torn_C.F2:IntProperty@56 = 7 at=<Torn+38> anchor=1 mask=0
    Torn#20 BP_Torn_C.F3:IntProperty@60 = 7 at=<Torn+3C> anchor=1 mask=0)~~" },
    { "asked.changed.any",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.changed.int32",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.changed.string",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.changed.string.case",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.contains.string",
      R"~~(found 4 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[0]:StrProperty@48 = Iron Sword at=<#1> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[1]:StrProperty@48 = iron sword at=<#1+10> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[2]:StrProperty@48 = Sword at=<#1+20> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[3]:StrProperty@48 = Swordfish at=<#1+30> num=5 anchor=2 stride=16)~~" },
    { "asked.contains.string.case",
      R"~~(found 3 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[0]:StrProperty@48 = Iron Sword at=<#1> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[2]:StrProperty@48 = Sword at=<#1+20> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[3]:StrProperty@48 = Swordfish at=<#1+30> num=5 anchor=2 stride=16)~~" },
    { "asked.crowd",
      R"~~(found 5 in 11 objects of 4 classes
    Vault#20 BP_First_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#21 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#22 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Grass#30 Texture2D.Size:IntProperty@48 = 4242 at=<Grass+30> anchor=1 mask=0
    None#31 Texture2D.Size:IntProperty@48 = 4242 at=<None+30> anchor=1 mask=0)~~" },
    { "asked.crowd.cancelled",
      R"~~(found 0 in 0 objects of 0 classes, cut short)~~" },
    { "asked.crowd.game",
      R"~~(found 3 in 11 objects of 3 classes
    Vault#20 BP_First_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#21 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#22 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0)~~" },
    { "asked.crowd.newest",
      R"~~(found 5 in 11 objects of 4 classes
    None#31 Texture2D.Size:IntProperty@48 = 4242 at=<None+30> anchor=1 mask=0
    Grass#30 Texture2D.Size:IntProperty@48 = 4242 at=<Grass+30> anchor=1 mask=0
    Vault#22 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#21 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_First_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0)~~" },
    { "asked.crowd.quiet",
      R"~~(found 3 in 11 objects of 3 classes
    Vault#20 BP_First_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#21 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#22 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0)~~" },
    { "asked.crowd.two",
      R"~~(found 2 in 11 objects of 4 classes, cut short
    Vault#20 BP_First_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#21 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0)~~" },
    { "asked.decreased.any",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.decreased.int32",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.ends.string",
      R"~~(found 3 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[0]:StrProperty@48 = Iron Sword at=<#1> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[1]:StrProperty@48 = iron sword at=<#1+10> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[2]:StrProperty@48 = Sword at=<#1+20> num=5 anchor=2 stride=16)~~" },
    { "asked.ends.string.case",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[0]:StrProperty@48 = Iron Sword at=<#1> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[2]:StrProperty@48 = Sword at=<#1+20> num=5 anchor=2 stride=16)~~" },
    { "asked.exact.any",
      R"~~(found 1 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[2]:IntProperty@48 = 30 at=<#1+8> num=5 anchor=2 stride=4)~~" },
    { "asked.exact.int32",
      R"~~(found 1 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[2]:IntProperty@48 = 30 at=<#1+8> num=5 anchor=2 stride=4)~~" },
    { "asked.exact.string",
      R"~~(found 1 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[2]:StrProperty@48 = Sword at=<#1+20> num=5 anchor=2 stride=16)~~" },
    { "asked.exact.string.case",
      R"~~(found 1 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[2]:StrProperty@48 = Sword at=<#1+20> num=5 anchor=2 stride=16)~~" },
    { "asked.exact.vector",
      R"~~(found 1 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[2]:StructProperty@48 = 20, 20, 30 at=<#1+18> num=5 anchor=2 stride=12 width=12)~~" },
    { "asked.increased.any",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.increased.int32",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.inherited",
      R"~~(found 2 in 5 objects of 1 classes
    Heir#20 BP_Derived_C.Old:IntProperty@48 = 5 of='BP_Base_C' at=<Heir+30> anchor=1 mask=0
    Heir#20 BP_Derived_C.New:IntProperty@56 = 5 at=<Heir+38> anchor=1 mask=0)~~" },
    { "asked.most.array",
      R"~~(found 1 in 5 objects of 1 classes, cut short
    Vault#20 BP_Vault_C.List[0]:IntProperty@48 = 0 at=<#1> num=3 anchor=2 stride=4)~~" },
    { "asked.most.array-of-struct",
      R"~~(found 1 in 5 objects of 1 classes, cut short
    Vault#20 BP_Vault_C.Items[0].Part.Inner:IntProperty@48 = 0 at=<#1+10> num=3 anchor=2 stride=24 intra=16 mask=0)~~" },
    { "asked.most.map-key",
      R"~~(found 1 in 5 objects of 1 classes, cut short
    Vault#20 BP_Vault_C.OfNumber.Key[0]:IntProperty@48 = 0 at=<#1> num=3 anchor=3 stride=24)~~" },
    { "asked.most.map-to-struct",
      R"~~(found 1 in 5 objects of 1 classes, cut short
    Vault#20 BP_Vault_C.Stock[0].Inner:IntProperty@0 = 0 at=<#1+10> mask=0)~~" },
    { "asked.most.map-value",
      R"~~(found 1 in 5 objects of 1 classes, cut short
    Vault#20 BP_Vault_C.ByNumber.Value[0]:IntProperty@48 = 0 at=<#1+8> num=3 anchor=3 stride=24 intra=8)~~" },
    { "asked.most.nested",
      R"~~(found 1 in 5 objects of 1 classes, cut short
    Vault#20 BP_Vault_C.Slots[1].Held[0]:IntProperty@0 = 0 at=<#2>)~~" },
    { "asked.most.set",
      R"~~(found 1 in 5 objects of 1 classes, cut short
    Vault#20 BP_Vault_C.Bag[0]:IntProperty@48 = 0 at=<#1> num=3 anchor=3 stride=12)~~" },
    { "asked.most.set-of-struct",
      R"~~(found 1 in 5 objects of 1 classes, cut short
    Vault#20 BP_Vault_C.Parts[0].Inner:IntProperty@0 = 0 at=<#1+8> mask=0)~~" },
    { "asked.smaller.any",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[0]:IntProperty@48 = 10 at=<#1> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[1]:IntProperty@48 = 20 at=<#1+4> num=5 anchor=2 stride=4)~~" },
    { "asked.smaller.int32",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[0]:IntProperty@48 = 10 at=<#1> num=5 anchor=2 stride=4
    Ladder#20 BP_Ladder_C.Steps[1]:IntProperty@48 = 20 at=<#1+4> num=5 anchor=2 stride=4)~~" },
    { "asked.smaller.vector",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[0]:StructProperty@48 = 0, 20, 30 at=<#1> num=5 anchor=2 stride=12 width=12
    Ladder#20 BP_Ladder_C.Steps[1]:StructProperty@48 = 10, 20, 30 at=<#1+C> num=5 anchor=2 stride=12 width=12)~~" },
    { "asked.starts.string",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[2]:StrProperty@48 = Sword at=<#1+20> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[3]:StrProperty@48 = Swordfish at=<#1+30> num=5 anchor=2 stride=16)~~" },
    { "asked.starts.string.case",
      R"~~(found 2 in 5 objects of 1 classes
    Ladder#20 BP_Ladder_C.Steps[2]:StrProperty@48 = Sword at=<#1+20> num=5 anchor=2 stride=16
    Ladder#20 BP_Ladder_C.Steps[3]:StrProperty@48 = Swordfish at=<#1+30> num=5 anchor=2 stride=16)~~" },
    { "asked.string.nothing",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.unchanged.any",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "asked.unchanged.int32",
      R"~~(found 0 in 0 objects of 0 classes)~~" },
    { "broken.array-of-struct.empty",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array-of-struct.gone",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array-of-struct.huge",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array-of-struct.more-than-room",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array-of-struct.negative",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array-of-struct.no-data",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array.empty",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array.gone",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array.huge",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array.more-than-room",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array.negative",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.array.no-data",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-key.empty",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-key.gone",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-key.huge",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-key.more-than-room",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-key.negative",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-key.no-data",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-to-struct.empty",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-to-struct.gone",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-to-struct.huge",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-to-struct.more-than-room",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-to-struct.negative",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-to-struct.no-data",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-value.empty",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-value.gone",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-value.huge",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-value.more-than-room",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-value.negative",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.map-value.no-data",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.nested.empty",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.nested.gone",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.nested.huge",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.nested.more-than-room",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.nested.negative",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.nested.no-data",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.nought.any.array",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.List[0]:IntProperty@48 = 0 at=<Torn> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.List[1]:IntProperty@48 = 0 at=<Torn+4> num=3 anchor=2 stride=4)~~" },
    { "broken.nought.any.array-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 4 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Items[0].Part.Other:DoubleProperty@48 = 0 at=<Torn+8> num=3 anchor=2 stride=24 intra=8 mask=0
    Vault#20 BP_Vault_C.Items[1].Part.Other:DoubleProperty@48 = 0 at=<Torn+20> num=3 anchor=2 stride=24 intra=8 mask=0
    Vault#20 BP_Vault_C.Items[0].Part.Inner:IntProperty@48 = 0 at=<Torn+10> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@48 = 0 at=<Torn+28> num=3 anchor=2 stride=24 intra=16 mask=0)~~" },
    { "broken.nought.any.body",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:IntProperty@48 = 0 at=<Torn+30> anchor=1 mask=0
    Torn#20 BP_Torn_C.F1:IntProperty@56 = 0 at=<Torn+38> anchor=1 mask=0)~~" },
    { "broken.nought.any.body.by-field",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:IntProperty@48 = 0 at=<Torn+30> anchor=1 mask=0
    Torn#20 BP_Torn_C.F1:IntProperty@56 = 0 at=<Torn+38> anchor=1 mask=0)~~" },
    { "broken.nought.any.map-key",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[0]:IntProperty@48 = 0 at=<Torn> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.OfNumber.Value[0]:Int64Property@48 = 0 at=<Torn+8> num=3 anchor=3 stride=24 intra=8)~~" },
    { "broken.nought.any.map-to-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 3 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Stock.Key[0]:Int64Property@48 = 0 at=<Torn> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.Stock[0].Other:DoubleProperty@0 = 0 at=<Torn+8> mask=0
    Vault#20 BP_Vault_C.Stock[0].Inner:IntProperty@0 = 0 at=<Torn+10> mask=0)~~" },
    { "broken.nought.any.map-value",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Key[0]:Int64Property@48 = 0 at=<Torn> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[0]:IntProperty@48 = 0 at=<Torn+8> num=3 anchor=3 stride=24 intra=8)~~" },
    { "broken.nought.any.set",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[0]:IntProperty@48 = 0 at=<Torn> num=3 anchor=3 stride=12)~~" },
    { "broken.nought.any.set-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Parts[0].Other:DoubleProperty@0 = 0 at=<Torn> mask=0
    Vault#20 BP_Vault_C.Parts[0].Inner:IntProperty@0 = 0 at=<Torn+8> mask=0)~~" },
    { "broken.nought.bool.array",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.List[0]:BoolProperty@48 = false at=<Torn> num=3 anchor=2 stride=1
    Vault#20 BP_Vault_C.List[1]:BoolProperty@48 = false at=<Torn+1> num=3 anchor=2 stride=1)~~" },
    { "broken.nought.bool.array-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Items[0].Part.Inner:BoolProperty@48 = false at=<Torn+10> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Items[1].Part.Inner:BoolProperty@48 = false at=<Torn+28> num=3 anchor=2 stride=24 intra=16 mask=0)~~" },
    { "broken.nought.bool.body",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:BoolProperty@48 = false at=<Torn+30> anchor=1 mask=0
    Torn#20 BP_Torn_C.F1:BoolProperty@56 = false at=<Torn+38> anchor=1 mask=0)~~" },
    { "broken.nought.bool.body.by-field",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:BoolProperty@48 = false at=<Torn+30> anchor=1 mask=0
    Torn#20 BP_Torn_C.F1:BoolProperty@56 = false at=<Torn+38> anchor=1 mask=0)~~" },
    { "broken.nought.bool.map-key",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[0]:BoolProperty@48 = false at=<Torn> num=3 anchor=3 stride=24)~~" },
    { "broken.nought.bool.map-to-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Stock[0].Inner:BoolProperty@0 = false at=<Torn+10> mask=0)~~" },
    { "broken.nought.bool.map-value",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Value[0]:BoolProperty@48 = false at=<Torn+8> num=3 anchor=3 stride=24 intra=8)~~" },
    { "broken.nought.bool.set",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[0]:BoolProperty@48 = false at=<Torn> num=3 anchor=3 stride=12)~~" },
    { "broken.nought.bool.set-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Parts[0].Inner:BoolProperty@0 = false at=<Torn+8> mask=0)~~" },
    { "broken.nought.int32.array",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.List[0]:IntProperty@48 = 0 at=<Torn> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.List[1]:IntProperty@48 = 0 at=<Torn+4> num=3 anchor=2 stride=4)~~" },
    { "broken.nought.int32.array-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Items[0].Part.Inner:IntProperty@48 = 0 at=<Torn+10> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@48 = 0 at=<Torn+28> num=3 anchor=2 stride=24 intra=16 mask=0)~~" },
    { "broken.nought.int32.body",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:IntProperty@48 = 0 at=<Torn+30> anchor=1 mask=0
    Torn#20 BP_Torn_C.F1:IntProperty@56 = 0 at=<Torn+38> anchor=1 mask=0)~~" },
    { "broken.nought.int32.body.by-field",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:IntProperty@48 = 0 at=<Torn+30> anchor=1 mask=0
    Torn#20 BP_Torn_C.F1:IntProperty@56 = 0 at=<Torn+38> anchor=1 mask=0)~~" },
    { "broken.nought.int32.map-key",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[0]:IntProperty@48 = 0 at=<Torn> num=3 anchor=3 stride=24)~~" },
    { "broken.nought.int32.map-to-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Stock[0].Inner:IntProperty@0 = 0 at=<Torn+10> mask=0)~~" },
    { "broken.nought.int32.map-value",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Value[0]:IntProperty@48 = 0 at=<Torn+8> num=3 anchor=3 stride=24 intra=8)~~" },
    { "broken.nought.int32.set",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[0]:IntProperty@48 = 0 at=<Torn> num=3 anchor=3 stride=12)~~" },
    { "broken.nought.int32.set-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Parts[0].Inner:IntProperty@0 = 0 at=<Torn+8> mask=0)~~" },
    { "broken.nought.vector.array",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.List[0]:StructProperty@48 = 0, 0, 0 at=<Torn> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.List[1]:StructProperty@48 = 0, 0, 0 at=<Torn+C> num=3 anchor=2 stride=12 width=12)~~" },
    { "broken.nought.vector.array-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Items[0].Part.Inner:StructProperty@48 = 0, 0, 0 at=<Torn+10> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@48 = 0, 0, 0 at=<Torn+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12)~~" },
    { "broken.nought.vector.body",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:StructProperty@48 = 0, 0, 0 at=<Torn+30> anchor=1 mask=0 width=12
    Torn#20 BP_Torn_C.F1:StructProperty@64 = 0, 0, 0 at=<Torn+40> anchor=1 mask=0 width=12)~~" },
    { "broken.nought.vector.body.by-field",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:StructProperty@48 = 0, 0, 0 at=<Torn+30> anchor=1 mask=0 width=12
    Torn#20 BP_Torn_C.F1:StructProperty@64 = 0, 0, 0 at=<Torn+40> anchor=1 mask=0 width=12)~~" },
    { "broken.nought.vector.map-key",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[0]:StructProperty@48 = 0, 0, 0 at=<Torn> num=3 anchor=3 stride=32 width=12)~~" },
    { "broken.nought.vector.map-to-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Stock[0].Inner:StructProperty@0 = 0, 0, 0 at=<Torn+10> mask=0 width=12)~~" },
    { "broken.nought.vector.map-value",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Value[0]:StructProperty@48 = 0, 0, 0 at=<Torn+8> num=3 anchor=3 stride=32 intra=8 width=12)~~" },
    { "broken.nought.vector.set",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[0]:StructProperty@48 = 0, 0, 0 at=<Torn> num=3 anchor=3 stride=20 width=12)~~" },
    { "broken.nought.vector.set-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Parts[0].Inner:StructProperty@0 = 0, 0, 0 at=<Torn+8> mask=0 width=12)~~" },
    { "broken.nought.wide-vector.array",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.List[0]:StructProperty@48 = 0, 0, 0 at=<Torn> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.List[1]:StructProperty@48 = 0, 0, 0 at=<Torn+18> num=3 anchor=2 stride=24 width=24)~~" },
    { "broken.nought.wide-vector.array-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 2 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Items[0].Part.Inner:StructProperty@48 = 0, 0, 0 at=<Torn+10> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@48 = 0, 0, 0 at=<Torn+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24)~~" },
    { "broken.nought.wide-vector.body",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:StructProperty@48 = 0, 0, 0 at=<Torn+30> anchor=1 mask=0 width=24
    Torn#20 BP_Torn_C.F1:StructProperty@72 = 0, 0, 0 at=<Torn+48> anchor=1 mask=0 width=24)~~" },
    { "broken.nought.wide-vector.body.by-field",
      R"~~(found 2 in 5 objects of 1 classes
    Torn#20 BP_Torn_C.F0:StructProperty@48 = 0, 0, 0 at=<Torn+30> anchor=1 mask=0 width=24
    Torn#20 BP_Torn_C.F1:StructProperty@72 = 0, 0, 0 at=<Torn+48> anchor=1 mask=0 width=24)~~" },
    { "broken.nought.wide-vector.map-key",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[0]:StructProperty@48 = 0, 0, 0 at=<Torn> num=3 anchor=3 stride=40 width=24)~~" },
    { "broken.nought.wide-vector.map-to-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Stock[0].Inner:StructProperty@0 = 0, 0, 0 at=<Torn+10> mask=0 width=24)~~" },
    { "broken.nought.wide-vector.map-value",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Value[0]:StructProperty@48 = 0, 0, 0 at=<Torn+8> num=3 anchor=3 stride=40 intra=8 width=24)~~" },
    { "broken.nought.wide-vector.set",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[0]:StructProperty@48 = 0, 0, 0 at=<Torn> num=3 anchor=3 stride=32 width=24)~~" },
    { "broken.nought.wide-vector.set-of-struct",
      R"~~(
  empty: 0
  negative: 0
  huge: 0
  more-than-room: 0
  no-data: 0
  gone: 0
  torn: found 1 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Parts[0].Inner:StructProperty@0 = 0, 0, 0 at=<Torn+8> mask=0 width=24)~~" },
    { "broken.optional.int",
      R"~~(found 0 in 5 objects of 0 classes)~~" },
    { "broken.optional.name",
      R"~~(found 1 in 5 objects of 1 classes
    Maybe#20 BP_Maybe_C.Set:NameProperty@48 = Sword at=<Maybe+30> anchor=1 sentinel=2)~~" },
    { "broken.optional.string",
      R"~~(found 1 in 5 objects of 1 classes
    Maybe#20 BP_Maybe_C.Set:StrProperty@48 = Sword at=<Maybe+30> anchor=1 sentinel=1)~~" },
    { "broken.optional.text",
      R"~~(found 1 in 5 objects of 1 classes
    Maybe#20 BP_Maybe_C.Set:TextProperty@48 = Sword at=<Maybe+30> anchor=1 sentinel=3)~~" },
    { "broken.set-of-struct.empty",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set-of-struct.gone",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set-of-struct.huge",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set-of-struct.more-than-room",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set-of-struct.negative",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set-of-struct.no-data",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set.empty",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set.gone",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set.huge",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set.more-than-room",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set.negative",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "broken.set.no-data",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "classes.list",
      R"~~(9 of 9 in 42:
      23 BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) 3 fields, 1280 bytes
      12 BP_Bag_C : ActorComponent (//Game/Hero/BP_Bag_C) 1 fields, 144 bytes
      9 W_Bar_C : UserWidget (//Game/Hero/W_Bar_C) 1 fields, 144 bytes
      5 Actor : Object (//Script/Engine/Actor) 1 fields, 512 bytes
      0 Actor : Object (//Game/Hero/Actor) 0 fields, 64 bytes
      0 ActorComponent : Object (//Script/Engine/ActorComponent) 0 fields, 128 bytes
      0 Object :  (//Script/Engine/Object) 0 fields, 40 bytes
      0 UserWidget : Object (//Script/UMG/UserWidget) 0 fields, 128 bytes
      0 W_Bar_C : Object (//Game/Hero/W_Bar_C) 0 fields, 144 bytes
  the game's: 5 of 5 in 42:
      23 BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) 3 fields, 1280 bytes
      12 BP_Bag_C : ActorComponent (//Game/Hero/BP_Bag_C) 1 fields, 144 bytes
      9 W_Bar_C : UserWidget (//Game/Hero/W_Bar_C) 1 fields, 144 bytes
      0 Actor : Object (//Game/Hero/Actor) 0 fields, 64 bytes
      0 W_Bar_C : Object (//Game/Hero/W_Bar_C) 0 fields, 144 bytes
  at most 9: 9 of 9 in 42:
      23 BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) 3 fields, 1280 bytes
      12 BP_Bag_C : ActorComponent (//Game/Hero/BP_Bag_C) 1 fields, 144 bytes
      9 W_Bar_C : UserWidget (//Game/Hero/W_Bar_C) 1 fields, 144 bytes
      5 Actor : Object (//Script/Engine/Actor) 1 fields, 512 bytes
      0 Actor : Object (//Game/Hero/Actor) 0 fields, 64 bytes
      0 ActorComponent : Object (//Script/Engine/ActorComponent) 0 fields, 128 bytes
      0 Object :  (//Script/Engine/Object) 0 fields, 40 bytes
      0 UserWidget : Object (//Script/UMG/UserWidget) 0 fields, 128 bytes
      0 W_Bar_C : Object (//Game/Hero/W_Bar_C) 0 fields, 144 bytes
  at most 8: 8 of 9 in 42, more:
      23 BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) 3 fields, 1280 bytes
      12 BP_Bag_C : ActorComponent (//Game/Hero/BP_Bag_C) 1 fields, 144 bytes
      9 W_Bar_C : UserWidget (//Game/Hero/W_Bar_C) 1 fields, 144 bytes
      5 Actor : Object (//Script/Engine/Actor) 1 fields, 512 bytes
      0 Actor : Object (//Game/Hero/Actor) 0 fields, 64 bytes
      0 ActorComponent : Object (//Script/Engine/ActorComponent) 0 fields, 128 bytes
      0 Object :  (//Script/Engine/Object) 0 fields, 40 bytes
      0 UserWidget : Object (//Script/UMG/UserWidget) 0 fields, 128 bytes
  at most 2: 2 of 9 in 42, more:
      5 Actor : Object (//Script/Engine/Actor) 1 fields, 512 bytes
      0 Object :  (//Script/Engine/Object) 0 fields, 40 bytes
  at most 0: 0 of 9 in 42, more:
  gone: 0 of 0 in 42:)~~" },
    { "classes.noise",
      R"~~(
    W_Bar_C: kept
    Actor: kept
    UserWidget: noise, engine package
    BP_Boss_C: kept
    BP_Bag_C: kept
    Nothing: kept
    S_Stat: kept
    ActorComponent: noise, engine package
    Object: noise, engine package
  no namesake:
    Actor: noise, engine package
    W_Bar_C: kept
  nor the other:
    W_Bar_C: noise, engine base class
    Actor: noise, engine package
  none asked:
  gone:
    Actor: kept)~~" },
    { "classes.walked",
      R"~~( Object=0 Actor=1 UserWidget=0 ActorComponent=0 BP_Boss_C=3 W_Bar_C=1 BP_Bag_C=1 BP_Bag_C=1 S_Stat=0 Default__Class=0 Boss=0 nobody=0 Classless=0 nobody=0;; gone:)~~" },
    { "classes.worth",
      R"~~( FloatProperty=3 DoubleProperty=3 ArrayProperty=3 IntProperty=2 Int8Property=2 Int16Property=2 Int32Property=2 Int64Property=2 UInt16Property=2 UInt32Property=2 UInt64Property=2 StructProperty=2 ObjectProperty=2 ClassProperty=2 WeakObjectProperty=2 LazyObjectProperty=2 SoftObjectProperty=2 SoftClassProperty=2 InterfaceProperty=2 AssetObjectProperty=2 AssetClassProperty=2 MapProperty=2 SetProperty=2 EnumProperty=1 BoolProperty=1 StrProperty=1 TextProperty=1 NameProperty=1 ByteProperty=1 OddProperty=1
  below: ''=0 'Object'=0 'Character'=20 'MyPawn'=20 'PlayerController'=15 'AIController'=15 'Controller'=15 'PlayerState'=15 'GameState'=15 'GameStateBase'=15 'GameMode'=15 'GameInstance'=10 'Actor'=10 'INFO_ACTOR'=10 'ActorComponent'=8 'SceneComponent'=8 'UserWidget'=5 'Widget'=5 'AnimInstance'=5 'PrimaryDataAsset'=5 'CharacterMovementComponent'=20
  sizes: -1=5 -1f=1 0=5 0f=1 1=6 1f=2 256=6 256f=2 257=8 257f=4 1024=8 1024f=4 1025=10 1025f=6 bare=0)~~" },
    { "containers.array",
      R"~~(
    a byte before (21/21, 1 with containers): nowhere
    the first (21/21, 1 with containers):
        Vault#20 BP_Vault_C.List[0]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
    the second (21/21, 1 with containers):
        Vault#20 BP_Vault_C.List[1]+1 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
    the last byte of the third (21/21, 1 with containers):
        Vault#20 BP_Vault_C.List[2]+3 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
    the fourth (21/21, 1 with containers):
        Vault#20 BP_Vault_C.List[3]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1> slack
    the fifth (21/21, 1 with containers): nowhere)~~" },
    { "containers.array-of-struct",
      R"~~(
    a byte before (21/21, 1 with containers): nowhere
    the first (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Items[0]+0 @48:ArrayProperty<StructProperty> of 3x24 at <#1>
    the second (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Items[1]+1 @48:ArrayProperty<StructProperty> of 3x24 at <#1>
    the last byte of the third (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Items[2]+23 @48:ArrayProperty<StructProperty> of 3x24 at <#1>
    the fourth (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Items[3]+0 @48:ArrayProperty<StructProperty> of 3x24 at <#1> slack
    the fifth (21/21, 1 with containers): nowhere)~~" },
    { "containers.cancelled",
      R"~~(
    <#1> (0/21, 0 with containers, cut short): nowhere)~~" },
    { "containers.fixed-array",
      R"~~(
    <#1+4> (21/21, 1 with containers):
        Shelf#20 BP_Shelf_C.Bags[1][1]+0 @152:ArrayProperty<IntProperty> of 3x4 at <#1>
    <#3+10> (21/21, 1 with containers):
        Shelf#20 BP_Shelf_C.Boxes[1][2]+0 @200:ArrayProperty<ObjectProperty> of 3x8 at <#3>
    <#2+14> (21/21, 1 with containers):
        Shelf#20 BP_Shelf_C.Lines[1]+8 @168:ArrayProperty<StructProperty> of 2x12 at <#2>)~~" },
    { "containers.inside.map-both",
      R"~~(
    <#2+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[0]+0 @48:MapProperty<StructProperty → StructProperty> of 2x40 at <#1>
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#2>
    <#3+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[0]+0 @48:MapProperty<StructProperty → StructProperty> of 2x40 at <#1> value
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#3>
    <#4+4> (21/21, 1 with containers): nowhere
    <#5+4> (21/21, 1 with containers): nowhere
    <#6+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[2]+0 @48:MapProperty<StructProperty → StructProperty> of 2x40 at <#1>
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#6>
    <#7+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[2]+0 @48:MapProperty<StructProperty → StructProperty> of 2x40 at <#1> value
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#7>)~~" },
    { "containers.inside.map-key",
      R"~~(
    <#2+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[0]+0 @48:MapProperty<StructProperty → Int64Property> of 2x32 at <#1>
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#2>
    <#3+4> (21/21, 1 with containers): nowhere
    <#4+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[2]+0 @48:MapProperty<StructProperty → Int64Property> of 2x32 at <#1>
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#4>)~~" },
    { "containers.inside.map-value",
      R"~~(
    <#2+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[0]+0 @48:MapProperty<Int64Property → StructProperty> of 2x32 at <#1> value
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#2>
    <#3+4> (21/21, 1 with containers): nowhere
    <#4+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[2]+0 @48:MapProperty<Int64Property → StructProperty> of 2x32 at <#1> value
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#4>)~~" },
    { "containers.inside.set",
      R"~~(
    <#2+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[0]+0 @48:SetProperty<StructProperty> of 2x24 at <#1>
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#2>
    <#3+4> (21/21, 1 with containers): nowhere
    <#4+4> (21/21, 1 with containers): nowhere
      deep:
        Bags#20 BP_Bags_C.Bags[2]+0 @48:SetProperty<StructProperty> of 2x24 at <#1>
            > Held[1]+0 @0:ArrayProperty<IntProperty> of 2x4 at <#4>)~~" },
    { "containers.levels.1",
      R"~~(
    <#1> (21/21, 1 with containers):
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<IntProperty> of 1x4 at <#1>
   two at most:
    <#1> (21/21, 1 with containers):
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<IntProperty> of 1x4 at <#1>
   none at most:
    <#1> (21/21, 1 with containers):
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<IntProperty> of 1x4 at <#1>)~~" },
    { "containers.levels.2",
      R"~~(
    <#2> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<StructProperty> of 1x16 at <#1>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 1x4 at <#2>
   two at most:
    <#2> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<StructProperty> of 1x16 at <#1>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 1x4 at <#2>
   none at most:
    <#2> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<StructProperty> of 1x16 at <#1>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 1x4 at <#2>)~~" },
    { "containers.levels.3",
      R"~~(
    <#3> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<StructProperty> of 1x16 at <#1>
            > List2[0]+0 @0:ArrayProperty<StructProperty> of 1x16 at <#2>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 1x4 at <#3>
   two at most:
    <#3> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<StructProperty> of 1x16 at <#1>
            > List2[0]+0 @0:ArrayProperty<StructProperty> of 1x16 at <#2>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 1x4 at <#3>
   none at most:
    <#3> (21/21, 1 with containers): nowhere)~~" },
    { "containers.levels.4",
      R"~~(
    <#4> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<StructProperty> of 1x16 at <#1>
            > List3[0]+0 @0:ArrayProperty<StructProperty> of 1x16 at <#2>
            > List2[0]+0 @0:ArrayProperty<StructProperty> of 1x16 at <#3>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 1x4 at <#4>
   two at most:
    <#4> (21/21, 1 with containers): nowhere
   none at most:
    <#4> (21/21, 1 with containers): nowhere)~~" },
    { "containers.levels.5",
      R"~~(
    <#5> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[0]+0 @48:ArrayProperty<StructProperty> of 1x16 at <#1>
            > List4[0]+0 @0:ArrayProperty<StructProperty> of 1x16 at <#2>
            > List3[0]+0 @0:ArrayProperty<StructProperty> of 1x16 at <#3>
            > List2[0]+0 @0:ArrayProperty<StructProperty> of 1x16 at <#4>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 1x4 at <#5>
   two at most:
    <#5> (21/21, 1 with containers): nowhere
   none at most:
    <#5> (21/21, 1 with containers): nowhere)~~" },
    { "containers.levels.6",
      R"~~(
    <#6> (21/21, 1 with containers): nowhere
   two at most:
    <#6> (21/21, 1 with containers): nowhere
   none at most:
    <#6> (21/21, 1 with containers): nowhere)~~" },
    { "containers.map-from-struct",
      R"~~(
    a byte before (21/21, 1 with containers): nowhere
    the first (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Known[0]+0 @48:MapProperty<StructProperty → Int64Property> of 2x32 at <#1>
    the second (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Known[1]+1 @48:MapProperty<StructProperty → Int64Property> of 2x32 at <#1> freed
    the last byte of the third (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Known[2]+31 @48:MapProperty<StructProperty → Int64Property> of 2x32 at <#1> value
    the fourth (21/21, 1 with containers): nowhere
    the fifth (21/21, 1 with containers): nowhere)~~" },
    { "containers.map-key",
      R"~~(
    a byte before (21/21, 1 with containers): nowhere
    the first (21/21, 1 with containers):
        Vault#20 BP_Vault_C.OfNumber[0]+0 @48:MapProperty<IntProperty → Int64Property> of 2x24 at <#1>
    the second (21/21, 1 with containers):
        Vault#20 BP_Vault_C.OfNumber[1]+1 @48:MapProperty<IntProperty → Int64Property> of 2x24 at <#1> freed
    the last byte of the third (21/21, 1 with containers):
        Vault#20 BP_Vault_C.OfNumber[2]+23 @48:MapProperty<IntProperty → Int64Property> of 2x24 at <#1> value
    the fourth (21/21, 1 with containers): nowhere
    the fifth (21/21, 1 with containers): nowhere)~~" },
    { "containers.map-to-struct",
      R"~~(
    a byte before (21/21, 1 with containers): nowhere
    the first (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Stock[0]+0 @48:MapProperty<Int64Property → StructProperty> of 2x32 at <#1>
    the second (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Stock[1]+1 @48:MapProperty<Int64Property → StructProperty> of 2x32 at <#1> freed
    the last byte of the third (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Stock[2]+31 @48:MapProperty<Int64Property → StructProperty> of 2x32 at <#1> value
    the fourth (21/21, 1 with containers): nowhere
    the fifth (21/21, 1 with containers): nowhere)~~" },
    { "containers.map-value",
      R"~~(
    a byte before (21/21, 1 with containers): nowhere
    the first (21/21, 1 with containers):
        Vault#20 BP_Vault_C.ByNumber[0]+0 @48:MapProperty<Int64Property → IntProperty> of 2x24 at <#1>
    the second (21/21, 1 with containers):
        Vault#20 BP_Vault_C.ByNumber[1]+1 @48:MapProperty<Int64Property → IntProperty> of 2x24 at <#1> freed
    the last byte of the third (21/21, 1 with containers):
        Vault#20 BP_Vault_C.ByNumber[2]+23 @48:MapProperty<Int64Property → IntProperty> of 2x24 at <#1> value
    the fourth (21/21, 1 with containers): nowhere
    the fifth (21/21, 1 with containers): nowhere)~~" },
    { "containers.nested",
      R"~~(
    <#2> (21/21, 1 with containers): nowhere
      deep:
        Vault#20 BP_Vault_C.Slots[1]+0 @48:ArrayProperty<StructProperty> of 3x16 at <#1>
            > Held[0]+0 @0:ArrayProperty<IntProperty> of 3x4 at <#2>
    <#2+B> (21/21, 1 with containers): nowhere
      deep:
        Vault#20 BP_Vault_C.Slots[1]+0 @48:ArrayProperty<StructProperty> of 3x16 at <#1>
            > Held[2]+3 @0:ArrayProperty<IntProperty> of 3x4 at <#2>
    past its end (21/21, 1 with containers): nowhere)~~" },
    { "containers.none",
      R"~~(
    0x0 (0/0, 0 with containers): nowhere
    <Hero> (21/21, 1 with containers): nowhere
    0x10 (21/21, 1 with containers): nowhere)~~" },
    { "containers.of-a-struct.plain",
      R"~~(
    <#1+18> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.List[1]+8 @48:ArrayProperty<StructProperty> of 2x16 at <#1>
    <#2+20> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.Bag[1]+8 @64:SetProperty<StructProperty> of 2x24 at <#2>
    <#3+28> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.ByKey[1]+8 @144:MapProperty<StructProperty → Int64Property> of 2x32 at <#3>
    <#4+30> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.ByValue[1]+16 @224:MapProperty<Int64Property → StructProperty> of 2x32 at <#4> value
    <#5+4> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.Numbers[1]+0 @304:ArrayProperty<IntProperty> of 2x4 at <#5>
  a value: found 2 in 5 objects of 1 classes
    Kit#20 BP_Kit_C.Kit.List[1].Count:IntProperty@48 = 4242 at=<#1+18> num=2 anchor=2 stride=16 intra=8 mask=0
    Kit#20 BP_Kit_C.Kit.Numbers[1]:IntProperty@304 = 4242 at=<#5+4> num=2 anchor=2 stride=4
  deep: found 5 in 5 objects of 1 classes
    Kit#20 BP_Kit_C.Kit.List[1].Count:IntProperty@48 = 4242 at=<#1+18> num=2 anchor=2 stride=16 intra=8 mask=0
    Kit#20 BP_Kit_C.Kit.Numbers[1]:IntProperty@304 = 4242 at=<#5+4> num=2 anchor=2 stride=4
    Kit#20 BP_Kit_C.Kit.Bag[1].Count:IntProperty@0 = 4242 at=<#2+20> mask=0
    Kit#20 BP_Kit_C.Kit.ByKey.Key[1].Count:IntProperty@0 = 4242 at=<#3+28> mask=0
    Kit#20 BP_Kit_C.Kit.ByValue[1].Count:IntProperty@0 = 4242 at=<#4+30> mask=0
  a way: not_reachable, none, 0 steps, 1 seen
  a way further in: ok, 1 steps, 2 seen
    <Kit>.Kit.List[1]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16)~~" },
    { "containers.of-a-struct.set",
      R"~~(
    <#1+18> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.List[1]+8 @48:ArrayProperty<StructProperty> of 2x16 at <#1>
    <#2+20> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.Bag[1]+8 @64:SetProperty<StructProperty> of 2x24 at <#2>
    <#3+28> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.ByKey[1]+8 @144:MapProperty<StructProperty → Int64Property> of 2x32 at <#3>
    <#4+30> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.ByValue[1]+16 @224:MapProperty<Int64Property → StructProperty> of 2x32 at <#4> value
    <#5+4> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.Numbers[1]+0 @304:ArrayProperty<IntProperty> of 2x4 at <#5>
  a value: found 2 in 5 objects of 1 classes
    Kit#20 BP_Kit_C.Kit.List[1].Count:IntProperty@48 = 4242 at=<#1+18> num=2 anchor=2 stride=16 intra=8 mask=0
    Kit#20 BP_Kit_C.Kit.Numbers[1]:IntProperty@304 = 4242 at=<#5+4> num=2 anchor=2 stride=4
  deep: found 5 in 5 objects of 1 classes
    Kit#20 BP_Kit_C.Kit.List[1].Count:IntProperty@48 = 4242 at=<#1+18> num=2 anchor=2 stride=16 intra=8 mask=0
    Kit#20 BP_Kit_C.Kit.Numbers[1]:IntProperty@304 = 4242 at=<#5+4> num=2 anchor=2 stride=4
    Kit#20 BP_Kit_C.Kit.Bag[1].Count:IntProperty@0 = 4242 at=<#2+20> mask=0
    Kit#20 BP_Kit_C.Kit.ByKey.Key[1].Count:IntProperty@0 = 4242 at=<#3+28> mask=0
    Kit#20 BP_Kit_C.Kit.ByValue[1].Count:IntProperty@0 = 4242 at=<#4+30> mask=0
  a way: not_reachable, none, 0 steps, 1 seen
  a way further in: ok, 1 steps, 2 seen
    <Kit>.Kit.List[1]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16)~~" },
    { "containers.of-a-struct.unset",
      R"~~(
    <#1+18> (21/21, 1 with containers): nowhere
    <#2+20> (21/21, 1 with containers): nowhere
    <#3+28> (21/21, 1 with containers): nowhere
    <#4+30> (21/21, 1 with containers): nowhere
    <#5+4> (21/21, 1 with containers): nowhere
  a value: found 0 in 5 objects of 1 classes
  deep: found 0 in 5 objects of 1 classes
  a way: not_reachable, none, 0 steps, 1 seen
  a way further in: not_reachable, none, 0 steps, 1 seen)~~" },
    { "containers.optional.set",
      R"~~(
    <#1+4> (21/21, 1 with containers):
        Kit#20 BP_Kit_C.Kit.Tools[1]+0 @48:ArrayProperty<IntProperty> of 2x4 at <#1>)~~" },
    { "containers.optional.unset",
      R"~~(
    <#1+4> (21/21, 1 with containers): nowhere)~~" },
    { "containers.set",
      R"~~(
    a byte before (21/21, 1 with containers): nowhere
    the first (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Bag[0]+0 @48:SetProperty<IntProperty> of 2x12 at <#1>
    the second (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Bag[1]+1 @48:SetProperty<IntProperty> of 2x12 at <#1> freed
    the last byte of the third (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Bag[2]+11 @48:SetProperty<IntProperty> of 2x12 at <#1>
    the fourth (21/21, 1 with containers): nowhere
    the fifth (21/21, 1 with containers): nowhere)~~" },
    { "containers.set-of-struct",
      R"~~(
    a byte before (21/21, 1 with containers): nowhere
    the first (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Parts[0]+0 @48:SetProperty<StructProperty> of 2x24 at <#1>
    the second (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Parts[1]+1 @48:SetProperty<StructProperty> of 2x24 at <#1> freed
    the last byte of the third (21/21, 1 with containers):
        Vault#20 BP_Vault_C.Parts[2]+23 @48:SetProperty<StructProperty> of 2x24 at <#1>
    the fourth (21/21, 1 with containers): nowhere
    the fifth (21/21, 1 with containers): nowhere)~~" },
    { "containers.shared",
      R"~~(
    <#1> (22/22, 2 with containers):
        Vault#20 BP_Vault_C.List[0]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
        Vault#21 BP_Other_C.List[0]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
      deep:
        Vault#20 BP_Vault_C.List[0]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
   one at most:
    <#1> (21/22, 1 with containers):
        Vault#20 BP_Vault_C.List[0]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
   by default:
    <#1> (22/22, 2 with containers):
        Vault#20 BP_Vault_C.List[0]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
        Vault#21 BP_Other_C.List[0]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1>
      deep:
        Vault#20 BP_Vault_C.List[0]+0 @48:ArrayProperty<IntProperty> of 3x4 at <#1>)~~" },
    { "containers.wide",
      R"~~(
    <#2> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[255]+0 @48:ArrayProperty<StructProperty> of 256x16 at <#1>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 256x4 at <#2>
    <#4> (21/21, 1 with containers): nowhere
   by default:
    <#4> (21/21, 1 with containers): nowhere
   300 of them:
    <#4> (21/21, 1 with containers): nowhere
      deep:
        Nest#20 BP_Nest_C.Top[256]+0 @48:ArrayProperty<StructProperty> of 257x16 at <#3>
            > List1[0]+0 @0:ArrayProperty<IntProperty> of 257x4 at <#4>)~~" },
    { "deep.at most",
      R"~~(
   1 in 21 objects of 1 classes, full
    /BP_Hoard_C .Gold:IntProperty@48x4 in=<BP_Hoard_C> bytes=640 prop=<prop Gold>
   2 in 21 objects of 1 classes, full
    /BP_Hoard_C .Gold:IntProperty@48x4 in=<BP_Hoard_C> bytes=640 prop=<prop Gold>
    /BP_Hoard_C .Pocket.Gold:IntProperty@64x4 nested prop=<prop Gold>
   3 in 21 objects of 1 classes, full
    /BP_Hoard_C .Gold:IntProperty@48x4 in=<BP_Hoard_C> bytes=640 prop=<prop Gold>
    /BP_Hoard_C .Pocket.Gold:IntProperty@64x4 nested prop=<prop Gold>
    /BP_Hoard_C .Pocket.Goldsmith:NameProperty@68x8 nested prop=<prop Goldsmith>
   13 in 21 objects of 1 classes, full
    /BP_Hoard_C .Gold:IntProperty@48x4 in=<BP_Hoard_C> bytes=640 prop=<prop Gold>
    /BP_Hoard_C .Pocket.Gold:IntProperty@64x4 nested prop=<prop Gold>
    /BP_Hoard_C .Pocket.Goldsmith:NameProperty@68x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Coat.Inside.Gold:IntProperty@88x4 nested prop=<prop Gold>
    /BP_Hoard_C .Coat.Inside.Goldsmith:NameProperty@92x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Chests[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Chests[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Bags[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Bags[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .ByName[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .ByName[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .ByPurse[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .ByPurse[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>)~~" },
    { "deep.everywhere",
      R"~~(19 in 21 objects of 1 classes
    /BP_Hoard_C .Gold:IntProperty@48x4 in=<BP_Hoard_C> bytes=640 prop=<prop Gold>
    /BP_Hoard_C .Pocket.Gold:IntProperty@64x4 nested prop=<prop Gold>
    /BP_Hoard_C .Pocket.Goldsmith:NameProperty@68x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Coat.Inside.Gold:IntProperty@88x4 nested prop=<prop Gold>
    /BP_Hoard_C .Coat.Inside.Goldsmith:NameProperty@92x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Chests[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Chests[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Bags[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Bags[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .ByName[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .ByName[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .ByPurse[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .ByPurse[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Trades[].Value.Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Trades[].Value.Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Trades[].Key.Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Trades[].Key.Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Maybe.Gold:IntProperty@616x4 nested prop=<prop Gold>
    /BP_Hoard_C .Maybe.Goldsmith:NameProperty@620x8 nested prop=<prop Goldsmith>)~~" },
    { "deep.everywhere [U]",
      R"~~(17 in 21 objects of 1 classes
    /BP_Hoard_C .Gold:IntProperty@48x4 in=<BP_Hoard_C> bytes=640 prop=<prop Gold>
    /BP_Hoard_C .Pocket.Gold:IntProperty@64x4 nested prop=<prop Gold>
    /BP_Hoard_C .Pocket.Goldsmith:NameProperty@68x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Coat.Inside.Gold:IntProperty@88x4 nested prop=<prop Gold>
    /BP_Hoard_C .Coat.Inside.Goldsmith:NameProperty@92x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Chests[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Chests[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Bags[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Bags[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .ByName[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .ByName[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .ByPurse[].Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .ByPurse[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Trades[].Value.Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Trades[].Value.Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Trades[].Key.Gold:IntProperty@8x4 nested prop=<prop Gold>
    /BP_Hoard_C .Trades[].Key.Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>)~~" },
    { "deep.how-far",
      R"~~(6 in 21 objects of 1 classes
    /BP_Far_C .In.Gold:IntProperty@48x4 nested prop=<prop Gold>
    /BP_Far_C .In.In.Gold:IntProperty@56x4 nested prop=<prop Gold>
    /BP_Far_C .In.In.In.Gold:IntProperty@64x4 nested prop=<prop Gold>
    /BP_Far_C .In.In.In.In.Gold:IntProperty@72x4 nested prop=<prop Gold>
    /BP_Far_C .One.Gold:IntProperty@96x4 nested prop=<prop Gold>
    /BP_Far_C .Two.Gold:IntProperty@128x4 nested prop=<prop Gold>)~~" },
    { "deep.inherited",
      R"~~(
   2 in 23 objects of 3 classes
    /BP_Base_C .Stats.Gold:IntProperty@52x4 others=2 nested prop=<prop Gold>
    /BP_Kid_C : BP_Base_C .More.Gold:IntProperty@64x4 nested prop=<prop Gold>
   2 in 23 objects of 3 classes
    /BP_Base_C .Stats.Gold:IntProperty@52x4 others=2 nested prop=<prop Gold>
    /BP_Kid_C : BP_Base_C .More.Gold:IntProperty@64x4 nested prop=<prop Gold>)~~" },
    { "deep.nothing-there",
      R"~~(6 in 21 objects of 1 classes
    /BP_Holes_C .None:StructProperty@48x8 in=<BP_Holes_C> bytes=256 prop=<prop None>
    /BP_Holes_C .Nones:ArrayProperty@56x16 inner='StructProperty' in=<BP_Holes_C> bytes=256 prop=<prop Nones>
    /BP_Holes_C .Bad:StructProperty@72x8 in=<BP_Holes_C> bytes=256 prop=<prop Bad>
    /BP_Holes_C .Sets:SetProperty@80x80 in=<BP_Holes_C> bytes=256 prop=<prop Sets>
    /BP_Holes_C .Maybe:OptionalProperty@160x8 inner='StructProperty' in=<BP_Holes_C> bytes=256 prop=<prop Maybe>
    /BP_Holes_C .Nobody:OptionalProperty@168x8 in=<BP_Holes_C> bytes=256 prop=<prop Nobody>)~~" },
    { "deep.of-a-type",
      R"~~(9 in 21 objects of 1 classes
    /BP_Hoard_C .Pocket.Goldsmith:NameProperty@68x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Coat.Inside.Goldsmith:NameProperty@92x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Chests[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Bags[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .ByName[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .ByPurse[].Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Trades[].Value.Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Trades[].Key.Goldsmith:NameProperty@12x8 nested prop=<prop Goldsmith>
    /BP_Hoard_C .Maybe.Goldsmith:NameProperty@620x8 nested prop=<prop Goldsmith>)~~" },
    { "deep.too-many",
      R"~~(4000, the last Row57.Gold9)~~" },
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
    { "functions.events",
      R"~~(1 from 1/1 functions of 21
      /BP_Boss_C/ExecuteUbergraph_BP_Boss (ExecuteUbergraph_BP_Boss) of BP_Boss_C: instance x5 in ReceiveBeginPlay, ReceiveHit, ReceiveTick
    10 ReceiveBeginPlay
    50 ReceiveHit
    90 ReceiveTick
  nobody's: 00
  whole to the last byte: 4)~~" },
    { "functions.form.at-end",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 12 bytes
      X:IntProperty instance x1)~~" },
    { "functions.form.at-start",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 18 bytes)~~" },
    { "functions.form.both",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: local x2, 1 written
  Y: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x2
  touched: bytecode 38 bytes
      X:IntProperty instance x2, 1 written
      Y:FloatProperty instance x2)~~" },
    { "functions.form.context",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1
  Y: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1
  touched: bytecode 32 bytes
      X:IntProperty instance x1
      Y:FloatProperty instance x1)~~" },
    { "functions.form.cut-off",
      R"~~(X: 0 from 1/1 functions of 21
  Y: 0 from 1/1 functions of 21
  touched: bytecode 11 bytes)~~" },
    { "functions.form.default",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 13 bytes
      X:IntProperty default x1)~~" },
    { "functions.form.frame",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1, 1 written
  Y: 0 from 1/1 functions of 21
  touched: bytecode 13 bytes
      X:IntProperty frame x1, 1 written)~~" },
    { "functions.form.instance",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 13 bytes
      X:IntProperty instance x1)~~" },
    { "functions.form.let",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1, 1 written
  Y: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1
  touched: bytecode 27 bytes
      X:IntProperty instance x1, 1 written
      Y:FloatProperty instance x1)~~" },
    { "functions.form.let-bool",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1, 1 written
  Y: 0 from 1/1 functions of 21
  touched: bytecode 11 bytes
      X:IntProperty instance x1, 1 written)~~" },
    { "functions.form.let-bool-member",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 19 bytes
      X:IntProperty struct x1)~~" },
    { "functions.form.let-delegate",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1, 1 written
  Y: 0 from 1/1 functions of 21
  touched: bytecode 11 bytes
      X:IntProperty default x1, 1 written)~~" },
    { "functions.form.let-late",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1, 1 written
  Y: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  touched: bytecode 21 bytes
      X:IntProperty local x1, 1 written)~~" },
    { "functions.form.let-multicast",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: local x1, 1 written
  Y: 0 from 1/1 functions of 21
  touched: bytecode 11 bytes
      X:IntProperty local x1, 1 written)~~" },
    { "functions.form.let-no-property",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 19 bytes
      X:IntProperty instance x1)~~" },
    { "functions.form.let-object",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1, 1 written
  Y: 0 from 1/1 functions of 21
  touched: bytecode 11 bytes
      X:IntProperty local x1, 1 written)~~" },
    { "functions.form.let-other",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1
  Y: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x1, 1 written
  touched: bytecode 27 bytes
      Y:FloatProperty instance x1, 1 written
      X:IntProperty instance x1)~~" },
    { "functions.form.let-weak",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1, 1 written
  Y: 0 from 1/1 functions of 21
  touched: bytecode 11 bytes
      X:IntProperty sparse x1, 1 written)~~" },
    { "functions.form.local",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: local x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 13 bytes
      X:IntProperty local x1)~~" },
    { "functions.form.local-then-instance",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: local x3, 1 written
  Y: 0 from 1/1 functions of 21
  touched: bytecode 29 bytes
      X:IntProperty instance x3, 1 written)~~" },
    { "functions.form.member",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 13 bytes
      X:IntProperty struct x1)~~" },
    { "functions.form.named-only",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  Y: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  touched: bytecode 19 bytes
      Y:FloatProperty struct x1)~~" },
    { "functions.form.no-operation",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 13 bytes)~~" },
    { "functions.form.out",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 13 bytes
      X:IntProperty local x1)~~" },
    { "functions.form.sparse",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: ref x1
  Y: 0 from 1/1 functions of 21
  touched: bytecode 13 bytes
      X:IntProperty sparse x1)~~" },
    { "functions.form.twice",
      R"~~(X: 1 from 1/1 functions of 21
      /BP_Code_C/Run (Run) of BP_Code_C: instance x2
  Y: 0 from 1/1 functions of 21
  touched: bytecode 20 bytes
      X:IntProperty instance x2)~~" },
    { "functions.index",
      R"~~(
 28 entries of 32 functions in 38 objects
   +0 First
   +8 Second
   +8 Shares
   +16 Third
   at +0: 1 First
   at +8: 2 Second
   at +16: 1 Third
   at +24: 0
   at +32: 24 Common
   at +40: 0
 28 entries of 0 functions in 0 objects
   +0 First
   +8 Second
   +8 Shares
   +16 Third
   at +0: 1 First
   at +8: 2 Second
   at +16: 1 Third
   at +24: 0
   at +32: 24 Common
   at +40: 0
 0 entries of 0 functions in 0 objects, cut short
   at +0: 0
   at +8: 0
   at +16: 0
   at +24: 0
   at +32: 0
   at +40: 0)~~" },
    { "functions.list",
      R"~~(3/3 from 3 classes of 27
      Actor :  (//Script/Engine/Actor) Destroy flags 1024, 0 parameters, 0 bytes, buffer 0
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Idle flags 2048, 0 parameters, 0 bytes, buffer 0
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Hit flags 67109889, 2 parameters, 16 bytes, buffer 16
  the game's: 2/2 from 2 classes of 27
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Idle flags 2048, 0 parameters, 0 bytes, buffer 0
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Hit flags 67109889, 2 parameters, 16 bytes, buffer 16
  at most 4: 3/3 from 3 classes of 27
      Actor :  (//Script/Engine/Actor) Destroy flags 1024, 0 parameters, 0 bytes, buffer 0
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Idle flags 2048, 0 parameters, 0 bytes, buffer 0
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Hit flags 67109889, 2 parameters, 16 bytes, buffer 16
  at most 3: 3/3 from 2 classes of 27, more
      Actor :  (//Script/Engine/Actor) Destroy flags 1024, 0 parameters, 0 bytes, buffer 0
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Idle flags 2048, 0 parameters, 0 bytes, buffer 0
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Hit flags 67109889, 2 parameters, 16 bytes, buffer 16
  at most 2: 2/2 from 2 classes of 27, more
      Actor :  (//Script/Engine/Actor) Destroy flags 1024, 0 parameters, 0 bytes, buffer 0
      BP_Boss_C : Actor (//Game/Hero/BP_Boss_C) Idle flags 2048, 0 parameters, 0 bytes, buffer 0
  at most 1: 1/1 from 1 classes of 27, more
      Actor :  (//Script/Engine/Actor) Destroy flags 1024, 0 parameters, 0 bytes, buffer 0
  at most 0: 0/0 from 0 classes of 27, more
  gone: 0/0 from 0 classes of 27, cut short)~~" },
    { "functions.native",
      R"~~(
 7 functions, 0 without code: entry not found at 0, of a script none, of none 0
  touched: none 0 bytes
  touched: none 0 bytes
  touched: none 0 bytes
  touched: none 0 bytes
  no code: none 0 bytes
 7 functions, 1 without code: entry not found at 0, of a script none, of none 0
 7 functions, 2 without code: entry not found at 0, of a script none, of none 0
 8 functions, 0 without code: entry found at 232, of a script none, of none 0
  touched: disasm 0 bytes, 1 unmapped
      Count:IntProperty instance x1, 1 written @72 high at +4
      Target:ObjectProperty instance x1 @64 high
  touched: blueprint_no_script 0 bytes
  touched: disasm 0 bytes, 1 unmapped
      Count:IntProperty instance x1, 1 written @72 high at +4
      Target:ObjectProperty instance x1 @64 high
  touched: disasm 0 bytes
  no code: none 0 bytes
 8 functions, 1 without code: entry found at 232, of a script none, of none 0
 8 functions, 2 without code: entry not found at 0, of a script none, of none 0)~~" },
    { "functions.taking",
      R"~~(16 from 16/23 functions of 43
      /Shop/TakeStructProperty (TakeStructProperty) of Shop: param x1
      /Shop/TakeObjectProperty (TakeObjectProperty) of Shop: param x1
      /Shop/TakeClassProperty (TakeClassProperty) of Shop: param x1
      /Shop/TakeWeakObjectProperty (TakeWeakObjectProperty) of Shop: param x1
      /Shop/TakeSoftObjectProperty (TakeSoftObjectProperty) of Shop: param x1
      /Shop/TakeSoftClassProperty (TakeSoftClassProperty) of Shop: param x1
      /Shop/TakeInterfaceProperty (TakeInterfaceProperty) of Shop: param x1
      /Shop/TakeLazyObjectProperty (TakeLazyObjectProperty) of Shop: param x1
      /Shop/TakeAssetObjectProperty (TakeAssetObjectProperty) of Shop: param x1
      /Shop/TakeAssetClassProperty (TakeAssetClassProperty) of Shop: param x1
      /Shop/Give (Give) of Shop: return x2
      /Shop/Make (Make) of Shop: return x1
      /Nobodys (Nobodys) of nobody: param x1
      /Shop/Ring (Ring) of Shop: param x1
      /Shop/Torn (Torn) of Shop: param x1
      /Shop/Many (Many) of Shop: param x256
  another: 2 from 2/23 functions of 43
      /Shop/Make (Make) of Shop: param x1
      /Shop/OtherOne (OtherOne) of Shop: param x1)~~" },
    { "functions.taking.how-many",
      R"~~(the game's: 3 from 3/4 functions of 26
      //Game/Hero/Shop.Buy (Buy) of Shop: param x1
      //Game/Hero/Shop.Sell (Sell) of Shop: param x1
      /Nobodys (Nobodys) of nobody: param x1
  at most 4: 4 from 4/4 functions of 26, full at 4
      //Script/Engine/Lib.InEngine (InEngine) of Lib: param x1
      //Game/Hero/Shop.Buy (Buy) of Shop: param x1
      //Game/Hero/Shop.Sell (Sell) of Shop: param x1
      /Nobodys (Nobodys) of nobody: param x1
  at most 3: 3 from 3/3 functions of 26, full at 3
      //Script/Engine/Lib.InEngine (InEngine) of Lib: param x1
      //Game/Hero/Shop.Buy (Buy) of Shop: param x1
      //Game/Hero/Shop.Sell (Sell) of Shop: param x1
  at most 1: 1 from 1/1 functions of 26, full at 1
      //Script/Engine/Lib.InEngine (InEngine) of Lib: param x1
  at most 0: 4 from 4/4 functions of 26
      //Script/Engine/Lib.InEngine (InEngine) of Lib: param x1
      //Game/Hero/Shop.Buy (Buy) of Shop: param x1
      //Game/Hero/Shop.Sell (Sell) of Shop: param x1
      /Nobodys (Nobodys) of nobody: param x1
  at most -1: 4 from 4/4 functions of 26
      //Script/Engine/Lib.InEngine (InEngine) of Lib: param x1
      //Game/Hero/Shop.Buy (Buy) of Shop: param x1
      //Game/Hero/Shop.Sell (Sell) of Shop: param x1
      /Nobodys (Nobodys) of nobody: param x1
  of nothing: 0 from 0/0 functions of 0
  gone: 0 from 0/0 functions of 26, cut short)~~" },
    { "functions.xrefs",
      R"~~(4 from 5/8 functions of 30
      //Script/Engine/Lib.InEngine (InEngine) of Lib: instance x1
      //Game/Hero/BP_Boss_C.One (One) of BP_Boss_C: instance x1
      //Game/Hero/BP_Boss_C.Two (Two) of BP_Boss_C: instance x1
      /Nobodys (Nobodys) of nobody: instance x1
  the game's: 3 from 5/8 functions of 30
      //Game/Hero/BP_Boss_C.One (One) of BP_Boss_C: instance x1
      //Game/Hero/BP_Boss_C.Two (Two) of BP_Boss_C: instance x1
      /Nobodys (Nobodys) of nobody: instance x1
  at most 4: 4 from 4/4 functions of 30, full at 4
      //Script/Engine/Lib.InEngine (InEngine) of Lib: instance x1
      //Game/Hero/BP_Boss_C.One (One) of BP_Boss_C: instance x1
      //Game/Hero/BP_Boss_C.Two (Two) of BP_Boss_C: instance x1
      /Nobodys (Nobodys) of nobody: instance x1
  at most 3: 3 from 3/3 functions of 30, full at 3
      //Script/Engine/Lib.InEngine (InEngine) of Lib: instance x1
      //Game/Hero/BP_Boss_C.One (One) of BP_Boss_C: instance x1
      //Game/Hero/BP_Boss_C.Two (Two) of BP_Boss_C: instance x1
  at most 1: 1 from 1/1 functions of 30, full at 1
      //Script/Engine/Lib.InEngine (InEngine) of Lib: instance x1
  at most 0: 4 from 5/8 functions of 30
      //Script/Engine/Lib.InEngine (InEngine) of Lib: instance x1
      //Game/Hero/BP_Boss_C.One (One) of BP_Boss_C: instance x1
      //Game/Hero/BP_Boss_C.Two (Two) of BP_Boss_C: instance x1
      /Nobodys (Nobodys) of nobody: instance x1
  at most -1: 4 from 5/8 functions of 30
      //Script/Engine/Lib.InEngine (InEngine) of Lib: instance x1
      //Game/Hero/BP_Boss_C.One (One) of BP_Boss_C: instance x1
      //Game/Hero/BP_Boss_C.Two (Two) of BP_Boss_C: instance x1
      /Nobodys (Nobodys) of nobody: instance x1
  touched: bytecode_unreadable 12 bytes
  touched: none 0 bytes
  touched: none 0 bytes
  touched:  0 bytes
  of nothing: 0 from 0/0 functions of 0
  gone: 0 from 0/0 functions of 30, cut short)~~" },
    { "groups.byte",
      R"~~(
   0 in 5 objects of 3 classes
   1 in 5 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
      - BP_Sheet_C.Stats.Level:ByteProperty@60=05 of='Stats' at=<Sheet+3C> anchor=1 mask=0)~~" },
    { "groups.compared",
      R"~~(1 in 5 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Dex:FloatProperty@56=00004041 of='Stats' at=<Sheet+38> anchor=1 mask=0
   1 in 5 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Stats.Dex:FloatProperty@56=00004041 of='Stats' at=<Sheet+38> anchor=1 mask=0
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0 BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0)~~" },
    { "groups.containers",
      R"~~(6 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.ToPair[1].B:IntProperty@0=29000000 at=<#4+1C> anchor=3 num=2 mask=0
      - BP_Box_C.ToPair[1].A:IntProperty@0=2A000000 at=<#4+18> anchor=3 num=2 mask=0
    Box#20
      - BP_Box_C.Plain[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Plain[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3
    Box#20
      - BP_Box_C.Pairs[1].A:IntProperty@0=29000000 at=<#2+8> anchor=2 num=3 mask=0
      - BP_Box_C.Pairs[1].B:IntProperty@0=2A000000 at=<#2+C> anchor=2 num=3 mask=0
    Box#20
      - BP_Box_C.Bag[0]:IntProperty@0=29000000 at=<#3> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#3+18> anchor=3 num=3
    Box#20
      - BP_Box_C.OfPair.Key[1].A:IntProperty@0=29000000 at=<#5+14> anchor=3 num=2 mask=0
      - BP_Box_C.OfPair.Key[1].B:IntProperty@0=2A000000 at=<#5+18> anchor=3 num=2 mask=0
    Box#20
      - BP_Box_C.Rows[1].Cells[0]:IntProperty@0=29000000 at=<#7> anchor=4 num=2
      - BP_Box_C.Rows[1].Cells[1]:IntProperty@0=2A000000 at=<#7+4> anchor=4 num=2
  at most 1: 1, cut short
  at most 3: 3, cut short)~~" },
    { "groups.containers.not-deep",
      R"~~(0 in 5 objects of 3 classes)~~" },
    { "groups.crowd",
      R"~~(
  all: 3 in 7 objects of 5 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
    Sheet#21
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
    Sheet#22
      - Level.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - Level.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  of the game: 2 in 6 objects of 4 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
    Sheet#21
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  quiet: 2 in 6 objects of 4 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
    Sheet#21
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  newest first: 3 in 7 objects of 5 classes
    Sheet#22
      - Level.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - Level.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
    Sheet#21
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  the newest: 1 in 1 objects of 1 classes, cut short
    Sheet#22
      - Level.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - Level.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  one: 1 in 5 objects of 3 classes, cut short
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  one, deep: 1 in 5 objects of 3 classes, cut short
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  the usual time: 3 in 7 objects of 5 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
    Sheet#21
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
    Sheet#22
      - Level.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - Level.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  cancelled: 0 in 0 objects of 0 classes, cut short)~~" },
    { "groups.fields",
      R"~~(1 in 5 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
      - BP_Sheet_C.Stats.Dex:FloatProperty@56=00004041 of='Stats' at=<Sheet+38> anchor=1 mask=0)~~" },
    { "groups.fixed-array",
      R"~~(1 in 5 objects of 3 classes
    Shelf#20
      - BP_Shelf_C.Stats[3]:IntProperty@60=11000000 at=<Shelf+3C> anchor=1 mask=0
      - BP_Shelf_C.Kits[1].Count:IntProperty@80=64000000 of='Kit' at=<Shelf+50> anchor=1 mask=0)~~" },
    { "groups.fixed-array.element",
      R"~~(1 in 5 objects of 3 classes
    Squad#20
      - BP_Squad_C.Units[1].Life:IntProperty@0=64000000 at=<#1+4010> anchor=2 num=2 mask=0
      - BP_Squad_C.Units[1].Mana:IntProperty@0=32000000 at=<#1+4014> anchor=2 num=2 mask=0)~~" },
    { "groups.fixed-array.long",
      R"~~(1 in 5 objects of 3 classes
    Long#20
      - BP_Long_C.Long[1023]:IntProperty@4140=11000000 at=<Long+102C> anchor=1 mask=0
      - BP_Long_C.Last:IntProperty@20464=64000000 at=<Long+4FF0> anchor=1 mask=0
   1 in 5 objects of 3 classes
    Long#20
      - BP_Long_C.More[1]:IntProperty@4148=12000000 at=<Long+1034> anchor=1 mask=0
      - BP_Long_C.Last:IntProperty@20464=64000000 at=<Long+4FF0> anchor=1 mask=0
   past the limit: 0 in 5 objects of 3 classes)~~" },
    { "groups.ill-asked",
      R"~~(0 in 0 objects of 0 classes
   0 in 0 objects of 0 classes
   0 in 0 objects of 0 classes
   0 in 0 objects of 0 classes)~~" },
    { "groups.missing-one",
      R"~~(0 in 5 objects of 3 classes
   the same value twice: 0 in 5 objects of 3 classes)~~" },
    { "groups.more-than-kept",
      R"~~(
  1 in 5 objects of 3 classes, more than kept
    Many#20
      - BP_Many_C.N0:IntProperty@48=05000000 at=<Many+30> anchor=1 mask=0 BP_Many_C.N1:IntProperty@52=05000000 at=<Many+34> anchor=1 mask=0
      - BP_Many_C.N7:IntProperty@76=06000000 at=<Many+4C> anchor=1 mask=0
  1 in 5 objects of 3 classes
    Many#20
      - BP_Many_C.N0:IntProperty@48=05000000 at=<Many+30> anchor=1 mask=0 BP_Many_C.N1:IntProperty@52=05000000 at=<Many+34> anchor=1 mask=0 BP_Many_C.N2:IntProperty@56=05000000 at=<Many+38> anchor=1 mask=0 BP_Many_C.N3:IntProperty@60=05000000 at=<Many+3C> anchor=1 mask=0 BP_Many_C.N4:IntProperty@64=05000000 at=<Many+40> anchor=1 mask=0 BP_Many_C.N5:IntProperty@68=05000000 at=<Many+44> anchor=1 mask=0 BP_Many_C.N6:IntProperty@72=05000000 at=<Many+48> anchor=1 mask=0
      - BP_Many_C.N7:IntProperty@76=06000000 at=<Many+4C> anchor=1 mask=0
  1 in 5 objects of 3 classes
    Many#20
      - BP_Many_C.N0:IntProperty@48=05000000 at=<Many+30> anchor=1 mask=0 BP_Many_C.N1:IntProperty@52=05000000 at=<Many+34> anchor=1 mask=0 BP_Many_C.N2:IntProperty@56=05000000 at=<Many+38> anchor=1 mask=0 BP_Many_C.N3:IntProperty@60=05000000 at=<Many+3C> anchor=1 mask=0 BP_Many_C.N4:IntProperty@64=05000000 at=<Many+40> anchor=1 mask=0 BP_Many_C.N5:IntProperty@68=05000000 at=<Many+44> anchor=1 mask=0 BP_Many_C.N6:IntProperty@72=05000000 at=<Many+48> anchor=1 mask=0
      - BP_Many_C.N7:IntProperty@76=06000000 at=<Many+4C> anchor=1 mask=0)~~" },
    { "groups.native",
      R"~~(
  1 in 5 objects of 3 classes
    Half#20
      - BP_Half_C.Life:IntProperty@48=64000000 at=<Half+30> anchor=1 mask=0
      - BP_Half_C.<raw@0x40>:Int16Property@64=2900 of='nobody' at=<Half+40> anchor=1 native guess='Int16' BP_Half_C.<raw@0x40>:UInt16Property@64=2900 of='nobody' at=<Half+40> anchor=1 native guess='UInt16' BP_Half_C.<raw@0x40>:IntProperty@64=29000000 of='nobody' at=<Half+40> anchor=1 native guess='Int32' BP_Half_C.<raw@0x40>:UInt32Property@64=29000000 of='nobody' at=<Half+40> anchor=1 native guess='UInt32' BP_Half_C.<raw@0x40>:Int64Property@64=2900000000000000 of='nobody' at=<Half+40> anchor=1 native guess='Int64' BP_Half_C.<raw@0x40>:UInt64Property@64=2900000000000000 of='nobody' at=<Half+40> anchor=1 native guess='UInt64'
  0 in 5 objects of 3 classes
  1 in 5 objects of 3 classes
    Half#20
      - BP_Half_C.<raw@0x40>:Int16Property@64=2900 of='nobody' at=<Half+40> anchor=1 native guess='Int16' BP_Half_C.<raw@0x40>:UInt16Property@64=2900 of='nobody' at=<Half+40> anchor=1 native guess='UInt16' BP_Half_C.<raw@0x40>:IntProperty@64=29000000 of='nobody' at=<Half+40> anchor=1 native guess='Int32' BP_Half_C.<raw@0x40>:UInt32Property@64=29000000 of='nobody' at=<Half+40> anchor=1 native guess='UInt32' BP_Half_C.<raw@0x40>:Int64Property@64=2900000000000000 of='nobody' at=<Half+40> anchor=1 native guess='Int64' BP_Half_C.<raw@0x40>:UInt64Property@64=2900000000000000 of='nobody' at=<Half+40> anchor=1 native guess='UInt64'
      - BP_Half_C.<raw@0x48>:FloatProperty@72=00004841 of='nobody' at=<Half+48> anchor=1 native guess='Float'
  0 in 5 objects of 3 classes
  1 in 5 objects of 3 classes
    Half#20
      - BP_Half_C.<raw@0x40>:Int16Property@64=2900 of='nobody' at=<Half+40> anchor=1 native guess='Int16' BP_Half_C.<raw@0x40>:UInt16Property@64=2900 of='nobody' at=<Half+40> anchor=1 native guess='UInt16' BP_Half_C.<raw@0x40>:IntProperty@64=29000000 of='nobody' at=<Half+40> anchor=1 native guess='Int32' BP_Half_C.<raw@0x40>:UInt32Property@64=29000000 of='nobody' at=<Half+40> anchor=1 native guess='UInt32' BP_Half_C.<raw@0x40>:Int64Property@64=2900000000000000 of='nobody' at=<Half+40> anchor=1 native guess='Int64' BP_Half_C.<raw@0x40>:UInt64Property@64=2900000000000000 of='nobody' at=<Half+40> anchor=1 native guess='UInt64'
      - BP_Half_C.<raw@0x48>:FloatProperty@72=00004841 of='nobody' at=<Half+48> anchor=1 native guess='Float'
  0 in 5 objects of 3 classes
  1 in 5 objects of 3 classes
    Half#20
      - BP_Half_C.Life:IntProperty@48=64000000 at=<Half+30> anchor=1 mask=0 BP_Half_C.<raw@0x3C>:Int64Property@60=0000000029000000 of='nobody' at=<Half+3C> anchor=1 native guess='Int64' BP_Half_C.<raw@0x3C>:UInt64Property@60=0000000029000000 of='nobody' at=<Half+3C> anchor=1 native guess='UInt64' BP_Half_C.<raw@0x40>:Int16Property@64=2900 of='nobody' at=<Half+40> anchor=1 native guess='Int16' BP_Half_C.<raw@0x40>:UInt16Property@64=2900 of='nobody' at=<Half+40> anchor=1 native guess='UInt16' BP_Half_C.<raw@0x40>:IntProperty@64=29000000 of='nobody' at=<Half+40> anchor=1 native guess='Int32' BP_Half_C.<raw@0x40>:UInt32Property@64=29000000 of='nobody' at=<Half+40> anchor=1 native guess='UInt32' BP_Half_C.<raw@0x40>:Int64Property@64=2900000000000000 of='nobody' at=<Half+40> anchor=1 native guess='Int64' BP_Half_C.<raw@0x40>:UInt64Property@64=2900000000000000 of='nobody' at=<Half+40> anchor=1 native guess='UInt64' BP_Half_C.<raw@0x44>:Int64Property@68=0000000000004841 of='nobody' at=<Half+44> anchor=1 native guess='Int64' BP_Half_C.<raw@0x44>:UInt64Property@68=0000000000004841 of='nobody' at=<Half+44> anchor=1 native guess='UInt64' BP_Half_C.<raw@0x44>:DoubleProperty@68=0000000000004841 of='nobody' at=<Half+44> anchor=1 native guess='Double' BP_Half_C.<raw@0x48>:IntProperty@72=00004841 of='nobody' at=<Half+48> anchor=1 native guess='Int32' BP_Half_C.<raw@0x48>:UInt32Property@72=00004841 of='nobody' at=<Half+48> anchor=1 native guess='UInt32' BP_Half_C.<raw@0x48>:Int64Property@72=0000484100000000 of='nobody' at=<Half+48> anchor=1 native guess='Int64' BP_Half_C.<raw@0x48>:UInt64Property@72=0000484100000000 of='nobody' at=<Half+48> anchor=1 native guess='UInt64'
      - BP_Half_C.Life:IntProperty@48=64000000 at=<Half+30> anchor=1 mask=0
  0 in 5 objects of 3 classes)~~" },
    { "groups.native.into-the-next",
      R"~~(0 in 5 objects of 3 classes
   1 in 5 objects of 3 classes
    Edge#20
      - BP_Edge_C.<raw@0x30>:Int16Property@48=0B00 of='nobody' at=<Edge+30> anchor=1 native guess='Int16' BP_Edge_C.<raw@0x30>:UInt16Property@48=0B00 of='nobody' at=<Edge+30> anchor=1 native guess='UInt16' BP_Edge_C.<raw@0x30>:IntProperty@48=0B000000 of='nobody' at=<Edge+30> anchor=1 native guess='Int32' BP_Edge_C.<raw@0x30>:UInt32Property@48=0B000000 of='nobody' at=<Edge+30> anchor=1 native guess='UInt32'
      - BP_Edge_C.<raw@0x34>:Int16Property@52=0500 of='nobody' at=<Edge+34> anchor=1 native guess='Int16' BP_Edge_C.<raw@0x34>:UInt16Property@52=0500 of='nobody' at=<Edge+34> anchor=1 native guess='UInt16')~~" },
    { "groups.native.many",
      R"~~(1 with 64)~~" },
    { "groups.owned",
      R"~~(
  700 and 300: 1 in 11 objects of 9 classes
    Pawn#21
      - BP_Pawn_C.Health.Life:IntProperty@56=BC020000 of='HealthComponent' in <Health> HealthComponent at=<Health+38> anchor=1 mask=0
      - BP_Pawn_C.Owned[1].Mana:IntProperty@56=2C010000 of='BP_AbilitySystemComponent_C' in <Ability> BP_AbilitySystemComponent_C at=<Ability+38> anchor=1 mask=0
  300 and 55: 2 in 11 objects of 9 classes
    Pawn#21
      - BP_Pawn_C.Owned[1].Mana:IntProperty@56=2C010000 of='BP_AbilitySystemComponent_C' in <Ability> BP_AbilitySystemComponent_C at=<Ability+38> anchor=1 mask=0
      - BP_Pawn_C.Owned[1].Set.Power:IntProperty@56=37000000 of='LifeAttributeSet' in <Attributes> LifeAttributeSet at=<Attributes+38> anchor=1 mask=0
    Ability#23
      - BP_AbilitySystemComponent_C.Mana:IntProperty@56=2C010000 at=<Ability+38> anchor=1 mask=0
      - BP_AbilitySystemComponent_C.Set.Power:IntProperty@56=37000000 of='LifeAttributeSet' in <Attributes> LifeAttributeSet at=<Attributes+38> anchor=1 mask=0
  700 and 12: 0 in 11 objects of 9 classes
  700 and 9: 0 in 11 objects of 9 classes)~~" },
    { "groups.owned.many",
      R"~~(
  1 in 5 objects of 3 classes
    Swarm#20
      - BP_Swarm_C.Parts[1].N:IntProperty@48=01000000 of='Part' in <Part> Part at=<Part+30> anchor=1 mask=0
      - BP_Swarm_C.Parts[63].N:IntProperty@48=3F000000 of='Part' in <Part> Part at=<Part+30> anchor=1 mask=0
  0 in 5 objects of 3 classes)~~" },
    { "groups.owned.not-asked",
      R"~~(
  700 and 300: 0 in 11 objects of 9 classes
  300 and 55: 0 in 11 objects of 9 classes
  700 and 12: 0 in 11 objects of 9 classes
  700 and 9: 0 in 11 objects of 9 classes)~~" },
    { "groups.wide-enum",
      R"~~(2 in 5 objects of 3 classes
    Squad#20
      - BP_Squad_C.Kind:IntProperty@64=C05D0000 at=<Squad+40> anchor=1 mask=0
      - BP_Squad_C.Life:IntProperty@68=64000000 at=<Squad+44> anchor=1 mask=0
    Squad#20
      - BP_Squad_C.Units[1].Kind:IntProperty@0=C05D0000 at=<#1+8> anchor=2 num=2 mask=0
      - BP_Squad_C.Units[1].Life:IntProperty@0=64000000 at=<#1+C> anchor=2 num=2 mask=0
   its low byte: 0 in 5 objects of 3 classes)~~" },
    { "held.any",
      R"~~(found 9 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#1+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#2+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#2+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#2+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#3+8> mask=0
  one by one: found 9 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#1+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#2+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#2+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#2+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#3+8> mask=0)~~" },
    { "held.any.again",
      R"~~(
  without Kit
  then found 0 in 9 objects of 1 classes
  without Extra
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#9+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#10+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#10+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#10+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#11+8> mask=0
  without Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#17+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#18+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#18+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#18+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#19+8> mask=0
  without List[1].Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#25+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#26+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#26+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#27+8> mask=0
  without List[1].Extra
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#33+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#34+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#34+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#35+8> mask=0
  without List[1].Spot
  then found 9 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#41+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#42+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#42+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#42+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#43+8> mask=0
  without List[1].Row[1].Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#49+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#50+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#50+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#50+44> num=2 anchor=2 stride=56 intra=12)~~" },
    { "held.any.again.deep",
      R"~~(
  without Kit
  then found 0 in 9 objects of 1 classes
  without Extra
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#9+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#10+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#10+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#10+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#11+8> mask=0
  without Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#17+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#18+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#18+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#18+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#19+8> mask=0
  without List[1].Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#25+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#26+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#26+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#27+8> mask=0
  without List[1].Extra
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#33+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#34+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#34+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#35+8> mask=0
  without List[1].Spot
  then found 9 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#41+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#42+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#42+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#42+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#43+8> mask=0
  without List[1].Row[1].Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#49+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#50+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#50+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#50+44> num=2 anchor=2 stride=56 intra=12)~~" },
    { "held.any.deep",
      R"~~(found 9 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#1+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#2+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#2+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#2+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#3+8> mask=0
  one by one: found 9 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#1+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#2+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#2+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#2+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#3+8> mask=0)~~" },
    { "held.fixed-array",
      R"~~(
  found 2 in 5 objects of 1 classes
    Row#20 BP_Row_C.Slots[0].Count:IntProperty@48 = 4242 at=<Row+30> anchor=1 mask=0
    Row#20 BP_Row_C.Slots[2].Count:IntProperty@64 = 4243 at=<Row+40> anchor=1 mask=0
  found 2 in 5 objects of 1 classes
    Row#20 BP_Row_C.Slots[0].Count:IntProperty@48 = 4242 at=<Row+30> anchor=1 mask=0
    Row#20 BP_Row_C.Slots[2].Count:IntProperty@64 = 4243 at=<Row+40> anchor=1 mask=0
  together: 1 in 5 objects of 3 classes
    Row#20
      - BP_Row_C.Slots[0].Count:IntProperty@48=92100000 of='Pocket' at=<Row+30> anchor=1 mask=0
      - BP_Row_C.Slots[2].Count:IntProperty@64=93100000 of='Pocket' at=<Row+40> anchor=1 mask=0
  took 21 of 21
    #20 BP_Row_C Row in  /Row at=<Row>
        Slots[0].Count:IntProperty@48=92100000
        Slots[2].Count:IntProperty@64=93100000)~~" },
    { "held.flag",
      R"~~(found 1 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  one by one: found 1 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4)~~" },
    { "held.flag.again",
      R"~~(
  without Kit
  then found 0 in 1 objects of 1 classes
  without Extra
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without List[1].Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without List[1].Extra
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without List[1].Spot
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without List[1].Row[1].Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4)~~" },
    { "held.flag.again.deep",
      R"~~(
  without Kit
  then found 0 in 1 objects of 1 classes
  without Extra
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without List[1].Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without List[1].Extra
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without List[1].Spot
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  without List[1].Row[1].Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4)~~" },
    { "held.flag.deep",
      R"~~(found 1 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4
  one by one: found 1 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Ready:BoolProperty@60 = true at=<Packed+3C> anchor=1 mask=4)~~" },
    { "held.further",
      R"~~(
  without Out: found 6 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#2+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#1+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#4+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#5+8> mask=0
  then found 4 in 6 objects of 1 classes
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#4+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#5+8> mask=0
  a new one: found 4 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#4+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#5+8> mask=0
  without Out.In: found 6 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#9+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#13+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#14+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#8+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#11+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#12+8> mask=0
  then found 4 in 6 objects of 1 classes
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#13+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#14+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#11+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#12+8> mask=0
  a new one: found 4 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#13+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#14+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#11+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#12+8> mask=0
  without Places[1].Bag: found 6 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#16+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#20+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#21+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#15+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#18+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#19+8> mask=0
  then found 4 in 6 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#16+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#20+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#21+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#15+20> mask=0
  a new one: found 4 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#16+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#20+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#21+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#15+20> mask=0
  without Bag: found 6 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#23+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#27+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#28+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#22+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#25+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#26+8> mask=0
  then found 4 in 6 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#23+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#22+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#25+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#26+8> mask=0
  a new one: found 4 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#23+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#22+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#25+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#26+8> mask=0
  after the array moved: found 6 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#30+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#34+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#35+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#29+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#32+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#33+8> mask=0
  then found 6 in 6 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#30+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#34+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#35+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#29+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#32+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#33+8> mask=0
  a new one: found 6 in 5 objects of 1 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#30+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#34+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#35+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#29+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#32+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#33+8> mask=0)~~" },
    { "held.further.group",
      R"~~(
  without Out: 3 in 5 objects of 3 classes
    Rack#20
      - BP_Rack_C.Out.In.Numbers[0]:IntProperty@0=11000000 at=<#2> anchor=2 num=2
      - BP_Rack_C.Out.In.Numbers[1]:IntProperty@0=92100000 at=<#2+4> anchor=2 num=2
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#4> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#4+4> anchor=4 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#6> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#6+4> anchor=2 num=2
  then 2 in 2 objects of 3 classes
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#4> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#4+4> anchor=4 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#6> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#6+4> anchor=2 num=2
  without Out.In: 3 in 5 objects of 3 classes
    Rack#20
      - BP_Rack_C.Out.In.Numbers[0]:IntProperty@0=11000000 at=<#9> anchor=2 num=2
      - BP_Rack_C.Out.In.Numbers[1]:IntProperty@0=92100000 at=<#9+4> anchor=2 num=2
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#11> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#11+4> anchor=4 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#13> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#13+4> anchor=2 num=2
  then 2 in 2 objects of 3 classes
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#11> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#11+4> anchor=4 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#13> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#13+4> anchor=2 num=2
  without Places[1].Bag: 3 in 5 objects of 3 classes
    Rack#20
      - BP_Rack_C.Out.In.Numbers[0]:IntProperty@0=11000000 at=<#16> anchor=2 num=2
      - BP_Rack_C.Out.In.Numbers[1]:IntProperty@0=92100000 at=<#16+4> anchor=2 num=2
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#18> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#18+4> anchor=4 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#20> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#20+4> anchor=2 num=2
  then 2 in 2 objects of 3 classes
    Rack#20
      - BP_Rack_C.Out.In.Numbers[0]:IntProperty@0=11000000 at=<#16> anchor=2 num=2
      - BP_Rack_C.Out.In.Numbers[1]:IntProperty@0=92100000 at=<#16+4> anchor=2 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#20> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#20+4> anchor=2 num=2
  without Bag: 3 in 5 objects of 3 classes
    Rack#20
      - BP_Rack_C.Out.In.Numbers[0]:IntProperty@0=11000000 at=<#23> anchor=2 num=2
      - BP_Rack_C.Out.In.Numbers[1]:IntProperty@0=92100000 at=<#23+4> anchor=2 num=2
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#25> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#25+4> anchor=4 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#27> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#27+4> anchor=2 num=2
  then 2 in 2 objects of 3 classes
    Rack#20
      - BP_Rack_C.Out.In.Numbers[0]:IntProperty@0=11000000 at=<#23> anchor=2 num=2
      - BP_Rack_C.Out.In.Numbers[1]:IntProperty@0=92100000 at=<#23+4> anchor=2 num=2
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#25> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#25+4> anchor=4 num=2
  after the array moved: 3 in 5 objects of 3 classes
    Rack#20
      - BP_Rack_C.Out.In.Numbers[0]:IntProperty@0=11000000 at=<#30> anchor=2 num=2
      - BP_Rack_C.Out.In.Numbers[1]:IntProperty@0=92100000 at=<#30+4> anchor=2 num=2
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#32> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#32+4> anchor=4 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#34> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#34+4> anchor=2 num=2
  then 3 in 3 objects of 3 classes
    Rack#20
      - BP_Rack_C.Out.In.Numbers[0]:IntProperty@0=11000000 at=<#30> anchor=2 num=2
      - BP_Rack_C.Out.In.Numbers[1]:IntProperty@0=92100000 at=<#30+4> anchor=2 num=2
    Rack#20
      - BP_Rack_C.Places[1].Bag.Numbers[0]:IntProperty@0=11000000 at=<#32> anchor=4 num=2
      - BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0=92100000 at=<#32+4> anchor=4 num=2
    Rack#20
      - BP_Rack_C.Bag.Numbers[0]:IntProperty@0=11000000 at=<#34> anchor=2 num=2
      - BP_Rack_C.Bag.Numbers[1]:IntProperty@0=92100000 at=<#34+4> anchor=2 num=2)~~" },
    { "held.further.map",
      R"~~(found 2 in 5 objects of 1 classes
    Shop#20 BP_Shop_C.Shelves[1].Prices.ByNumber.Value[1]:IntProperty@0 = 4242 at=<#2+14>
    Shop#20 BP_Shop_C.Shelves[1].Prices.ByNumber.Key[1]:IntProperty@0 = 4242 at=<#2+10>
  then found 0 in 2 objects of 1 classes)~~" },
    { "held.further.native",
      R"~~(
  without Out: found 8 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#2+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#1+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#4+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#5+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#1+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#7+C> native guess='Int32'
  then found 5 in 8 objects of 3 classes
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#4+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#5+8> mask=0
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#7+C> native guess='Int32'
  a new one: found 5 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#4+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#5+8> mask=0
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#7+C> native guess='Int32'
  without Out.In: found 8 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#9+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#13+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#14+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#8+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#11+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#12+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#8+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#14+C> native guess='Int32'
  then found 5 in 8 objects of 3 classes
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#13+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#14+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#11+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#12+8> mask=0
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#14+C> native guess='Int32'
  a new one: found 5 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#13+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#14+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#11+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#12+8> mask=0
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#14+C> native guess='Int32'
  without Places[1].Bag: found 8 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#16+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#20+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#21+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#15+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#18+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#19+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#15+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#21+C> native guess='Int32'
  then found 6 in 8 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#16+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#20+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#21+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#15+20> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#15+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#21+C> native guess='Int32'
  a new one: found 6 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#16+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#20+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#21+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#15+20> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#15+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#21+C> native guess='Int32'
  without Bag: found 8 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#23+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#27+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#28+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#22+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#25+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#26+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#22+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#28+C> native guess='Int32'
  then found 5 in 8 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#23+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#22+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#25+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#26+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#22+24> native guess='Int32'
  a new one: found 5 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#23+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#22+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#25+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#26+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#22+24> native guess='Int32'
  after the array moved: found 8 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#30+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#34+4> num=2 anchor=2 )~~"
      R"~~(stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#35+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#29+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#32+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#33+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#29+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#35+C> native guess='Int32'
  then found 8 in 8 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#30+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#34+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#35+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#29+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#32+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#33+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#29+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#35+C> native guess='Int32'
  a new one: found 8 in 5 objects of 3 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#30+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#34+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#35+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#29+20> mask=0
    Rack#20 BP_Rack_C.Places[1].Bag.Numbers[1]:IntProperty@0 = 4242 at=<#32+4>
    Rack#20 BP_Rack_C.Places[1].Bag.Items[1].Count:IntProperty@0 = 4242 at=<#33+8> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#29+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#35+C> native guess='Int32')~~" },
    { "held.group",
      R"~~(1 in 5 objects of 3 classes
    Packed#20
      - BP_Packed_C.Life:IntProperty@48=64000000 at=<Packed+30> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
  without Kit: 0 in 0 objects of 3 classes
  without Extra: 1 in 1 objects of 3 classes
    Packed#20
      - BP_Packed_C.Life:IntProperty@48=64000000 at=<Packed+30> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
  without Pouch: 1 in 1 objects of 3 classes
    Packed#20
      - BP_Packed_C.Life:IntProperty@48=64000000 at=<Packed+30> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1
  without List[1].Pouch: 1 in 1 objects of 3 classes
    Packed#20
      - BP_Packed_C.Life:IntProperty@48=64000000 at=<Packed+30> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
  without List[1].Extra: 1 in 1 objects of 3 classes
    Packed#20
      - BP_Packed_C.Life:IntProperty@48=64000000 at=<Packed+30> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
  without List[1].Spot: 1 in 1 objects of 3 classes
    Packed#20
      - BP_Packed_C.Life:IntProperty@48=64000000 at=<Packed+30> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
  without List[1].Row[1].Pouch: 1 in 1 objects of 3 classes
    Packed#20
      - BP_Packed_C.Life:IntProperty@48=64000000 at=<Packed+30> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0)~~" },
    { "held.group.deep",
      R"~~(2 in 5 objects of 3 classes
    Packed#20
      - BP_Packed_C.Kit.Spot.X:FloatProperty@80=0000803F of='Vector' at=<Packed+50> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
    Packed#20
      - BP_Packed_C.Kit.List[1].Spot.X:FloatProperty@0=0000803F at=<#2+4C> anchor=2 num=2 mask=0
      - BP_Packed_C.Kit.List[1].Count:IntProperty@0=92100000 at=<#2+38> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@0=92100000 at=<#2+3C> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Extra:IntProperty@0=92100000 at=<#2+44> anchor=2 num=2
  without Kit: 0 in 0 objects of 3 classes
  without Extra: 2 in 2 objects of 3 classes
    Packed#20
      - BP_Packed_C.Kit.Spot.X:FloatProperty@80=0000803F of='Vector' at=<Packed+50> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
    Packed#20
      - BP_Packed_C.Kit.List[1].Spot.X:FloatProperty@0=0000803F at=<#10+4C> anchor=2 num=2 mask=0
      - BP_Packed_C.Kit.List[1].Count:IntProperty@0=92100000 at=<#10+38> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@0=92100000 at=<#10+3C> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Extra:IntProperty@0=92100000 at=<#10+44> anchor=2 num=2
  without Pouch: 2 in 2 objects of 3 classes
    Packed#20
      - BP_Packed_C.Kit.Spot.X:FloatProperty@80=0000803F of='Vector' at=<Packed+50> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1
    Packed#20
      - BP_Packed_C.Kit.List[1].Spot.X:FloatProperty@0=0000803F at=<#18+4C> anchor=2 num=2 mask=0
      - BP_Packed_C.Kit.List[1].Count:IntProperty@0=92100000 at=<#18+38> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@0=92100000 at=<#18+3C> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Extra:IntProperty@0=92100000 at=<#18+44> anchor=2 num=2
  without List[1].Pouch: 2 in 2 objects of 3 classes
    Packed#20
      - BP_Packed_C.Kit.Spot.X:FloatProperty@80=0000803F of='Vector' at=<Packed+50> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
    Packed#20
      - BP_Packed_C.Kit.List[1].Spot.X:FloatProperty@0=0000803F at=<#26+4C> anchor=2 num=2 mask=0
      - BP_Packed_C.Kit.List[1].Count:IntProperty@0=92100000 at=<#26+38> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Extra:IntProperty@0=92100000 at=<#26+44> anchor=2 num=2
  without List[1].Extra: 2 in 2 objects of 3 classes
    Packed#20
      - BP_Packed_C.Kit.Spot.X:FloatProperty@80=0000803F of='Vector' at=<Packed+50> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
    Packed#20
      - BP_Packed_C.Kit.List[1].Spot.X:FloatProperty@0=0000803F at=<#34+4C> anchor=2 num=2 mask=0
      - BP_Packed_C.Kit.List[1].Count:IntProperty@0=92100000 at=<#34+38> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@0=92100000 at=<#34+3C> anchor=2 num=2 mask=0
  without List[1].Spot: 1 in 1 objects of 3 classes
    Packed#20
      - BP_Packed_C.Kit.Spot.X:FloatProperty@80=0000803F of='Vector' at=<Packed+50> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
  without List[1].Row[1].Pouch: 2 in 2 objects of 3 classes
    Packed#20
      - BP_Packed_C.Kit.Spot.X:FloatProperty@80=0000803F of='Vector' at=<Packed+50> anchor=1 mask=0
      - BP_Packed_C.Kit.Count:IntProperty@56=92100000 of='Kit' at=<Packed+38> anchor=1 mask=0 BP_Packed_C.Kit.Pocket.Count:IntProperty@92=92100000 of='Pocket' at=<Packed+5C> anchor=1 mask=0 BP_Packed_C.Kit.Extra:IntProperty@96=92100000 of='Kit' at=<Packed+60> anchor=1 BP_Packed_C.Kit.Pouch.Count:IntProperty@104=92100000 of='Pocket' at=<Packed+68> anchor=1 mask=0
    Packed#20
      - BP_Packed_C.Kit.List[1].Spot.X:FloatProperty@0=0000803F at=<#50+4C> anchor=2 num=2 mask=0
      - BP_Packed_C.Kit.List[1].Count:IntProperty@0=92100000 at=<#50+38> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@0=92100000 at=<#50+3C> anchor=2 num=2 mask=0 BP_Packed_C.Kit.List[1].Extra:IntProperty@0=92100000 at=<#50+44> anchor=2 num=2)~~" },
    { "held.number",
      R"~~(found 9 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#1+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#2+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#2+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#2+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#3+8> mask=0
  one by one: found 9 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#1+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#2+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#2+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#2+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#3+8> mask=0)~~" },
    { "held.number.again",
      R"~~(
  without Kit
  then found 0 in 9 objects of 1 classes
  without Extra
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#9+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#10+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#10+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#10+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#11+8> mask=0
  without Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#17+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#18+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#18+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#18+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#19+8> mask=0
  without List[1].Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#25+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#26+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#26+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#27+8> mask=0
  without List[1].Extra
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#33+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#34+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#34+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#35+8> mask=0
  without List[1].Spot
  then found 9 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#41+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#42+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#42+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#42+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#43+8> mask=0
  without List[1].Row[1].Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#49+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#50+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#50+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#50+44> num=2 anchor=2 stride=56 intra=12)~~" },
    { "held.number.again.deep",
      R"~~(
  without Kit
  then found 0 in 9 objects of 1 classes
  without Extra
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#9+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#10+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#10+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#10+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#11+8> mask=0
  without Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#17+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#18+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#18+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#18+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#19+8> mask=0
  without List[1].Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#25+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#26+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#26+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#27+8> mask=0
  without List[1].Extra
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#33+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#34+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#34+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#35+8> mask=0
  without List[1].Spot
  then found 9 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#41+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#42+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#42+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#42+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#43+8> mask=0
  without List[1].Row[1].Pouch
  then found 8 in 9 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#49+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#50+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#50+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#50+44> num=2 anchor=2 stride=56 intra=12)~~" },
    { "held.number.deep",
      R"~~(found 9 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#1+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#2+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#2+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#2+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#3+8> mask=0
  one by one: found 9 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Count:IntProperty@56 = 4242 at=<Packed+38> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Pocket.Count:IntProperty@92 = 4242 at=<Packed+5C> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Extra:IntProperty@96 = 4242 at=<Packed+60> anchor=1 flag=4
    Packed#20 BP_Packed_C.Kit.Pouch.Count:IntProperty@104 = 4242 at=<Packed+68> anchor=1 mask=0
    Packed#20 BP_Packed_C.Kit.Numbers[1]:IntProperty@112 = 4242 at=<#1+4> num=2 anchor=2 stride=4
    Packed#20 BP_Packed_C.Kit.List[1].Count:IntProperty@128 = 4242 at=<#2+38> num=2 anchor=2 stride=56 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Pouch.Count:IntProperty@128 = 4242 at=<#2+3C> num=2 anchor=2 stride=56 intra=4 mask=0
    Packed#20 BP_Packed_C.Kit.List[1].Extra:IntProperty@128 = 4242 at=<#2+44> num=2 anchor=2 stride=56 intra=12
    Packed#20 BP_Packed_C.Kit.List[1].Row[1].Pouch.Count:IntProperty@0 = 4242 at=<#3+8> mask=0)~~" },
    { "held.of-one-name",
      R"~~(found 8 in 6 objects of 2 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#2+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#1+20> mask=0
    Rack#21 BP_Rack_C.Out.In.Numbers[1]:IntProperty@136 = 4242 at=<#9+4> num=2 anchor=2 stride=4
    Rack#21 BP_Rack_C.Bag.Numbers[1]:IntProperty@208 = 4242 at=<#13+4> num=2 anchor=2 stride=4
    Rack#21 BP_Rack_C.Bag.Items[1].Count:IntProperty@224 = 4242 at=<#14+8> num=2 anchor=2 stride=8 mask=0
    Rack#21 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#8+20> mask=0
  then found 4 in 8 objects of 2 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#2+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#1+20> mask=0)~~" },
    { "held.of-one-name.native",
      R"~~(found 12 in 6 objects of 4 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#2+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#1+20> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#1+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#7+C> native guess='Int32'
    Rack#21 BP_Rack_C.Out.In.Numbers[1]:IntProperty@136 = 4242 at=<#9+4> num=2 anchor=2 stride=4
    Rack#21 BP_Rack_C.Bag.Numbers[1]:IntProperty@208 = 4242 at=<#13+4> num=2 anchor=2 stride=4
    Rack#21 BP_Rack_C.Bag.Items[1].Count:IntProperty@224 = 4242 at=<#14+8> num=2 anchor=2 stride=8 mask=0
    Rack#21 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#8+20> mask=0
    Rack#21 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#8+24> native guess='Int32'
    Rack#21 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#14+C> native guess='Int32'
  then found 6 in 12 objects of 4 classes
    Rack#20 BP_Rack_C.Out.In.Numbers[1]:IntProperty@128 = 4242 at=<#2+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Numbers[1]:IntProperty@200 = 4242 at=<#6+4> num=2 anchor=2 stride=4
    Rack#20 BP_Rack_C.Bag.Items[1].Count:IntProperty@216 = 4242 at=<#7+8> num=2 anchor=2 stride=8 mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].Count:IntProperty@0 = 4242 at=<#1+20> mask=0
    Rack#20 BP_Rack_C.Out.In.ByNumber[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#1+24> native guess='Int32'
    Rack#20 BP_Rack_C.Bag.Items[1].<raw@0x4>:IntProperty@0 = 4242 of='nobody' at=<#7+C> native guess='Int32')~~" },
    { "held.snapshot",
      R"~~(took 21 of 21
    #20 BP_Packed_C Packed in  /Packed at=<Packed>
        Life:IntProperty@48=64000000
        Kit.Count:IntProperty@56=92100000
        Kit.Spot.X:FloatProperty@80=0000803F
        Kit.Spot.Y:FloatProperty@84=00000040
        Kit.Spot.Z:FloatProperty@88=00004040
        Kit.Pocket.Count:IntProperty@92=92100000
        Kit.Extra:IntProperty@96=92100000
        Kit.Pouch.Count:IntProperty@104=92100000
        Kit.List[0] Count=0: Count:IntProperty@0=00000000
        Kit.List[1] Count=4242: Count:IntProperty@0=92100000 Pouch.Count:IntProperty@0=92100000 Extra:IntProperty@0=92100000 Spot.X:FloatProperty@0=0000803F Spot.Y:FloatProperty@0=00000040 Spot.Z:FloatProperty@0=00004040
        Kit.List[1].Row[1]: Pouch.Count:IntProperty@0=92100000
  without what the kit may have: took 21 of 21
    #20 BP_Packed_C Packed in  /Packed at=<Packed>
        Life:IntProperty@48=64000000
        Kit.Count:IntProperty@56=92100000
        Kit.Spot.X:FloatProperty@80=0000803F
        Kit.Spot.Y:FloatProperty@84=00000040
        Kit.Spot.Z:FloatProperty@88=00004040
        Kit.Pocket.Count:IntProperty@92=92100000
        Kit.List[0] Count=0: Count:IntProperty@0=00000000
        Kit.List[1] Count=4242: Count:IntProperty@0=92100000
  without the kit: took 21 of 21
    #20 BP_Packed_C Packed in  /Packed at=<Packed>
        Life:IntProperty@48=64000000)~~" },
    { "held.text",
      R"~~(found 1 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  one by one: found 1 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0)~~" },
    { "held.text.again",
      R"~~(
  without Kit
  then found 0 in 1 objects of 1 classes
  without Extra
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without List[1].Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without List[1].Extra
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without List[1].Spot
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without List[1].Row[1].Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0)~~" },
    { "held.text.again.deep",
      R"~~(
  without Kit
  then found 0 in 1 objects of 1 classes
  without Extra
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without List[1].Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without List[1].Extra
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without List[1].Spot
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  without List[1].Row[1].Pouch
  then found 1 in 1 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0)~~" },
    { "held.text.deep",
      R"~~(found 1 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0
  one by one: found 1 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Title:StrProperty@64 = 4242 at=<Packed+40> anchor=1 mask=0)~~" },
    { "held.vector",
      R"~~(found 2 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#2+4C> num=2 anchor=2 stride=56 intra=20 width=12
  one by one: found 2 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#2+4C> num=2 anchor=2 stride=56 intra=20 width=12)~~" },
    { "held.vector.again",
      R"~~(
  without Kit
  then found 0 in 2 objects of 1 classes
  without Extra
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#10+4C> num=2 anchor=2 stride=56 intra=20 width=12
  without Pouch
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#18+4C> num=2 anchor=2 stride=56 intra=20 width=12
  without List[1].Pouch
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#26+4C> num=2 anchor=2 stride=56 intra=20 width=12
  without List[1].Extra
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#34+4C> num=2 anchor=2 stride=56 intra=20 width=12
  without List[1].Spot
  then found 1 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
  without List[1].Row[1].Pouch
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#50+4C> num=2 anchor=2 stride=56 intra=20 width=12)~~" },
    { "held.vector.again.deep",
      R"~~(
  without Kit
  then found 0 in 2 objects of 1 classes
  without Extra
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#10+4C> num=2 anchor=2 stride=56 intra=20 width=12
  without Pouch
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#18+4C> num=2 anchor=2 stride=56 intra=20 width=12
  without List[1].Pouch
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#26+4C> num=2 anchor=2 stride=56 intra=20 width=12
  without List[1].Extra
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#34+4C> num=2 anchor=2 stride=56 intra=20 width=12
  without List[1].Spot
  then found 1 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
  without List[1].Row[1].Pouch
  then found 2 in 2 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#50+4C> num=2 anchor=2 stride=56 intra=20 width=12)~~" },
    { "held.vector.deep",
      R"~~(found 2 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#2+4C> num=2 anchor=2 stride=56 intra=20 width=12
  one by one: found 2 in 5 objects of 1 classes
    Packed#20 BP_Packed_C.Kit.Spot:StructProperty@80 = 1, 2, 3 at=<Packed+50> anchor=1 mask=0 width=12
    Packed#20 BP_Packed_C.Kit.List[1].Spot:StructProperty@128 = 1, 2, 3 at=<#2+4C> num=2 anchor=2 stride=56 intra=20 width=12)~~" },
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
    { "items.between",
      R"~~(
  free: detected 100 of 200: every 24 at +0 right=240 flags
  junk: tentative 100 of 200: every 24 at +0 right=240 flags
  junk mostly: tentative 60 of 200: every 32 at +0 right=1 other flags serial=1004
  a class of junk: tentative 100 of 200: every 24 at +0 right=240 flags
  not to be read: tentative 100 of 200: every 24 at +0 right=240 flags
  a small number: tentative 100 of 200: every 24 at +0 right=240 flags)~~" },
    { "items.chunks",
      R"~~(detected 200 of 200: every 24 at +0 count=65538 right=240 flags
  found, serial 5, flags 6; past the end 0 0; before it 0 0
  no chunk: 0 0
  no table: 0 0)~~" },
    { "items.few",
      R"~~(
  3: detected 3 of 200: every 24 at +0 right=3 other flags serial=0
  2: detected 2 of 200: every 24 at +0 right=2 other flags serial=0
  1: tentative 1 of 200: every 20 at +0 right=1 other flags serial=0
  0: undetected 0 of 0: every 16 at +0 right=0 other flags serial=0)~~" },
    { "items.flat",
      R"~~(
  of two chunks, 16: detected 200 of 200: every 16 at +0 flat count=65537 right=240 flags
  by its header, 16: detected 200 of 200: every 16 at +0 flat count=4096 table=0 right=240 flags
  of two chunks, 24: detected 200 of 200: every 24 at +0 flat count=65537 right=240 flags
  by its header, 24: detected 200 of 200: every 24 at +0 flat count=4096 table=0 right=240 flags)~~" },
    { "items.fork",
      R"~~(
  whole: detected 200 of 200: every 32 at +16 count=4096 table=40 right=240
  eight: detected 8 of 200: every 32 at +16 count=4096 table=40 right=8
  half of them junk: tentative 50 of 200: every 16 at +0 count=4096 table=40 right=60 other flags serial=0
  nameless: detected 200 of 200: every 32 at +16 count=4096 table=40 right=240
  a stock item in it: detected 200 of 200: every 24 at +0 count=4096 table=40 right=240 flags)~~" },
    { "items.late",
      R"~~(
  16: detected 100 of 100: every 16 at +0 count=2000 right=240 flags
  24: detected 100 of 100: every 24 at +0 count=2000 right=240 flags
  32: detected 100 of 100: every 32 at +0 count=2000 right=240 flags)~~" },
    { "items.nameless",
      R"~~(
  240: detected 200 of 200: every 24 at +0 right=240 flags
  3: detected 3 of 200: every 24 at +0 right=3 other flags serial=0
  2: tentative 2 of 200: every 24 at +0 right=2 other flags serial=0)~~" },
    { "items.not-there",
      R"~~(
  no table: undetected 0 of 0: every 16 at +0 right=0 serial=0
  no chunk: undetected 0 of 0: every 16 at +0 right=0 serial=0
  not to be read: undetected 0 of 0: every 16 at +0 right=0 serial=0
  small numbers: undetected 0 of 0: every 16 at +0 right=0 other flags serial=0
  no array: 0 0 0 0)~~" },
    { "items.packed",
      R"~~(
  detected 200 of 200: every 24 at +0 packed right=240
  detected 200 of 200: every 16 at +0 packed right=240
  nameless: undetected 0 of 0: every 16 at +0 right=0 other flags serial=1002
  one: undetected 0 of 0: every 16 at +0 right=0 other flags serial=0
  free between: detected 100 of 200: every 24 at +0 packed right=240)~~" },
    { "items.packed.asked",
      R"~~(
  forced 0 of 0: every 24 at +0 right=0 other flags serial=0
  not told: forced 0 of 0: every 24 at +0 right=0 other flags serial=0
  told: forced 0 of 0: every 24 at +0 packed right=240
  another shift: forced 0 of 0: every 24 at +0 packed right=0
  another place of the serial number: read there)~~" },
    { "items.sizes",
      R"~~(
  16 at 0: detected 200 of 200: every 16 at +0 right=240 flags
  20 at 0: detected 200 of 200: every 20 at +0 right=240 flags
  24 at 0: detected 200 of 200: every 24 at +0 right=240 flags
  24 at 8: detected 200 of 200: every 24 at +8 right=240
  32 at 0: detected 200 of 200: every 32 at +0 right=240 flags
  32 at 8: detected 200 of 200: every 32 at +8 right=240
  40 at 0: detected 200 of 200: every 40 at +0 right=240 flags
  40 at 8: detected 200 of 200: every 40 at +8 right=240)~~" },
    { "items.wide-named-half",
      R"~~(
  detected 100 of 200: every 24 at +0 right=1 other flags serial=0
  tentative 100 of 200: every 24 at +0 right=1 other flags serial=0)~~" },
    { "layouts.counts",
      R"~~(
  stock 70000/2097152 in 2/32: yes
  few 4095/2097152 in 1/32: no
  few 4096/2097152 in 1/32: yes
  few 4097/2097152 in 1/32: yes
  many 4194303/16777216 in 8/32: yes
  many 4194304/16777216 in 9/32: yes
  many 4194305/16777216 in 9/32: no
  more than fit 2097168/2097152 in 33/32: no
  ceiling 70000/33554432 in 1/64: yes
  ceiling 70000/33554448 in 1/64: no
  chunks 70000/2097152 in 0/32: no
  chunks 70000/2097152 in 1/32: no
  chunks 70000/2097152 in 2/32: yes
  chunks 70000/2097152 in 3/32: no
  chunks 1179653/2097152 in 19/32: yes
  chunks 1245189/2097152 in 20/32: yes
  chunks 1310725/2097152 in 21/32: no
  most chunks 70000/327680 in 2/5: no
  most chunks 70000/393216 in 2/6: yes
  most chunks 16389/31436800 in 1/1535: no
  most chunks 16389/31457280 in 1/1536: no
  most chunks 16389/33521664 in 1/1023: yes
  most chunks 16389/33554432 in 1/1024: yes
  most chunks 16389/33587200 in 1/1025: no
  a chunk of 16389/262016 in 1/8: no
  a chunk of 16389/262144 in 1/8: yes
  a chunk of 16389/262208 in 1/8: no
  a chunk of 16389/262272 in 1/8: yes
  a chunk of 16389/4194304 in 1/8: yes
  a chunk of 16389/4194432 in 1/8: no
  most is odd 70000/2097160 in 2/32: no
  most is no whole number of chunks 70000/2097152 in 2/31: no
  a chunk exactly 65536/2097152 in 2/32: yes
  a chunk exactly 65536/2097152 in 1/32: yes
  a chunk less one 65535/2097152 in 1/32: yes)~~" },
    { "layouts.known",
      R"~~(
  Default: objects 0, most 16, count 20, most chunks 24, chunks 28
    no chunk yet: objects 0, most 16, count 20, most chunks 24, chunks 28
  Back4Blood: objects 16, most 0, count 4, most chunks 8, chunks 12
    no chunk yet: objects 16, most 0, count 4, most chunks 8, chunks 12
  Multiversus: objects 24, most 16, count 0, most chunks 20, chunks 32
    no chunk yet: objects 24, most 16, count 0, most chunks 20, chunks 32
  MindsEye: objects 24, most 0, count 20, most chunks 16, chunks 4
    no chunk yet: objects 24, most 0, count 20, most chunks 16, chunks 4
  UE5.8: objects 0, most 12, count 8, most chunks 20, chunks 16
    no chunk yet: objects 0, most 12, count 8, most chunks 20, chunks 16
  PBZ: objects 8, most 20, count 16, most chunks 0, chunks 4
    no chunk yet: objects 8, most 20, count 16, most chunks 0, chunks 4
  UE4-Extended: objects 16, most 24, count 28, most chunks 32, chunks 36
    no chunk yet: objects 16, most 24, count 28, most chunks 32, chunks 36
  UE5-Extended: objects 16, most 32, count 36, most chunks 40, chunks 44
    no chunk yet: objects 16, most 32, count 36, most chunks 40, chunks 44
  MindsEye-Extended: objects 40, most 16, count 36, most chunks 32, chunks 20, items of 32 from 16
    no chunk yet: objects 40, most 16, count 36, most chunks 32, chunks 20, items of 32 from 16
  UE5.7-Mistfall: objects 16, most 32, count 36, most chunks 4, chunks 8
    no chunk yet: objects 16, most 32, count 36, most chunks 4, chunks 8
  PBZ-Base: objects 24, most 36, count 32, most chunks 16, chunks 20
    no chunk yet: objects 24, most 36, count 32, most chunks 16, chunks 20
  Flat: objects 0, most 8, count 12, most chunks -, chunks -, flat
    no chunk yet: objects 0, most 8, count 12, most chunks -, chunks -, flat
  Flat-Base: objects 16, most 24, count 28, most chunks -, chunks -, flat
    no chunk yet: objects 16, most 24, count 28, most chunks -, chunks -, flat)~~" },
    { "layouts.loose",
      R"~~(
  first, 4095: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  first, 4096: objects 0, most 16, count 20, most chunks 24, chunks 28
  first, 70000: objects 0, most 16, count 20, most chunks 24, chunks 28
  first, as many as fit: objects 0, most 16, count 20, most chunks 24, chunks 28
  first, more than fit: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  first, past all sense: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  first, no table: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  second, 4095: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  second, 4096: objects 16, most 8, count 4, most chunks 12, chunks -
  second, 70000: objects 16, most 8, count 4, most chunks 12, chunks -
  second, all chunks: objects 16, most 8, count 4, most chunks 12, chunks -
  second, more chunks than fit: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  second, no chunks: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  second, no table: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  5.8, 4095: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  5.8, 4096: objects 0, most 12, count 8, most chunks 20, chunks 16
  5.8, 70000: objects 0, most 12, count 8, most chunks 20, chunks 16
  5.8, more chunks than fit: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  5.8, no whole chunks: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  5.8, a chunk of 32767: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  5.8, a chunk of 32768: objects 0, most 12, count 8, most chunks 20, chunks 16
  5.8, a chunk of 524288: objects 0, most 12, count 8, most chunks 20, chunks 16
  5.8, a chunk of 524289: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  5.8, table of nothing: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  UE4, 4095: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  UE4, 4096: objects 16, most 24, count 28, most chunks -, chunks -, flat
  UE4, 70000: objects 16, most 24, count 28, most chunks -, chunks -, flat
  UE4, more than fit: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  UE4, no table: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  UE5, 0: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  UE5, 1: objects 16, most 32, count 36, most chunks 40, chunks 44
  UE5, 70000: objects 16, most 32, count 36, most chunks 40, chunks 44
  UE5, as many as fit: objects 16, most 32, count 36, most chunks 40, chunks 44
  UE5, more than fit: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  UE5, room for 33554432: objects 16, most 32, count 36, most chunks 40, chunks 44
  UE5, room for 33554433: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  UE5, no table: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default
  nothing: objects 0, most 16, count 20, most chunks 24, chunks 28
      ! ObjectArray: Could not detect layout, using default)~~" },
    { "layouts.tables",
      R"~~(
  none: no
  a small number: no
  not to be read: no
  in the image: no
  first chunk a small number: no
  chunk 1 of 2 a small number: no
  chunk 1 of 5 a small number: no
  chunk 1 of 6 a small number: no
  chunk 4 of 2 a small number: yes
  chunk 4 of 5 a small number: no
  chunk 4 of 6 a small number: no
  chunk 5 of 2 a small number: yes
  chunk 5 of 5 a small number: yes
  chunk 5 of 6 a small number: yes
  second chunk not there: yes
  a table of one, said to have two: no
  a table of one: yes
  its first entry is the counts themselves: no
  a header of 16: no
  a header of 20: no
  a header of 24: no
  a header of 28: no)~~" },
    { "names.class-at",
      R"~~(
  '/Game/Maps.Coin': Coin#23
  '/Game/Maps.Coin_2': none
  'Coin': none
  '/Game/Other.Coin': none
  '': none)~~" },
    { "names.derived",
      R"~~(
  THING: 5 of 40/22/8, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag (5)
  coin: 5 of 40/22/8, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag (5)
  GoldCoin: 2 of 40/22/2: Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other (2)
  Bag: 1 of 40/22/1: Bag#34:Bag</Game/Maps (1)
  Package: 3 of 40/22/3: /Script/CoreUObject#0:Package /Game/Maps#20:Package /Game/Other#21:Package (3)
  Coi: 0 of 40/22/0: (0)
  : 0 of 0/0/0: (0)
  at most 5: 5 of 40/22/8, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag (5)
    not counted: 5 of 40/19/8, more, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag
  at most 4: 4 of 40/22/8, more, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other (5)
    not counted: 4 of 40/17/7, more, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other
  at most 2: 2 of 40/22/8, more, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps (5)
    not counted: 2 of 40/15/5, more, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps
  at most 0: 0 of 0/0/0: (0)
  at most -1: 0 of 0/0/0: (0)
  in the map: 2 of 40/22/3, 1 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps (2)
  one in the map: 1 of 40/22/3, more, 1 templates: Coin_2#30:Coin</Game/Maps (2)
    not counted: 1 of 40/14/2, more, 1 templates: Coin_2#30:Coin</Game/Maps
  under a default: 1 of 40/22/1: Part#27:Coin<Default__Coin (1)
  in no level: 0 of 0/0/0: (0)
  gone: 0 of 40/0/0, cut short:
  a ring: 0 of 40/22/0: (0)
  far below: 2 of 43/25/2: At62#40:Step62 At63#41:Step63 (2))~~" },
    { "names.instances",
      R"~~(
  part of the name: 9 of 40/22/20: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag #39:Coin</Game/Maps
  the whole name: 7 of 40/22/20: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin_2#35:Coin<Bag #39:Coin</Game/Maps
  newest: 9 of 40/22/20: #39:Coin</Game/Maps Coin_2#35:Coin<Bag Coin.Twin_1#33:GoldCoin</Game/Other Coin#32:GoldCoin</Game/Other Coin_0#31:Coin</Game/Maps Coin_2#30:Coin</Game/Maps Coin_GEN#28:Coin<Bag Part#27:Coin<Default__Coin Default__Coin#26:Coin</Game/Maps
  two: 2 of 40/12/12, more: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin
  two newest: 2 of 40/4/2, more: #39:Coin</Game/Maps Coin_2#35:Coin<Bag
  two, all counted: 2 of 40/22/20, more: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin
     of 2: Coin=7 GoldCoin=2
  six, all counted: 6 of 40/22/20, more: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other
     of 2: Coin=7 GoldCoin=2
  eight, all counted: 8 of 40/22/20, more: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag
     of 2: Coin=7 GoldCoin=2
  live: 6 of 40/22/20, 3 templates: Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag #39:Coin</Game/Maps
     of 2: Coin=4 GoldCoin=2
  one live: 1 of 40/14/14, more, 3 templates: Coin_2#30:Coin</Game/Maps
  named: 2 of 40/22/20: Coin_2#30:Coin</Game/Maps Coin_2#35:Coin<Bag
     of 1: Coin=2
  by name alone: 9 of 40/22/20: Coin#23:Class GoldCoin#24:Class Default__Coin#26:Coin</Game/Maps Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag
     of 3: Coin=5 Class=2 GoldCoin=2
  by name alone, exactly: 9 of 40/22/20: Coin#23:Class GoldCoin#24:Class Default__Coin#26:Coin</Game/Maps Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag
     of 3: Coin=5 Class=2 GoldCoin=2
  without gold: 7 of 40/22/20: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin_2#35:Coin<Bag #39:Coin</Game/Maps
     of 2: Coin=7 GoldCoin=2
  without gold, no count: 7 of 40/22/20: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin_2#35:Coin<Bag #39:Coin</Game/Maps
  without gold, two: 2 of 40/22/20, more: #39:Coin</Game/Maps Coin_2#35:Coin<Bag
     of 2: Coin=7 GoldCoin=2
  without goldcoin: 9 of 40/22/20: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag #39:Coin</Game/Maps
     of 2: Coin=7 GoldCoin=2
  everything: 3 of 40/22/20, more: /Script/CoreUObject#0:Package Hero#7:BP_Hero_C</Game/Map Dying#8:BP_Hero_C
     of 6: Coin=7 Class=4 BP_Hero_C=3 Package=3 GoldCoin=2 Bag=1
  nothing: 0 of 40/22/20:
  none: 0 of 40/0/0, more:
  gone: 0 of 40/0/0, cut short:)~~" },
    { "names.one",
      R"~~(
  'Coin': Coin#23 | path Coin#23 | either Coin#23
  'Coin_2': Coin_2#30 | path none | either Coin_2#30
  'Coin_0': Coin_0#31 | path none | either Coin_0#31
  'Coin_1': none | path none | either none
  'Coin_': none | path none | either none
  'Coi': none | path none | either none
  'coin': none | path none | either none
  'Part': Part#27 | path none | either Part#27
  'Coin.Twin': Coin.Twin_1#33 | path none | either Coin.Twin_1#33
  'Coin.Twin_1': Coin.Twin_1#33 | path none | either Coin.Twin_1#33
  'Nothing': none | path none | either none
  '': none | path none | either none
  '/Game/Maps.Coin_2': none | path Coin_2#30 | either Coin_2#30
  '/Game/Maps.Coin': none | path none | either none
  '/Game/Other.Coin': none | path Coin#32 | either Coin#32
  '/Game/Other.Coin_2': none | path none | either none
  '/Game/Maps.Bag.Coin_2': none | path Coin_2#35 | either Coin_2#35
  '/Game/Maps/Bag.Coin_2': none | path Coin_2#35 | either Coin_2#35
  '/Game/Maps.Bag:Coin_2': none | path Coin_2#35 | either Coin_2#35
  'Package /Game/Maps': none | path none | either none
  '/Game/Maps': /Game/Maps#20 | path none | either /Game/Maps#20
  'Coin /Game/Maps.Coin_2': none | path Coin_2#30 | either Coin_2#30
  '/Game/None.Coin_2': none | path none | either none
  '.': none | path none | either none
  '/': none | path none | either none
  gone: none cut none cut none cut; and nobody asks: none none)~~" },
    { "names.outer",
      R"~~(6 of 40/22/5: Default__Coin#26:Coin</Game/Maps Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Bag#34:Bag</Game/Maps Classless#38:</Game/Maps #39:Coin</Game/Maps
  other: 2 of 40/22/2: Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other
  at most 6: 6 of 40/22/5: Default__Coin#26:Coin</Game/Maps Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Bag#34:Bag</Game/Maps Classless#38:</Game/Maps #39:Coin</Game/Maps
  at most 2: 2 of 40/22/2, more: Default__Coin#26:Coin</Game/Maps Coin_2#30:Coin</Game/Maps
  at most 1: 1 of 40/22/1, more: Default__Coin#26:Coin</Game/Maps
  at most 0: 1 of 40/22/1, more: Default__Coin#26:Coin</Game/Maps
  at most -1: 1 of 40/22/1, more: Default__Coin#26:Coin</Game/Maps
  nobody: 0 of 0/0/0:
  gone: 0 of 40/0/0, cut short:)~~" },
    { "names.search",
      R"~~(
  'coin': 10 of 40/22/20: Coin#23:Class GoldCoin#24:Class Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag
    things only: 8 of 40/22/20: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin Coin_GEN#28:Coin<Bag Coin_2#30:Coin</Game/Maps Coin_0#31:Coin</Game/Maps Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other Coin_2#35:Coin<Bag
  'COIN_2': 2 of 40/22/20: Coin_2#30:Coin</Game/Maps Coin_2#35:Coin<Bag
    things only: 2 of 40/22/20: Coin_2#30:Coin</Game/Maps Coin_2#35:Coin<Bag
  'coin gold': 3 of 40/22/20: GoldCoin#24:Class Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other
    things only: 2 of 40/22/20: Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other
  'gold twin': 1 of 40/22/20: Coin.Twin_1#33:GoldCoin</Game/Other
    things only: 1 of 40/22/20: Coin.Twin_1#33:GoldCoin</Game/Other
  '  gold   coin ': 3 of 40/22/20: GoldCoin#24:Class Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other
    things only: 2 of 40/22/20: Coin#32:GoldCoin</Game/Other Coin.Twin_1#33:GoldCoin</Game/Other
  'class': 5 of 40/22/20: Thing#22:Class Coin#23:Class GoldCoin#24:Class Bag#25:Class Classless#38:</Game/Maps
    things only: 1 of 40/22/20: Classless#38:</Game/Maps
  'nothing': 0 of 40/22/20:
    things only: 0 of 40/22/20:
  'package game': 2 of 40/22/20: /Game/Maps#20:Package /Game/Other#21:Package
    things only: 0 of 40/22/20:
  at most 2: 2 of 40/12/12, more: Default__Coin#26:Coin</Game/Maps Part#27:Coin<Default__Coin
  at most 1: 1 of 40/11/11, more: Default__Coin#26:Coin</Game/Maps
  at most 0: 0 of 40/0/0, more:
  gone: 0 of 40/0/0, cut short:)~~" },
    { "native.align.1",
      R"~~(found 4 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x30>:IntProperty@48 = 16909060 of='nobody' at=<Bare+30> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x3A>:IntProperty@58 = 16909060 of='nobody' at=<Bare+3A> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x45>:IntProperty@69 = 16909060 of='nobody' at=<Bare+45> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x54>:IntProperty@84 = 16909060 of='nobody' at=<Bare+54> native guess='Int32')~~" },
    { "native.align.2",
      R"~~(found 3 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x30>:IntProperty@48 = 16909060 of='nobody' at=<Bare+30> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x3A>:IntProperty@58 = 16909060 of='nobody' at=<Bare+3A> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x54>:IntProperty@84 = 16909060 of='nobody' at=<Bare+54> native guess='Int32')~~" },
    { "native.align.3",
      R"~~(found 2 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x30>:IntProperty@48 = 16909060 of='nobody' at=<Bare+30> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x54>:IntProperty@84 = 16909060 of='nobody' at=<Bare+54> native guess='Int32')~~" },
    { "native.align.4",
      R"~~(found 2 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x30>:IntProperty@48 = 16909060 of='nobody' at=<Bare+30> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x54>:IntProperty@84 = 16909060 of='nobody' at=<Bare+54> native guess='Int32')~~" },
    { "native.align.8",
      R"~~(found 1 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x30>:IntProperty@48 = 16909060 of='nobody' at=<Bare+30> native guess='Int32')~~" },
    { "native.between",
      R"~~(found 3 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x38>:IntProperty@56 = 20 of='nobody' at=<Bare+38> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x40>:IntProperty@64 = 30 of='nobody' at=<Bare+40> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x48>:IntProperty@72 = 40 of='nobody' at=<Bare+48> native guess='Int32')~~" },
    { "native.between.any",
      R"~~(found 2 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x40>:FloatProperty@64 = 21 of='nobody' at=<Bare+40> native guess='Float'
    Bare#20 BP_Bare_C.<raw@0x48>:FloatProperty@72 = 31.5 of='nobody' at=<Bare+48> native guess='Float')~~" },
    { "native.in-array.alone",
      R"~~(found 3 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+1C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+2C> native guess='Int32')~~" },
    { "native.in-array.alone.any",
      R"~~(found 12 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+C> native guess='UInt32'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+1C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+1C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+1C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+1C> native guess='UInt32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+2C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+2C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+2C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+2C> native guess='UInt32')~~" },
    { "native.in-array.beside",
      R"~~(found 3 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+1C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+2C> native guess='Int32')~~" },
    { "native.in-array.beside.any",
      R"~~(found 12 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+C> native guess='UInt32'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+1C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+1C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+1C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[1].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+1C> native guess='UInt32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+2C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+2C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+2C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+2C> native guess='UInt32')~~" },
    { "native.in-array.many",
      R"~~(474)~~" },
    { "native.in-map.alone",
      R"~~(found 2 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+10> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+48> native guess='Int32')~~" },
    { "native.in-map.alone.any",
      R"~~(found 8 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+10> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+10> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+10> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+10> native guess='UInt32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+48> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+48> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+48> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+48> native guess='UInt32')~~" },
    { "native.in-map.beside",
      R"~~(found 2 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+10> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+48> native guess='Int32')~~" },
    { "native.in-map.beside.any",
      R"~~(found 8 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+10> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+10> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+10> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+10> native guess='UInt32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+48> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+48> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+48> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+48> native guess='UInt32')~~" },
    { "native.in-set.alone",
      R"~~(found 2 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+3C> native guess='Int32')~~" },
    { "native.in-set.alone.any",
      R"~~(found 8 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+C> native guess='UInt32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+3C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+3C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+3C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+3C> native guess='UInt32')~~" },
    { "native.in-set.beside",
      R"~~(found 2 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+3C> native guess='Int32')~~" },
    { "native.in-set.beside.any",
      R"~~(found 8 in 5 objects of 3 classes
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[0].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+C> native guess='UInt32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:Int16Property@0 = 4242 of='nobody' at=<#1+3C> native guess='Int16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt16Property@0 = 4242 of='nobody' at=<#1+3C> native guess='UInt16'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:IntProperty@0 = 4242 of='nobody' at=<#1+3C> native guess='Int32'
    Timed#20 BP_Timed_C.Timers[2].<raw@0xC>:UInt32Property@0 = 4242 of='nobody' at=<#1+3C> native guess='UInt32')~~" },
    { "native.into-the-next.array",
      R"~~(
 131077: found 0 in 5 objects of 3 classes
 5: found 0 in 5 objects of 3 classes
 131077: found 0 in 5 objects of 3 classes
 5: found 2 in 5 objects of 3 classes
    Edge#20 BP_Edge_C.List[0].<raw@0x4>:Int16Property@0 = 5 of='nobody' at=<#1+4> native guess='Int16'
    Edge#20 BP_Edge_C.List[0].<raw@0x4>:UInt16Property@0 = 5 of='nobody' at=<#1+4> native guess='UInt16')~~" },
    { "native.into-the-next.object",
      R"~~(
 131077: found 0 in 5 objects of 3 classes
 5: found 0 in 5 objects of 3 classes
 131077: found 0 in 5 objects of 3 classes
 5: found 2 in 5 objects of 3 classes
    Edge#20 BP_Edge_C.<raw@0x34>:Int16Property@52 = 5 of='nobody' at=<Edge+34> native guess='Int16'
    Edge#20 BP_Edge_C.<raw@0x34>:UInt16Property@52 = 5 of='nobody' at=<Edge+34> native guess='UInt16')~~" },
    { "native.many",
      R"~~(472)~~" },
    { "native.most",
      R"~~(found 3 in 5 objects of 3 classes, cut short
    /Script/CoreUObject#0 Package.<raw@0x28>:IntProperty@40 = 0 of='nobody' at=</Script/CoreUObject+28> native guess='Int32'
    /Script/CoreUObject#0 Package.<raw@0x2C>:IntProperty@44 = 0 of='nobody' at=</Script/CoreUObject+2C> native guess='Int32'
    /Script/CoreUObject#0 Package.<raw@0x30>:IntProperty@48 = 0 of='nobody' at=</Script/CoreUObject+30> native guess='Int32')~~" },
    { "native.never.bool",
      R"~~(found 0 in 5 objects of 0 classes)~~" },
    { "native.never.string",
      R"~~(found 0 in 5 objects of 0 classes)~~" },
    { "native.no-size",
      R"~~(found 2 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x30>:IntProperty@48 = 77 of='nobody' at=<Bare+30> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0x424>:IntProperty@1060 = 77 of='nobody' at=<Bare+424> native guess='Int32')~~" },
    { "native.torn",
      R"~~(found 0 in 5 objects of 3 classes)~~" },
    { "native.very-large",
      R"~~(found 2 in 5 objects of 3 classes
    Bare#20 BP_Bare_C.<raw@0x30>:IntProperty@48 = 77 of='nobody' at=<Bare+30> native guess='Int32'
    Bare#20 BP_Bare_C.<raw@0xFFFC>:IntProperty@65532 = 77 of='nobody' at=<Bare+FFFC> native guess='Int32')~~" },
    { "next.asked",
      R"~~(
  then 1 in 1 objects of 4 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=5A000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  then 0 in 0 objects of 4 classes)~~" },
    { "next.changed",
      R"~~(
  then 1 in 1 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=65000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=12000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  then 1 in 1 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=65000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=12000000 of='Stats' at=<Sheet+34> anchor=1 mask=0)~~" },
    { "next.changed-not",
      R"~~(
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "next.container.frees.array",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3)~~" },
    { "next.container.frees.set",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+18> anchor=3 num=3
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "next.container.goes.array",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "next.container.goes.set",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+18> anchor=3 num=3
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "next.container.moves.array",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#2+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#2+8> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#2+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#2+8> anchor=2 num=3)~~" },
    { "next.container.moves.set",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+18> anchor=3 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#2+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#2+18> anchor=3 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#2+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#2+18> anchor=3 num=3)~~" },
    { "next.container.shrinks.array",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "next.container.shrinks.set",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+18> anchor=3 num=3
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "next.container.stays.array",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+4> anchor=2 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+8> anchor=2 num=3)~~" },
    { "next.container.stays.set",
      R"~~(1 in 5 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+18> anchor=3 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+18> anchor=3 num=3
  then 1 in 1 objects of 3 classes
    Box#20
      - BP_Box_C.Bag[1]:IntProperty@0=29000000 at=<#1+C> anchor=3 num=3
      - BP_Box_C.Bag[2]:IntProperty@0=2A000000 at=<#1+18> anchor=3 num=3)~~" },
    { "next.decreased",
      R"~~(
  then 1 in 1 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=63000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=10000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  then 1 in 1 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=63000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=10000000 of='Stats' at=<Sheet+34> anchor=1 mask=0)~~" },
    { "next.fixed-array",
      R"~~(256, more than kept
  then 1 in 1 objects of 3 classes
    Long#20
      - BP_Long_C.Life:IntProperty@2096=46000000 at=<Long+830> anchor=1 mask=0 BP_Long_C.Mana:IntProperty@2100=1E000000 at=<Long+834> anchor=1 mask=0
      - BP_Long_C.Life:IntProperty@2096=46000000 at=<Long+830> anchor=1 mask=0 BP_Long_C.Mana:IntProperty@2100=1E000000 at=<Long+834> anchor=1 mask=0)~~" },
    { "next.gone",
      R"~~(1 in 5 objects of 3 classes
    Torn#20
      - BP_Torn_C.A:IntProperty@48=01000000 at=<torn+30> anchor=1 mask=0
      - BP_Torn_C.B:IntProperty@52=02000000 at=<torn+34> anchor=1 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.ill-kept",
      R"~~(
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "next.increased",
      R"~~(
  then 1 in 1 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=65000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=12000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  then 1 in 1 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=65000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=12000000 of='Stats' at=<Sheet+34> anchor=1 mask=0)~~" },
    { "next.increased-not",
      R"~~(
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "next.nought.gone",
      R"~~(1 in 5 objects of 3 classes
    Torn#20
      - BP_Torn_C.A:IntProperty@48=00000000 at=<torn+30> anchor=1 mask=0 BP_Torn_C.B:IntProperty@52=00000000 at=<torn+34> anchor=1 mask=0
      - BP_Torn_C.A:IntProperty@48=00000000 at=<torn+30> anchor=1 mask=0 BP_Torn_C.B:IntProperty@52=00000000 at=<torn+34> anchor=1 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.byte.array",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:ByteProperty@0=C8 at=<#1+2> anchor=2 num=3
      - BP_Vault_C.List[0]:ByteProperty@0=00 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:ByteProperty@0=00 at=<#1+1> anchor=2 num=3
  one each: 1 in 5 objects of 3 classes, more than kept
    Vault#20
      - BP_Vault_C.List[2]:ByteProperty@0=C8 at=<#1+2> anchor=2 num=3
      - BP_Vault_C.List[0]:ByteProperty@0=00 at=<#1> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:ByteProperty@0=C8 at=<#1+2> anchor=2 num=3
      - BP_Vault_C.List[0]:ByteProperty@0=00 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:ByteProperty@0=00 at=<#1+1> anchor=2 num=3
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.byte.array-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:ByteProperty@0=C8 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:ByteProperty@0=C8 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:ByteProperty@0=C8 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.byte.map-to-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:ByteProperty@0=C8 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:ByteProperty@0=C8 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:ByteProperty@0=C8 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.byte.set-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:ByteProperty@0=C8 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:ByteProperty@0=C8 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:ByteProperty@0=C8 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.double.array",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:DoubleProperty@0=0000000000404540 at=<#1+10> anchor=2 num=3
      - BP_Vault_C.List[0]:DoubleProperty@0=0000000000000000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:DoubleProperty@0=0000000000000000 at=<#1+8> anchor=2 num=3
  one each: 1 in 5 objects of 3 classes, more than kept
    Vault#20
      - BP_Vault_C.List[2]:DoubleProperty@0=0000000000404540 at=<#1+10> anchor=2 num=3
      - BP_Vault_C.List[0]:DoubleProperty@0=0000000000000000 at=<#1> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:DoubleProperty@0=0000000000404540 at=<#1+10> anchor=2 num=3
      - BP_Vault_C.List[0]:DoubleProperty@0=0000000000000000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:DoubleProperty@0=0000000000000000 at=<#1+8> anchor=2 num=3
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.double.array-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:DoubleProperty@0=0000000000404540 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:DoubleProperty@0=0000000000404540 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:DoubleProperty@0=0000000000404540 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.double.map-to-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:DoubleProperty@0=0000000000404540 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:DoubleProperty@0=0000000000404540 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:DoubleProperty@0=0000000000404540 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.double.set-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:DoubleProperty@0=0000000000404540 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:DoubleProperty@0=0000000000404540 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:DoubleProperty@0=0000000000404540 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.float.array",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:FloatProperty@0=00002A42 at=<#1+8> anchor=2 num=3
      - BP_Vault_C.List[0]:FloatProperty@0=00000000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:FloatProperty@0=00000000 at=<#1+4> anchor=2 num=3
  one each: 1 in 5 objects of 3 classes, more than kept
    Vault#20
      - BP_Vault_C.List[2]:FloatProperty@0=00002A42 at=<#1+8> anchor=2 num=3
      - BP_Vault_C.List[0]:FloatProperty@0=00000000 at=<#1> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:FloatProperty@0=00002A42 at=<#1+8> anchor=2 num=3
      - BP_Vault_C.List[0]:FloatProperty@0=00000000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:FloatProperty@0=00000000 at=<#1+4> anchor=2 num=3
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.float.array-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:FloatProperty@0=00002A42 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:FloatProperty@0=00002A42 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:FloatProperty@0=00002A42 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.float.map-to-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:FloatProperty@0=00002A42 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:FloatProperty@0=00002A42 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:FloatProperty@0=00002A42 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.float.set-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:FloatProperty@0=00002A42 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:FloatProperty@0=00002A42 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:FloatProperty@0=00002A42 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int16.array",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:Int16Property@0=6EEF at=<#1+4> anchor=2 num=3
      - BP_Vault_C.List[0]:Int16Property@0=0000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:Int16Property@0=0000 at=<#1+2> anchor=2 num=3
  one each: 1 in 5 objects of 3 classes, more than kept
    Vault#20
      - BP_Vault_C.List[2]:Int16Property@0=6EEF at=<#1+4> anchor=2 num=3
      - BP_Vault_C.List[0]:Int16Property@0=0000 at=<#1> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:Int16Property@0=6EEF at=<#1+4> anchor=2 num=3
      - BP_Vault_C.List[0]:Int16Property@0=0000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:Int16Property@0=0000 at=<#1+2> anchor=2 num=3
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int16.array-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int16Property@0=6EEF at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int16Property@0=6EEF at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int16Property@0=6EEF at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int16.map-to-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int16Property@0=6EEF at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int16Property@0=6EEF at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int16Property@0=6EEF at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int16.set-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int16Property@0=6EEF at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int16Property@0=6EEF at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int16Property@0=6EEF at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int64.array",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:Int64Property@0=0000000000010000 at=<#1+10> anchor=2 num=3
      - BP_Vault_C.List[0]:Int64Property@0=0000000000000000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:Int64Property@0=0000000000000000 at=<#1+8> anchor=2 num=3
  one each: 1 in 5 objects of 3 classes, more than kept
    Vault#20
      - BP_Vault_C.List[2]:Int64Property@0=0000000000010000 at=<#1+10> anchor=2 num=3
      - BP_Vault_C.List[0]:Int64Property@0=0000000000000000 at=<#1> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:Int64Property@0=0000000000010000 at=<#1+10> anchor=2 num=3
      - BP_Vault_C.List[0]:Int64Property@0=0000000000000000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:Int64Property@0=0000000000000000 at=<#1+8> anchor=2 num=3
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int64.array-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int64Property@0=0000000000010000 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int64Property@0=0000000000010000 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int64Property@0=0000000000010000 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int64.map-to-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int64Property@0=0000000000010000 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int64Property@0=0000000000010000 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int64Property@0=0000000000010000 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int64.set-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int64Property@0=0000000000010000 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int64Property@0=0000000000010000 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int64Property@0=0000000000010000 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int8.array",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:Int8Property@0=D6 at=<#1+2> anchor=2 num=3
      - BP_Vault_C.List[0]:Int8Property@0=00 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:Int8Property@0=00 at=<#1+1> anchor=2 num=3
  one each: 1 in 5 objects of 3 classes, more than kept
    Vault#20
      - BP_Vault_C.List[2]:Int8Property@0=D6 at=<#1+2> anchor=2 num=3
      - BP_Vault_C.List[0]:Int8Property@0=00 at=<#1> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:Int8Property@0=D6 at=<#1+2> anchor=2 num=3
      - BP_Vault_C.List[0]:Int8Property@0=00 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:Int8Property@0=00 at=<#1+1> anchor=2 num=3
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int8.array-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int8Property@0=D6 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int8Property@0=D6 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:Int8Property@0=D6 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int8.map-to-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int8Property@0=D6 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int8Property@0=D6 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:Int8Property@0=D6 at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.int8.set-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int8Property@0=D6 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int8Property@0=D6 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:Int8Property@0=D6 at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.native",
      R"~~(1 in 5 objects of 3 classes
    Bare#20
      - BP_Bare_C.<raw@0x30>:Int16Property@48=4D00 of='nobody' at=<Bare+30> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x30>:UInt16Property@48=4D00 of='nobody' at=<Bare+30> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x30>:IntProperty@48=4D000000 of='nobody' at=<Bare+30> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x30>:UInt32Property@48=4D000000 of='nobody' at=<Bare+30> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x38>:Int16Property@56=4D00 of='nobody' at=<Bare+38> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x38>:UInt16Property@56=4D00 of='nobody' at=<Bare+38> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x38>:IntProperty@56=4D000000 of='nobody' at=<Bare+38> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x38>:UInt32Property@56=4D000000 of='nobody' at=<Bare+38> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x40>:Int16Property@64=4D00 of='nobody' at=<Bare+40> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x40>:UInt16Property@64=4D00 of='nobody' at=<Bare+40> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x40>:IntProperty@64=4D000000 of='nobody' at=<Bare+40> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x40>:UInt32Property@64=4D000000 of='nobody' at=<Bare+40> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x48>:Int16Property@72=4D00 of='nobody' at=<Bare+48> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x48>:UInt16Property@72=4D00 of='nobody' at=<Bare+48> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x48>:IntProperty@72=4D000000 of='nobody' at=<Bare+48> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x48>:UInt32Property@72=4D000000 of='nobody' at=<Bare+48> anchor=1 native guess='UInt32'
      - BP_Bare_C.<raw@0x34>:Int16Property@52=6300 of='nobody' at=<Bare+34> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x34>:UInt16Property@52=6300 of='nobody' at=<Bare+34> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x34>:IntProperty@52=63000000 of='nobody' at=<Bare+34> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x34>:UInt32Property@52=63000000 of='nobody' at=<Bare+34> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x3C>:Int16Property@60=6300 of='nobody' at=<Bare+3C> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x3C>:UInt16Property@60=6300 of='nobody' at=<Bare+3C> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x3C>:IntProperty@60=63000000 of='nobody' at=<Bare+3C> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x3C>:UInt32Property@60=63000000 of='nobody' at=<Bare+3C> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x44>:Int16Property@68=6300 of='nobody' at=<Bare+44> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x44>:UInt16Property@68=6300 of='nobody' at=<Bare+44> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x44>:IntProperty@68=63000000 of='nobody' at=<Bare+44> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x44>:UInt32Property@68=63000000 of='nobody' at=<Bare+44> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x4C>:Int16Property@76=6300 of='nobody' at=<Bare+4C> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x4C>:UInt16Property@76=6300 of='nobody' at=<Bare+4C> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x4C>:IntProperty@76=63000000 of='nobody' at=<Bare+4C> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x4C>:UInt32Property@76=63000000 of='nobody' at=<Bare+4C> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x4C>:Int64Property@76=6300000000000000 of='nobody' at=<Bare+4C> anchor=1 native guess='Int64' BP_Bare_C.<raw@0x4C>:UInt64Property@76=6300000000000000 of='nobody' at=<Bare+4C> anchor=1 native guess='UInt64'
  two each: 1 in 5 objects of 3 classes, more than kept
    Bare#20
      - BP_Bare_C.<raw@0x30>:Int16Property@48=4D00 of='nobody' at=<Bare+30> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x30>:UInt16Property@48=4D00 of='nobody' at=<Bare+30> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x30>:IntProperty@48=4D000000 of='nobody' at=<Bare+30> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x30>:UInt32Property@48=4D000000 of='nobody' at=<Bare+30> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x38>:Int16Property@56=4D00 of='nobody' at=<Bare+38> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x38>:UInt16Property@56=4D00 of='nobody' at=<Bare+38> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x38>:IntProperty@56=4D000000 of='nobody' at=<Bare+38> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x38>:UInt32Property@56=4D000000 of='nobody' at=<Bare+38> anchor=1 native guess='UInt32'
      - BP_Bare_C.<raw@0x34>:Int16Property@52=6300 of='nobody' at=<Bare+34> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x34>:UInt16Property@52=6300 of='nobody' at=<Bare+34> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x34>:IntProperty@52=63000000 of='nobody' at=<Bare+34> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x34>:UInt32Property@52=63000000 of='nobody' at=<Bare+34> anchor=1 native guess='UInt32' BP_Bare_C.<raw@0x3C>:Int16Property@60=6300 of='nobody' at=<Bare+3C> anchor=1 native guess='Int16' BP_Bare_C.<raw@0x3C>:UInt16Property@60=6300 of='nobody' at=<Bare+3C> anchor=1 native guess='UInt16' BP_Bare_C.<raw@0x3C>:IntProperty@60=63000000 of='nobody' at=<Bare+3C> anchor=1 native guess='Int32' BP_Bare_C.<raw@0x3C>:UInt32Property@60=63000000 of='nobody' at=<Bare+3C> anchor=1 native guess='UInt32')~~" },
    { "next.pair.uint32.array",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:UInt32Property@0=00286BEE at=<#1+8> anchor=2 num=3
      - BP_Vault_C.List[0]:UInt32Property@0=00000000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:UInt32Property@0=00000000 at=<#1+4> anchor=2 num=3
  one each: 1 in 5 objects of 3 classes, more than kept
    Vault#20
      - BP_Vault_C.List[2]:UInt32Property@0=00286BEE at=<#1+8> anchor=2 num=3
      - BP_Vault_C.List[0]:UInt32Property@0=00000000 at=<#1> anchor=2 num=3
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.List[2]:UInt32Property@0=00286BEE at=<#1+8> anchor=2 num=3
      - BP_Vault_C.List[0]:UInt32Property@0=00000000 at=<#1> anchor=2 num=3 BP_Vault_C.List[1]:UInt32Property@0=00000000 at=<#1+4> anchor=2 num=3
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.uint32.array-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:UInt32Property@0=00286BEE at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:UInt32Property@0=00286BEE at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:UInt32Property@0=00286BEE at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.uint32.map-to-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:UInt32Property@0=00286BEE at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:UInt32Property@0=00286BEE at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Stock[2].Inner:UInt32Property@0=00286BEE at=<#1+50> anchor=3 num=3 mask=0
      - BP_Vault_C.Stock[2].Other:DoubleProperty@0=0000000000000000 at=<#1+48> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.pair.uint32.set-of-struct",
      R"~~(1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:UInt32Property@0=00286BEE at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  one each: 1 in 5 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:UInt32Property@0=00286BEE at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 1 in 1 objects of 3 classes
    Vault#20
      - BP_Vault_C.Parts[2].Inner:UInt32Property@0=00286BEE at=<#1+38> anchor=3 num=3 mask=0
      - BP_Vault_C.Parts[2].Other:DoubleProperty@0=0000000000000000 at=<#1+30> anchor=3 num=3 mask=0
  then 0 in 0 objects of 3 classes)~~" },
    { "next.unchanged",
      R"~~(
  then 1 in 1 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0
  then 1 in 1 objects of 3 classes
    Sheet#20
      - BP_Sheet_C.Life:IntProperty@48=64000000 at=<Sheet+30> anchor=1 mask=0
      - BP_Sheet_C.Stats.Str:IntProperty@52=11000000 of='Stats' at=<Sheet+34> anchor=1 mask=0)~~" },
    { "next.unchanged-not",
      R"~~(
  then 0 in 0 objects of 3 classes
  then 0 in 0 objects of 3 classes)~~" },
    { "paths.cancelled",
      R"~~(cancelled, none, cut short, 0 steps, 1 seen)~~" },
    { "paths.chain",
      R"~~(ok, 3 steps, 4 seen
    <A>.o1@56:ObjectProperty -> <B> 'B' BP_B_C
    <B>.o0@48:ObjectProperty -> <C> 'C' BP_C_C
    <C>.o0@48:ObjectProperty -> <D> 'D' BP_D_C
   itself: ok, 0 steps, 1 seen
   two steps: not_reachable, none, 0 steps, 3 seen
   three: ok, 3 steps, 4 seen
    <A>.o1@56:ObjectProperty -> <B> 'B' BP_B_C
    <B>.o0@48:ObjectProperty -> <C> 'C' BP_C_C
    <C>.o0@48:ObjectProperty -> <D> 'D' BP_D_C
   by default: ok, 3 steps, 4 seen
    <A>.o1@56:ObjectProperty -> <B> 'B' BP_B_C
    <B>.o0@48:ObjectProperty -> <C> 'C' BP_C_C
    <C>.o0@48:ObjectProperty -> <D> 'D' BP_D_C
   many: ok, 3 steps, 4 seen
    <A>.o1@56:ObjectProperty -> <B> 'B' BP_B_C
    <B>.o0@48:ObjectProperty -> <C> 'C' BP_C_C
    <C>.o0@48:ObjectProperty -> <D> 'D' BP_D_C
   nobody points there: not_reachable, none, 0 steps, 4 seen
   nobody: invalid, none, 0 steps, 0 seen
   to nobody: invalid, none, 0 steps, 0 seen)~~" },
    { "paths.deep.gone.map-of-structs",
      R"~~(ok, 1 steps, 2 seen
    <Holder>.PackMap.Value[2]@48:MapProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 72 +32
   none: not_reachable, none, 0 steps, 1 seen
   gone: not_reachable, none, 0 steps, 1 seen)~~" },
    { "paths.deep.gone.set-of-structs",
      R"~~(ok, 1 steps, 2 seen
    <Holder>.PackSet[2]@48:SetProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 40
   none: not_reachable, none, 0 steps, 1 seen
   gone: not_reachable, none, 0 steps, 1 seen)~~" },
    { "paths.deep.gone.structs",
      R"~~(ok, 1 steps, 2 seen
    <Holder>.Packs[2]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32
   none: not_reachable, none, 0 steps, 1 seen
   gone: not_reachable, none, 0 steps, 1 seen)~~" },
    { "paths.deep.in-two-optionals",
      R"~~(ok, 1 steps, 2 seen
    <Row>.Places[1]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32
   inner gone: not_reachable, none, 0 steps, 1 seen
   outer gone: not_reachable, none, 0 steps, 1 seen
   by handle: ok, 1 steps, 3 seen, raw not_reachable
    <Row>.Places[1]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32 +8 by handle
   inner gone: not_reachable, none, 0 steps, 1 seen
   outer gone: not_reachable, none, 0 steps, 1 seen)~~" },
    { "paths.deep.of.256",
      R"~~(ok, 1 steps, 2 seen
    <Long>.Pairs[255]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16 +8)~~" },
    { "paths.deep.of.257",
      R"~~(not_reachable, none, 0 steps, 1 seen)~~" },
    { "paths.every",
      R"~~(
  object: ok, 1 steps, 2 seen
    <Holder>.Object@48:ObjectProperty -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.Object@48:ObjectProperty -> <Hero> 'Hero' BP_Hero_C
  class: ok, 1 steps, 2 seen
    <Holder>.Kind@48:ClassProperty -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.Kind@48:ClassProperty -> <Hero> 'Hero' BP_Hero_C
  interface: ok, 1 steps, 2 seen
    <Holder>.Face@48:InterfaceProperty -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.Face@48:InterfaceProperty -> <Hero> 'Hero' BP_Hero_C
  weak: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Weak@48:WeakObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Weak@48:WeakObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
  soft: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Soft@48:SoftObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Soft@48:SoftObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
  soft-class: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftKind@48:SoftClassProperty -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftKind@48:SoftClassProperty -> <Hero> 'Hero' BP_Hero_C by handle
  lazy: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Lazy@48:LazyObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Lazy@48:LazyObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
  delegate: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Call@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Call@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
  delegate-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallChecked@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallChecked@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
  delegate-odd: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallOdd@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallOdd@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
  multicast: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  multicast-old: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  multicast-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  multicast-odd: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  objects: ok, 1 steps, 2 seen
    <Holder>.Objects[2]@48:ArrayProperty<ObjectProperty> -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.Objects[2]@48:ArrayProperty<ObjectProperty> -> <Hero> 'Hero' BP_Hero_C
  classes: ok, 1 steps, 2 seen
    <Holder>.Kinds[2]@48:ArrayProperty<ClassProperty> -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.Kinds[2]@48:ArrayProperty<ClassProperty> -> <Hero> 'Hero' BP_Hero_C
  interfaces: ok, 1 steps, 2 seen
    <Holder>.Faces[2]@48:ArrayProperty<InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16
   deep: ok, 1 steps, 2 seen
    <Holder>.Faces[2]@48:ArrayProperty<InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16
  weaks: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Weaks[2]@48:ArrayProperty<WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Weaks[2]@48:ArrayProperty<WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  softs: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Softs[2]@48:ArrayProperty<SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Softs[2]@48:ArrayProperty<SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  lazies: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Lazies[2]@48:ArrayProperty<LazyObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Lazies[2]@48:ArrayProperty<LazyObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  delegates: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Bindings[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Bindings[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  delegates-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.BindingsChecked[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.BindingsChecked[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  delegates-odd: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.BindingsOdd[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.BindingsOdd[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  set: ok, 1 steps, 2 seen
    <Holder>.Bag[2]@48:SetProperty<ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16
   deep: ok, 1 steps, 2 seen
    <Holder>.Bag[2]@48:SetProperty<ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16
  map-key: ok, 1 steps, 2 seen
    <Holder>.ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
   deep: ok, 1 steps, 2 seen
    <Holder>.ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
  map-value: ok, 1 steps, 2 seen
    <Holder>.ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 +8
   deep: ok, 1 steps, 2 seen
    <Holder>.ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 +8
  map-both: ok, 1 steps, 2 seen
    <Holder>.Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
   deep: ok, 1 steps, 2 seen
    <Holder>.Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
  set-of-weaks: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.WeakBag[2]@48:SetProperty<WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.WeakBag[2]@48:SetProperty<WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16 by handle
  set-of-softs: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftBag[2]@48:SetProperty<SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 48 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftBag[2]@48:SetProperty<SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 48 by handle
  set-of-lazies: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.LazyBag[2]@48:SetProperty<LazyObjectProperty> -> <Hero> 'Hero' BP_Hero_C pi)~~"
      R"~~(tch 32 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.LazyBag[2]@48:SetProperty<LazyObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32 by handle
  set-of-interfaces: ok, 1 steps, 2 seen
    <Holder>.FaceBag[2]@48:SetProperty<InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
   deep: ok, 1 steps, 2 seen
    <Holder>.FaceBag[2]@48:SetProperty<InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
  set-of-delegates: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallBag[2]@48:SetProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallBag[2]@48:SetProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 by handle
  set-of-delegates-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallBagChecked[2]@48:SetProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallBagChecked[2]@48:SetProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32 by handle
  map-weak-key: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty> -> <Hero> 'Hero' BP_Hero_C pitch 20 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty> -> <Hero> 'Hero' BP_Hero_C pitch 20 by handle
  map-weak-value: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 +8 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 +8 by handle
  map-soft-value: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 56 +8 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 56 +8 by handle
  map-soft-class-key: ok, 1 steps, 4 seen, raw replaced, 1 handles left out
    <Holder>.BySoftKind.Value[2]@48:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 56 +40
   deep: ok, 1 steps, 4 seen, raw replaced, 1 handles left out
    <Holder>.BySoftKind.Value[2]@48:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 56 +40
  map-interface-value: ok, 1 steps, 2 seen
    <Holder>.FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32 +8
   deep: ok, 1 steps, 2 seen
    <Holder>.FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32 +8
  map-delegate-value: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 28 +4 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 28 +4 by handle
  map-delegate-value-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 40 +8 by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 40 +8 by handle
  struct: ok, 1 steps, 2 seen
    <Holder>.Outer.Pack.Item@56:ObjectProperty -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.Outer.Pack.Item@56:ObjectProperty -> <Hero> 'Hero' BP_Hero_C
  structs: not_reachable, none, 0 steps, 1 seen
   deep: ok, 1 steps, 2 seen
    <Holder>.Packs[2]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32
  set-of-structs: not_reachable, none, 0 steps, 1 seen
   deep: ok, 1 steps, 2 seen
    <Holder>.PackSet[2]@48:SetProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 40
  map-of-structs: not_reachable, none, 0 steps, 1 seen
   deep: ok, 1 steps, 2 seen
    <Holder>.PackMap.Value[2]@48:MapProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 72 +32
  maybe-object: ok, 1 steps, 2 seen
    <Holder>.MaybeObject@48:OptionalProperty -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.MaybeObject@48:OptionalProperty -> <Hero> 'Hero' BP_Hero_C
  maybe-weak: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.MaybeWeak@48:OptionalProperty -> <Hero> 'Hero' BP_Hero_C by handle
   deep: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.MaybeWeak@48:OptionalProperty -> <Hero> 'Hero' BP_Hero_C by handle
  maybe-weak-unset: not_reachable, none, 0 steps, 1 seen
   deep: not_reachable, none, 0 steps, 1 seen
  maybe-interface: ok, 1 steps, 2 seen
    <Holder>.MaybeFace@48:OptionalProperty -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.MaybeFace@48:OptionalProperty -> <Hero> 'Hero' BP_Hero_C
  maybe-interface-unset: not_reachable, none, 0 steps, 1 seen
   deep: not_reachable, none, 0 steps, 1 seen
  maybe-struct: ok, 1 steps, 2 seen
    <Holder>.MaybePack.Item@48:ObjectProperty -> <Hero> 'Hero' BP_Hero_C
   deep: ok, 1 steps, 2 seen
    <Holder>.MaybePack.Item@48:ObjectProperty -> <Hero> 'Hero' BP_Hero_C
  maybe-struct-unset: not_reachable, none, 0 steps, 1 seen
   deep: not_reachable, none, 0 steps, 1 seen)~~" },
    { "paths.every [before 4.25] [U]",
      R"~~(
  object: ok, 1 steps, 2 seen
    <Holder>.Object@48:ObjectProperty -> <Hero> 'Hero' BP_Hero_C
  class: ok, 1 steps, 2 seen
    <Holder>.Kind@48:ClassProperty -> <Hero> 'Hero' BP_Hero_C
  interface: ok, 1 steps, 2 seen
    <Holder>.Face@48:InterfaceProperty -> <Hero> 'Hero' BP_Hero_C
  weak: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Weak@48:WeakObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
  soft: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Soft@48:SoftObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
  soft-class: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftKind@48:SoftClassProperty -> <Hero> 'Hero' BP_Hero_C by handle
  lazy: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Lazy@48:LazyObjectProperty -> <Hero> 'Hero' BP_Hero_C by handle
  delegate: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Call@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
  delegate-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallChecked@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
  delegate-odd: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallOdd@48:DelegateProperty -> <Hero> 'Hero' BP_Hero_C by handle
  multicast: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  multicast-old: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  multicast-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  multicast-odd: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  objects: ok, 1 steps, 2 seen
    <Holder>.Objects[2]@48:ArrayProperty<ObjectProperty> -> <Hero> 'Hero' BP_Hero_C
  classes: ok, 1 steps, 2 seen
    <Holder>.Kinds[2]@48:ArrayProperty<ClassProperty> -> <Hero> 'Hero' BP_Hero_C
  interfaces: ok, 1 steps, 2 seen
    <Holder>.Faces[2]@48:ArrayProperty<InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16
  weaks: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Weaks[2]@48:ArrayProperty<WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  softs: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Softs[2]@48:ArrayProperty<SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  lazies: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Lazies[2]@48:ArrayProperty<LazyObjectProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  delegates: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.Bindings[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  delegates-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.BindingsChecked[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  delegates-odd: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.BindingsOdd[2]@48:ArrayProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C by handle
  set: ok, 1 steps, 2 seen
    <Holder>.Bag[2]@48:SetProperty<ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16
  map-key: ok, 1 steps, 2 seen
    <Holder>.ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
  map-value: ok, 1 steps, 2 seen
    <Holder>.ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 +8
  map-both: ok, 1 steps, 2 seen
    <Holder>.Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
  set-of-weaks: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.WeakBag[2]@48:SetProperty<WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 16 by handle
  set-of-softs: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftBag[2]@48:SetProperty<SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 48 by handle
  set-of-lazies: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.LazyBag[2]@48:SetProperty<LazyObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 36 by handle
  set-of-interfaces: ok, 1 steps, 2 seen
    <Holder>.FaceBag[2]@48:SetProperty<InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24
  set-of-delegates: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallBag[2]@48:SetProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 by handle
  set-of-delegates-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallBagChecked[2]@48:SetProperty<DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32 by handle
  map-weak-key: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty> -> <Hero> 'Hero' BP_Hero_C pitch 20 by handle
  map-weak-value: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 24 +8 by handle
  map-soft-value: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 56 +8 by handle
  map-soft-class-key: ok, 1 steps, 4 seen, raw replaced, 1 handles left out
    <Holder>.BySoftKind.Value[2]@48:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> 'Hero' BP_Hero_C pitch 56 +40
  map-interface-value: ok, 1 steps, 2 seen
    <Holder>.FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32 +8
  map-delegate-value: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 28 +4 by handle
  map-delegate-value-checked: ok, 1 steps, 3 seen, raw not_reachable
    <Holder>.CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> 'Hero' BP_Hero_C pitch 40 +8 by handle
  struct: ok, 1 steps, 2 seen
    <Holder>.Outer.Pack.Item@56:ObjectProperty -> <Hero> 'Hero' BP_Hero_C
  structs: ok, 1 steps, 2 seen
    <Holder>.Packs[2]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32
  set-of-structs: ok, 1 steps, 2 seen
    <Holder>.PackSet[2]@48:SetProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 40
  map-of-structs: ok, 1 steps, 2 seen
    <Holder>.PackMap.Value[2]@48:MapProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 72 +32)~~" },
    { "paths.fixed-array",
      R"~~(ok, 1 steps, 2 seen
    <Shelf>.Kits[1].Owner@88:ObjectProperty -> <Hero> 'Hero' BP_Hero_Cok, 1 steps, 2 seen
    <Shelf>.Slots[1]@120:ObjectProperty -> <Hero> 'Hero' BP_Hero_Cok, 1 steps, 2 seen
    <Shelf>.Boxes[1][2]@200:ArrayProperty<ObjectProperty> -> <Hero> 'Hero' BP_Hero_C)~~" },
    { "paths.handle",
      R"~~(ok, 1 steps, 3 seen, raw not_reachable
    <A>.w0@48:WeakObjectProperty -> <C> 'C' BP_C_C by handle
   and by pointers: ok, 2 steps, 6 seen, raw replaced, 1 handles left out
    <A>.o1@56:ObjectProperty -> <B> 'B' BP_B_C
    <B>.o0@48:ObjectProperty -> <C> 'C' BP_C_C)~~" },
    { "paths.level",
      R"~~(ok_via_level, 2 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C
   its part, with no pointer to it: ok_via_level, 2 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C
   its part: ok_via_level, 3 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C
    <Actor>.o0@48:ObjectProperty -> <Part> 'Part' BP_Part_C
   from the actor's own: not_reachable, none, 0 steps, 2 seen
   the level: not_reachable, none, 0 steps, 1 seen
   nobody's: not_reachable, none, 0 steps, 1 seen
   of another world: not_reachable, none, 0 steps, 1 seen
   of none: ok_via_level, 2 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C)~~" },
    { "paths.level.climb",
      R"~~(
  6 in: ok_via_level, 2 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C
  7 in: ok_via_level, 2 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C
  8 in: not_reachable, none, 0 steps, 1 seen)~~" },
    { "paths.level.deep",
      R"~~(ok_via_level, 2 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Holder> 'Holder' BP_Holder_C
   deep: ok_via_level, 3 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Holder> 'Holder' BP_Holder_C
    <Holder>.Packs[2]@48:ArrayProperty<StructProperty> -> <Hero> 'Hero' BP_Hero_C pitch 32)~~" },
    { "paths.level.handle",
      R"~~(ok_via_level, 3 steps, 1 seen, raw not_reachable
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C
    <Actor>.w0@48:WeakObjectProperty -> <Part> 'Part' BP_Part_C by handle
   and by pointers: ok_via_level, 4 steps, 1 seen, raw replaced, 1 handles left out
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C
    <Actor>.o1@56:ObjectProperty -> <Between> 'Between' BP_Between_C
    <Between>.o0@48:ObjectProperty -> <Part> 'Part' BP_Part_C)~~" },
    { "paths.level.no-owner",
      R"~~(ok_via_level, 2 steps, 1 seen
    <Map>.Levels@-1:WorldLevel -> <PersistentLevel> 'PersistentLevel' Level
    <PersistentLevel>.Actors@-1:LevelActor -> <Actor> 'Actor' BP_Actor_C)~~" },
    { "picks.camera",
      R"~~(
 only the camera's:
  'PlayerController'
    invoke: DebugCameraOwned Cam#20 of MyCamera
    exact first: DebugCameraOwned Cam#20 of MyCamera
    state: Cam#20, not a debug camera's: none
    ! FindLiveOrDefaultOf 'PlayerController' -> objects of a subclass exist, but none live and no default object of its own
    ! FindLiveInstanceOf 'PlayerController' -> <Cam> (Cam): only objects of or owned by a DebugCameraController were live
    ! ResolveUserInstance 'PlayerController' -> <Cam> (Cam): only objects of or owned by a DebugCameraController were live
  'DebugCameraController'
    invoke: Live Cam#20 of MyCamera
    exact first: Live Cam#20 of MyCamera
    state: Cam#20, not a debug camera's: Cam#20
  'MyCamera'
    invoke: Live Cam#20 of MyCamera
    exact first: Live Cam#20 of MyCamera
    state: Cam#20, not a debug camera's: Cam#20
  'HUD'
    invoke: DebugCameraOwned CamHud#21 of HUD
    exact first: DebugCameraOwned CamHud#21 of HUD
    state: CamHud#21, not a debug camera's: none
    ! FindLiveOrDefaultOf 'HUD' -> objects of a subclass exist, but none live and no default object of its own
    ! FindLiveInstanceOf 'HUD' -> <CamHud> (CamHud): only objects of or owned by a DebugCameraController were live
    ! ResolveUserInstance 'HUD' -> <CamHud> (CamHud): only objects of or owned by a DebugCameraController were live
  'CheatManager'
    invoke: DebugCameraOwned CamCheat#22 of CheatManager
    exact first: DebugCameraOwned CamCheat#22 of CheatManager
    state: CamCheat#22, not a debug camera's: none
    ! FindLiveOrDefaultOf 'CheatManager' -> objects of a subclass exist, but none live and no default object of its own
    ! FindLiveInstanceOf 'CheatManager' -> <CamCheat> (CamCheat): only objects of or owned by a DebugCameraController were live
    ! ResolveUserInstance 'CheatManager' -> <CamCheat> (CamCheat): only objects of or owned by a DebugCameraController were live
  'OddHUD'
    invoke: Live Odd#25 of OddHUD
    exact first: Live Odd#25 of OddHUD
    state: Odd#25, not a debug camera's: Odd#25
  'Actor'
    invoke: DebugCameraOwned Cam#20 of MyCamera
    exact first: DebugCameraOwned Cam#20 of MyCamera
    state: Cam#20, not a debug camera's: none
    ! FindLiveOrDefaultOf 'Actor' -> objects of a subclass exist, but none live and no default object of its own
    ! FindLiveInstanceOf 'Actor' -> <Cam> (Cam): only objects of or owned by a DebugCameraController were live
    ! ResolveUserInstance 'Actor' -> <Cam> (Cam): only objects of or owned by a DebugCameraController were live
 and the player's:
  'PlayerController'
    invoke: Live Player#26 of PlayerController
    exact first: Live Player#26 of PlayerController
    state: Cam#20, not a debug camera's: Player#26
  'DebugCameraController'
    invoke: Live Cam#20 of MyCamera
    exact first: Live Cam#20 of MyCamera
    state: Cam#20, not a debug camera's: Cam#20
  'MyCamera'
    invoke: Live Cam#20 of MyCamera
    exact first: Live Cam#20 of MyCamera
    state: Cam#20, not a debug camera's: Cam#20
  'HUD'
    invoke: Live PlayerHud#27 of HUD
    exact first: Live PlayerHud#27 of HUD
    state: CamHud#21, not a debug camera's: PlayerHud#27
  'CheatManager'
    invoke: Live PlayerCheat#28 of CheatManager
    exact first: Live PlayerCheat#28 of CheatManager
    state: CamCheat#22, not a debug camera's: PlayerCheat#28
  'OddHUD'
    invoke: Live Odd#25 of OddHUD
    exact first: Live Odd#25 of OddHUD
    state: Odd#25, not a debug camera's: Odd#25
  'Actor'
    invoke: Live Player#26 of PlayerController
    exact first: Live Player#26 of PlayerController
    state: Cam#20, not a debug camera's: Player#26
 far up: 15 outers DebugCameraOwned Deep#29 of Deep; 16 outers DebugCameraOwned Deep#29 of Deep; 17 outers Live Deep#29 of Deep; 15 owners DebugCameraOwned Deep#29 of Deep; 16 owners DebugCameraOwned Deep#29 of Deep; 17 owners Live Deep#29 of Deep;
 its own owner: Live Loop#29 of Loop
 nobody's: Live Loop#29 of Loop
 of something without a class: Live Loop#29 of Loop)~~" },
    { "picks.less",
      R"~~(
 the coins are dying:
  'Coin'
    invoke: Live Coin#32 of GoldCoin
    exact first: Live Coin#32 of GoldCoin
    state: Coin#32, not a debug camera's: Coin#32
  'Thing'
    invoke: Live Coin#32 of GoldCoin
    exact first: Live Coin#32 of GoldCoin
    state: Coin#32, not a debug camera's: Coin#32
  'Coi'
    invoke: PartialLive Coin#32 of GoldCoin
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'Coi' -> not found (scanned=40)
    ! FindLiveOrDefaultOf 'Coi' -> not found (scanned=40)
    ! FindLiveInstanceOf 'Coi' -> not found (scanned=40)
    ! ResolveUserInstance 'Coi' -> no class of that name has objects; matched as part of a class name: <Coin> (Coin, class GoldCoin) (passed over 3 destroyed)
 the gold ones too:
  'Coin'
    invoke: ClassDefault Default__Coin#26 of Coin
    exact first: ClassDefault Default__Coin#26 of Coin
    state: Default__Coin#26, not a debug camera's: Default__Coin#26
    ! FindLiveOrDefaultOf 'Coin' -> only its CDO: <Default__Coin> (passed over 5 destroyed)
    ! FindLiveOrDefaultOf 'Coin' -> only its CDO: <Default__Coin> (passed over 5 destroyed)
    ! FindLiveInstanceOf 'Coin' -> only its CDO: <Default__Coin> (passed over 5 destroyed)
    ! ResolveUserInstance 'Coin' -> only its CDO: <Default__Coin> (passed over 5 destroyed)
  'Thing'
    invoke: None none
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'Thing' -> objects of a subclass exist, but none live and no default object of its own (passed over 5 destroyed)
    ! FindLiveOrDefaultOf 'Thing' -> objects of a subclass exist, but none live and no default object of its own (passed over 5 destroyed)
    ! FindLiveInstanceOf 'Thing' -> objects of a subclass exist, but none live and no default object of its own (passed over 5 destroyed)
    ! ResolveUserInstance 'Thing' -> objects of a subclass exist, but none live and no default object of its own (passed over 5 destroyed)
  'Coi'
    invoke: PartialDefault Default__Coin#26 of Coin
    exact first: None none
    state: none, not a debug camera's: none
    ! ResolveUserInstance 'Coi' -> no class of that name has objects; matched as part of a class name: <Default__Coin> (Default__Coin, class Coin) (passed over 5 destroyed)
 none is left:
  'Coin'
    invoke: ClassDefault Default__Coin#26 of Coin
    exact first: ClassDefault Default__Coin#26 of Coin
    state: Default__Coin#26, not a debug camera's: Default__Coin#26
  'Thing'
    invoke: None none
    exact first: None none
    state: none, not a debug camera's: none
  'Coi'
    invoke: PartialDefault Default__Coin#26 of Coin
    exact first: None none
    state: none, not a debug camera's: none
 nor a default object:
  'Coin'
    invoke: None none
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'Coin' -> objects of a subclass exist, but none live and no default object of its own
    ! FindLiveOrDefaultOf 'Coin' -> objects of a subclass exist, but none live and no default object of its own
    ! FindLiveInstanceOf 'Coin' -> objects of a subclass exist, but none live and no default object of its own
    ! ResolveUserInstance 'Coin' -> objects of a subclass exist, but none live and no default object of its own
  'Thing'
    invoke: None none
    exact first: None none
    state: none, not a debug camera's: none
  'Coi'
    invoke: PartialDefault Part#27 of Coin
    exact first: None none
    state: none, not a debug camera's: none
    ! ResolveUserInstance 'Coi' -> no class of that name has objects; matched as part of a class name: <Part> (Part, class Coin)
 nor its parts:
  'Coin'
    invoke: None none
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'Coin' -> not found (scanned=40)
    ! FindLiveOrDefaultOf 'Coin' -> not found (scanned=40)
    ! FindLiveInstanceOf 'Coin' -> not found (scanned=40)
    ! ResolveUserInstance 'Coin' -> not found (scanned=40)
  'Thing'
    invoke: None none
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'Thing' -> not found (scanned=40)
    ! FindLiveOrDefaultOf 'Thing' -> not found (scanned=40)
    ! FindLiveInstanceOf 'Thing' -> not found (scanned=40)
    ! ResolveUserInstance 'Thing' -> not found (scanned=40)
  'Coi'
    invoke: None none
    exact first: None none
    state: none, not a debug camera's: none
    ! ResolveUserInstance 'Coi' -> not found (scanned=40))~~" },
    { "picks.player",
      R"~~(
  none: None none
  a camera with no player: None none
  one with no player: NoPlayer Idle#21
  another's: OtherPlayer Remote#23
  a dying one of mine: OtherPlayer Remote#23
  mine: LocalPlayer Mine#26
  the camera is mine: LocalPlayer Cam#20
  gone: Cancelled none)~~" },
    { "picks.template",
      R"~~(
  default: class_default of <Default__Coin>
  part: template of <Default__Coin>
  blueprint: template of <Bag>
  coin: no
  nothing: no
  default by name: class_default of <Default__Coin>
  part of it: template of <Default__Coin>
  default by flag: class_default of <Odd>
  template of nobody: template
  template of itself: template
  15 under a default: template of <Default__Coin>
  16 under a default: template of <Default__Coin>
  17 under a default: no
  in a ring: no
  under what does not read: no)~~" },
    { "picks.town",
      R"~~(
  'Thing'
    invoke: Live Coin_2#30 of Coin
    exact first: Live Coin_2#30 of Coin
    state: Coin_2#30, not a debug camera's: Coin_2#30
  'coin'
    invoke: Live Coin_2#30 of Coin
    exact first: Live Coin_2#30 of Coin
    state: Coin_2#30, not a debug camera's: Coin_2#30
  'GoldCoin'
    invoke: Live Coin#32 of GoldCoin
    exact first: Live Coin#32 of GoldCoin
    state: Coin#32, not a debug camera's: Coin#32
  'Bag'
    invoke: Live Bag#34 of Bag
    exact first: Live Bag#34 of Bag
    state: Bag#34, not a debug camera's: Bag#34
  'Coi'
    invoke: PartialLive Coin_2#30 of Coin
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'Coi' -> not found (scanned=40)
    ! FindLiveOrDefaultOf 'Coi' -> not found (scanned=40)
    ! FindLiveInstanceOf 'Coi' -> not found (scanned=40)
    ! ResolveUserInstance 'Coi' -> no class of that name has objects; matched as part of a class name: <Coin> (Coin_2, class Coin)
  'old'
    invoke: PartialLive Coin#32 of GoldCoin
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'old' -> not found (scanned=40)
    ! FindLiveOrDefaultOf 'old' -> not found (scanned=40)
    ! FindLiveInstanceOf 'old' -> not found (scanned=40)
    ! ResolveUserInstance 'old' -> no class of that name has objects; matched as part of a class name: <Coin> (Coin, class GoldCoin)
  'ag'
    invoke: PartialLive /Script/CoreUObject#0 of Package
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'ag' -> not found (scanned=40)
    ! FindLiveOrDefaultOf 'ag' -> not found (scanned=40)
    ! FindLiveInstanceOf 'ag' -> not found (scanned=40)
    ! ResolveUserInstance 'ag' -> no class of that name has objects; matched as part of a class name: </Script/CoreUObject> (/Script/CoreUObject, class Package)
  'Nothing'
    invoke: None none
    exact first: None none
    state: none, not a debug camera's: none
    ! FindLiveOrDefaultOf 'Nothing' -> not found (scanned=40)
    ! FindLiveOrDefaultOf 'Nothing' -> not found (scanned=40)
    ! FindLiveInstanceOf 'Nothing' -> not found (scanned=40)
    ! ResolveUserInstance 'Nothing' -> not found (scanned=40)
  ''
    invoke: None none of 0
    exact first: None none of 0
    state: none, not a debug camera's: none
  gone: Cancelled none none)~~" },
    { "previews.child-before-own",
      R"~~(1 in 33 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold> shows='500')~~" },
    { "previews.deep",
      R"~~(2 in 31 objects of 1 classes
    /BP_Both_C .Gold:IntProperty@48x4 in=<BP_Both_C> bytes=64 prop=<prop Gold> shows='5'
    /BP_Both_C .Purse.Gold:IntProperty@52x4 nested prop=<prop Gold>)~~" },
    { "previews.default-of-a-child",
      R"~~(1 in 32 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold>)~~" },
    { "previews.default-only",
      R"~~(1 in 32 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold> shows='1 (CDO default)')~~" },
    { "previews.enum",
      R"~~(1 in 31 objects of 1 classes
    /BP_Bar_C .Metal:EnumProperty@48x1 in=<BP_Bar_C> bytes=64 prop=<prop Metal> shows='EMetal::Gold')~~" },
    { "previews.live-after-default",
      R"~~(1 in 33 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold> shows='500')~~" },
    { "previews.nobody",
      R"~~(1 in 22 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold>)~~" },
    { "previews.of-a-child",
      R"~~(1 in 33 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold> shows='700 (subclass instance)')~~" },
    { "previews.templates",
      R"~~(1 in 33 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold>)~~" },
    { "previews.two-classes",
      R"~~(1 in 31 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold> shows='700 (subclass instance)'2 in 31 objects of 2 classes
    /BP_Chest_C .Gold:IntProperty@48x4 others=1 in=<BP_BigChest_C> bytes=80 prop=<prop Gold> shows='700 (subclass instance)'
    /BP_BigChest_C : BP_Chest_C .Silver:IntProperty@64x4 in=<BP_BigChest_C> bytes=80 prop=<prop Silver> shows='701')~~" },
    { "properties.cancelled",
      R"~~(0 in 1 objects of 0 classes, cut short
  0 in 1 objects of 0 classes, cut short
  0 in 1 objects of 0 classes, cut short)~~" },
    { "properties.children-first.all",
      R"~~(7 in 24 objects of 4 classes
    //Script/Engine/Actor .bCanBeDamaged:BoolProperty@48x1 others=3 mask=4 in=<BP_Boss_C> bytes=96 prop=<prop bCanBeDamaged>
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Pawn_C : Actor .Label:StrProperty@72x16 in=<BP_Pawn_C> bytes=80 prop=<prop Label>)~~" },
    { "properties.children-first.at most",
      R"~~(
   0: 0 in 0 objects of 0 classes, full
  0 in 1 objects of 0 classes, full
  0 in 1 objects of 0 classes, full
   1: 1 in 21 objects of 1 classes, full
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
  1 in 22 objects of 1 classes, full
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
  1 in 22 objects of 1 classes, full
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Life>
   2: 2 in 21 objects of 1 classes, full
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  2 in 22 objects of 1 classes, full
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  2 in 22 objects of 1 classes, full
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Life>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
   4: 4 in 23 objects of 3 classes, full
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
  4 in 24 objects of 3 classes, full
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
  4 in 24 objects of 3 classes, full
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
   5: 4 in 24 objects of 4 classes
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
  4 in 24 objects of 4 classes
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
  5 in 24 objects of 4 classes, full
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>)~~" },
    { "properties.children-first.health",
      R"~~(4 in 24 objects of 4 classes
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>)~~" },
    { "properties.children-first.inherited",
      R"~~(1 in 24 objects of 4 classes
    //Script/Engine/Actor .bCanBeDamaged:BoolProperty@48x1 others=3 mask=4 in=<BP_Boss_C> bytes=96 prop=<prop bCanBeDamaged>
   of the game: 1 in 24 objects of 3 classes
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>)~~" },
    { "properties.children-first.together",
      R"~~(
  4 in 24 objects of 4 classes
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
  1 in 24 objects of 4 classes
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
  0 in 24 objects of 4 classes
   of the game: 
  1 in 24 objects of 3 classes
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
  1 in 24 objects of 3 classes
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>)~~" },
    { "properties.fixed-arrays",
      R"~~(6 in 31 objects of 3 classes
    /BP_Gun_C .Ammo[0]:IntProperty@48x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop Ammo> shows='10'
    /BP_Gun_C .Ammo[1]:IntProperty@52x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop Ammo> shows='20'
    /BP_Gun_C .Ammo[2]:IntProperty@56x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop Ammo> shows='30'
    /BP_Gun_C .bAmmoUsed[0]:BoolProperty@976x1 others=1 native in=<BP_BigGun_C> bytes=1040 prop=<prop bAmmoUsed> shows='false'
    /BP_Gun_C .bAmmoUsed[1]:BoolProperty@977x1 others=1 native in=<BP_BigGun_C> bytes=1040 prop=<prop bAmmoUsed> shows='true'
    /BP_Gun_C .AmmoWrong:IntProperty@1020x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop AmmoWrong> shows='0'
   one: 1 in 31 objects of 3 classes
    /BP_Gun_C .Ammo[1]:IntProperty@52x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop Ammo> shows='20'
   at most 2: 2 in 21 objects of 1 classes, full
    /BP_Gun_C .Ammo[0]:IntProperty@48x4 in=<BP_Gun_C> bytes=1024 prop=<prop Ammo> shows='10'
    /BP_Gun_C .Ammo[1]:IntProperty@52x4 in=<BP_Gun_C> bytes=1024 prop=<prop Ammo> shows='20'
   a long one: 32
   far in it: 1 in 31 objects of 3 classes
    /BP_Gun_C .Track[99]:FloatProperty@460x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop Track> shows='0'
   past it: 0 in 31 objects of 3 classes
   a very long one: 1 in 31 objects of 3 classes
    /BP_Tape_C .Tape[1500]:ByteProperty@1756x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>1 in 31 objects of 3 classes
    /BP_Tape_C .Tape[1023]:ByteProperty@1279x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
   part of a place: 11 in 31 objects of 3 classes
    /BP_Tape_C .Tape[99]:ByteProperty@355x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[990]:ByteProperty@1246x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[991]:ByteProperty@1247x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[992]:ByteProperty@1248x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[993]:ByteProperty@1249x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[994]:ByteProperty@1250x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[995]:ByteProperty@1251x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[996]:ByteProperty@1252x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[997]:ByteProperty@1253x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[998]:ByteProperty@1254x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
    /BP_Tape_C .Tape[999]:ByteProperty@1255x1 in=<BP_Tape_C> bytes=2304 prop=<prop Tape>
   past that: 0 in 31 objects of 3 classes
   a place of a place: 0 in 31 objects of 3 classes0 in 31 objects of 3 classes
   a place alone: 1 in 31 objects of 3 classes
    /BP_Gun_C .Ammo[2]:IntProperty@56x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop Ammo> shows='30'
   together: 
  3 in 31 objects of 3 classes
    /BP_Gun_C .Ammo:IntProperty@48x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop Ammo>
    /BP_Gun_C .bAmmoUsed:BoolProperty@976x1 others=1 native in=<BP_BigGun_C> bytes=1040 prop=<prop bAmmoUsed>
    /BP_Gun_C .AmmoWrong:IntProperty@1020x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop AmmoWrong>
  1 in 31 objects of 3 classes
    /BP_Gun_C .Track:FloatProperty@64x4 others=1 in=<BP_BigGun_C> bytes=1040 prop=<prop Track>
  0 in 31 objects of 3 classes)~~" },
    { "properties.metadata",
      R"~~(5 in 21 objects of 1 classes
    /BP_Kinds_C .AtStruct:StructProperty@48x24 struct='Vector' flags=16777220 in=<BP_Kinds_C> bytes=512 prop=<prop AtStruct>
    /BP_Kinds_C .AtArray:ArrayProperty@72x16 inner='NameProperty' in=<BP_Kinds_C> bytes=512 prop=<prop AtArray>
    /BP_Kinds_C .AtMap:MapProperty@88x80 key='NameProperty' value='IntProperty' in=<BP_Kinds_C> bytes=512 prop=<prop AtMap>
    /BP_Kinds_C .AtNative:BoolProperty@168x1 native in=<BP_Kinds_C> bytes=512 prop=<prop AtNative>
    /BP_Kinds_C .AtBit:BoolProperty@169x1 mask=8 in=<BP_Kinds_C> bytes=512 prop=<prop AtBit>
  5 in 21 objects of 1 classes
    /BP_Kinds_C .AtStruct:StructProperty@48x24 struct='Vector' flags=16777220 in=<BP_Kinds_C> bytes=512 prop=<prop AtStruct>
    /BP_Kinds_C .AtArray:ArrayProperty@72x16 inner='NameProperty' in=<BP_Kinds_C> bytes=512 prop=<prop AtArray>
    /BP_Kinds_C .AtMap:MapProperty@88x80 key='NameProperty' value='IntProperty' in=<BP_Kinds_C> bytes=512 prop=<prop AtMap>
    /BP_Kinds_C .AtNative:BoolProperty@168x1 native in=<BP_Kinds_C> bytes=512 prop=<prop AtNative>
    /BP_Kinds_C .AtBit:BoolProperty@169x1 mask=8 in=<BP_Kinds_C> bytes=512 prop=<prop AtBit>)~~" },
    { "properties.of-a-type",
      R"~~(
   2 in 24 objects of 4 classes
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
  2 in 24 objects of 4 classes
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
  0 in 24 objects of 4 classes
   3 in 24 objects of 4 classes
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  3 in 24 objects of 4 classes
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  1 in 24 objects of 4 classes
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
   0 in 24 objects of 4 classes
  0 in 24 objects of 4 classes
  0 in 24 objects of 4 classes)~~" },
    { "properties.parents-first.all",
      R"~~(7 in 24 objects of 4 classes
    //Script/Engine/Actor .bCanBeDamaged:BoolProperty@48x1 others=3 mask=4 in=<BP_Boss_C> bytes=96 prop=<prop bCanBeDamaged>
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Pawn_C : Actor .Label:StrProperty@72x16 in=<BP_Pawn_C> bytes=80 prop=<prop Label>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>)~~" },
    { "properties.parents-first.at most",
      R"~~(
   0: 0 in 0 objects of 0 classes, full
  0 in 1 objects of 0 classes, full
  0 in 1 objects of 0 classes, full
   1: 1 in 22 objects of 2 classes, full
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
  1 in 23 objects of 2 classes, full
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
  1 in 23 objects of 2 classes, full
    //Script/Engine/Actor .Life:FloatProperty@52x4 in=<Actor> bytes=64 prop=<prop Life>
   2: 2 in 22 objects of 2 classes, full
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
  2 in 23 objects of 2 classes, full
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
  2 in 23 objects of 2 classes, full
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=1 in=<BP_Pawn_C> bytes=80 prop=<prop Life>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
   4: 4 in 24 objects of 4 classes, full
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  4 in 24 objects of 4 classes, full
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  4 in 24 objects of 4 classes, full
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=1 in=<BP_Pawn_C> bytes=80 prop=<prop Life>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Pawn_C : Actor .Label:StrProperty@72x16 in=<BP_Pawn_C> bytes=80 prop=<prop Label>
   5: 4 in 24 objects of 4 classes
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  4 in 24 objects of 4 classes
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  5 in 24 objects of 4 classes, full
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=2 in=<BP_Pawn_C> bytes=80 prop=<prop Life>
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Pawn_C : Actor .Label:StrProperty@72x16 in=<BP_Pawn_C> bytes=80 prop=<prop Label>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 in=<BP_Enemy_C> bytes=72 prop=<prop Health>)~~" },
    { "properties.parents-first.health",
      R"~~(4 in 24 objects of 4 classes
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>)~~" },
    { "properties.parents-first.inherited",
      R"~~(1 in 24 objects of 4 classes
    //Script/Engine/Actor .bCanBeDamaged:BoolProperty@48x1 others=3 mask=4 in=<BP_Boss_C> bytes=96 prop=<prop bCanBeDamaged>
   of the game: 1 in 24 objects of 3 classes
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>)~~" },
    { "properties.parents-first.together",
      R"~~(
  4 in 24 objects of 4 classes
    //Game/Pawns/BP_Pawn_C : Actor .Health:FloatProperty@64x4 in=<BP_Pawn_C> bytes=80 prop=<prop Health>
    //Game/Pawns/BP_Pawn_C : Actor .MaxHealth:IntProperty@68x4 in=<BP_Pawn_C> bytes=80 prop=<prop MaxHealth>
    //Game/Pawns/BP_Enemy_C : Actor .Health:IntProperty@64x4 others=1 in=<BP_Boss_C> bytes=96 prop=<prop Health>
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>
  1 in 24 objects of 4 classes
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
  0 in 24 objects of 4 classes
   of the game: 
  1 in 24 objects of 3 classes
    //Script/Engine/Actor .Life:FloatProperty@52x4 others=3 in=<BP_Boss_C> bytes=96 prop=<prop Life>
  1 in 24 objects of 3 classes
    //Game/Pawns/BP_Boss_C : BP_Enemy_C .HealthBars:ArrayProperty@72x16 inner='FloatProperty' in=<BP_Boss_C> bytes=96 prop=<prop HealthBars>)~~" },
    { "properties.which-classes",
      R"~~(6 in 35 objects of 7 classes
    /OfClass .Gold:IntProperty@48x4 in=<OfClass> bytes=64 prop=<prop Gold>
    /OfBlueprintGeneratedClass .Gold:IntProperty@48x4 in=<OfBlueprintGeneratedClass> bytes=64 prop=<prop Gold>
    /OfAnimBlueprintGeneratedClass .Gold:IntProperty@48x4 in=<OfAnimBlueprintGeneratedClass> bytes=64 prop=<prop Gold>
    /OfWidgetBlueprintGeneratedClass .Gold:IntProperty@48x4 in=<OfWidgetBlueprintGeneratedClass> bytes=64 prop=<prop Gold>
    /OfDynamicClass .Gold:IntProperty@48x4 in=<OfDynamicClass> bytes=64 prop=<prop Gold>
    /BP_Twice_C .Gold:IntProperty@48x4 in=<BP_Twice_C> bytes=64 prop=<prop Gold>
  6 in 35 objects of 7 classes
    /OfClass .Gold:IntProperty@48x4 in=<OfClass> bytes=64 prop=<prop Gold>
    /OfBlueprintGeneratedClass .Gold:IntProperty@48x4 in=<OfBlueprintGeneratedClass> bytes=64 prop=<prop Gold>
    /OfAnimBlueprintGeneratedClass .Gold:IntProperty@48x4 in=<OfAnimBlueprintGeneratedClass> bytes=64 prop=<prop Gold>
    /OfWidgetBlueprintGeneratedClass .Gold:IntProperty@48x4 in=<OfWidgetBlueprintGeneratedClass> bytes=64 prop=<prop Gold>
    /OfDynamicClass .Gold:IntProperty@48x4 in=<OfDynamicClass> bytes=64 prop=<prop Gold>
    /BP_Twice_C .Gold:IntProperty@48x4 in=<BP_Twice_C> bytes=64 prop=<prop Gold>)~~" },
    { "properties.whose",
      R"~~(
    0x0: 0x0 0x0 0x0 0x0 0x0 0x0
    <Actor>: <Actor> <Actor> <Actor> <Actor> <Actor> <Actor>
    <BP_Pawn_C>: <Actor> <Actor> <BP_Pawn_C> <BP_Pawn_C> <BP_Pawn_C> <BP_Pawn_C>
    <BP_Enemy_C>: <Actor> <Actor> <BP_Enemy_C> <BP_Enemy_C> <BP_Enemy_C> <BP_Enemy_C>
    <BP_Boss_C>: <Actor> <Actor> <BP_Enemy_C> <BP_Enemy_C> <BP_Boss_C> <BP_Boss_C>
    <BP_Odd_C>: <BP_Odd_C> <BP_Odd_C> <BP_Odd_C> <BP_Odd_C> <BP_Odd_C> <BP_Odd_C>
    <BP_Torn_C>: <BP_Torn_C> <BP_Torn_C> <BP_Torn_C> <BP_Torn_C> <BP_Torn_C> <BP_Torn_C>
    <Loop>: <Loop> <Loop> <Loop> <Loop> <Loop> <Loop>)~~" },
    { "references.broken.delegates",
      R"~~(
  none: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.interfaces",
      R"~~(
  none: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.map-key",
      R"~~(
  none: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.map-of-structs",
      R"~~(
  none: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.map-value",
      R"~~(
  none: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.objects",
      R"~~(
  none: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.set",
      R"~~(
  none: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.set-of-structs",
      R"~~(
  none: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.softs",
      R"~~(
  none: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.structs",
      R"~~(
  none: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.broken.weaks",
      R"~~(
  none: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  no data: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0
  negative: 0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.cancelled",
      R"~~(0 of 0/21 objects, 0 with ties, cut short)~~" },
    { "references.depth",
      R"~~(4 of 21/21 objects, 1 with ties, sparse delegates not read
    Deep#20 BP_Deep_C.D0@48:ObjectProperty
    Deep#20 BP_Deep_C.D1.End@56:ObjectProperty
    Deep#20 BP_Deep_C.D2.In1.End@64:ObjectProperty
    Deep#20 BP_Deep_C.D3.In2.In1.End@72:ObjectProperty)~~" },
    { "references.dying",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Weaks[0]@48:ArrayProperty<WeakObjectProperty>
    1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Weaks[2]@48:ArrayProperty<WeakObjectProperty>
    out: 2
    Weaks[0]@48:ArrayProperty<WeakObjectProperty> -> <Dying> by handle
    Weaks[2]@48:ArrayProperty<WeakObjectProperty> -> <Hero> by handle)~~" },
    { "references.every",
      R"~~(51 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Object@48:ObjectProperty
    Holder#20 BP_Holder_C.Kind@56:ClassProperty
    Holder#20 BP_Holder_C.Face@64:InterfaceProperty
    Holder#20 BP_Holder_C.Outer.Pack.Item@1848:ObjectProperty
    Holder#20 BP_Holder_C.MaybeObject@2056:OptionalProperty
    Holder#20 BP_Holder_C.MaybeFace@2096:OptionalProperty
    Holder#20 BP_Holder_C.MaybePack.Item@2144:ObjectProperty
    Holder#20 BP_Holder_C.Weak@80:WeakObjectProperty
    Holder#20 BP_Holder_C.Soft@88:SoftObjectProperty
    Holder#20 BP_Holder_C.SoftKind@128:SoftClassProperty
    Holder#20 BP_Holder_C.Lazy@168:LazyObjectProperty
    Holder#20 BP_Holder_C.Call@192:DelegateProperty
    Holder#20 BP_Holder_C.CallChecked@208:DelegateProperty
    Holder#20 BP_Holder_C.CallOdd@232:DelegateProperty
    Holder#20 BP_Holder_C.Outer.Pack.Mark@1856:WeakObjectProperty
    Holder#20 BP_Holder_C.MaybeWeak@2064:OptionalProperty
    Holder#20 BP_Holder_C.MaybePack.Mark@2152:WeakObjectProperty
    Holder#20 BP_Holder_C.Objects[2]@336:ArrayProperty<ObjectProperty>
    Holder#20 BP_Holder_C.Kinds[2]@352:ArrayProperty<ClassProperty>
    Holder#20 BP_Holder_C.Outer.Pack.Row[2]@1864:ArrayProperty<ObjectProperty>
    Holder#20 BP_Holder_C.MaybePack.Row[2]@2160:ArrayProperty<ObjectProperty>
    Holder#20 BP_Holder_C.Faces[2]@368:ArrayProperty<InterfaceProperty>
    Holder#20 BP_Holder_C.Calls[2]@256:ArrayProperty<MulticastInlineDelegateProperty>
    Holder#20 BP_Holder_C.OldCalls[2]@272:ArrayProperty<MulticastDelegateProperty>
    Holder#20 BP_Holder_C.CallsChecked[2]@288:ArrayProperty<MulticastInlineDelegateProperty>
    Holder#20 BP_Holder_C.CallsOdd[2]@312:ArrayProperty<MulticastInlineDelegateProperty>
    Holder#20 BP_Holder_C.Weaks[2]@384:ArrayProperty<WeakObjectProperty>
    Holder#20 BP_Holder_C.Softs[2]@400:ArrayProperty<SoftObjectProperty>
    Holder#20 BP_Holder_C.Lazies[2]@416:ArrayProperty<LazyObjectProperty>
    Holder#20 BP_Holder_C.Bindings[2]@432:ArrayProperty<DelegateProperty>
    Holder#20 BP_Holder_C.BindingsChecked[2]@448:ArrayProperty<DelegateProperty>
    Holder#20 BP_Holder_C.BindingsOdd[2]@464:ArrayProperty<DelegateProperty>
    Holder#20 BP_Holder_C.ByObject.Key[2]@560:MapProperty<ObjectProperty → IntProperty>
    Holder#20 BP_Holder_C.ByNumber.Value[2]@640:MapProperty<IntProperty → ClassProperty>
    Holder#20 BP_Holder_C.Pairs.Key[2]@720:MapProperty<ObjectProperty → ObjectProperty>
    Holder#20 BP_Holder_C.Pairs.Value[2]@720:MapProperty<ObjectProperty → ObjectProperty>
    Holder#20 BP_Holder_C.ByWeak.Key[2]@1280:MapProperty<WeakObjectProperty → IntProperty>
    Holder#20 BP_Holder_C.WeakByName.Value[2]@1360:MapProperty<NameProperty → WeakObjectProperty>
    Holder#20 BP_Holder_C.SoftByNumber.Value[2]@1440:MapProperty<IntProperty → SoftObjectProperty>
    Holder#20 BP_Holder_C.BySoftKind.Key[2]@1520:MapProperty<SoftClassProperty → ObjectProperty>
    Holder#20 BP_Holder_C.BySoftKind.Value[2]@1520:MapProperty<SoftClassProperty → ObjectProperty>
    Holder#20 BP_Holder_C.FaceByNumber.Value[2]@1600:MapProperty<IntProperty → InterfaceProperty>
    Holder#20 BP_Holder_C.CallByNumber.Value[2]@1680:MapProperty<IntProperty → DelegateProperty>
    Holder#20 BP_Holder_C.CallByNumberChecked.Value[2]@1760:MapProperty<IntProperty → DelegateProperty>
    Holder#20 BP_Holder_C.Bag[2]@480:SetProperty<ObjectProperty>
    Holder#20 BP_Holder_C.WeakBag[2]@800:SetProperty<WeakObjectProperty>
    Holder#20 BP_Holder_C.SoftBag[2]@880:SetProperty<SoftObjectProperty>
    Holder#20 BP_Holder_C.LazyBag[2]@960:SetProperty<LazyObjectProperty>
    Holder#20 BP_Holder_C.FaceBag[2]@1040:SetProperty<InterfaceProperty>
    Holder#20 BP_Holder_C.CallBag[2]@1120:SetProperty<DelegateProperty>
    Holder#20 BP_Holder_C.CallBagChecked[2]@1200:SetProperty<DelegateProperty>)~~" },
    { "references.every [U]",
      R"~~(45 of 21/21 objects, 1 with ties
    Holder#20 BP_Holder_C.Object@48:ObjectProperty
    Holder#20 BP_Holder_C.Kind@56:ClassProperty
    Holder#20 BP_Holder_C.Face@64:InterfaceProperty
    Holder#20 BP_Holder_C.Outer.Pack.Item@1856:ObjectProperty
    Holder#20 BP_Holder_C.Weak@80:WeakObjectProperty
    Holder#20 BP_Holder_C.Soft@88:SoftObjectProperty
    Holder#20 BP_Holder_C.SoftKind@128:SoftClassProperty
    Holder#20 BP_Holder_C.Lazy@168:LazyObjectProperty
    Holder#20 BP_Holder_C.Call@200:DelegateProperty
    Holder#20 BP_Holder_C.CallChecked@216:DelegateProperty
    Holder#20 BP_Holder_C.CallOdd@240:DelegateProperty
    Holder#20 BP_Holder_C.Outer.Pack.Mark@1864:WeakObjectProperty
    Holder#20 BP_Holder_C.Objects[2]@344:ArrayProperty<ObjectProperty>
    Holder#20 BP_Holder_C.Kinds[2]@360:ArrayProperty<ClassProperty>
    Holder#20 BP_Holder_C.Outer.Pack.Row[2]@1872:ArrayProperty<ObjectProperty>
    Holder#20 BP_Holder_C.Faces[2]@376:ArrayProperty<InterfaceProperty>
    Holder#20 BP_Holder_C.Calls[2]@264:ArrayProperty<MulticastInlineDelegateProperty>
    Holder#20 BP_Holder_C.OldCalls[2]@280:ArrayProperty<MulticastDelegateProperty>
    Holder#20 BP_Holder_C.CallsChecked[2]@296:ArrayProperty<MulticastInlineDelegateProperty>
    Holder#20 BP_Holder_C.CallsOdd[2]@320:ArrayProperty<MulticastInlineDelegateProperty>
    Holder#20 BP_Holder_C.Weaks[2]@392:ArrayProperty<WeakObjectProperty>
    Holder#20 BP_Holder_C.Softs[2]@408:ArrayProperty<SoftObjectProperty>
    Holder#20 BP_Holder_C.Lazies[2]@424:ArrayProperty<LazyObjectProperty>
    Holder#20 BP_Holder_C.Bindings[2]@440:ArrayProperty<DelegateProperty>
    Holder#20 BP_Holder_C.BindingsChecked[2]@456:ArrayProperty<DelegateProperty>
    Holder#20 BP_Holder_C.BindingsOdd[2]@472:ArrayProperty<DelegateProperty>
    Holder#20 BP_Holder_C.ByObject.Key[2]@568:MapProperty<ObjectProperty → IntProperty>
    Holder#20 BP_Holder_C.ByNumber.Value[2]@648:MapProperty<IntProperty → ClassProperty>
    Holder#20 BP_Holder_C.Pairs.Key[2]@728:MapProperty<ObjectProperty → ObjectProperty>
    Holder#20 BP_Holder_C.Pairs.Value[2]@728:MapProperty<ObjectProperty → ObjectProperty>
    Holder#20 BP_Holder_C.ByWeak.Key[2]@1288:MapProperty<WeakObjectProperty → IntProperty>
    Holder#20 BP_Holder_C.WeakByName.Value[2]@1368:MapProperty<NameProperty → WeakObjectProperty>
    Holder#20 BP_Holder_C.SoftByNumber.Value[2]@1448:MapProperty<IntProperty → SoftObjectProperty>
    Holder#20 BP_Holder_C.BySoftKind.Key[2]@1528:MapProperty<SoftClassProperty → ObjectProperty>
    Holder#20 BP_Holder_C.BySoftKind.Value[2]@1528:MapProperty<SoftClassProperty → ObjectProperty>
    Holder#20 BP_Holder_C.FaceByNumber.Value[2]@1608:MapProperty<IntProperty → InterfaceProperty>
    Holder#20 BP_Holder_C.CallByNumber.Value[2]@1688:MapProperty<IntProperty → DelegateProperty>
    Holder#20 BP_Holder_C.CallByNumberChecked.Value[2]@1768:MapProperty<IntProperty → DelegateProperty>
    Holder#20 BP_Holder_C.Bag[2]@488:SetProperty<ObjectProperty>
    Holder#20 BP_Holder_C.WeakBag[2]@808:SetProperty<WeakObjectProperty>
    Holder#20 BP_Holder_C.SoftBag[2]@888:SetProperty<SoftObjectProperty>
    Holder#20 BP_Holder_C.LazyBag[2]@968:SetProperty<LazyObjectProperty>
    Holder#20 BP_Holder_C.FaceBag[2]@1048:SetProperty<InterfaceProperty>
    Holder#20 BP_Holder_C.CallBag[2]@1128:SetProperty<DelegateProperty>
    Holder#20 BP_Holder_C.CallBagChecked[2]@1208:SetProperty<DelegateProperty>)~~" },
    { "references.first.class",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Kind@48:ClassProperty)~~" },
    { "references.first.classes",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Kinds[2]@48:ArrayProperty<ClassProperty>)~~" },
    { "references.first.delegate",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Call@48:DelegateProperty)~~" },
    { "references.first.delegate-checked",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.CallChecked@48:DelegateProperty)~~" },
    { "references.first.delegate-odd",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.CallOdd@48:DelegateProperty)~~" },
    { "references.first.delegates",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Bindings[2]@48:ArrayProperty<DelegateProperty>)~~" },
    { "references.first.delegates-checked",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.BindingsChecked[2]@48:ArrayProperty<DelegateProperty>)~~" },
    { "references.first.delegates-odd",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.BindingsOdd[2]@48:ArrayProperty<DelegateProperty>)~~" },
    { "references.first.interface",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Face@48:InterfaceProperty)~~" },
    { "references.first.interfaces",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Faces[2]@48:ArrayProperty<InterfaceProperty>)~~" },
    { "references.first.lazies",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Lazies[2]@48:ArrayProperty<LazyObjectProperty>)~~" },
    { "references.first.lazy",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Lazy@48:LazyObjectProperty)~~" },
    { "references.first.map-both",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty>)~~" },
    { "references.first.map-delegate-value",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty>)~~" },
    { "references.first.map-delegate-value-checked",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty>)~~" },
    { "references.first.map-interface-value",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty>)~~" },
    { "references.first.map-key",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty>)~~" },
    { "references.first.map-of-structs",
      R"~~(0 of 22/22 objects, 0 with ties, sparse delegates not read)~~" },
    { "references.first.map-soft-class-key",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.BySoftKind.Key[2]@48:MapProperty<SoftClassProperty → ObjectProperty>)~~" },
    { "references.first.map-soft-value",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty>)~~" },
    { "references.first.map-value",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty>)~~" },
    { "references.first.map-weak-key",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty>)~~" },
    { "references.first.map-weak-value",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty>)~~" },
    { "references.first.maybe-interface",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.MaybeFace@48:OptionalProperty)~~" },
    { "references.first.maybe-interface-unset",
      R"~~(0 of 22/22 objects, 2 with ties, sparse delegates not read)~~" },
    { "references.first.maybe-object",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.MaybeObject@48:OptionalProperty)~~" },
    { "references.first.maybe-struct",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.MaybePack.Item@48:ObjectProperty)~~" },
    { "references.first.maybe-struct-unset",
      R"~~(0 of 22/22 objects, 2 with ties, sparse delegates not read)~~" },
    { "references.first.maybe-weak",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.MaybeWeak@48:OptionalProperty)~~" },
    { "references.first.maybe-weak-unset",
      R"~~(0 of 22/22 objects, 2 with ties, sparse delegates not read)~~" },
    { "references.first.multicast",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty>)~~" },
    { "references.first.multicast-checked",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty>)~~" },
    { "references.first.multicast-odd",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty>)~~" },
    { "references.first.multicast-old",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty>)~~" },
    { "references.first.object",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Object@48:ObjectProperty)~~" },
    { "references.first.objects",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Objects[2]@48:ArrayProperty<ObjectProperty>)~~" },
    { "references.first.set",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Bag[2]@48:SetProperty<ObjectProperty>)~~" },
    { "references.first.set-of-delegates",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.CallBag[2]@48:SetProperty<DelegateProperty>)~~" },
    { "references.first.set-of-delegates-checked",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.CallBagChecked[2]@48:SetProperty<DelegateProperty>)~~" },
    { "references.first.set-of-interfaces",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.FaceBag[2]@48:SetProperty<InterfaceProperty>)~~" },
    { "references.first.set-of-lazies",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.LazyBag[2]@48:SetProperty<LazyObjectProperty>)~~" },
    { "references.first.set-of-softs",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.SoftBag[2]@48:SetProperty<SoftObjectProperty>)~~" },
    { "references.first.set-of-structs",
      R"~~(0 of 22/22 objects, 0 with ties, sparse delegates not read)~~" },
    { "references.first.set-of-weaks",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.WeakBag[2]@48:SetProperty<WeakObjectProperty>)~~" },
    { "references.first.soft",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Soft@48:SoftObjectProperty)~~" },
    { "references.first.soft-class",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.SoftKind@48:SoftClassProperty)~~" },
    { "references.first.softs",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Softs[2]@48:ArrayProperty<SoftObjectProperty>)~~" },
    { "references.first.struct",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Outer.Pack.Item@56:ObjectProperty)~~" },
    { "references.first.structs",
      R"~~(0 of 22/22 objects, 0 with ties, sparse delegates not read)~~" },
    { "references.first.weak",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Weak@48:WeakObjectProperty)~~" },
    { "references.first.weaks",
      R"~~(1 of 21/22 objects, 1 with ties, at the limit of 1
    Holder#20 BP_Holder_C.Weaks[2]@48:ArrayProperty<WeakObjectProperty>)~~" },
    { "references.fixed-array",
      R"~~(3 of 21/21 objects, 1 with ties, sparse delegates not read
    Shelf#20 BP_Shelf_C.Kits[1].Owner@88:ObjectProperty
    Shelf#20 BP_Shelf_C.Slots[1]@120:ObjectProperty
    Shelf#20 BP_Shelf_C.Boxes[1][2]@200:ArrayProperty<ObjectProperty>
    out: 3
    Kits[1].Owner@88:ObjectProperty -> <Hero>
    Slots[1]@120:ObjectProperty -> <Hero>
    Boxes[1][2]@200:ArrayProperty<ObjectProperty> -> <Hero>)~~" },
    { "references.fixed-array [U]",
      R"~~(3 of 21/21 objects, 1 with ties
    Shelf#20 BP_Shelf_C.Kits[1].Owner@88:ObjectProperty
    Shelf#20 BP_Shelf_C.Slots[1]@120:ObjectProperty
    Shelf#20 BP_Shelf_C.Boxes[1][2]@200:ArrayProperty<ObjectProperty>
    out: 3
    Kits[1].Owner@88:ObjectProperty -> <Hero>
    Slots[1]@120:ObjectProperty -> <Hero>
    Boxes[1][2]@200:ArrayProperty<ObjectProperty> -> <Hero>)~~" },
    { "references.gone.interfaces",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.gone.map-both",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.gone.objects",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.gone.set",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.gone.weaks",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-optional.class",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Kind@48:ClassProperty
    out: 1
    There.Kind@48:ClassProperty -> <Hero>)~~" },
    { "references.in-optional.classes",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Kinds[2]@48:ArrayProperty<ClassProperty>
    out: 1
    There.Kinds[2]@48:ArrayProperty<ClassProperty> -> <Hero>)~~" },
    { "references.in-optional.delegate",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Call@48:DelegateProperty
    out: 1
    There.Call@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.in-optional.delegate-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.CallChecked@48:DelegateProperty
    out: 1
    There.CallChecked@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.in-optional.delegate-odd",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.CallOdd@48:DelegateProperty
    out: 1
    There.CallOdd@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.in-optional.delegates",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Bindings[2]@48:ArrayProperty<DelegateProperty>
    out: 1
    There.Bindings[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.delegates-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.BindingsChecked[2]@48:ArrayProperty<DelegateProperty>
    out: 1
    There.BindingsChecked[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.delegates-odd",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.BindingsOdd[2]@48:ArrayProperty<DelegateProperty>
    out: 1
    There.BindingsOdd[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.interface",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Face@48:InterfaceProperty
    out: 1
    There.Face@48:InterfaceProperty -> <Hero>)~~" },
    { "references.in-optional.interfaces",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Faces[2]@48:ArrayProperty<InterfaceProperty>
    out: 1
    There.Faces[2]@48:ArrayProperty<InterfaceProperty> -> <Hero> pitch 16)~~" },
    { "references.in-optional.lazies",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Lazies[2]@48:ArrayProperty<LazyObjectProperty>
    out: 1
    There.Lazies[2]@48:ArrayProperty<LazyObjectProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.lazy",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Lazy@48:LazyObjectProperty
    out: 1
    There.Lazy@48:LazyObjectProperty -> <Hero> by handle)~~" },
    { "references.in-optional.map-both",
      R"~~(2 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty>
    Holder#20 BP_Holder_C.There.Pairs.Value[2]@48:MapProperty<ObjectProperty → ObjectProperty>
    out: 2
    There.Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24
    There.Pairs.Value[2]@48:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24 +8)~~" },
    { "references.in-optional.map-delegate-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty>
    out: 1
    There.CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 28 +4 by handle)~~" },
    { "references.in-optional.map-delegate-value-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty>
    out: 1
    There.CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 40 +8 by handle)~~" },
    { "references.in-optional.map-interface-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty>
    out: 1
    There.FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty> -> <Hero> pitch 32 +8)~~" },
    { "references.in-optional.map-key",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty>
    out: 1
    There.ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty> -> <Hero> pitch 24)~~" },
    { "references.in-optional.map-of-structs",
      R"~~(0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-optional.map-soft-class-key",
      R"~~(2 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.BySoftKind.Key[2]@48:MapProperty<SoftClassProperty → ObjectProperty>
    Holder#20 BP_Holder_C.There.BySoftKind.Value[2]@48:MapProperty<SoftClassProperty → ObjectProperty>
    out: 2
    There.BySoftKind.Key[2]@48:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 by handle
    There.BySoftKind.Value[2]@48:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 +40)~~" },
    { "references.in-optional.map-soft-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty>
    out: 1
    There.SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty> -> <Hero> pitch 56 +8 by handle)~~" },
    { "references.in-optional.map-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty>
    out: 1
    There.ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty> -> <Hero> pitch 24 +8)~~" },
    { "references.in-optional.map-weak-key",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty>
    out: 1
    There.ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty> -> <Hero> pitch 20 by handle)~~" },
    { "references.in-optional.map-weak-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty>
    out: 1
    There.WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty> -> <Hero> pitch 24 +8 by handle)~~" },
    { "references.in-optional.multicast",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty>
    out: 1
    There.Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.multicast-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty>
    out: 1
    There.CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.multicast-odd",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty>
    out: 1
    There.CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.multicast-old",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty>
    out: 1
    There.OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.object",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Object@48:ObjectProperty
    out: 1
    There.Object@48:ObjectProperty -> <Hero>)~~" },
    { "references.in-optional.objects",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Objects[2]@48:ArrayProperty<ObjectProperty>
    out: 1
    There.Objects[2]@48:ArrayProperty<ObjectProperty> -> <Hero>)~~" },
    { "references.in-optional.set",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Bag[2]@48:SetProperty<ObjectProperty>
    out: 1
    There.Bag[2]@48:SetProperty<ObjectProperty> -> <Hero> pitch 16)~~" },
    { "references.in-optional.set-of-delegates",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.CallBag[2]@48:SetProperty<DelegateProperty>
    out: 1
    There.CallBag[2]@48:SetProperty<DelegateProperty> -> <Hero> pitch 24 by handle)~~" },
    { "references.in-optional.set-of-delegates-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.CallBagChecked[2]@48:SetProperty<DelegateProperty>
    out: 1
    There.CallBagChecked[2]@48:SetProperty<DelegateProperty> -> <Hero> pitch 32 by handle)~~" },
    { "references.in-optional.set-of-interfaces",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.FaceBag[2]@48:SetProperty<InterfaceProperty>
    out: 1
    There.FaceBag[2]@48:SetProperty<InterfaceProperty> -> <Hero> pitch 24)~~" },
    { "references.in-optional.set-of-lazies",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.LazyBag[2]@48:SetProperty<LazyObjectProperty>
    out: 1
    There.LazyBag[2]@48:SetProperty<LazyObjectProperty> -> <Hero> pitch 32 by handle)~~" },
    { "references.in-optional.set-of-softs",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.SoftBag[2]@48:SetProperty<SoftObjectProperty>
    out: 1
    There.SoftBag[2]@48:SetProperty<SoftObjectProperty> -> <Hero> pitch 48 by handle)~~" },
    { "references.in-optional.set-of-structs",
      R"~~(0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-optional.set-of-weaks",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.WeakBag[2]@48:SetProperty<WeakObjectProperty>
    out: 1
    There.WeakBag[2]@48:SetProperty<WeakObjectProperty> -> <Hero> pitch 16 by handle)~~" },
    { "references.in-optional.soft",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Soft@48:SoftObjectProperty
    out: 1
    There.Soft@48:SoftObjectProperty -> <Hero> by handle)~~" },
    { "references.in-optional.soft-class",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.SoftKind@48:SoftClassProperty
    out: 1
    There.SoftKind@48:SoftClassProperty -> <Hero> by handle)~~" },
    { "references.in-optional.softs",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Softs[2]@48:ArrayProperty<SoftObjectProperty>
    out: 1
    There.Softs[2]@48:ArrayProperty<SoftObjectProperty> -> <Hero> by handle)~~" },
    { "references.in-optional.struct",
      R"~~(3 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Outer.Pack.Item@56:ObjectProperty
    Holder#20 BP_Holder_C.There.Outer.Pack.Mark@64:WeakObjectProperty
    Holder#20 BP_Holder_C.There.Outer.Pack.Row[2]@72:ArrayProperty<ObjectProperty>
    out: 3
    There.Outer.Pack.Item@56:ObjectProperty -> <Hero>
    There.Outer.Pack.Mark@64:WeakObjectProperty -> <Hero> by handle
    There.Outer.Pack.Row[2]@72:ArrayProperty<ObjectProperty> -> <Hero>)~~" },
    { "references.in-optional.structs",
      R"~~(0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-optional.weak",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Weak@48:WeakObjectProperty
    out: 1
    There.Weak@48:WeakObjectProperty -> <Hero> by handle)~~" },
    { "references.in-optional.weaks",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.There.Weaks[2]@48:ArrayProperty<WeakObjectProperty>
    out: 1
    There.Weaks[2]@48:ArrayProperty<WeakObjectProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.class",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Kind@48:ClassProperty
    out: 1
    Both.In.Kind@48:ClassProperty -> <Hero>)~~" },
    { "references.in-two-optionals.classes",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Kinds[2]@48:ArrayProperty<ClassProperty>
    out: 1
    Both.In.Kinds[2]@48:ArrayProperty<ClassProperty> -> <Hero>)~~" },
    { "references.in-two-optionals.delegate",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Call@48:DelegateProperty
    out: 1
    Both.In.Call@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.in-two-optionals.delegate-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.CallChecked@48:DelegateProperty
    out: 1
    Both.In.CallChecked@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.in-two-optionals.delegate-odd",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.CallOdd@48:DelegateProperty
    out: 1
    Both.In.CallOdd@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.in-two-optionals.delegates",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Bindings[2]@48:ArrayProperty<DelegateProperty>
    out: 1
    Both.In.Bindings[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.delegates-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.BindingsChecked[2]@48:ArrayProperty<DelegateProperty>
    out: 1
    Both.In.BindingsChecked[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.delegates-odd",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.BindingsOdd[2]@48:ArrayProperty<DelegateProperty>
    out: 1
    Both.In.BindingsOdd[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.interface",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Face@48:InterfaceProperty
    out: 1
    Both.In.Face@48:InterfaceProperty -> <Hero>)~~" },
    { "references.in-two-optionals.interfaces",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Faces[2]@48:ArrayProperty<InterfaceProperty>
    out: 1
    Both.In.Faces[2]@48:ArrayProperty<InterfaceProperty> -> <Hero> pitch 16)~~" },
    { "references.in-two-optionals.lazies",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Lazies[2]@48:ArrayProperty<LazyObjectProperty>
    out: 1
    Both.In.Lazies[2]@48:ArrayProperty<LazyObjectProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.lazy",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Lazy@48:LazyObjectProperty
    out: 1
    Both.In.Lazy@48:LazyObjectProperty -> <Hero> by handle)~~" },
    { "references.in-two-optionals.map-both",
      R"~~(2 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty>
    Holder#20 BP_Holder_C.Both.In.Pairs.Value[2]@48:MapProperty<ObjectProperty → ObjectProperty>
    out: 2
    Both.In.Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24
    Both.In.Pairs.Value[2]@48:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24 +8)~~" },
    { "references.in-two-optionals.map-delegate-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty>
    out: 1
    Both.In.CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 28 +4 by handle)~~" },
    { "references.in-two-optionals.map-delegate-value-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty>
    out: 1
    Both.In.CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 40 +8 by handle)~~" },
    { "references.in-two-optionals.map-interface-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty>
    out: 1
    Both.In.FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty> -> <Hero> pitch 32 +8)~~" },
    { "references.in-two-optionals.map-key",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty>
    out: 1
    Both.In.ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty> -> <Hero> pitch 24)~~" },
    { "references.in-two-optionals.map-of-structs",
      R"~~(0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-two-optionals.map-soft-class-key",
      R"~~(2 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.BySoftKind.Key[2]@48:MapProperty<SoftClassProperty → ObjectProperty>
    Holder#20 BP_Holder_C.Both.In.BySoftKind.Value[2]@48:MapProperty<SoftClassProperty → ObjectProperty>
    out: 2
    Both.In.BySoftKind.Key[2]@48:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 by handle
    Both.In.BySoftKind.Value[2]@48:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 +40)~~" },
    { "references.in-two-optionals.map-soft-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty>
    out: 1
    Both.In.SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty> -> <Hero> pitch 56 +8 by handle)~~" },
    { "references.in-two-optionals.map-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty>
    out: 1
    Both.In.ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty> -> <Hero> pitch 24 +8)~~" },
    { "references.in-two-optionals.map-weak-key",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty>
    out: 1
    Both.In.ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty> -> <Hero> pitch 20 by handle)~~" },
    { "references.in-two-optionals.map-weak-value",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty>
    out: 1
    Both.In.WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty> -> <Hero> pitch 24 +8 by handle)~~" },
    { "references.in-two-optionals.maybe-interface",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.MaybeFace@48:OptionalProperty
    out: 1
    Both.In.MaybeFace@48:OptionalProperty -> <Hero>)~~" },
    { "references.in-two-optionals.maybe-interface-unset",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-two-optionals.maybe-object",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.MaybeObject@48:OptionalProperty
    out: 1
    Both.In.MaybeObject@48:OptionalProperty -> <Hero>)~~" },
    { "references.in-two-optionals.maybe-struct",
      R"~~(3 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.MaybePack.Item@48:ObjectProperty
    Holder#20 BP_Holder_C.Both.In.MaybePack.Mark@56:WeakObjectProperty
    Holder#20 BP_Holder_C.Both.In.MaybePack.Row[2]@64:ArrayProperty<ObjectProperty>
    out: 3
    Both.In.MaybePack.Item@48:ObjectProperty -> <Hero>
    Both.In.MaybePack.Mark@56:WeakObjectProperty -> <Hero> by handle
    Both.In.MaybePack.Row[2]@64:ArrayProperty<ObjectProperty> -> <Hero>)~~" },
    { "references.in-two-optionals.maybe-struct-unset",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-two-optionals.maybe-weak",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.MaybeWeak@48:OptionalProperty
    out: 1
    Both.In.MaybeWeak@48:OptionalProperty -> <Hero> by handle)~~" },
    { "references.in-two-optionals.maybe-weak-unset",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-two-optionals.multicast",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty>
    out: 1
    Both.In.Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.multicast-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty>
    out: 1
    Both.In.CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.multicast-odd",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty>
    out: 1
    Both.In.CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.multicast-old",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty>
    out: 1
    Both.In.OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.object",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Object@48:ObjectProperty
    out: 1
    Both.In.Object@48:ObjectProperty -> <Hero>)~~" },
    { "references.in-two-optionals.objects",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Objects[2]@48:ArrayProperty<ObjectProperty>
    out: 1
    Both.In.Objects[2]@48:ArrayProperty<ObjectProperty> -> <Hero>)~~" },
    { "references.in-two-optionals.set",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Bag[2]@48:SetProperty<ObjectProperty>
    out: 1
    Both.In.Bag[2]@48:SetProperty<ObjectProperty> -> <Hero> pitch 16)~~" },
    { "references.in-two-optionals.set-of-delegates",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.CallBag[2]@48:SetProperty<DelegateProperty>
    out: 1
    Both.In.CallBag[2]@48:SetProperty<DelegateProperty> -> <Hero> pitch 24 by handle)~~" },
    { "references.in-two-optionals.set-of-delegates-checked",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.CallBagChecked[2]@48:SetProperty<DelegateProperty>
    out: 1
    Both.In.CallBagChecked[2]@48:SetProperty<DelegateProperty> -> <Hero> pitch 32 by handle)~~" },
    { "references.in-two-optionals.set-of-interfaces",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.FaceBag[2]@48:SetProperty<InterfaceProperty>
    out: 1
    Both.In.FaceBag[2]@48:SetProperty<InterfaceProperty> -> <Hero> pitch 24)~~" },
    { "references.in-two-optionals.set-of-lazies",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.LazyBag[2]@48:SetProperty<LazyObjectProperty>
    out: 1
    Both.In.LazyBag[2]@48:SetProperty<LazyObjectProperty> -> <Hero> pitch 32 by handle)~~" },
    { "references.in-two-optionals.set-of-softs",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.SoftBag[2]@48:SetProperty<SoftObjectProperty>
    out: 1
    Both.In.SoftBag[2]@48:SetProperty<SoftObjectProperty> -> <Hero> pitch 48 by handle)~~" },
    { "references.in-two-optionals.set-of-structs",
      R"~~(0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-two-optionals.set-of-weaks",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.WeakBag[2]@48:SetProperty<WeakObjectProperty>
    out: 1
    Both.In.WeakBag[2]@48:SetProperty<WeakObjectProperty> -> <Hero> pitch 16 by handle)~~" },
    { "references.in-two-optionals.soft",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Soft@48:SoftObjectProperty
    out: 1
    Both.In.Soft@48:SoftObjectProperty -> <Hero> by handle)~~" },
    { "references.in-two-optionals.soft-class",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.SoftKind@48:SoftClassProperty
    out: 1
    Both.In.SoftKind@48:SoftClassProperty -> <Hero> by handle)~~" },
    { "references.in-two-optionals.softs",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Softs[2]@48:ArrayProperty<SoftObjectProperty>
    out: 1
    Both.In.Softs[2]@48:ArrayProperty<SoftObjectProperty> -> <Hero> by handle)~~" },
    { "references.in-two-optionals.struct",
      R"~~(0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-two-optionals.structs",
      R"~~(0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 0)~~" },
    { "references.in-two-optionals.weak",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Weak@48:WeakObjectProperty
    out: 1
    Both.In.Weak@48:WeakObjectProperty -> <Hero> by handle)~~" },
    { "references.in-two-optionals.weaks",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Holder#20 BP_Holder_C.Both.In.Weaks[2]@48:ArrayProperty<WeakObjectProperty>
    out: 1
    Both.In.Weaks[2]@48:ArrayProperty<WeakObjectProperty> -> <Hero> by handle)~~" },
    { "references.itself",
      R"~~(0 of 21/21 objects, 0 with ties, sparse delegates not read
    out: 1
    Object@48:ObjectProperty -> <Holder>)~~" },
    { "references.nobody",
      R"~~(0 of 21/21 objects, 1 with ties, sparse delegates not read
    none: 0 of 0/0 objects, 0 with ties
    out of none: 0)~~" },
    { "references.odd-optionals",
      R"~~(1 of 21/21 objects, 1 with ties, sparse delegates not read
    Odd#20 BP_Odd_C.Known.Item@120:ObjectProperty
    out: 1
    Known.Item@120:ObjectProperty -> <Hero>)~~" },
    { "references.out.every",
      R"~~(51
    Object@48:ObjectProperty -> <Hero>
    Kind@56:ClassProperty -> <Hero>
    Face@64:InterfaceProperty -> <Hero>
    Outer.Pack.Item@1848:ObjectProperty -> <Hero>
    MaybeObject@2056:OptionalProperty -> <Hero>
    MaybeFace@2096:OptionalProperty -> <Hero>
    MaybePack.Item@2144:ObjectProperty -> <Hero>
    Weak@80:WeakObjectProperty -> <Hero> by handle
    Soft@88:SoftObjectProperty -> <Hero> by handle
    SoftKind@128:SoftClassProperty -> <Hero> by handle
    Lazy@168:LazyObjectProperty -> <Hero> by handle
    Call@192:DelegateProperty -> <Hero> by handle
    CallChecked@208:DelegateProperty -> <Hero> by handle
    CallOdd@232:DelegateProperty -> <Hero> by handle
    Outer.Pack.Mark@1856:WeakObjectProperty -> <Hero> by handle
    MaybeWeak@2064:OptionalProperty -> <Hero> by handle
    MaybePack.Mark@2152:WeakObjectProperty -> <Hero> by handle
    Objects[2]@336:ArrayProperty<ObjectProperty> -> <Hero>
    Kinds[2]@352:ArrayProperty<ClassProperty> -> <Hero>
    Outer.Pack.Row[2]@1864:ArrayProperty<ObjectProperty> -> <Hero>
    MaybePack.Row[2]@2160:ArrayProperty<ObjectProperty> -> <Hero>
    Faces[2]@368:ArrayProperty<InterfaceProperty> -> <Hero> pitch 16
    Calls[2]@256:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle
    OldCalls[2]@272:ArrayProperty<MulticastDelegateProperty> -> <Hero> by handle
    CallsChecked[2]@288:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle
    CallsOdd[2]@312:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle
    Weaks[2]@384:ArrayProperty<WeakObjectProperty> -> <Hero> by handle
    Softs[2]@400:ArrayProperty<SoftObjectProperty> -> <Hero> by handle
    Lazies[2]@416:ArrayProperty<LazyObjectProperty> -> <Hero> by handle
    Bindings[2]@432:ArrayProperty<DelegateProperty> -> <Hero> by handle
    BindingsChecked[2]@448:ArrayProperty<DelegateProperty> -> <Hero> by handle
    BindingsOdd[2]@464:ArrayProperty<DelegateProperty> -> <Hero> by handle
    ByObject.Key[2]@560:MapProperty<ObjectProperty → IntProperty> -> <Hero> pitch 24
    ByNumber.Value[2]@640:MapProperty<IntProperty → ClassProperty> -> <Hero> pitch 24 +8
    Pairs.Key[2]@720:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24
    Pairs.Value[2]@720:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24 +8
    ByWeak.Key[2]@1280:MapProperty<WeakObjectProperty → IntProperty> -> <Hero> pitch 20 by handle
    WeakByName.Value[2]@1360:MapProperty<NameProperty → WeakObjectProperty> -> <Hero> pitch 24 +8 by handle
    SoftByNumber.Value[2]@1440:MapProperty<IntProperty → SoftObjectProperty> -> <Hero> pitch 56 +8 by handle
    BySoftKind.Key[2]@1520:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 by handle
    BySoftKind.Value[2]@1520:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 +40
    FaceByNumber.Value[2]@1600:MapProperty<IntProperty → InterfaceProperty> -> <Hero> pitch 32 +8
    CallByNumber.Value[2]@1680:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 28 +4 by handle
    CallByNumberChecked.Value[2]@1760:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 40 +8 by handle
    Bag[2]@480:SetProperty<ObjectProperty> -> <Hero> pitch 16
    WeakBag[2]@800:SetProperty<WeakObjectProperty> -> <Hero> pitch 16 by handle
    SoftBag[2]@880:SetProperty<SoftObjectProperty> -> <Hero> pitch 48 by handle
    LazyBag[2]@960:SetProperty<LazyObjectProperty> -> <Hero> pitch 32 by handle
    FaceBag[2]@1040:SetProperty<InterfaceProperty> -> <Hero> pitch 24
    CallBag[2]@1120:SetProperty<DelegateProperty> -> <Hero> pitch 24 by handle
    CallBagChecked[2]@1200:SetProperty<DelegateProperty> -> <Hero> pitch 32 by handle)~~" },
    { "references.out.every [U]",
      R"~~(45
    Object@48:ObjectProperty -> <Hero>
    Kind@56:ClassProperty -> <Hero>
    Face@64:InterfaceProperty -> <Hero>
    Outer.Pack.Item@1856:ObjectProperty -> <Hero>
    Weak@80:WeakObjectProperty -> <Hero> by handle
    Soft@88:SoftObjectProperty -> <Hero> by handle
    SoftKind@128:SoftClassProperty -> <Hero> by handle
    Lazy@168:LazyObjectProperty -> <Hero> by handle
    Call@200:DelegateProperty -> <Hero> by handle
    CallChecked@216:DelegateProperty -> <Hero> by handle
    CallOdd@240:DelegateProperty -> <Hero> by handle
    Outer.Pack.Mark@1864:WeakObjectProperty -> <Hero> by handle
    Objects[2]@344:ArrayProperty<ObjectProperty> -> <Hero>
    Kinds[2]@360:ArrayProperty<ClassProperty> -> <Hero>
    Outer.Pack.Row[2]@1872:ArrayProperty<ObjectProperty> -> <Hero>
    Faces[2]@376:ArrayProperty<InterfaceProperty> -> <Hero> pitch 16
    Calls[2]@264:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle
    OldCalls[2]@280:ArrayProperty<MulticastDelegateProperty> -> <Hero> by handle
    CallsChecked[2]@296:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle
    CallsOdd[2]@320:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle
    Weaks[2]@392:ArrayProperty<WeakObjectProperty> -> <Hero> by handle
    Softs[2]@408:ArrayProperty<SoftObjectProperty> -> <Hero> by handle
    Lazies[2]@424:ArrayProperty<LazyObjectProperty> -> <Hero> by handle
    Bindings[2]@440:ArrayProperty<DelegateProperty> -> <Hero> by handle
    BindingsChecked[2]@456:ArrayProperty<DelegateProperty> -> <Hero> by handle
    BindingsOdd[2]@472:ArrayProperty<DelegateProperty> -> <Hero> by handle
    ByObject.Key[2]@568:MapProperty<ObjectProperty → IntProperty> -> <Hero> pitch 24
    ByNumber.Value[2]@648:MapProperty<IntProperty → ClassProperty> -> <Hero> pitch 24 +8
    Pairs.Key[2]@728:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24
    Pairs.Value[2]@728:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24 +8
    ByWeak.Key[2]@1288:MapProperty<WeakObjectProperty → IntProperty> -> <Hero> pitch 20 by handle
    WeakByName.Value[2]@1368:MapProperty<NameProperty → WeakObjectProperty> -> <Hero> pitch 24 +8 by handle
    SoftByNumber.Value[2]@1448:MapProperty<IntProperty → SoftObjectProperty> -> <Hero> pitch 56 +8 by handle
    BySoftKind.Key[2]@1528:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 by handle
    BySoftKind.Value[2]@1528:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 +40
    FaceByNumber.Value[2]@1608:MapProperty<IntProperty → InterfaceProperty> -> <Hero> pitch 32 +8
    CallByNumber.Value[2]@1688:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 28 +4 by handle
    CallByNumberChecked.Value[2]@1768:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 40 +8 by handle
    Bag[2]@488:SetProperty<ObjectProperty> -> <Hero> pitch 16
    WeakBag[2]@808:SetProperty<WeakObjectProperty> -> <Hero> pitch 16 by handle
    SoftBag[2]@888:SetProperty<SoftObjectProperty> -> <Hero> pitch 48 by handle
    LazyBag[2]@968:SetProperty<LazyObjectProperty> -> <Hero> pitch 36 by handle
    FaceBag[2]@1048:SetProperty<InterfaceProperty> -> <Hero> pitch 24
    CallBag[2]@1128:SetProperty<DelegateProperty> -> <Hero> pitch 24 by handle
    CallBagChecked[2]@1208:SetProperty<DelegateProperty> -> <Hero> pitch 32 by handle)~~" },
    { "references.out.first.class",
      R"~~(1
    Kind@48:ClassProperty -> <Hero>)~~" },
    { "references.out.first.classes",
      R"~~(1
    Kinds[2]@48:ArrayProperty<ClassProperty> -> <Hero>)~~" },
    { "references.out.first.delegate",
      R"~~(1
    Call@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.out.first.delegate-checked",
      R"~~(1
    CallChecked@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.out.first.delegate-odd",
      R"~~(1
    CallOdd@48:DelegateProperty -> <Hero> by handle)~~" },
    { "references.out.first.delegates",
      R"~~(1
    Bindings[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.out.first.delegates-checked",
      R"~~(1
    BindingsChecked[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.out.first.delegates-odd",
      R"~~(1
    BindingsOdd[2]@48:ArrayProperty<DelegateProperty> -> <Hero> by handle)~~" },
    { "references.out.first.interface",
      R"~~(1
    Face@48:InterfaceProperty -> <Hero>)~~" },
    { "references.out.first.interfaces",
      R"~~(1
    Faces[2]@48:ArrayProperty<InterfaceProperty> -> <Hero> pitch 16)~~" },
    { "references.out.first.lazies",
      R"~~(1
    Lazies[2]@48:ArrayProperty<LazyObjectProperty> -> <Hero> by handle)~~" },
    { "references.out.first.lazy",
      R"~~(1
    Lazy@48:LazyObjectProperty -> <Hero> by handle)~~" },
    { "references.out.first.map-both",
      R"~~(1
    Pairs.Key[2]@48:MapProperty<ObjectProperty → ObjectProperty> -> <Hero> pitch 24)~~" },
    { "references.out.first.map-delegate-value",
      R"~~(1
    CallByNumber.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 28 +4 by handle)~~" },
    { "references.out.first.map-delegate-value-checked",
      R"~~(1
    CallByNumberChecked.Value[2]@48:MapProperty<IntProperty → DelegateProperty> -> <Hero> pitch 40 +8 by handle)~~" },
    { "references.out.first.map-interface-value",
      R"~~(1
    FaceByNumber.Value[2]@48:MapProperty<IntProperty → InterfaceProperty> -> <Hero> pitch 32 +8)~~" },
    { "references.out.first.map-key",
      R"~~(1
    ByObject.Key[2]@48:MapProperty<ObjectProperty → IntProperty> -> <Hero> pitch 24)~~" },
    { "references.out.first.map-of-structs",
      R"~~(0)~~" },
    { "references.out.first.map-soft-class-key",
      R"~~(1
    BySoftKind.Key[2]@48:MapProperty<SoftClassProperty → ObjectProperty> -> <Hero> pitch 56 by handle)~~" },
    { "references.out.first.map-soft-value",
      R"~~(1
    SoftByNumber.Value[2]@48:MapProperty<IntProperty → SoftObjectProperty> -> <Hero> pitch 56 +8 by handle)~~" },
    { "references.out.first.map-value",
      R"~~(1
    ByNumber.Value[2]@48:MapProperty<IntProperty → ClassProperty> -> <Hero> pitch 24 +8)~~" },
    { "references.out.first.map-weak-key",
      R"~~(1
    ByWeak.Key[2]@48:MapProperty<WeakObjectProperty → IntProperty> -> <Hero> pitch 20 by handle)~~" },
    { "references.out.first.map-weak-value",
      R"~~(1
    WeakByName.Value[2]@48:MapProperty<NameProperty → WeakObjectProperty> -> <Hero> pitch 24 +8 by handle)~~" },
    { "references.out.first.maybe-interface",
      R"~~(1
    MaybeFace@48:OptionalProperty -> <Hero>)~~" },
    { "references.out.first.maybe-interface-unset",
      R"~~(0)~~" },
    { "references.out.first.maybe-object",
      R"~~(1
    MaybeObject@48:OptionalProperty -> <Hero>)~~" },
    { "references.out.first.maybe-struct",
      R"~~(1
    MaybePack.Item@48:ObjectProperty -> <Hero>)~~" },
    { "references.out.first.maybe-struct-unset",
      R"~~(0)~~" },
    { "references.out.first.maybe-weak",
      R"~~(1
    MaybeWeak@48:OptionalProperty -> <Hero> by handle)~~" },
    { "references.out.first.maybe-weak-unset",
      R"~~(0)~~" },
    { "references.out.first.multicast",
      R"~~(1
    Calls[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.out.first.multicast-checked",
      R"~~(1
    CallsChecked[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.out.first.multicast-odd",
      R"~~(1
    CallsOdd[2]@48:ArrayProperty<MulticastInlineDelegateProperty> -> <Hero> by handle)~~" },
    { "references.out.first.multicast-old",
      R"~~(1
    OldCalls[2]@48:ArrayProperty<MulticastDelegateProperty> -> <Hero> by handle)~~" },
    { "references.out.first.object",
      R"~~(1
    Object@48:ObjectProperty -> <Hero>)~~" },
    { "references.out.first.objects",
      R"~~(1
    Objects[2]@48:ArrayProperty<ObjectProperty> -> <Hero>)~~" },
    { "references.out.first.set",
      R"~~(1
    Bag[2]@48:SetProperty<ObjectProperty> -> <Hero> pitch 16)~~" },
    { "references.out.first.set-of-delegates",
      R"~~(1
    CallBag[2]@48:SetProperty<DelegateProperty> -> <Hero> pitch 24 by handle)~~" },
    { "references.out.first.set-of-delegates-checked",
      R"~~(1
    CallBagChecked[2]@48:SetProperty<DelegateProperty> -> <Hero> pitch 32 by handle)~~" },
    { "references.out.first.set-of-interfaces",
      R"~~(1
    FaceBag[2]@48:SetProperty<InterfaceProperty> -> <Hero> pitch 24)~~" },
    { "references.out.first.set-of-lazies",
      R"~~(1
    LazyBag[2]@48:SetProperty<LazyObjectProperty> -> <Hero> pitch 32 by handle)~~" },
    { "references.out.first.set-of-softs",
      R"~~(1
    SoftBag[2]@48:SetProperty<SoftObjectProperty> -> <Hero> pitch 48 by handle)~~" },
    { "references.out.first.set-of-structs",
      R"~~(0)~~" },
    { "references.out.first.set-of-weaks",
      R"~~(1
    WeakBag[2]@48:SetProperty<WeakObjectProperty> -> <Hero> pitch 16 by handle)~~" },
    { "references.out.first.soft",
      R"~~(1
    Soft@48:SoftObjectProperty -> <Hero> by handle)~~" },
    { "references.out.first.soft-class",
      R"~~(1
    SoftKind@48:SoftClassProperty -> <Hero> by handle)~~" },
    { "references.out.first.softs",
      R"~~(1
    Softs[2]@48:ArrayProperty<SoftObjectProperty> -> <Hero> by handle)~~" },
    { "references.out.first.struct",
      R"~~(1
    Outer.Pack.Item@56:ObjectProperty -> <Hero>)~~" },
    { "references.out.first.structs",
      R"~~(0)~~" },
    { "references.out.first.weak",
      R"~~(1
    Weak@48:WeakObjectProperty -> <Hero> by handle)~~" },
    { "references.out.first.weaks",
      R"~~(1
    Weaks[2]@48:ArrayProperty<WeakObjectProperty> -> <Hero> by handle)~~" },
    { "refined.any.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.any.changed.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>)~~" },
    { "refined.any.decreased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.any.decreased.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.any.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.any.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>)~~" },
    { "refined.any.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.any.increased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.any.increased.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>)~~" },
    { "refined.any.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4242 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4242 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4242 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4242 at=<#7+8>)~~" },
    { "refined.any.unchanged.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.array-of-struct.frees",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@48 = 4242 at=<#1+28> num=3 anchor=2 stride=24 intra=16 mask=0
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@48 = 4242 at=<#1+28> num=3 anchor=2 stride=24 intra=16 mask=0)~~" },
    { "refined.array-of-struct.goes",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.array-of-struct.grows",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@48 = 4242 at=<#1+28> num=4 anchor=2 stride=24 intra=16 mask=0
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@48 = 4242 at=<#1+28> num=4 anchor=2 stride=24 intra=16 mask=0)~~" },
    { "refined.array-of-struct.moves",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@48 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@48 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0)~~" },
    { "refined.array-of-struct.moves.other-value",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.array-of-struct.shrinks",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.array-of-struct.unreadable",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.array.frees",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.List[2]:IntProperty@48 = 4242 at=<#1+8> num=3 anchor=2 stride=4
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.List[2]:IntProperty@48 = 4242 at=<#1+8> num=3 anchor=2 stride=4)~~" },
    { "refined.array.goes",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.array.grows",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.List[2]:IntProperty@48 = 4242 at=<#1+8> num=4 anchor=2 stride=4
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.List[2]:IntProperty@48 = 4242 at=<#1+8> num=4 anchor=2 stride=4)~~" },
    { "refined.array.moves",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.List[2]:IntProperty@48 = 4242 at=<#2+8> num=3 anchor=2 stride=4
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.List[2]:IntProperty@48 = 4242 at=<#2+8> num=3 anchor=2 stride=4)~~" },
    { "refined.array.moves.other-value",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.array.shrinks",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.array.unreadable",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.between",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.between.any",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.between.vector",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.flag",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Flagged#20 BP_Flags_C.Third:BoolProperty@48 = true at=<Flagged+30> anchor=1 mask=4
  then found 1 in 1 objects of 1 classes
    Flagged#20 BP_Flags_C.Third:BoolProperty@48 = false at=<Flagged+30> anchor=1 mask=4)~~" },
    { "refined.flag.whole-byte",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Flagged#20 BP_Flags_C.Whole:BoolProperty@48 = true at=<Flagged+30> anchor=1 mask=0
  then found 1 in 1 objects of 1 classes
    Flagged#20 BP_Flags_C.Whole:BoolProperty@48 = false at=<Flagged+30> anchor=1 mask=0)~~" },
    { "refined.float.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.changed.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.decreased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.decreased.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 43.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 43.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 43.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 43.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 43.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 43.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 43.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 43.25 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 43.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 43.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 43.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 43.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 43.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 43.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 43.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 43.25 at=<#7+8>)~~" },
    { "refined.float.far.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.far.changed.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 45.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 45.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 45.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 45.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 45.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 45.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 45.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 45.25 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 45.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 45.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 45.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 45.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 45.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 45.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 45.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 45.25 at=<#7+8>)~~" },
    { "refined.float.far.decreased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.far.decreased.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.far.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.far.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 45.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 45.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 45.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 45.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 45.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 45.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 45.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 45.25 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 45.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 45.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 45.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 45.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 45.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 45.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 45.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 45.25 at=<#7+8>)~~" },
    { "refined.float.far.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.float.far.increased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.far.increased.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 45.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 45.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 45.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 45.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 45.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 45.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 45.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 45.25 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 45.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 45.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 45.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 45.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 45.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 45.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 45.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 45.25 at=<#7+8>)~~" },
    { "refined.float.far.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 42.5 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 42.5 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 42.5 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 42.5 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 42.5 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 42.5 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 42.5 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 42.5 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 42.5 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 42.5 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 42.5 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 42.5 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 42.5 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 42.5 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 42.5 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 42.5 at=<#7+8>)~~" },
    { "refined.float.far.unchanged.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.float.increased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.increased.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.float.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 42.5 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 42.5 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 42.5 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 42.5 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 42.5 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 42.5 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 42.5 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 42.5 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 42.5 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 42.5 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 42.5 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 42.5 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 42.5 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 42.5 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 42.5 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 42.5 at=<#7+8>)~~" },
    { "refined.float.unchanged.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 43.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 43.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 43.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 43.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 43.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 43.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 43.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 43.25 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:FloatProperty@48 = 43.25 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:FloatProperty@56 = 43.25 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:FloatProperty@72 = 43.25 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:FloatProperty@88 = 43.25 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:FloatProperty@104 = 43.25 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:FloatProperty@184 = 43.25 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:FloatProperty@264 = 43.25 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:FloatProperty@0 = 43.25 at=<#7+8>)~~" },
    { "refined.ill-asked",
      R"~~(
  no such type: looked at 0, left 1
  no value: looked at 0, left 1
  one end: looked at 0, left 1
  no numbers: looked at 0, left 1
  empty numbers: looked at 0, left 1
  one end of numbers: looked at 0, left 1
  an empty end: looked at 0, left 1
  a type that is no number: looked at 1, left 0
  a vector without its width: looked at 1, left 0)~~" },
    { "refined.int32.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int32.changed.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>)~~" },
    { "refined.int32.decreased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int32.decreased.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int32.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int32.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>)~~" },
    { "refined.int32.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.int32.increased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int32.increased.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4243 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4243 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4243 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4243 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4243 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4243 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4243 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4243 at=<#7+8>)~~" },
    { "refined.int32.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4242 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4242 at=<#7+8>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@56 = 4242 at=<Vault+38> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@72 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@88 = 4242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@104 = 4242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@184 = 4242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@264 = 4242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 4242 at=<#7+8>)~~" },
    { "refined.int32.unchanged.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int64.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int64.changed.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -8 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@56 = -8 at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@88 = -8 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@104 = -8 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@120 = -8 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@200 = -8 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@280 = -8 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -8 at=<#7+10>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -8 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@56 = -8 at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@88 = -8 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@104 = -8 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@120 = -8 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@200 = -8 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@280 = -8 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -8 at=<#7+10>)~~" },
    { "refined.int64.decreased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int64.decreased.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -8 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@56 = -8 at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@88 = -8 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@104 = -8 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@120 = -8 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@200 = -8 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@280 = -8 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -8 at=<#7+10>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -8 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@56 = -8 at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@88 = -8 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@104 = -8 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@120 = -8 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@200 = -8 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@280 = -8 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -8 at=<#7+10>)~~" },
    { "refined.int64.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int64.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -8 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@56 = -8 at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@88 = -8 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@104 = -8 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@120 = -8 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@200 = -8 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@280 = -8 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -8 at=<#7+10>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -8 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@56 = -8 at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@88 = -8 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@104 = -8 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@120 = -8 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@200 = -8 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@280 = -8 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -8 at=<#7+10>)~~" },
    { "refined.int64.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.int64.increased.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int64.increased.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.int64.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -7 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@56 = -7 at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@88 = -7 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@104 = -7 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@120 = -7 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@200 = -7 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@280 = -7 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -7 at=<#7+10>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -7 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@56 = -7 at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@88 = -7 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@104 = -7 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@120 = -7 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@200 = -7 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@280 = -7 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -7 at=<#7+10>)~~" },
    { "refined.int64.unchanged.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-key.frees",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-key.goes",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-key.grows",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@48 = 4242 at=<#1+30> num=4 anchor=3 stride=24
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@48 = 4242 at=<#1+30> num=4 anchor=3 stride=24)~~" },
    { "refined.map-key.moves",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@48 = 4242 at=<#2+30> num=3 anchor=3 stride=24
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@48 = 4242 at=<#2+30> num=3 anchor=3 stride=24)~~" },
    { "refined.map-key.moves.other-value",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-key.shrinks",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-key.unreadable",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-value.frees",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-value.goes",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-value.grows",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@48 = 4242 at=<#1+38> num=4 anchor=3 stride=24 intra=8
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@48 = 4242 at=<#1+38> num=4 anchor=3 stride=24 intra=8)~~" },
    { "refined.map-value.moves",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@48 = 4242 at=<#2+38> num=3 anchor=3 stride=24 intra=8
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@48 = 4242 at=<#2+38> num=3 anchor=3 stride=24 intra=8)~~" },
    { "refined.map-value.moves.other-value",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-value.shrinks",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.map-value.unreadable",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.name.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.name.changed.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Shield at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:NameProperty@56 = Shield at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:NameProperty@88 = Shield at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:NameProperty@104 = Shield at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:NameProperty@120 = Shield at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:NameProperty@200 = Shield at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:NameProperty@280 = Shield at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:NameProperty@0 = Shield at=<#7+10>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Shield at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:NameProperty@56 = Shield at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:NameProperty@88 = Shield at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:NameProperty@104 = Shield at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:NameProperty@120 = Shield at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:NameProperty@200 = Shield at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:NameProperty@280 = Shield at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:NameProperty@0 = Shield at=<#7+10>)~~" },
    { "refined.name.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.name.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Shield at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:NameProperty@56 = Shield at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:NameProperty@88 = Shield at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:NameProperty@104 = Shield at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:NameProperty@120 = Shield at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:NameProperty@200 = Shield at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:NameProperty@280 = Shield at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:NameProperty@0 = Shield at=<#7+10>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Shield at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:NameProperty@56 = Shield at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:NameProperty@88 = Shield at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:NameProperty@104 = Shield at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:NameProperty@120 = Shield at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:NameProperty@200 = Shield at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:NameProperty@280 = Shield at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:NameProperty@0 = Shield at=<#7+10>)~~" },
    { "refined.name.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.name.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:NameProperty@56 = Sword at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:NameProperty@88 = Sword at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:NameProperty@104 = Sword at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:NameProperty@120 = Sword at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:NameProperty@200 = Sword at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:NameProperty@280 = Sword at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:NameProperty@0 = Sword at=<#7+10>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:NameProperty@48 = Sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:NameProperty@56 = Sword at=<Vault+38> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:NameProperty@88 = Sword at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:NameProperty@104 = Sword at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:NameProperty@120 = Sword at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:NameProperty@200 = Sword at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:NameProperty@280 = Sword at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:NameProperty@0 = Sword at=<#7+10>)~~" },
    { "refined.name.unchanged.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.optional.emptied",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.optional.emptied.text",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Maybe#20 BP_Maybe_C.Set:StrProperty@48 = Sword at=<Maybe+30> anchor=1 sentinel=1
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.set.frees",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.set.goes",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.set.grows",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@48 = 4242 at=<#1+18> num=4 anchor=3 stride=12
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@48 = 4242 at=<#1+18> num=4 anchor=3 stride=12)~~" },
    { "refined.set.moves",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@48 = 4242 at=<#2+18> num=3 anchor=3 stride=12
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@48 = 4242 at=<#2+18> num=3 anchor=3 stride=12)~~" },
    { "refined.set.moves.other-value",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.set.shrinks",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.set.unreadable",
      R"~~(
  then found 0 in 1 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.string.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.string.changed.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = Shield at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:StrProperty@64 = Shield at=<Vault+40> anchor=1 flag=16
    Vault#20 BP_Vault_C.List[2]:StrProperty@112 = Shield at=<#4+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StrProperty@128 = Shield at=<#6+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:StrProperty@144 = Shield at=<#8+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StrProperty@224 = Shield at=<#11+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StrProperty@304 = Shield at=<#13+40> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StrProperty@0 = Shield at=<#16+20>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = Shield at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:StrProperty@64 = Shield at=<Vault+40> anchor=1 flag=16
    Vault#20 BP_Vault_C.List[2]:StrProperty@112 = Shield at=<#4+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StrProperty@128 = Shield at=<#6+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:StrProperty@144 = Shield at=<#8+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StrProperty@224 = Shield at=<#11+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StrProperty@304 = Shield at=<#13+40> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StrProperty@0 = Shield at=<#16+20>)~~" },
    { "refined.string.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.string.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = Shield at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:StrProperty@64 = Shield at=<Vault+40> anchor=1 flag=16
    Vault#20 BP_Vault_C.List[2]:StrProperty@112 = Shield at=<#4+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StrProperty@128 = Shield at=<#6+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:StrProperty@144 = Shield at=<#8+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StrProperty@224 = Shield at=<#11+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StrProperty@304 = Shield at=<#13+40> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StrProperty@0 = Shield at=<#16+20>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = Shield at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:StrProperty@64 = Shield at=<Vault+40> anchor=1 flag=16
    Vault#20 BP_Vault_C.List[2]:StrProperty@112 = Shield at=<#4+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StrProperty@128 = Shield at=<#6+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:StrProperty@144 = Shield at=<#8+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StrProperty@224 = Shield at=<#11+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StrProperty@304 = Shield at=<#13+40> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StrProperty@0 = Shield at=<#16+20>)~~" },
    { "refined.string.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.string.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = Sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:StrProperty@64 = Sword at=<Vault+40> anchor=1 flag=16
    Vault#20 BP_Vault_C.List[2]:StrProperty@112 = Sword at=<#4+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StrProperty@128 = Sword at=<#6+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:StrProperty@144 = Sword at=<#8+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StrProperty@224 = Sword at=<#11+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StrProperty@304 = Sword at=<#13+40> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StrProperty@0 = Sword at=<#16+20>
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = Sword at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:StrProperty@64 = Sword at=<Vault+40> anchor=1 flag=16
    Vault#20 BP_Vault_C.List[2]:StrProperty@112 = Sword at=<#4+20> num=3 anchor=2 stride=16
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StrProperty@128 = Sword at=<#6+30> num=3 anchor=2 stride=32 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:StrProperty@144 = Sword at=<#8+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StrProperty@224 = Sword at=<#11+48> num=3 anchor=3 stride=32 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StrProperty@304 = Sword at=<#13+40> num=3 anchor=3 stride=32
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StrProperty@0 = Sword at=<#16+20>)~~" },
    { "refined.string.unchanged.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.text.ends",
      R"~~(
  then found 1 in 1 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StrProperty@48 = A Sword at=<Vault+30> anchor=1 mask=0)~~" },
    { "refined.text.ends.case",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.vector.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.vector.changed.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 4 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@64 = 1, 2, 4 at=<Vault+40> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 1, 2, 4 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@112 = 1, 2, 4 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 1, 2, 4 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 1, 2, 4 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 1, 2, 4 at=<#5+40> num=3 anchor=3 stride=32 width=12
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 4 at=<#7+18> width=12
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 4 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@64 = 1, 2, 4 at=<Vault+40> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 1, 2, 4 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@112 = 1, 2, 4 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 1, 2, 4 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 1, 2, 4 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 1, 2, 4 at=<#5+40> num=3 anchor=3 stride=32 width=12
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 4 at=<#7+18> width=12)~~" },
    { "refined.vector.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.vector.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 4 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@64 = 1, 2, 4 at=<Vault+40> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 1, 2, 4 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@112 = 1, 2, 4 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 1, 2, 4 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 1, 2, 4 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 1, 2, 4 at=<#5+40> num=3 anchor=3 stride=32 width=12
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 4 at=<#7+18> width=12
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 4 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@64 = 1, 2, 4 at=<Vault+40> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 1, 2, 4 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@112 = 1, 2, 4 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 1, 2, 4 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 1, 2, 4 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 1, 2, 4 at=<#5+40> num=3 anchor=3 stride=32 width=12
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 4 at=<#7+18> width=12)~~" },
    { "refined.vector.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.vector.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@64 = 1, 2, 3 at=<Vault+40> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 1, 2, 3 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@112 = 1, 2, 3 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 1, 2, 3 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 1, 2, 3 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 1, 2, 3 at=<#5+40> num=3 anchor=3 stride=32 width=12
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 3 at=<#7+18> width=12
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@64 = 1, 2, 3 at=<Vault+40> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 1, 2, 3 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@112 = 1, 2, 3 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 1, 2, 3 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 1, 2, 3 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 1, 2, 3 at=<#5+40> num=3 anchor=3 stride=32 width=12
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 3 at=<#7+18> width=12)~~" },
    { "refined.vector.unchanged.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.wide-vector.changed.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.wide-vector.changed.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 4 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Maybe:StructProperty@72 = 1, 2, 4 at=<Vault+48> anchor=1 width=24 flag=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@136 = 1, 2, 4 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@152 = 1, 2, 4 at=<#2+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@168 = 1, 2, 4 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@248 = 1, 2, 4 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@328 = 1, 2, 4 at=<#5+50> num=3 anchor=3 stride=40 width=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 4 at=<#7+30> width=24
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 4 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Maybe:StructProperty@72 = 1, 2, 4 at=<Vault+48> anchor=1 width=24 flag=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@136 = 1, 2, 4 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@152 = 1, 2, 4 at=<#2+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@168 = 1, 2, 4 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@248 = 1, 2, 4 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@328 = 1, 2, 4 at=<#5+50> num=3 anchor=3 stride=40 width=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 4 at=<#7+30> width=24)~~" },
    { "refined.wide-vector.exact.stayed",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "refined.wide-vector.exact.went",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 4 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Maybe:StructProperty@72 = 1, 2, 4 at=<Vault+48> anchor=1 width=24 flag=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@136 = 1, 2, 4 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@152 = 1, 2, 4 at=<#2+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@168 = 1, 2, 4 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@248 = 1, 2, 4 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@328 = 1, 2, 4 at=<#5+50> num=3 anchor=3 stride=40 width=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 4 at=<#7+30> width=24
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 4 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Maybe:StructProperty@72 = 1, 2, 4 at=<Vault+48> anchor=1 width=24 flag=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@136 = 1, 2, 4 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@152 = 1, 2, 4 at=<#2+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@168 = 1, 2, 4 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@248 = 1, 2, 4 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@328 = 1, 2, 4 at=<#5+50> num=3 anchor=3 stride=40 width=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 4 at=<#7+30> width=24)~~" },
    { "refined.wide-vector.gone",
      R"~~(
  then found 0 in 1 objects of 1 classes)~~" },
    { "refined.wide-vector.unchanged.stayed",
      R"~~(
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Maybe:StructProperty@72 = 1, 2, 3 at=<Vault+48> anchor=1 width=24 flag=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@136 = 1, 2, 3 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@152 = 1, 2, 3 at=<#2+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@168 = 1, 2, 3 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@248 = 1, 2, 3 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@328 = 1, 2, 3 at=<#5+50> num=3 anchor=3 stride=40 width=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 3 at=<#7+30> width=24
  then found 8 in 8 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Maybe:StructProperty@72 = 1, 2, 3 at=<Vault+48> anchor=1 width=24 flag=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@136 = 1, 2, 3 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@152 = 1, 2, 3 at=<#2+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@168 = 1, 2, 3 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@248 = 1, 2, 3 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@328 = 1, 2, 3 at=<#5+50> num=3 anchor=3 stride=40 width=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 3 at=<#7+30> width=24)~~" },
    { "refined.wide-vector.unchanged.went",
      R"~~(
  then found 0 in 8 objects of 1 classes
  then found 0 in 0 objects of 1 classes)~~" },
    { "relations.attribute-component",
      R"~~(8 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 AttributeSetComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3)~~" },
    { "relations.cancelled",
      R"~~(4 of at most 128, cancelled
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48)~~" },
    { "relations.component",
      R"~~(6 of at most 128
    Self: Ability#23 BP_AbilitySystemComponent_C
    Class: BP_AbilitySystemComponent_C#0 Class
    Outer: Pawn#21 BP_Pawn_C
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 1
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 2
    Owned Object: Deep#26 BP_Deep_C by <Item>.Deep@48 depth 3
   3 of at most 128
    Self: Deep#26 BP_Deep_C
    Class: BP_Deep_C#0 Class
    Outer: Item#25 BP_Item_C)~~" },
    { "relations.controller",
      R"~~(4 of at most 128
    Self: Controller#20 BP_Controller_C
    Class: BP_Controller_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Pawn: Pawn#21 BP_Pawn_C by <Controller>.AcknowledgedPawn@48
   by its other name: 4 of at most 128
    Self: Controller#20 BP_Controller_C
    Class: BP_Controller_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Pawn: Pawn#21 BP_Pawn_C by <Controller>.Pawn@48)~~" },
    { "relations.limits",
      R"~~(
  8 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3
  1 of at most 1, full
    Self: Pawn#21 BP_Pawn_C
  2 of at most 2, full
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
  3 of at most 3, full
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
  4 of at most 4, full
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
  5 of at most 5, full
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
  6 of at most 6, full
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
  7 of at most 7, full
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
  8 of at most 8
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3
  8 of at most 9
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3
  owned 0: 4 of at most 128, more than 0 owned
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
  owned 1: 5 of at most 128, more than 1 owned
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
  owned 2: 6 of at most 128, more than 2 owned
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
  owned 3: 7 of at most 128, more than 3 owned
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
  owned 4: 8 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3
  ties 0: 4 of at most 128, past 0 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
  ties 1: 4 of at most 128, past 1 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
  ties 2: 5 of at most 128, past 2 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
  ties 3: 5 of at most 128, past 3 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
  ties 4: 5 of at most 128, past 4 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
  ties 5: 6 of at most 128, past 5 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
  ties 6: 6 of at most 128, past 6 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
  ties 7: 6 of at most 128, past 7 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
  ties 8: 7 of at most 128, past 8 ties
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
  ties 9: 8 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3
  ties 10: 8 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn)~~"
      R"~~(_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3
  ties 11: 8 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3
  ties 12: 8 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3
  no time: 4 of at most 128, out of time
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48)~~" },
    { "relations.nearest",
      R"~~(9 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    Owned Object: Item#25 BP_Item_C by <Health>.Back@48 depth 2
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Deep#26 BP_Deep_C by <Item>.Deep@48 depth 3)~~" },
    { "relations.nobody",
      R"~~(0 of at most 128
    1 of at most 128
    Self: None#0 )~~" },
    { "relations.pawn",
      R"~~(8 of at most 128
    Self: Pawn#21 BP_Pawn_C
    Class: BP_Pawn_C#0 Class
    Outer: Hero#7 BP_Hero_C
    Controller: Controller#20 BP_Controller_C by <Pawn>.Controller@48
    Owned Component: Health#22 HealthComponent by <Pawn>.Health@56 depth 1
    AbilitySystem (ASC): Ability#23 BP_AbilitySystemComponent_C by <Pawn>.Owned[1]@-1 depth 1
    AttributeSet: Attributes#24 LifeAttributeSet by <Ability>.Set@48 depth 2
    Owned Object: Item#25 BP_Item_C by <Attributes>.Item@48 depth 3)~~" },
    { "snapshot.cancelled",
      R"~~(took 21 of 21
  said 1)~~" },
    { "snapshot.everything",
      R"~~(took 21 of 21
    #20 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        Outer.Middle.Other:DoubleProperty@64=0000000000000000
        Outer.Middle.Inner:IntProperty@72=92100000
        Maybe:IntProperty@80=92100000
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
    { "snapshot.everything [U]",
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
    { "snapshot.fixed-array",
      R"~~(took 21 of 21
    #20 BP_Shelf_C Shelf in  /Shelf at=<Shelf>
        Stats[0]:IntProperty@48=00000000
        Stats[1]:IntProperty@52=00000000
        Stats[2]:IntProperty@56=92100000
        Stats[3]:IntProperty@60=00000000
        Last:IntProperty@216=92100000
        Kits[0].Count:IntProperty@64=00000000
        Kits[1].Count:IntProperty@80=00000000
        Kits[2].Count:IntProperty@96=92100000
        Lines[0] Vals=0: Vals[0]:IntProperty@0=00000000 Vals[1]:IntProperty@0=00000000 Vals[2]:IntProperty@0=00000000
        Lines[1] Vals=0: Vals[0]:IntProperty@0=00000000 Vals[1]:IntProperty@0=00000000 Vals[2]:IntProperty@0=92100000)~~" },
    { "snapshot.fixed-array.many",
      R"~~(1028 Long[512]|Last Last|Pairs[0].A Pairs[256].B)~~" },
    { "snapshot.gameplay",
      R"~~(took 2 of 22
    #20 BP_Pawn_C It in  /It at=<It>
        Gauge[0]: :FloatProperty@0=0000C03F
        Gauge[1]: :FloatProperty@0=00002040
        Gauge[2]: :FloatProperty@0=00006040
        Ids[0]: :IntProperty@0=07000000
        Ids[2]: :IntProperty@0=09000000
  at most 2: took 2 of 22, 1 capped
    #20 BP_Pawn_C It in  /It at=<It> capped
        Gauge[0]: :FloatProperty@0=0000C03F
        Gauge[1]: :FloatProperty@0=00002040
        Ids[0]: :IntProperty@0=07000000
  at most 0: took 2 of 22
    #20 BP_Pawn_C It in  /It at=<It>
        Gauge[0]: :FloatProperty@0=0000C03F
        Gauge[1]: :FloatProperty@0=00002040
        Gauge[2]: :FloatProperty@0=00006040
        Ids[0]: :IntProperty@0=07000000
        Ids[2]: :IntProperty@0=09000000
  at most -1: took 2 of 22
    #20 BP_Pawn_C It in  /It at=<It>
        Gauge[0]: :FloatProperty@0=0000C03F
        Gauge[1]: :FloatProperty@0=00002040
        Gauge[2]: :FloatProperty@0=00006040
        Ids[0]: :IntProperty@0=07000000
        Ids[2]: :IntProperty@0=09000000)~~" },
    { "snapshot.key.BoolProperty",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0]: Load:FloatProperty@0=00000040
        Cargo[1]: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.ByteProperty",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=1: Load:FloatProperty@0=00000040
        Cargo[1] Kind=254: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.Int16Property",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=1: Load:FloatProperty@0=00000040
        Cargo[1] Kind=-2: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.Int64Property",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=1: Load:FloatProperty@0=00000040
        Cargo[1] Kind=-2: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.Int8Property",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=1: Load:FloatProperty@0=00000040
        Cargo[1] Kind=-2: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.IntProperty",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=1: Load:FloatProperty@0=00000040
        Cargo[1] Kind=-2: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.NameProperty",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=Ore: Load:FloatProperty@0=00000040
        Cargo[1] Kind=Fuel_2: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.UInt16Property",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=1: Load:FloatProperty@0=00000040
        Cargo[1] Kind=65534: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.UInt32Property",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=1: Load:FloatProperty@0=00000040
        Cargo[1] Kind=4294967294: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.UInt64Property",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Kind=1: Load:FloatProperty@0=00000040
        Cargo[1] Kind=18446744073709551614: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.choice",
      R"~~(took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] ItemID=Ore: Load:FloatProperty@0=00000040
        Cargo[1] ItemID=Fuel_2: Load:FloatProperty@0=00000040
  took 1 of 21
    #20 BP_Cargo_C Hold in  /Hold at=<Hold>
        Cargo[0] Colour=Ore: Load:FloatProperty@0=00000040
        Cargo[1] Colour=Fuel_2: Load:FloatProperty@0=00000040)~~" },
    { "snapshot.key.of-a-map",
      R"~~(took 1 of 21
    #20 BP_Book_C Book in  /Book at=<Book>
        Book.Value[0] Tag=Ore: Load:FloatProperty@0=00000040
        Book.Value[1] Tag=Fuel: Load:FloatProperty@0=00000040
        Book.Key[0] Id=70: Id:IntProperty@0=46000000 Rank:FloatProperty@0=0000803F
        Book.Key[1] Id=71: Id:IntProperty@0=47000000 Rank:FloatProperty@0=0000803F)~~" },
    { "snapshot.longer",
      R"~~(took 14 of 34, 6 capped
    #20 BP_Same_C Same in  /Same at=<Same>
        Rows[0] Id=1: Id:IntProperty@0=01000000
        Rows[1] Id=2: Id:IntProperty@0=02000000
        Rows[2] Id=3: Id:IntProperty@0=03000000
    #21 BP_Longer_C Longer in  /Longer at=<Longer> capped
        Rows[0] Id=1: Id:IntProperty@0=01000000
        Rows[1] Id=2: Id:IntProperty@0=02000000
        Rows[2] Id=3: Id:IntProperty@0=03000000
    #24 BP_Nested_C Nested in  /Nested at=<Nested> capped
        Grids[0].Cells[0]: :IntProperty@0=01000000
        Grids[0].Cells[1]: :IntProperty@0=02000000
        Grids[0].Cells[2]: :IntProperty@0=03000000
    #25 BP_SetFree_C SetFree in  /SetFree at=<SetFree>
        Parts[0] Id=0: Id:IntProperty@0=00000000
        Parts[1] Id=0: Id:IntProperty@0=00000000
        Parts[2] Id=0: Id:IntProperty@0=00000000
    #26 BP_SetHeld_C SetHeld in  /SetHeld at=<SetHeld> capped
        Parts[0] Id=0: Id:IntProperty@0=00000000
        Parts[1] Id=0: Id:IntProperty@0=00000000
        Parts[2] Id=0: Id:IntProperty@0=00000000
    #27 BP_SetLate_C SetLate in  /SetLate at=<SetLate> capped
    #28 BP_GridLate_C GridLate in  /GridLate at=<GridLate> capped
    #30 BP_MapLate_C MapLate in  /MapLate at=<MapLate> capped)~~" },
    { "snapshot.native",
      R"~~(took 21 of 21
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
    #20 BP_Bare_C Bare in  /Bare at=<Bare>
        <raw@0x30>:IntProperty@48=92100000)~~" },
    { "snapshot.native.families",
      R"~~(
  took 21 of 21
    #20 BP_Bare_C Bare in  /Bare at=<Bare>
        <raw@0x30>:IntProperty@48=92100000
        <raw@0x34>:IntProperty@52=00000000
        <raw@0x38>:FloatProperty@56=00004841
        <raw@0x3C>:IntProperty@60=00000000
        <raw@0x48>:IntProperty@72=07000000
  took 21 of 21
    #20 BP_Bare_C Bare in  /Bare at=<Bare>
        <raw@0x30>:IntProperty@48=92100000
        <raw@0x34>:IntProperty@52=00000000
        <raw@0x38>:FloatProperty@56=00004841
        <raw@0x3C>:IntProperty@60=00000000
        <raw@0x48>:IntProperty@72=07000000
  took 21 of 21
  took 21 of 21
    #20 BP_Bare_C Bare in  /Bare at=<Bare>
        <raw@0x30>:IntProperty@48=92100000
        <raw@0x34>:IntProperty@52=00000000
        <raw@0x3C>:IntProperty@60=00000000
        <raw@0x48>:IntProperty@72=07000000
  took 21 of 21
    #20 BP_Bare_C Bare in  /Bare at=<Bare>
        <raw@0x30>:IntProperty@48=92100000
        <raw@0x34>:IntProperty@52=00000000
        <raw@0x3C>:IntProperty@60=00000000
        <raw@0x48>:IntProperty@72=07000000
  took 21 of 21
  took 21 of 21
    #20 BP_Bare_C Bare in  /Bare at=<Bare>
        <raw@0x38>:FloatProperty@56=00004841
  took 21 of 21
    #20 BP_Bare_C Bare in  /Bare at=<Bare>
        <raw@0x38>:FloatProperty@56=00004841
  took 21 of 21)~~" },
    { "snapshot.native.many",
      R"~~(256, the last <raw@0x42C>=9F870100)~~" },
    { "snapshot.numbers.any",
      R"~~(took 21 of 21
    #20 BP_Numbers_C Numbers in  /Numbers at=<Numbers>
        AInt8:Int8Property@48=01
        AByte:ByteProperty@49=02
        AInt16:Int16Property@50=0304
        AUInt16:UInt16Property@52=0506
        AInt:IntProperty@56=090A0B0C
        AUInt32:UInt32Property@60=0D0E0F10
        AInt64:Int64Property@64=1112131415161718
        AUInt64:UInt64Property@72=191A1B1C1D1E1F20
        AFloat:FloatProperty@80=21222324
        ADouble:DoubleProperty@88=292A2B2C2D2E2F30
        In.Deep.AInt8:Int8Property@136=59
        In.Deep.AByte:ByteProperty@137=5A
        In.Deep.AInt16:Int16Property@138=5B5C
        In.Deep.AUInt16:UInt16Property@140=5D5E
        In.Deep.AInt:IntProperty@144=61626364
        In.Deep.AUInt32:UInt32Property@148=65666768
        In.Deep.AInt64:Int64Property@152=696A6B6C6D6E6F70
        In.Deep.AUInt64:UInt64Property@160=7172737475767778
        In.Deep.AFloat:FloatProperty@168=797A7B7C
        In.Deep.ADouble:DoubleProperty@176=8182838485868788
        Rows[0] AName=: AInt8:Int8Property@0=81 AByte:ByteProperty@0=82 AInt16:Int16Property@0=8384 AUInt16:UInt16Property@0=8586 AInt:IntProperty@0=898A8B8C AUInt32:UInt32Property@0=8D8E8F90 AInt64:Int64Property@0=9192939495969798 AUInt64:UInt64Property@0=999A9B9C9D9E9FA0 AFloat:FloatProperty@0=A1A2A3A4 ADouble:DoubleProperty@0=A9AAABACADAEAFB0)~~" },
    { "snapshot.numbers.any.no-byte",
      R"~~(took 21 of 21
    #20 BP_Numbers_C Numbers in  /Numbers at=<Numbers>
        AInt16:Int16Property@50=0304
        AUInt16:UInt16Property@52=0506
        AInt:IntProperty@56=090A0B0C
        AUInt32:UInt32Property@60=0D0E0F10
        AInt64:Int64Property@64=1112131415161718
        AUInt64:UInt64Property@72=191A1B1C1D1E1F20
        AFloat:FloatProperty@80=21222324
        ADouble:DoubleProperty@88=292A2B2C2D2E2F30
        In.Deep.AInt16:Int16Property@138=5B5C
        In.Deep.AUInt16:UInt16Property@140=5D5E
        In.Deep.AInt:IntProperty@144=61626364
        In.Deep.AUInt32:UInt32Property@148=65666768
        In.Deep.AInt64:Int64Property@152=696A6B6C6D6E6F70
        In.Deep.AUInt64:UInt64Property@160=7172737475767778
        In.Deep.AFloat:FloatProperty@168=797A7B7C
        In.Deep.ADouble:DoubleProperty@176=8182838485868788
        Rows[0] AName=: AInt16:Int16Property@0=8384 AUInt16:UInt16Property@0=8586 AInt:IntProperty@0=898A8B8C AUInt32:UInt32Property@0=8D8E8F90 AInt64:Int64Property@0=9192939495969798 AUInt64:UInt64Property@0=999A9B9C9D9E9FA0 AFloat:FloatProperty@0=A1A2A3A4 ADouble:DoubleProperty@0=A9AAABACADAEAFB0)~~" },
    { "snapshot.numbers.any.not-a-scope",
      R"~~(took 21 of 21)~~" },
    { "snapshot.numbers.floats",
      R"~~(took 21 of 21
    #20 BP_Numbers_C Numbers in  /Numbers at=<Numbers>
        AFloat:FloatProperty@80=21222324
        ADouble:DoubleProperty@88=292A2B2C2D2E2F30
        In.Deep.AFloat:FloatProperty@168=797A7B7C
        In.Deep.ADouble:DoubleProperty@176=8182838485868788
        Rows[0] AName=: AFloat:FloatProperty@0=A1A2A3A4 ADouble:DoubleProperty@0=A9AAABACADAEAFB0)~~" },
    { "snapshot.numbers.floats.no-byte",
      R"~~(took 21 of 21
    #20 BP_Numbers_C Numbers in  /Numbers at=<Numbers>
        AFloat:FloatProperty@80=21222324
        ADouble:DoubleProperty@88=292A2B2C2D2E2F30
        In.Deep.AFloat:FloatProperty@168=797A7B7C
        In.Deep.ADouble:DoubleProperty@176=8182838485868788
        Rows[0] AName=: AFloat:FloatProperty@0=A1A2A3A4 ADouble:DoubleProperty@0=A9AAABACADAEAFB0)~~" },
    { "snapshot.numbers.floats.not-a-scope",
      R"~~(took 21 of 21)~~" },
    { "snapshot.numbers.integers",
      R"~~(took 21 of 21
    #20 BP_Numbers_C Numbers in  /Numbers at=<Numbers>
        AInt8:Int8Property@48=01
        AByte:ByteProperty@49=02
        AInt16:Int16Property@50=0304
        AUInt16:UInt16Property@52=0506
        AInt:IntProperty@56=090A0B0C
        AUInt32:UInt32Property@60=0D0E0F10
        AInt64:Int64Property@64=1112131415161718
        AUInt64:UInt64Property@72=191A1B1C1D1E1F20
        In.Deep.AInt8:Int8Property@136=59
        In.Deep.AByte:ByteProperty@137=5A
        In.Deep.AInt16:Int16Property@138=5B5C
        In.Deep.AUInt16:UInt16Property@140=5D5E
        In.Deep.AInt:IntProperty@144=61626364
        In.Deep.AUInt32:UInt32Property@148=65666768
        In.Deep.AInt64:Int64Property@152=696A6B6C6D6E6F70
        In.Deep.AUInt64:UInt64Property@160=7172737475767778
        Rows[0] AName=: AInt8:Int8Property@0=81 AByte:ByteProperty@0=82 AInt16:Int16Property@0=8384 AUInt16:UInt16Property@0=8586 AInt:IntProperty@0=898A8B8C AUInt32:UInt32Property@0=8D8E8F90 AInt64:Int64Property@0=9192939495969798 AUInt64:UInt64Property@0=999A9B9C9D9E9FA0)~~" },
    { "snapshot.numbers.integers.no-byte",
      R"~~(took 21 of 21
    #20 BP_Numbers_C Numbers in  /Numbers at=<Numbers>
        AInt16:Int16Property@50=0304
        AUInt16:UInt16Property@52=0506
        AInt:IntProperty@56=090A0B0C
        AUInt32:UInt32Property@60=0D0E0F10
        AInt64:Int64Property@64=1112131415161718
        AUInt64:UInt64Property@72=191A1B1C1D1E1F20
        In.Deep.AInt16:Int16Property@138=5B5C
        In.Deep.AUInt16:UInt16Property@140=5D5E
        In.Deep.AInt:IntProperty@144=61626364
        In.Deep.AUInt32:UInt32Property@148=65666768
        In.Deep.AInt64:Int64Property@152=696A6B6C6D6E6F70
        In.Deep.AUInt64:UInt64Property@160=7172737475767778
        Rows[0] AName=: AInt16:Int16Property@0=8384 AUInt16:UInt16Property@0=8586 AInt:IntProperty@0=898A8B8C AUInt32:UInt32Property@0=8D8E8F90 AInt64:Int64Property@0=9192939495969798 AUInt64:UInt64Property@0=999A9B9C9D9E9FA0)~~" },
    { "snapshot.numbers.integers.not-a-scope",
      R"~~(took 21 of 21)~~" },
    { "snapshot.quiet",
      R"~~(
  took 14 of 34
    #20 Actor A Actor0 in  /A Actor0 at=<A Actor0>
        Size:IntProperty@48=00000000
    #21 Actor A Actor1 in  /A Actor1 at=<A Actor1>
        Size:IntProperty@48=00000000
    #22 UserWidget A UserWidget0 in  /A UserWidget0 at=<A UserWidget0>
        Size:IntProperty@48=00000000
    #23 UserWidget A UserWidget1 in  /A UserWidget1 at=<A UserWidget1>
        Size:IntProperty@48=00000000
    #24 Light A Light0 in  /A Light0 at=<A Light0>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #25 Light A Light1 in  /A Light1 at=<A Light1>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #26 GameActor A GameActor0 in  /A GameActor0 at=<A GameActor0>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #27 GameActor A GameActor1 in  /A GameActor1 at=<A GameActor1>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #28 GameWidget A GameWidget0 in  /A GameWidget0 at=<A GameWidget0>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #29 GameWidget A GameWidget1 in  /A GameWidget1 at=<A GameWidget1>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #30 GameThing A GameThing0 in  /A GameThing0 at=<A GameThing0>
        Size:IntProperty@48=00000000
    #31 GameThing A GameThing1 in  /A GameThing1 at=<A GameThing1>
        Size:IntProperty@48=00000000
    #32 World A World0 in  /A World0 at=<A World0>
        Size:IntProperty@48=00000000
    #33 World A World1 in  /A World1 at=<A World1>
        Size:IntProperty@48=00000000
  took 14 of 34
    #20 Actor A Actor0 in  /A Actor0 at=<A Actor0>
        Size:IntProperty@48=00000000
    #21 Actor A Actor1 in  /A Actor1 at=<A Actor1>
        Size:IntProperty@48=00000000
    #24 Light A Light0 in  /A Light0 at=<A Light0>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #25 Light A Light1 in  /A Light1 at=<A Light1>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #26 GameActor A GameActor0 in  /A GameActor0 at=<A GameActor0>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #27 GameActor A GameActor1 in  /A GameActor1 at=<A GameActor1>
        Size:IntProperty@48=00000000
        Size:IntProperty@48=00000000
    #30 GameThing A GameThing0 in  /A GameThing0 at=<A GameThing0>
        Size:IntProperty@48=00000000
    #31 GameThing A GameThing1 in  /A GameThing1 at=<A GameThing1>
        Size:IntProperty@48=00000000)~~" },
    { "snapshot.range",
      R"~~(
  21 and 2: took 2 of 24
    #21 BP_V1_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
    #22 BP_V2_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
  22 and 100: took 2 of 24
    #22 BP_V2_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
    #23 BP_V3_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
  -5 and 21: took 21 of 24
    #20 BP_V0_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
  23 and 0: took 0 of 24
  24 and 5: took 0 of 24
  0 and -1: took 0 of 24
  100 and 5: took 0 of 24)~~" },
    { "snapshot.too-much",
      R"~~(1 cut, with no time 1 cut of 0 arrays
  BP_Sheet_C: 49950 in 50, cut
  BP_Small_C: 3 in 1
  said 2)~~" },
    { "snapshot.unreadable",
      R"~~(took 1 of 21
    #20 BP_Torn_C Torn in  /Torn at=<torn>
        Here:IntProperty@48=05000000
        Half.In:IntProperty@56=00000000)~~" },
    { "snapshot.who",
      R"~~(took 25 of 25
    #20 BP_Good_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
    #23 Level Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
  took 25 of 25
    #20 BP_Good_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000)~~" },
    { "snapshot.wide-enum",
      R"~~(took 21 of 21
    #20 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=C05D0000
        Outer.Middle.Other:DoubleProperty@64=0000000000000000
        Outer.Middle.Inner:IntProperty@72=C05D0000
        Maybe:IntProperty@80=C05D0000
        Items[0]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Items[1]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=C05D0000
        Items[2]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Parts[0]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Parts[2]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=C05D0000
        Stock[0]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Stock[2]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=C05D0000
        Known.Key[0]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Known.Key[2]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=C05D0000
        Slots[1].Held[0]: :IntProperty@0=00000000
        Slots[1].Held[1]: :IntProperty@0=00000000
        Slots[1].Held[2]: :IntProperty@0=C05D0000)~~" },
    { "snapshot.wide-enum [U]",
      R"~~(took 21 of 21
    #20 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=C05D0000
        Outer.Middle.Other:DoubleProperty@64=0000000000000000
        Outer.Middle.Inner:IntProperty@72=C05D0000
        Items[0]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Items[1]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=C05D0000
        Items[2]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Parts[0]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Parts[2]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=C05D0000
        Stock[0]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Stock[2]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=C05D0000
        Known.Key[0]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=00000000
        Known.Key[2]: Other:DoubleProperty@0=0000000000000000 Inner:IntProperty@0=C05D0000
        Slots[1].Held[0]: :IntProperty@0=00000000
        Slots[1].Held[1]: :IntProperty@0=00000000
        Slots[1].Held[2]: :IntProperty@0=C05D0000)~~" },
    { "snapshot.wide-enum.no-byte",
      R"~~(took 21 of 21
    #20 BP_Door_C Door in  /Door at=<Door>
        Wide:IntProperty@48=C05D0000
        Small:EnumProperty@52=07
  took 21 of 21
    #20 BP_Door_C Door in  /Door at=<Door>
        Wide:IntProperty@48=C05D0000)~~" },
    { "snapshot.wide-struct",
      R"~~(512, the last S5.N11@2092)~~" },
    { "subsystems.all-free",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.at-the-end",
      R"~~(256, unasked 256)~~" },
    { "subsystems.compact",
      R"~~(-1)~~" },
    { "subsystems.covered",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.data-gone",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.empty",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.few-bits",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.found",
      R"~~(at 256, again at 256, unasked at 256, for a walk at 256, pitch 24 +8
    [0] <Sub0> <Office0>
    [2] <Sub2> <Office2>
    ok, 1 steps, 3 seen
    <Court>.(SubsystemCollection).Value[2]@256:MapProperty<ClassProperty → ObjectProperty> -> <Office2> 'Office2' Sub2 pitch 24 +8
    not_reachable, none, 0 steps, 3 seen)~~" },
    { "subsystems.free-is-junk",
      R"~~(256, unasked 256)~~" },
    { "subsystems.large",
      R"~~(256, larger -1)~~" },
    { "subsystems.more-than-room",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.most",
      R"~~(256, 1025 places: -1)~~" },
    { "subsystems.moved",
      R"~~(256, then 384, and 384)~~" },
    { "subsystems.negative",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.no-data",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.no-key",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.no-value",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.nobody",
      R"~~(-1-1-1-100)~~" },
    { "subsystems.not-a-subsystem",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.other-key",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.other-owner",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.past-the-end",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.small",
      R"~~(-1, unasked -1)~~" },
    { "subsystems.twice",
      R"~~(-1 (two of them), unasked -1 (two of them))~~" },
    { "subsystems.unknown",
      R"~~(-1, one of them 256)~~" },
    { "subsystems.walk.Actor",
      R"~~(-1, found at 256, then 256)~~" },
    { "subsystems.walk.Engine",
      R"~~(256, found at 256, then 256)~~" },
    { "subsystems.walk.GameInstance",
      R"~~(256, found at 256, then 256)~~" },
    { "subsystems.walk.LocalPlayer",
      R"~~(256, found at 256, then 256)~~" },
    { "subsystems.walk.World",
      R"~~(256, found at 256, then 256)~~" },
    { "threads.group",
      R"~~(5 in 9 objects of 7 classes
    Vault#20
      - BP_Vault_C.Items[1].Part.Inner:IntProperty@0=92100000 at=<#1+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#1+20> anchor=2 num=3 mask=0
    Vault#2500
      - BP_Chest_C.Items[1].Part.Inner:IntProperty@0=92100000 at=<#2+28> anchor=2 num=3 mask=0
      - BP_Chest_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#2+20> anchor=2 num=3 mask=0
    Vault#5000
      - BP_Vault_C.Items[1].Part.Inner:IntProperty@0=92100000 at=<#3+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#3+20> anchor=2 num=3 mask=0
    Vault#7000
      - BP_Chest_C.Items[1].Part.Inner:IntProperty@0=92100000 at=<#4+28> anchor=2 num=3 mask=0
      - BP_Chest_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#4+20> anchor=2 num=3 mask=0
    Vault#8990
      - BP_Vault_C.Items[1].Part.Inner:IntProperty@0=92100000 at=<#5+28> anchor=2 num=3 mask=0
      - BP_Vault_C.Items[1].Part.Other:DoubleProperty@0=0000000000000000 at=<#5+20> anchor=2 num=3 mask=0)~~" },
    { "threads.references",
      R"~~(3 of 8991/8991 objects, 3 with ties, sparse delegates not read
    Holder#100 BP_Holder_C.Objects[2]@48:ArrayProperty<ObjectProperty>
    Holder#3100 BP_Holder_C.Objects[2]@48:ArrayProperty<ObjectProperty>
    Holder#6100 BP_Holder_C.Objects[2]@48:ArrayProperty<ObjectProperty>)~~" },
    { "threads.references.most",
      R"~~(2 of 8991/8991 objects, 3 with ties, at the limit of 2
    Holder#100 BP_Holder_C.Objects[2]@48:ArrayProperty<ObjectProperty>
    Holder#3100 BP_Holder_C.Objects[2]@48:ArrayProperty<ObjectProperty>)~~" },
    { "threads.snapshot",
      R"~~(took 8991 of 8991
    #20 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        Items[0]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Items[1]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=92100000
        Items[2]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
    #2500 BP_Chest_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        Items[0]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Items[1]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=92100000
        Items[2]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
    #5000 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        Items[0]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Items[1]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=92100000
        Items[2]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
    #7000 BP_Chest_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        Items[0]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Items[1]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=92100000
        Items[2]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
    #8990 BP_Vault_C Vault in  /Vault at=<Vault>
        Direct:IntProperty@48=92100000
        Items[0]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000
        Items[1]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=92100000
        Items[2]: Part.Other:DoubleProperty@0=0000000000000000 Part.Inner:IntProperty@0=00000000)~~" },
    { "threads.value.many",
      R"~~(found 10 in 9 objects of 5 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#2500 BP_Chest_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#2500 BP_Chest_C.List[2]:IntProperty@56 = 4242 at=<#2+8> num=3 anchor=2 stride=4
    Vault#5000 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#5000 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#3+8> num=3 anchor=2 stride=4
    Vault#7000 BP_Chest_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#7000 BP_Chest_C.List[2]:IntProperty@56 = 4242 at=<#4+8> num=3 anchor=2 stride=4
    Vault#8990 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#8990 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#5+8> num=3 anchor=2 stride=4)~~" },
    { "threads.value.most.many",
      R"~~(found 5 in 9 objects of 5 classes, cut short
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#2500 BP_Chest_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#2500 BP_Chest_C.List[2]:IntProperty@56 = 4242 at=<#2+8> num=3 anchor=2 stride=4
    Vault#5000 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0)~~" },
    { "threads.value.most.one",
      R"~~(found 5 in 8 objects of 4 classes, cut short
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#2500 BP_Chest_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#2500 BP_Chest_C.List[2]:IntProperty@56 = 4242 at=<#2+8> num=3 anchor=2 stride=4
    Vault#5000 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0)~~" },
    { "threads.value.newest.many",
      R"~~(found 5 in 9 objects of 5 classes, cut short
    Vault#8990 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#8990 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#5+8> num=3 anchor=2 stride=4
    Vault#7000 BP_Chest_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#7000 BP_Chest_C.List[2]:IntProperty@56 = 4242 at=<#4+8> num=3 anchor=2 stride=4
    Vault#5000 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0)~~" },
    { "threads.value.newest.one",
      R"~~(found 5 in 3 objects of 3 classes, cut short
    Vault#8990 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#8990 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#5+8> num=3 anchor=2 stride=4
    Vault#7000 BP_Chest_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#7000 BP_Chest_C.List[2]:IntProperty@56 = 4242 at=<#4+8> num=3 anchor=2 stride=4
    Vault#5000 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0)~~" },
    { "threads.value.one",
      R"~~(found 10 in 9 objects of 5 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#1+8> num=3 anchor=2 stride=4
    Vault#2500 BP_Chest_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#2500 BP_Chest_C.List[2]:IntProperty@56 = 4242 at=<#2+8> num=3 anchor=2 stride=4
    Vault#5000 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#5000 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#3+8> num=3 anchor=2 stride=4
    Vault#7000 BP_Chest_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#7000 BP_Chest_C.List[2]:IntProperty@56 = 4242 at=<#4+8> num=3 anchor=2 stride=4
    Vault#8990 BP_Vault_C.Direct:IntProperty@48 = 4242 at=<Vault+30> anchor=1 mask=0
    Vault#8990 BP_Vault_C.List[2]:IntProperty@56 = 4242 at=<#5+8> num=3 anchor=2 stride=4)~~" },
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
    { "values.any.enum",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:EnumProperty@48 = 242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:EnumProperty@72 = 242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:EnumProperty@80 = 242 at=<Vault+50> anchor=1 flag=1
    Vault#20 BP_Vault_C.List[2]:EnumProperty@96 = 242 at=<#1+2> num=3 anchor=2 stride=1
    Vault#20 BP_Vault_C.Items[1].Part.Inner:EnumProperty@112 = 242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:EnumProperty@128 = 242 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:EnumProperty@208 = 242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:EnumProperty@288 = 242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:EnumProperty@0 = 242 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:EnumProperty@0 = 242 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:EnumProperty@0 = 242 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:EnumProperty@0 = 242 at=<#10+2>)~~" },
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
    { "values.any.wide-enum",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 24000 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:IntProperty@72 = 24000 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@80 = 24000 at=<Vault+50> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@96 = 24000 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@112 = 24000 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@128 = 24000 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@208 = 24000 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@288 = 24000 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:IntProperty@0 = 24000 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:IntProperty@0 = 24000 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:IntProperty@0 = 24000 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 24000 at=<#10+8>)~~" },
    { "values.any.wide-enum.of-its-size",
      R"~~(found 12 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int64Property@72 = -4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@80 = -4242424242 at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@112 = -4242424242 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@128 = -4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@144 = -4242424242 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@224 = -4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@304 = -4242424242 at=<#5+30> num=3 anchor=3 stride=24
    Vault#20 BP_Vault_C.Parts[2].Inner:Int64Property@0 = -4242424242 at=<#6+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Int64Property@0 = -4242424242 at=<#7+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Int64Property@0 = -4242424242 at=<#8+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -4242424242 at=<#10+10>)~~" },
    { "values.any.wide-enum.unsigned",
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
    { "values.enum",
      R"~~(found 0 in 5 objects of 0 classes)~~" },
    { "values.enum.deep",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "values.fixed-array",
      R"~~(found 2 in 5 objects of 3 classes
    Row#20 BP_Row_C.Stats[0]:IntProperty@48 = 4242 at=<Row+30> anchor=1 mask=0
    Row#20 BP_Row_C.Stats[2]:IntProperty@56 = 4242 at=<Row+38> anchor=1 mask=0)~~" },
    { "values.fixed-array.again",
      R"~~(
  then found 2 in 5 objects of 1 classes
    Shelf#20 BP_Shelf_C.Stats[2]:IntProperty@56 = 4243 at=<Shelf+38> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Kits[2].Count:IntProperty@96 = 4243 at=<Shelf+60> anchor=1 mask=0)~~" },
    { "values.fixed-array.beside",
      R"~~(
  found 2 in 5 objects of 1 classes
    Raw#20 BP_Raw_C.Slots[1].Count:IntProperty@2096 = 4242 at=<#1+18> num=2 anchor=2 stride=24 mask=0
    Raw#20 BP_Raw_C.Bag[1]:IntProperty@2112 = 4242 at=<#2+4> num=2 anchor=2 stride=4
  found 2 in 5 objects of 1 classes
    Raw#20 BP_Raw_C.Slots[1].Count:IntProperty@2096 = 4242 at=<#1+18> num=2 anchor=2 stride=24 mask=0
    Raw#20 BP_Raw_C.Bag[1]:IntProperty@2112 = 4242 at=<#2+4> num=2 anchor=2 stride=4)~~" },
    { "values.fixed-array.every",
      R"~~(found 5 in 5 objects of 1 classes
    Shelf#20 BP_Shelf_C.Stats[2]:IntProperty@56 = 4242 at=<Shelf+38> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Kits[2].Count:IntProperty@96 = 4242 at=<Shelf+60> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Bags[1][1]:IntProperty@152 = 4242 at=<#1+4> num=3 anchor=2 stride=4
    Shelf#20 BP_Shelf_C.Lines[1].Vals[2]:IntProperty@168 = 4242 at=<#2+14> num=2 anchor=2 stride=12 intra=8 mask=0
    Shelf#20 BP_Shelf_C.Last:IntProperty@216 = 4242 at=<Shelf+D8> anchor=1 mask=0)~~" },
    { "values.fixed-array.every.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Shelf#20 BP_Shelf_C.Stats[2]:IntProperty@56 = 4242 at=<Shelf+38> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Kits[2].Count:IntProperty@96 = 4242 at=<Shelf+60> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Bags[1][1]:IntProperty@152 = 4242 at=<#1+4> num=3 anchor=2 stride=4
    Shelf#20 BP_Shelf_C.Lines[1].Vals[2]:IntProperty@168 = 4242 at=<#2+14> num=2 anchor=2 stride=12 intra=8 mask=0
    Shelf#20 BP_Shelf_C.Last:IntProperty@216 = 4242 at=<Shelf+D8> anchor=1 mask=0)~~" },
    { "values.fixed-array.every.deep.one-by-one",
      R"~~(found 5 in 5 objects of 1 classes
    Shelf#20 BP_Shelf_C.Stats[2]:IntProperty@56 = 4242 at=<Shelf+38> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Kits[2].Count:IntProperty@96 = 4242 at=<Shelf+60> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Bags[1][1]:IntProperty@152 = 4242 at=<#1+4> num=3 anchor=2 stride=4
    Shelf#20 BP_Shelf_C.Lines[1].Vals[2]:IntProperty@168 = 4242 at=<#2+14> num=2 anchor=2 stride=12 intra=8 mask=0
    Shelf#20 BP_Shelf_C.Last:IntProperty@216 = 4242 at=<Shelf+D8> anchor=1 mask=0)~~" },
    { "values.fixed-array.every.one-by-one",
      R"~~(found 5 in 5 objects of 1 classes
    Shelf#20 BP_Shelf_C.Stats[2]:IntProperty@56 = 4242 at=<Shelf+38> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Kits[2].Count:IntProperty@96 = 4242 at=<Shelf+60> anchor=1 mask=0
    Shelf#20 BP_Shelf_C.Bags[1][1]:IntProperty@152 = 4242 at=<#1+4> num=3 anchor=2 stride=4
    Shelf#20 BP_Shelf_C.Lines[1].Vals[2]:IntProperty@168 = 4242 at=<#2+14> num=2 anchor=2 stride=12 intra=8 mask=0
    Shelf#20 BP_Shelf_C.Last:IntProperty@216 = 4242 at=<Shelf+D8> anchor=1 mask=0)~~" },
    { "values.fixed-array.ill-told",
      R"~~(found 1 in 5 objects of 1 classes
    Row#20 BP_Row_C.Stats:IntProperty@48 = 4242 at=<Row+30> anchor=1 mask=0)~~" },
    { "values.fixed-array.long",
      R"~~(
  1024: found 7 in 5 objects of 1 classes
    Long#20 BP_Long1024_C.Long0[1022]:IntProperty@4136 = 4242 at=<Long+1028> anchor=1 mask=0
    Long#20 BP_Long1024_C.Long0[1023]:IntProperty@4140 = 4242 at=<Long+102C> anchor=1 mask=0
    Long#20 BP_Long1024_C.Long1[1022]:IntProperty@8232 = 4242 at=<Long+2028> anchor=1 mask=0
    Long#20 BP_Long1024_C.Long1[1023]:IntProperty@8236 = 4242 at=<Long+202C> anchor=1 mask=0
    Long#20 BP_Long1024_C.Long2[1022]:IntProperty@12328 = 4242 at=<Long+3028> anchor=1 mask=0
    Long#20 BP_Long1024_C.Long2[1023]:IntProperty@12332 = 4242 at=<Long+302C> anchor=1 mask=0
    Long#20 BP_Long1024_C.Last:IntProperty@20528 = 4242 at=<Long+5030> anchor=1 mask=0
  1025: found 7 in 5 objects of 1 classes
    Long#20 BP_Long1025_C.Long0[1022]:IntProperty@4136 = 4242 at=<Long+1028> anchor=1 mask=0
    Long#20 BP_Long1025_C.Long0[1023]:IntProperty@4140 = 4242 at=<Long+102C> anchor=1 mask=0
    Long#20 BP_Long1025_C.Long1[1022]:IntProperty@8236 = 4242 at=<Long+202C> anchor=1 mask=0
    Long#20 BP_Long1025_C.Long1[1023]:IntProperty@8240 = 4242 at=<Long+2030> anchor=1 mask=0
    Long#20 BP_Long1025_C.Long2[1022]:IntProperty@12336 = 4242 at=<Long+3030> anchor=1 mask=0
    Long#20 BP_Long1025_C.Long2[1023]:IntProperty@12340 = 4242 at=<Long+3034> anchor=1 mask=0
    Long#20 BP_Long1025_C.Last:IntProperty@20548 = 4242 at=<Long+5044> anchor=1 mask=0)~~" },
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
    { "values.many-fields",
      R"~~(
 3998 ahead: found 2 in 5 objects of 1 classes
    Many#20 BP_Many_C.Last:IntProperty@52 = 4242 at=<Many+34> anchor=1 mask=0
    Many#20 BP_Many_C.List[0]:IntProperty@56 = 4242 at=<#1> num=1 anchor=2 stride=4
 3999 ahead: found 1 in 5 objects of 1 classes
    Many#20 BP_Many_C.Last:IntProperty@52 = 4242 at=<Many+34> anchor=1 mask=0
 4000 ahead: found 0 in 5 objects of 1 classes)~~" },
    { "values.many-fields.one-by-one",
      R"~~(
 3998 ahead: found 2 in 5 objects of 1 classes
    Many#20 BP_Many_C.Last:IntProperty@52 = 4242 at=<Many+34> anchor=1 mask=0
    Many#20 BP_Many_C.List[0]:IntProperty@56 = 4242 at=<#1> num=1 anchor=2 stride=4
 3999 ahead: found 1 in 5 objects of 1 classes
    Many#20 BP_Many_C.Last:IntProperty@52 = 4242 at=<Many+34> anchor=1 mask=0
 4000 ahead: found 0 in 5 objects of 1 classes)~~" },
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
    { "values.no-vector",
      R"~~(found 0 in 5 objects of 0 classes)~~" },
    { "values.no-vector.deep",
      R"~~(found 0 in 5 objects of 1 classes)~~" },
    { "values.rotator",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 10, 20, 30 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Outer.Middle.Inner:StructProperty@80 = 10, 20, 30 at=<Vault+50> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@96 = 10, 20, 30 at=<Vault+60> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@128 = 10, 20, 30 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@144 = 10, 20, 30 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@160 = 10, 20, 30 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@240 = 10, 20, 30 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@320 = 10, 20, 30 at=<#5+40> num=3 anchor=3 stride=32 width=12)~~" },
    { "values.rotator [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 10, 20, 30 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Outer.Middle.Inner:StructProperty@80 = 10, 20, 30 at=<Vault+50> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 10, 20, 30 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@112 = 10, 20, 30 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 10, 20, 30 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 10, 20, 30 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 10, 20, 30 at=<#5+40> num=3 anchor=3 stride=32 width=12)~~" },
    { "values.rotator.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 10, 20, 30 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Parts[2].Inner:StructProperty@0 = 10, 20, 30 at=<#1+48> mask=0 width=12
    Vault#20 BP_Vault_C.Stock[2].Inner:StructProperty@0 = 10, 20, 30 at=<#2+60> mask=0 width=12
    Vault#20 BP_Vault_C.Known.Key[2].Inner:StructProperty@0 = 10, 20, 30 at=<#3+58> mask=0 width=12
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 10, 20, 30 at=<#5+18> width=12)~~" },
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
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Outer.Middle.Inner:StructProperty@80 = 1, 2, 3 at=<Vault+50> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Maybe:StructProperty@96 = 1, 2, 3 at=<Vault+60> anchor=1 width=12 flag=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@128 = 1, 2, 3 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@144 = 1, 2, 3 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@160 = 1, 2, 3 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@240 = 1, 2, 3 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@320 = 1, 2, 3 at=<#5+40> num=3 anchor=3 stride=32 width=12)~~" },
    { "values.vector [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Outer.Middle.Inner:StructProperty@80 = 1, 2, 3 at=<Vault+50> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.List[2]:StructProperty@96 = 1, 2, 3 at=<#1+18> num=3 anchor=2 stride=12 width=12
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@112 = 1, 2, 3 at=<#2+30> num=3 anchor=2 stride=32 intra=16 mask=0 width=12
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@128 = 1, 2, 3 at=<#3+28> num=3 anchor=3 stride=20 width=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@208 = 1, 2, 3 at=<#4+48> num=3 anchor=3 stride=32 intra=8 width=12
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@288 = 1, 2, 3 at=<#5+40> num=3 anchor=3 stride=32 width=12)~~" },
    { "values.vector.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=12
    Vault#20 BP_Vault_C.Parts[2].Inner:StructProperty@0 = 1, 2, 3 at=<#1+48> mask=0 width=12
    Vault#20 BP_Vault_C.Stock[2].Inner:StructProperty@0 = 1, 2, 3 at=<#2+60> mask=0 width=12
    Vault#20 BP_Vault_C.Known.Key[2].Inner:StructProperty@0 = 1, 2, 3 at=<#3+58> mask=0 width=12
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 3 at=<#5+18> width=12)~~" },
    { "values.vector.held",
      R"~~(found 7 in 5 objects of 1 classes
    Trip#20 BP_Trip_C.Places[0].Translation:StructProperty@64 = 1, 2, 3 at=<Trip+40> anchor=1 mask=0 width=12
    Trip#20 BP_Trip_C.Places[1].Translation:StructProperty@96 = 1, 2, 3 at=<Trip+60> anchor=1 mask=0 width=12
    Trip#20 BP_Trip_C.Seen[1].Translation:StructProperty@112 = 1, 2, 3 at=<#1+30> num=2 anchor=2 stride=32 intra=16 mask=0 width=12
    Trip#20 BP_Trip_C.Routes[1].Start:StructProperty@128 = 1, 2, 3 at=<#2+90> num=2 anchor=2 stride=144 mask=0 width=12
    Trip#20 BP_Trip_C.Routes[1].Stops[1]:StructProperty@0 = 1, 2, 3 at=<#3+C> width=12
    Trip#20 BP_Trip_C.Routes[1].ByNumber.Value[0]:StructProperty@0 = 1, 2, 3 at=<#4+8> width=12
    Trip#20 BP_Trip_C.Routes[1].Bends[1].Place.Translation:StructProperty@0 = 1, 2, 3 at=<#5+90> mask=0 width=12
  then found 7 in 7 objects of 1 classes
    Trip#20 BP_Trip_C.Places[0].Translation:StructProperty@64 = 1, 2, 4 at=<Trip+40> anchor=1 mask=0 width=12
    Trip#20 BP_Trip_C.Places[1].Translation:StructProperty@96 = 1, 2, 4 at=<Trip+60> anchor=1 mask=0 width=12
    Trip#20 BP_Trip_C.Seen[1].Translation:StructProperty@112 = 1, 2, 4 at=<#1+30> num=2 anchor=2 stride=32 intra=16 mask=0 width=12
    Trip#20 BP_Trip_C.Routes[1].Start:StructProperty@128 = 1, 2, 4 at=<#2+90> num=2 anchor=2 stride=144 mask=0 width=12
    Trip#20 BP_Trip_C.Routes[1].Stops[1]:StructProperty@0 = 1, 2, 4 at=<#3+C> width=12
    Trip#20 BP_Trip_C.Routes[1].ByNumber.Value[0]:StructProperty@0 = 1, 2, 4 at=<#4+8> width=12
    Trip#20 BP_Trip_C.Routes[1].Bends[1].Place.Translation:StructProperty@0 = 1, 2, 4 at=<#5+90> mask=0 width=12)~~" },
    { "values.vector.held.deep",
      R"~~(found 7 in 5 objects of 1 classes
    Trip#20 BP_Trip_C.Places[0].Translation:StructProperty@64 = 1, 2, 3 at=<Trip+40> anchor=1 mask=0 width=12
    Trip#20 BP_Trip_C.Places[1].Translation:StructProperty@96 = 1, 2, 3 at=<Trip+60> anchor=1 mask=0 width=12
    Trip#20 BP_Trip_C.Seen[1].Translation:StructProperty@112 = 1, 2, 3 at=<#1+30> num=2 anchor=2 stride=32 intra=16 mask=0 width=12
    Trip#20 BP_Trip_C.Routes[1].Start:StructProperty@128 = 1, 2, 3 at=<#2+90> num=2 anchor=2 stride=144 mask=0 width=12
    Trip#20 BP_Trip_C.Routes[1].Stops[1]:StructProperty@0 = 1, 2, 3 at=<#3+C> width=12
    Trip#20 BP_Trip_C.Routes[1].ByNumber.Value[0]:StructProperty@0 = 1, 2, 3 at=<#4+8> width=12
    Trip#20 BP_Trip_C.Routes[1].Bends[1].Place.Translation:StructProperty@0 = 1, 2, 3 at=<#5+90> mask=0 width=12
  then found 7 in 7 objects of 1 classes
    Trip#20 BP_Trip_C.Places[0].Translation:StructProperty@64 = 1, 2, 4 at=<Trip+40> anchor=1 mask=0 width=12
    Trip#20 BP_Trip_C.Places[1].Translation:StructProperty@96 = 1, 2, 4 at=<Trip+60> anchor=1 mask=0 width=12
    Trip#20 BP_Trip_C.Seen[1].Translation:StructProperty@112 = 1, 2, 4 at=<#1+30> num=2 anchor=2 stride=32 intra=16 mask=0 width=12
    Trip#20 BP_Trip_C.Routes[1].Start:StructProperty@128 = 1, 2, 4 at=<#2+90> num=2 anchor=2 stride=144 mask=0 width=12
    Trip#20 BP_Trip_C.Routes[1].Stops[1]:StructProperty@0 = 1, 2, 4 at=<#3+C> width=12
    Trip#20 BP_Trip_C.Routes[1].ByNumber.Value[0]:StructProperty@0 = 1, 2, 4 at=<#4+8> width=12
    Trip#20 BP_Trip_C.Routes[1].Bends[1].Place.Translation:StructProperty@0 = 1, 2, 4 at=<#5+90> mask=0 width=12)~~" },
    { "values.wide-enum",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 24000 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:IntProperty@72 = 24000 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:IntProperty@80 = 24000 at=<Vault+50> anchor=1 flag=4
    Vault#20 BP_Vault_C.List[2]:IntProperty@96 = 24000 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@112 = 24000 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@128 = 24000 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@208 = 24000 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@288 = 24000 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.wide-enum [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 24000 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:IntProperty@72 = 24000 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:IntProperty@80 = 24000 at=<#1+8> num=3 anchor=2 stride=4
    Vault#20 BP_Vault_C.Items[1].Part.Inner:IntProperty@96 = 24000 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:IntProperty@112 = 24000 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:IntProperty@192 = 24000 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:IntProperty@272 = 24000 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.wide-enum.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:IntProperty@48 = 24000 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:IntProperty@0 = 24000 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:IntProperty@0 = 24000 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:IntProperty@0 = 24000 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:IntProperty@0 = 24000 at=<#5+8>)~~" },
    { "values.wide-enum.of-its-size",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int64Property@72 = -4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:Int64Property@80 = -4242424242 at=<Vault+50> anchor=1 flag=8
    Vault#20 BP_Vault_C.List[2]:Int64Property@112 = -4242424242 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@128 = -4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@144 = -4242424242 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@224 = -4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@304 = -4242424242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.wide-enum.of-its-size [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:Int64Property@72 = -4242424242 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:Int64Property@80 = -4242424242 at=<#1+10> num=3 anchor=2 stride=8
    Vault#20 BP_Vault_C.Items[1].Part.Inner:Int64Property@96 = -4242424242 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:Int64Property@112 = -4242424242 at=<#3+20> num=3 anchor=3 stride=16
    Vault#20 BP_Vault_C.ByNumber.Value[2]:Int64Property@192 = -4242424242 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:Int64Property@272 = -4242424242 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.wide-enum.of-its-size.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:Int64Property@48 = -4242424242 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:Int64Property@0 = -4242424242 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:Int64Property@0 = -4242424242 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:Int64Property@0 = -4242424242 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:Int64Property@0 = -4242424242 at=<#5+10>)~~" },
    { "values.wide-enum.unsigned",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt16Property@48 = 42424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt16Property@72 = 42424 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.Maybe:UInt16Property@80 = 42424 at=<Vault+50> anchor=1 flag=2
    Vault#20 BP_Vault_C.List[2]:UInt16Property@96 = 42424 at=<#1+4> num=3 anchor=2 stride=2
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt16Property@112 = 42424 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt16Property@128 = 42424 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt16Property@208 = 42424 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt16Property@288 = 42424 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.wide-enum.unsigned [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt16Property@48 = 42424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Outer.Middle.Inner:UInt16Property@72 = 42424 at=<Vault+48> anchor=1 mask=0
    Vault#20 BP_Vault_C.List[2]:UInt16Property@80 = 42424 at=<#1+4> num=3 anchor=2 stride=2
    Vault#20 BP_Vault_C.Items[1].Part.Inner:UInt16Property@96 = 42424 at=<#2+28> num=3 anchor=2 stride=24 intra=16 mask=0
    Vault#20 BP_Vault_C.Bag[2]:UInt16Property@112 = 42424 at=<#3+18> num=3 anchor=3 stride=12
    Vault#20 BP_Vault_C.ByNumber.Value[2]:UInt16Property@192 = 42424 at=<#4+38> num=3 anchor=3 stride=24 intra=8
    Vault#20 BP_Vault_C.OfNumber.Key[2]:UInt16Property@272 = 42424 at=<#5+30> num=3 anchor=3 stride=24)~~" },
    { "values.wide-enum.unsigned.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:UInt16Property@48 = 42424 at=<Vault+30> anchor=1 mask=0
    Vault#20 BP_Vault_C.Parts[2].Inner:UInt16Property@0 = 42424 at=<#1+38> mask=0
    Vault#20 BP_Vault_C.Stock[2].Inner:UInt16Property@0 = 42424 at=<#2+50> mask=0
    Vault#20 BP_Vault_C.Known.Key[2].Inner:UInt16Property@0 = 42424 at=<#3+48> mask=0
    Vault#20 BP_Vault_C.Slots[1].Held[2]:UInt16Property@0 = 42424 at=<#5+4>)~~" },
    { "values.wide-vector",
      R"~~(found 8 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Outer.Middle.Inner:StructProperty@88 = 1, 2, 3 at=<Vault+58> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Maybe:StructProperty@112 = 1, 2, 3 at=<Vault+70> anchor=1 width=24 flag=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@176 = 1, 2, 3 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@192 = 1, 2, 3 at=<#2+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@208 = 1, 2, 3 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@288 = 1, 2, 3 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@368 = 1, 2, 3 at=<#5+50> num=3 anchor=3 stride=40 width=24)~~" },
    { "values.wide-vector [U]",
      R"~~(found 7 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Outer.Middle.Inner:StructProperty@88 = 1, 2, 3 at=<Vault+58> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.List[2]:StructProperty@112 = 1, 2, 3 at=<#1+30> num=3 anchor=2 stride=24 width=24
    Vault#20 BP_Vault_C.Items[1].Part.Inner:StructProperty@128 = 1, 2, 3 at=<#2+38> num=3 anchor=2 stride=40 intra=16 mask=0 width=24
    Vault#20 BP_Vault_C.Bag[2]:StructProperty@144 = 1, 2, 3 at=<#3+40> num=3 anchor=3 stride=32 width=24
    Vault#20 BP_Vault_C.ByNumber.Value[2]:StructProperty@224 = 1, 2, 3 at=<#4+58> num=3 anchor=3 stride=40 intra=8 width=24
    Vault#20 BP_Vault_C.OfNumber.Key[2]:StructProperty@304 = 1, 2, 3 at=<#5+50> num=3 anchor=3 stride=40 width=24)~~" },
    { "values.wide-vector.deep",
      R"~~(found 5 in 5 objects of 1 classes
    Vault#20 BP_Vault_C.Direct:StructProperty@48 = 1, 2, 3 at=<Vault+30> anchor=1 mask=0 width=24
    Vault#20 BP_Vault_C.Parts[2].Inner:StructProperty@0 = 1, 2, 3 at=<#1+58> mask=0 width=24
    Vault#20 BP_Vault_C.Stock[2].Inner:StructProperty@0 = 1, 2, 3 at=<#2+70> mask=0 width=24
    Vault#20 BP_Vault_C.Known.Key[2].Inner:StructProperty@0 = 1, 2, 3 at=<#3+68> mask=0 width=24
    Vault#20 BP_Vault_C.Slots[1].Held[2]:StructProperty@0 = 1, 2, 3 at=<#5+30> width=24)~~" },
    { "-", "" },
};
