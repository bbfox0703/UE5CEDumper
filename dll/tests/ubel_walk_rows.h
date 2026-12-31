#pragma once
// Written by ubel_walk_test.cpp (see `Is` in reflection_world.h), read by eye. Not by hand.
static constexpr std::pair<const char*, const char*> kRows[] = {
    { "array.AnsiStrProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='AnsiStrProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] value='One' hex='<#2>0400000004000000'
    el[1] hex='00000000000000000000000000000000')~~" },
    { "array.AnsiStrProperty.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='AnsiStrProperty' elemSize=16 innerProp=<prop It> data=<gone>
    el[0] hex='00000000000000000000000000000000'
    el[1] value='???')~~" },
    { "array.AnsiStrProperty.wrong-size",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='AnsiStrProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Two' hex='<#2>0400000004000000')~~" },
    { "array.AssetClassProperty [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000003 00000005' count=3 inner='AssetClassProperty' elemSize=32 innerProp=<prop It> data=<#1>
    el[0] value='/Game/Map.Map' hex='00000000000000000000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='(none)' hex='00000000000000000000000000000000')~~" },
    { "array.AssetClassProperty.gone [U]",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='AssetClassProperty' elemSize=32 innerProp=<prop It> data=<gone>
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='???')~~" },
    { "array.AssetClassProperty.wrong-size [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='AssetClassProperty' elemSize=32 innerProp=<prop It> data=<#1>
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map.Map' hex='00000000000000000000000000000000')~~" },
    { "array.AssetObjectProperty [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000003 00000005' count=3 inner='AssetObjectProperty' elemSize=32 innerProp=<prop It> data=<#1>
    el[0] value='/Game/Map.Map' hex='00000000000000000000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='(none)' hex='00000000000000000000000000000000')~~" },
    { "array.AssetObjectProperty.gone [U]",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='AssetObjectProperty' elemSize=32 innerProp=<prop It> data=<gone>
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='???')~~" },
    { "array.AssetObjectProperty.wrong-size [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='AssetObjectProperty' elemSize=32 innerProp=<prop It> data=<#1>
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map.Map' hex='00000000000000000000000000000000')~~" },
    { "array.BoolProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='BoolProperty' elemSize=1 innerProp=<prop It> data=<#1>
    el[0] value='true' hex='FE'
    el[1] value='true' hex='40')~~" },
    { "array.ByteProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='ByteProperty' elemSize=1 innerProp=<prop It> data=<#1>
    el[0] value='254' hex='FE'
    el[1] value='64' hex='40')~~" },
    { "array.ClassProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='ClassProperty' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='null' hex='0000000000000000'
    el[2] value='None (BP_Hero_C)' hex='<None>' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[3] value='Orphan' hex='<Orphan>' ptr=<Orphan> ptrName='Orphan')~~" },
    { "array.DoubleProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='DoubleProperty' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='FE00000000000000'
    el[1] value='2' hex='0000000000000040')~~" },
    { "array.FloatProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='FloatProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='FE000000'
    el[1] value='2' hex='00000040')~~" },
    { "array.Int16Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='Int16Property' elemSize=2 innerProp=<prop It> data=<#1>
    el[0] value='254' hex='FE00'
    el[1] value='16384' hex='0040')~~" },
    { "array.Int64Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='Int64Property' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='254' hex='FE00000000000000'
    el[1] value='4611686018427387904' hex='0000000000000040')~~" },
    { "array.Int8Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='Int8Property' elemSize=1 innerProp=<prop It> data=<#1>
    el[0] value='-2' hex='FE'
    el[1] value='64' hex='40')~~" },
    { "array.MulticastDelegateProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000007 00000009' count=7 inner='MulticastDelegateProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] value='(1 binding) [Hero::On0]' hex='<#2>0100000001000000'
    el[1] value='(0 bindings)' hex='00000000000000000000000000000000'
    el[2] value='(4 bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, Hero::On3]' hex='<#3>0400000004000000'
    el[3] value='(6 bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, Hero::On3, ...]' hex='<#4>0600000006000000'
    el[4] value='(2 bindings)' hex='<#5>0200000002000000'
    el[5] value='(2 bindings)' hex='<gone>0200000002000000'
    el[6] value='???' hex='????????????????????????????????')~~" },
    { "array.MulticastDelegateProperty.checked",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='MulticastDelegateProperty' elemSize=24 innerProp=<prop It> data=<#1>
    el[0] value='(1 binding) [Hero::On0]' hex='0000000000000000 <#2>0100000001000000'
    el[1] value='(2 bindings) [Hero::On0, Dying::On1 [garbage]]' hex='0000000000000000 <#3>0200000002000000')~~" },
    { "array.MulticastDelegateProperty.checked.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='MulticastDelegateProperty' elemSize=24 innerProp=<prop It> data=<gone>
    el[0] value='(0 bindings)' hex='0000000000000000 00000000000000000000000000000000'
    el[1] value='???' hex='???????????????? ????????????????????????????????')~~" },
    { "array.MulticastDelegateProperty.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='MulticastDelegateProperty' elemSize=16 innerProp=<prop It> data=<gone>
    el[0] value='(0 bindings)' hex='00000000000000000000000000000000'
    el[1] value='???' hex='????????????????????????????????')~~" },
    { "array.MulticastDelegateProperty.odd-size",
      R"~~(It:ArrayProperty@30/16 typed='(multicast array — unexpected multicast element size 20, not read)' hex='<#1> 00000002 00000004' count=2 inner='MulticastDelegateProperty' elemSize=20 innerProp=<prop It> data=<#1>)~~" },
    { "array.MulticastInlineDelegateProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000007 00000009' count=7 inner='MulticastInlineDelegateProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] value='(1 binding) [Hero::On0]' hex='<#2>0100000001000000'
    el[1] value='(0 bindings)' hex='00000000000000000000000000000000'
    el[2] value='(4 bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, Hero::On3]' hex='<#3>0400000004000000'
    el[3] value='(6 bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, Hero::On3, ...]' hex='<#4>0600000006000000'
    el[4] value='(2 bindings)' hex='<#5>0200000002000000'
    el[5] value='(2 bindings)' hex='<gone>0200000002000000'
    el[6] value='???' hex='????????????????????????????????')~~" },
    { "array.MulticastInlineDelegateProperty.checked",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='MulticastInlineDelegateProperty' elemSize=24 innerProp=<prop It> data=<#1>
    el[0] value='(1 binding) [Hero::On0]' hex='0000000000000000 <#2>0100000001000000'
    el[1] value='(2 bindings) [Hero::On0, Dying::On1 [garbage]]' hex='0000000000000000 <#3>0200000002000000')~~" },
    { "array.MulticastInlineDelegateProperty.checked.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='MulticastInlineDelegateProperty' elemSize=24 innerProp=<prop It> data=<gone>
    el[0] value='(0 bindings)' hex='0000000000000000 00000000000000000000000000000000'
    el[1] value='???' hex='???????????????? ????????????????????????????????')~~" },
    { "array.MulticastInlineDelegateProperty.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='MulticastInlineDelegateProperty' elemSize=16 innerProp=<prop It> data=<gone>
    el[0] value='(0 bindings)' hex='00000000000000000000000000000000'
    el[1] value='???' hex='????????????????????????????????')~~" },
    { "array.MulticastInlineDelegateProperty.odd-size",
      R"~~(It:ArrayProperty@30/16 typed='(multicast array — unexpected multicast element size 20, not read)' hex='<#1> 00000002 00000004' count=2 inner='MulticastInlineDelegateProperty' elemSize=20 innerProp=<prop It> data=<#1>)~~" },
    { "array.ObjectProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='ObjectProperty' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='null' hex='0000000000000000'
    el[2] value='None (BP_Hero_C)' hex='<None>' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[3] value='Orphan' hex='<Orphan>' ptr=<Orphan> ptrName='Orphan')~~" },
    { "array.SoftClassProperty.4.22 [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000006 00000008' count=6 inner='SoftClassProperty' elemSize=40 innerProp=<prop It> data=<#1> softName=8 softPath=16
    el[0] value='/Game/Map' hex='07000000460000000000000000000000' raw=4 ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='(none)' hex='00000000000000000000000000000000'
    el[2] value='Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[3] value='Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[4] value='None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[5] value='(none)' hex='07000000470000000000000000000000')~~" },
    { "array.SoftClassProperty.5.2",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000006 00000008' count=6 inner='SoftClassProperty' elemSize=48 innerProp=<prop It> data=<#1> softName=8 softTop softPath=16
    el[0] value='/Game/Map.Map' hex='07000000460000000000000000000000' raw=4 ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='(none)' hex='00000000000000000000000000000000'
    el[2] value='Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[3] value='Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[4] value='None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[5] value='(none)' hex='07000000470000000000000000000000')~~" },
    { "array.SoftClassProperty.5.4",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000006 00000008' count=6 inner='SoftClassProperty' elemSize=40 innerProp=<prop It> data=<#1> softName=8 softTop softPath=8
    el[0] value='/Game/Map.Map' hex='07000000460000000400000000000000' raw=4 ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='(none)' hex='00000000000000000000000000000000'
    el[2] value='Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[3] value='Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[4] value='None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[5] value='(none)' hex='07000000470000000000000000000000')~~" },
    { "array.SoftClassProperty.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='SoftClassProperty' elemSize=40 innerProp=<prop It> data=<gone> softName=8 softTop softPath=8
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "array.SoftClassProperty.gone [U]",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='SoftClassProperty' elemSize=40 innerProp=<prop It> data=<gone> softName=8 softPath=16
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "array.SoftClassProperty.wrong-size",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='SoftClassProperty' innerProp=<prop It> data=<#1> softName=8 softTop softPath=8
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map./Game/Other' hex='00000000000000000400000000000000' raw=4)~~" },
    { "array.SoftClassProperty.wrong-size [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='SoftClassProperty' innerProp=<prop It> data=<#1> softName=8 softPath=16
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Other' hex='00000000000000000400000000000000' raw=8)~~" },
    { "array.SoftObjectProperty.4.22 [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000006 00000008' count=6 inner='SoftObjectProperty' elemSize=40 innerProp=<prop It> data=<#1> softName=8 softPath=16
    el[0] value='/Game/Map' hex='07000000460000000000000000000000' raw=4 ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='(none)' hex='00000000000000000000000000000000'
    el[2] value='Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[3] value='Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[4] value='None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[5] value='(none)' hex='07000000470000000000000000000000')~~" },
    { "array.SoftObjectProperty.5.2",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000006 00000008' count=6 inner='SoftObjectProperty' elemSize=48 innerProp=<prop It> data=<#1> softName=8 softTop softPath=16
    el[0] value='/Game/Map.Map' hex='07000000460000000000000000000000' raw=4 ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='(none)' hex='00000000000000000000000000000000'
    el[2] value='Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[3] value='Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[4] value='None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[5] value='(none)' hex='07000000470000000000000000000000')~~" },
    { "array.SoftObjectProperty.5.4",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000006 00000008' count=6 inner='SoftObjectProperty' elemSize=40 innerProp=<prop It> data=<#1> softName=8 softTop softPath=8
    el[0] value='/Game/Map.Map' hex='07000000460000000400000000000000' raw=4 ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='(none)' hex='00000000000000000000000000000000'
    el[2] value='Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[3] value='Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[4] value='None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[5] value='(none)' hex='07000000470000000000000000000000')~~" },
    { "array.SoftObjectProperty.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='SoftObjectProperty' elemSize=40 innerProp=<prop It> data=<gone> softName=8 softTop softPath=8
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "array.SoftObjectProperty.gone [U]",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='SoftObjectProperty' elemSize=40 innerProp=<prop It> data=<gone> softName=8 softPath=16
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "array.SoftObjectProperty.wrong-size",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='SoftObjectProperty' innerProp=<prop It> data=<#1> softName=8 softTop softPath=8
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map./Game/Other' hex='00000000000000000400000000000000' raw=4)~~" },
    { "array.SoftObjectProperty.wrong-size [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='SoftObjectProperty' innerProp=<prop It> data=<#1> softName=8 softPath=16
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Other' hex='00000000000000000400000000000000' raw=8)~~" },
    { "array.StrProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='StrProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] value='One' hex='<#2>0400000004000000'
    el[1] hex='00000000000000000000000000000000')~~" },
    { "array.StrProperty.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='StrProperty' elemSize=16 innerProp=<prop It> data=<gone>
    el[0] hex='00000000000000000000000000000000'
    el[1] value='???')~~" },
    { "array.StrProperty.wrong-size",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='StrProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Two' hex='<#2>0400000004000000')~~" },
    { "array.UInt16Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='UInt16Property' elemSize=2 innerProp=<prop It> data=<#1>
    el[0] value='254' hex='FE00'
    el[1] value='16384' hex='0040')~~" },
    { "array.UInt32Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='UInt32Property' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='254' hex='FE000000'
    el[1] value='1073741824' hex='00000040')~~" },
    { "array.UInt64Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='UInt64Property' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='254' hex='FE00000000000000'
    el[1] value='4611686018427387904' hex='0000000000000040')~~" },
    { "array.Utf8StrProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='Utf8StrProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] value='One' hex='<#2>0400000004000000'
    el[1] hex='00000000000000000000000000000000')~~" },
    { "array.Utf8StrProperty.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='Utf8StrProperty' elemSize=16 innerProp=<prop It> data=<gone>
    el[0] hex='00000000000000000000000000000000'
    el[1] value='???')~~" },
    { "array.Utf8StrProperty.wrong-size",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='Utf8StrProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Two' hex='<#2>0400000004000000')~~" },
    { "array.byte-enum",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='ByteProperty' elemSize=1 innerProp=<prop It> data=<#1> elemEnum=<EColor>
    elemEntry EColor::Red=0
    elemEntry EColor::Green=1
    elemEntry EColor::MAX=255
    el[0] value='EColor::Red' hex='00' enum='EColor::Red'
    el[1] value='EColor::Green' hex='01' enum='EColor::Green' raw=1)~~" },
    { "array.cut-short",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000005 00000007' count=5 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='00000000'
    el[1] value='1' hex='01000000')~~" },
    { "array.delegate",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000005 00000007' count=5 inner='DelegateProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] value='Hero::OnHit' hex='07000000460000000800000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='(unbound)' hex='00000000000000000000000000000000'
    el[2] value='(stale)::OnDone' hex='07000000470000000900000000000000'
    el[3] value='Dying::OnHit [garbage]' hex='08000000500000000800000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[4] value='None::OnHit' hex='090000005A0000000800000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C')~~" },
    { "array.delegate.checked",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='DelegateProperty' elemSize=24 innerProp=<prop It> data=<#1> elemPad=8
    el[0] value='Hero::OnHit' hex='0000000000000000 07000000460000000800000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Hero::OnDone' hex='0000000000000000 07000000460000000900000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "array.delegate.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='DelegateProperty' elemSize=16 innerProp=<prop It> data=<gone>
    el[0] value='(unbound)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "array.delegate.odd-size",
      R"~~(It:ArrayProperty@30/16 typed='(delegate array — unexpected FScriptDelegate element size 20, not read)' hex='<#1> 00000002 00000004' count=2 inner='DelegateProperty' elemSize=20 innerProp=<prop It> data=<#1>)~~" },
    { "array.elements-gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<gone>
    el[0] value='0' hex='00000000'
    el[1] value='???' hex='??'
    el[2] value='???' hex='??')~~" },
    { "array.empty",
      R"~~(It:ArrayProperty@30/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop It>)~~" },
    { "array.empty.reserved",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000000 00000010' count=0 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>)~~" },
    { "array.enum",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000003 00000005' count=3 inner='EnumProperty' elemSize=1 innerProp=<prop It> data=<#1> elemEnum=<EColor>
    elemEntry EColor::Red=0
    elemEntry EColor::Green=1
    elemEntry EColor::MAX=255
    el[0] value='EColor::Green' hex='01' enum='EColor::Green' raw=1
    el[1] value='EColor::MAX' hex='FF' enum='EColor::MAX' raw=255
    el[2] value='9' hex='09' raw=9)~~" },
    { "array.enum.wide",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='EnumProperty' elemSize=2 innerProp=<prop It> data=<#1> elemEnum=<EHigh>
    elemEntry EHigh::Max=65535
    el[0] value='EHigh::Max' hex='FFFF' enum='EHigh::Max' raw=65535
    el[1] value='32769' hex='0180' raw=32769)~~" },
    { "array.fieldpath",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='FieldPathProperty' elemSize=32 innerProp=<prop It> data=<#1>
    el[0] value='Health.BP_Hero_C' hex='00000000000000000000000000000000<#2>0200000002000000'
    el[1] value='a.b.c.d.e.f.g.h (+2 more)' hex='00000000000000000000000000000000<#3>0A0000000A000000'
    el[2] value='(unset)' hex='0000000000000000000000000000000000000000000000000000000000000000'
    el[3] value='Stamina.???' hex='00000000000000000000000000000000<gone>0200000002000000')~~" },
    { "array.fieldpath.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000002 00000002' count=2 inner='FieldPathProperty' elemSize=32 innerProp=<prop It> data=<gone>
    el[0] value='(unset)' hex='0000000000000000000000000000000000000000000000000000000000000000'
    el[1] value='???')~~" },
    { "array.fieldpath.no-path",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000003 00000005' count=3 inner='FieldPathProperty' elemSize=32 innerProp=<prop It> data=<#1>
    el[0] value='???' hex='00000000000000000000000000000000<#2>0100100001001000'
    el[1] value='???' hex='00000000000000000000000000000000<gone>0100000001000000'
    el[2] value='Health.???' hex='00000000000000000000000000000000<half>0200000002000000')~~" },
    { "array.fieldpath.small",
      R"~~(It:ArrayProperty@30/16 typed='(field-path array — FieldPath ElementSize 16 is too small to hold a path, not read)' hex='<#1> 00000001 00000003' count=1 inner='FieldPathProperty' elemSize=16 innerProp=<prop It> data=<#1>)~~" },
    { "array.gone",
      R"~~(It:ArrayProperty@30/16 typed='(TArray — unreadable at +0x30, not read)' count=0 inner='IntProperty' elemSize=4 innerProp=<prop It>)~~" },
    { "array.half-gone",
      R"~~(It:ArrayProperty@30/16 typed='(TArray — unreadable at +0x30, not read)' count=0 inner='IntProperty' elemSize=4 innerProp=<prop It>)~~" },
    { "array.inner-moved.-16",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000001' count=1 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='77' hex='4D000000')~~" },
    { "array.inner-moved.-4",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000001' count=1 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='77' hex='4D000000')~~" },
    { "array.inner-moved.-8",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000001' count=1 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='77' hex='4D000000')~~" },
    { "array.inner-moved.12",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000001' count=1 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='77' hex='4D000000')~~" },
    { "array.inner-moved.12 [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000001' count=1 data=<#1>)~~" },
    { "array.inner-moved.16",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000001' count=1 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='77' hex='4D000000')~~" },
    { "array.inner-moved.4",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000001' count=1 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='77' hex='4D000000')~~" },
    { "array.inner-moved.8",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000001' count=1 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='77' hex='4D000000')~~" },
    { "array.inner-unknown",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000002' count=2 data=<#1>)~~" },
    { "array.int",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000003 00000005' count=3 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='10' hex='0A000000'
    el[1] value='-20' hex='ECFFFFFF'
    el[2] value='30' hex='1E000000')~~" },
    { "array.interface",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='InterfaceProperty' elemSize=16 innerProp=<prop It> data=<#1>
    el[0] value='Hero (BP_Hero_C)' hex='<Hero><Hero+50>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='null' hex='00000000000000000000000000000000'
    el[2] value='None (BP_Hero_C)' hex='<None>0000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[3] value='Orphan' hex='<Orphan>0000000000000000' ptr=<Orphan> ptrName='Orphan')~~" },
    { "array.interface.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='InterfaceProperty' elemSize=16 innerProp=<prop It> data=<gone>
    el[0] value='null' hex='00000000000000000000000000000000'
    el[1] value='???' hex='????????????????????????????????'
    el[2] value='???' hex='????????????????????????????????')~~" },
    { "array.lazy.4.22 [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='LazyObjectProperty' elemSize=28 innerProp=<prop It> data=<#1>
    el[0] value='{00000001-00000002-00000003-00000004} Hero (BP_Hero_C)' hex='07000000460000000000000001000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[2] value='{00000005-00000006-00000007-00000008} Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000005000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[3] value='{00000000-00000000-00000000-00000000} None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C')~~" },
    { "array.lazy.5.4",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='LazyObjectProperty' elemSize=24 innerProp=<prop It> data=<#1>
    el[0] value='{00000001-00000002-00000003-00000004} Hero (BP_Hero_C)' hex='07000000460000000100000002000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[2] value='{00000005-00000006-00000007-00000008} Dying (BP_Hero_C) [garbage]' hex='08000000500000000500000006000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[3] value='{00000000-00000000-00000000-00000000} None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C')~~" },
    { "array.lazy.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='LazyObjectProperty' elemSize=24 innerProp=<prop It> data=<gone>
    el[0] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[1] value='???' hex='????????????????????????????????'
    el[2] value='???' hex='????????????????????????????????')~~" },
    { "array.lazy.gone [U]",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='LazyObjectProperty' elemSize=28 innerProp=<prop It> data=<gone>
    el[0] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[1] value='???' hex='????????????????????????????????'
    el[2] value='???' hex='????????????????????????????????')~~" },
    { "array.lazy.wrong-size",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='LazyObjectProperty' elemSize=24 innerProp=<prop It> data=<#1>
    el[0] value='{00000001-00000002-00000003-00000004} Hero (BP_Hero_C)' hex='07000000460000000100000002000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[2] value='{00000005-00000006-00000007-00000008} Dying (BP_Hero_C) [garbage]' hex='08000000500000000500000006000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[3] value='{00000000-00000000-00000000-00000000} None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C')~~" },
    { "array.lazy.wrong-size [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='LazyObjectProperty' elemSize=28 innerProp=<prop It> data=<#1>
    el[0] value='{00000001-00000002-00000003-00000004} Hero (BP_Hero_C)' hex='07000000460000000000000001000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[2] value='{00000005-00000006-00000007-00000008} Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000005000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[3] value='{00000000-00000000-00000000-00000000} None (BP_Hero_C)' hex='090000005A0000000000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C')~~" },
    { "array.limit.0",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='00000000')~~" },
    { "array.limit.negative",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='00000000')~~" },
    { "array.name",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='NameProperty' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='Sword' hex='0800000000000000' raw=8
    el[1] value='Shield_1' hex='0900000002000000' raw=9)~~" },
    { "array.negative",
      R"~~(It:ArrayProperty@30/16 typed='(TArray — implausible header, not read)' count=0 inner='IntProperty' elemSize=4 innerProp=<prop It>)~~" },
    { "array.no-data",
      R"~~(It:ArrayProperty@30/16 hex='0000000000000000 00000003 00000003' count=3 inner='IntProperty' elemSize=4 innerProp=<prop It>)~~" },
    { "array.no-inner",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000002' count=2 data=<#1>)~~" },
    { "array.nonsense",
      R"~~(It:ArrayProperty@30/16 typed='(TArray — implausible header, not read)' count=0 inner='IntProperty' elemSize=4 innerProp=<prop It>)~~" },
    { "array.object.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='ObjectProperty' elemSize=8 innerProp=<prop It> data=<gone>
    el[0] value='null' hex='0000000000000000'
    el[1] value='???' hex='????????????????'
    el[2] value='???' hex='????????????????')~~" },
    { "array.object.wrong-size",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000004 00000006' count=4 inner='ObjectProperty' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='null' hex='0000000000000000'
    el[2] value='None (BP_Hero_C)' hex='<None>' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[3] value='Orphan' hex='<Orphan>' ptr=<Orphan> ptrName='Orphan')~~" },
    { "array.odd-inner",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='OddProperty' elemSize=24 innerProp=<prop It> data=<#1>)~~" },
    { "array.odd-inner.huge",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000003' count=1 inner='OddProperty' innerProp=<prop It> data=<#1>)~~" },
    { "array.odd-inner.no-size",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='OddProperty' innerProp=<prop It> data=<#1>)~~" },
    { "array.of.ArrayProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='ArrayProperty' elemSize=24 innerProp=<prop It> data=<#1>)~~" },
    { "array.of.MapProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='MapProperty' elemSize=80 innerProp=<prop It> data=<#1>)~~" },
    { "array.of.OptionalProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='OptionalProperty' elemSize=24 innerProp=<prop It> data=<#1>)~~" },
    { "array.of.SetProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='SetProperty' elemSize=80 innerProp=<prop It> data=<#1>)~~" },
    { "array.of.TextProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='TextProperty' elemSize=24 innerProp=<prop It> data=<#1>)~~" },
    { "array.sparse-delegate",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='MulticastSparseDelegateProperty' elemSize=1 innerProp=<prop It> data=<#1>)~~" },
    { "array.struct",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='StructProperty' innerStruct='Vector' elemSize=12 innerProp=<prop It> innerStructAt=<Vector> data=<#1>
    el[0] value='{X=0, Y=0, Z=0}' hex='000000000000000000000000'
      .X:FloatProperty@0/4 value='0'
      .Y:FloatProperty@4/4 value='0'
      .Z:FloatProperty@8/4 value='0'
    el[1] value='{X=1.5000000000, Y=-2, Z=90}' hex='0000C03F000000C00000B442'
      .X:FloatProperty@0/4 value='1.5000000000'
      .Y:FloatProperty@4/4 value='-2'
      .Z:FloatProperty@8/4 value='90')~~" },
    { "array.struct.fieldless",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='StructProperty' innerStruct='Bare' elemSize=12 innerProp=<prop It> innerStructAt=<Bare> data=<#1>)~~" },
    { "array.struct.freed",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000003' count=1 inner='StructProperty' innerStruct='Texts' elemSize=72 innerProp=<prop It> innerStructAt=<Texts> data=<#1>
    el[0] value='{Text=???, Utf8=???, Caption=???, None=(empty)}' hex='<gone>0500000005000000'
      .Text:StrProperty@0/16 value='???'
      .Utf8:Utf8StrProperty@16/16 value='???'
      .Caption:TextProperty@32/24 value='???'
      .None:StrProperty@56/16 value='(empty)')~~" },
    { "array.struct.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='StructProperty' innerStruct='Vector' elemSize=12 innerProp=<prop It> innerStructAt=<Vector> data=<gone>
    el[0] value='{X=0, Y=0, Z=0}' hex='000000000000000000000000'
      .X:FloatProperty@0/4 value='0'
      .Y:FloatProperty@4/4 value='0'
      .Z:FloatProperty@8/4 value='0'
    el[1] value='???'
    el[2] value='???')~~" },
    { "array.struct.kit",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000003' count=1 inner='StructProperty' innerStruct='Kit' elemSize=632 innerProp=<prop It> innerStructAt=<Kit> data=<#1>
    memberEnum at=<EColor> EColor::Red=0 EColor::Green=1 EColor::MAX=255
    el[0] value='{Count=3, Weight=2.5000000000, bOn=true, bRaw=true, Tint=EColor::Green, Shade=EColor::MAX, Plain=6, Place={Vector}, Lost={Struct}, Weak=Hero, Stale=null (stale), Dying=Dying [garbage], NoName=None, Owner=Hero, Nobody=null, Kind=BP_Hero_C, NoName2=None, Iface=Hero, Soft=/Game/Map.Map, SoftNull=(none), Asset=/Game/Map.Map, AssetNull=(none), Lazy={00000001-00000002-00000003-00000004}, Title=Title, TitleNull=(empty), Note=Note, NoteNull=(empty), Note8=Note8, NoteA=NoteA, List=(Array), Table=(Map), Bag=(Set), Tag=Tag_2, Call=0700000046000000, Odd=AA00BB, Nothing=, WrongSize=Hero, WrongWeak=Hero, WrongInt=42}' hex='0300000000002040020101FF06000000'
      .Count:IntProperty@0/4 value='3'
      .Weight:FloatProperty@4/4 value='2.5000000000'
      .bOn:BoolProperty@8/1 value='true'
      .bRaw:BoolProperty@9/1 value='true'
      .Tint:EnumProperty@10/1 value='EColor::Green' enumAt=<EColor>
      .Shade:ByteProperty@11/1 value='EColor::MAX' enumAt=<EColor>
      .Plain:ByteProperty@12/1 value='6'
      .Place:StructProperty@16/12 value='{Vector}'
      .Lost:StructProperty@28/4 value='{Struct}'
      .Weak:WeakObjectProperty@32/8 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Stale:WeakObjectProperty@40/8 value='null (stale)'
      .Dying:WeakObjectProperty@48/8 value='Dying [garbage]' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .NoName:WeakObjectProperty@56/8 value='None' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Owner:ObjectProperty@64/8 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Nobody:ObjectProperty@72/8 value='null'
      .Kind:ClassProperty@80/8 value='BP_Hero_C' ptr=<BP_Hero_C> ptrName='BP_Hero_C' ptrClass='Class' ptrClassAt=<Class>
      .NoName2:ObjectProperty@88/8 value='None' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Iface:InterfaceProperty@96/16 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Soft:SoftObjectProperty@112/40 value='/Game/Map.Map'
      .SoftNull:SoftClassProperty@152/40 value='(none)'
      .Asset:AssetObjectProperty@192/32 value='/Game/Map.Map'
      .AssetNull:AssetClassProperty@224/32 value='(none)'
      .Lazy:LazyObjectProperty@256/24 value='{00000001-00000002-00000003-00000004}'
      .Title:TextProperty@288/24 value='Title'
      .TitleNull:TextProperty@312/24 value='(empty)'
      .Note:StrProperty@336/16 value='Note'
      .NoteNull:StrProperty@352/16 value='(empty)'
      .Note8:Utf8StrProperty@368/16 value='Note8'
      .NoteA:AnsiStrProperty@384/16 value='NoteA'
      .List:ArrayProperty@400/16 value='(Array)'
      .Table:MapProperty@416/80 value='(Map)'
      .Bag:SetProperty@496/80 value='(Set)'
      .Tag:NameProperty@576/8 value='Tag_2'
      .Call:DelegateProperty@584/16 value='0700000046000000'
      .Odd:OddProperty@600/3 value='AA00BB'
      .Nothing:OddProperty@604/0
      .WrongSize:ObjectProperty@608/1 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .WrongWeak:WeakObjectProperty@616/1 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .WrongInt:IntProperty@624/4 value='42')~~" },
    { "array.struct.kit [U]",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000001 00000003' count=1 inner='StructProperty' innerStruct='Kit' elemSize=632 innerProp=<prop It> innerStructAt=<Kit> data=<#1>
    memberEnum at=<EColor> EColor::Red=0 EColor::Green=1 EColor::MAX=255
    el[0] value='{Count=3, Weight=2.5000000000, bOn=true, bRaw=true, Tint=EColor::Green, Shade=EColor::MAX, Plain=6, Place={Vector}, Lost={Struct}, Weak=Hero, Stale=null (stale), Dying=Dying [garbage], NoName=None, Owner=Hero, Nobody=null, Kind=BP_Hero_C, NoName2=None, Iface=Hero, Soft=/Game/Map.Map, SoftNull=(none), Asset=/Game/Map.Map, AssetNull=(none), Lazy={00000001-00000002-00000003-00000004}, Title=Title, TitleNull=(empty), Note=Note, NoteNull=(empty), Note8=Note8, NoteA=NoteA, List=(Array), Table=(Map), Bag=(Set), Tag=Tag_2, Call=0700000046000000, Odd=AA00BB, Nothing=, WrongSize=Hero, WrongWeak=Hero, WrongInt=42}' hex='0300000000002040020101FF06000000'
      .Count:IntProperty@0/4 value='3'
      .Weight:FloatProperty@4/4 value='2.5000000000'
      .bOn:BoolProperty@8/1 value='true'
      .bRaw:BoolProperty@9/1 value='true'
      .Tint:EnumProperty@10/1 value='EColor::Green' enumAt=<EColor>
      .Shade:ByteProperty@11/1 value='EColor::MAX' enumAt=<EColor>
      .Plain:ByteProperty@12/1 value='6'
      .Place:StructProperty@16/12 value='{Vector}'
      .Lost:StructProperty@28/4 value='{Struct}'
      .Weak:WeakObjectProperty@32/8 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Stale:WeakObjectProperty@40/8 value='null (stale)'
      .Dying:WeakObjectProperty@48/8 value='Dying [garbage]' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .NoName:WeakObjectProperty@56/8 value='None' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Owner:ObjectProperty@64/8 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Nobody:ObjectProperty@72/8 value='null'
      .Kind:ClassProperty@80/8 value='BP_Hero_C' ptr=<BP_Hero_C> ptrName='BP_Hero_C' ptrClass='Class' ptrClassAt=<Class>
      .NoName2:ObjectProperty@88/8 value='None' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Iface:InterfaceProperty@96/16 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .Soft:SoftObjectProperty@112/40 value='/Game/Map.Map'
      .SoftNull:SoftClassProperty@152/40 value='(none)'
      .Asset:AssetObjectProperty@192/32 value='/Game/Map.Map'
      .AssetNull:AssetClassProperty@224/32 value='(none)'
      .Lazy:LazyObjectProperty@256/28 value='{00000001-00000002-00000003-00000004}'
      .Title:TextProperty@288/24 value='Title'
      .TitleNull:TextProperty@312/24 value='(empty)'
      .Note:StrProperty@336/16 value='Note'
      .NoteNull:StrProperty@352/16 value='(empty)'
      .Note8:Utf8StrProperty@368/16 value='Note8'
      .NoteA:AnsiStrProperty@384/16 value='NoteA'
      .List:ArrayProperty@400/16 value='(Array)'
      .Table:MapProperty@416/80 value='(Map)'
      .Bag:SetProperty@496/80 value='(Set)'
      .Tag:NameProperty@576/8 value='Tag_2'
      .Call:DelegateProperty@584/16 value='0700000046000000'
      .Odd:OddProperty@600/3 value='AA00BB'
      .Nothing:OddProperty@604/0
      .WrongSize:ObjectProperty@608/1 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .WrongWeak:WeakObjectProperty@616/1 value='Hero' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
      .WrongInt:IntProperty@624/4 value='42')~~" },
    { "array.struct.none",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='StructProperty' elemSize=12 innerProp=<prop It> data=<#1>)~~" },
    { "array.struct.size-from-struct",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='StructProperty' innerStruct='Vector' elemSize=12 innerProp=<prop It> innerStructAt=<Vector> data=<#1>
    el[0] value='{X=0, Y=0, Z=0}' hex='000000000000000000000000'
      .X:FloatProperty@0/4 value='0'
      .Y:FloatProperty@4/4 value='0'
      .Z:FloatProperty@8/4 value='0'
    el[1] value='{X=1.5000000000, Y=-2, Z=90}' hex='0000C03F000000C00000B442'
      .X:FloatProperty@0/4 value='1.5000000000'
      .Y:FloatProperty@4/4 value='-2'
      .Z:FloatProperty@8/4 value='90')~~" },
    { "array.struct.wide",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='StructProperty' innerStruct='Big' elemSize=2048 innerProp=<prop It> innerStructAt=<Big> data=<#1>
    el[0] value='{First=0, Last=0}' hex='00000000000000000000000000000000'
      .First:IntProperty@0/4 value='0'
      .Last:IntProperty@2040/4 value='0'
    el[1] value='{First=5, Last=6}' hex='05000000000000000000000000000000'
      .First:IntProperty@0/4 value='5'
      .Last:IntProperty@2040/4 value='6')~~" },
    { "array.struct.wide-enum",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='StructProperty' innerStruct='Wide' elemSize=8 innerProp=<prop It> innerStructAt=<Wide> data=<#1>
    memberEnum at=<EHigh> EHigh::Max=65535
    el[0] value='{Kind=EHigh::Max, Num=0}' hex='FFFF000000000000'
      .Kind:EnumProperty@0/2 value='EHigh::Max' enumAt=<EHigh>
      .Num:IntProperty@4/4 value='0'
    el[1] value='{Kind=32769, Num=0}' hex='0180000000000000'
      .Kind:EnumProperty@0/2 value='32769' enumAt=<EHigh>
      .Num:IntProperty@4/4 value='0')~~" },
    { "array.weak",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000005 00000007' count=5 inner='WeakObjectProperty' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='Hero (BP_Hero_C)' hex='0000000700000046' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='null' hex='0000000000000000'
    el[2] value='null (stale)' hex='0000000700000047'
    el[3] value='Dying (BP_Hero_C) [garbage]' hex='0000000800000050' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[4] value='None (BP_Hero_C)' hex='000000090000005A' ptr=<None> ptrName='None' ptrClass='BP_Hero_C')~~" },
    { "array.weak.gone",
      R"~~(It:ArrayProperty@30/16 hex='<gone> 00000003 00000003' count=3 inner='WeakObjectProperty' elemSize=8 innerProp=<prop It> data=<gone>
    el[0] value='null' hex='0000000000000000'
    el[1] value='???' hex='????????????????'
    el[2] value='???' hex='????????????????')~~" },
    { "array.wrong-size.BoolProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='BoolProperty' elemSize=1 innerProp=<prop It> data=<#1>
    el[0] value='true' hex='01'
    el[1] value='true' hex='02')~~" },
    { "array.wrong-size.ByteProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='ByteProperty' elemSize=1 innerProp=<prop It> data=<#1>
    el[0] value='1' hex='01'
    el[1] value='2' hex='02')~~" },
    { "array.wrong-size.DoubleProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='DoubleProperty' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='0100000000000000'
    el[1] value='0' hex='0200000000000000')~~" },
    { "array.wrong-size.FloatProperty",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='FloatProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='01000000'
    el[1] value='0' hex='02000000')~~" },
    { "array.wrong-size.Int16Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='Int16Property' elemSize=2 innerProp=<prop It> data=<#1>
    el[0] value='1' hex='0100'
    el[1] value='2' hex='0200')~~" },
    { "array.wrong-size.Int64Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='Int64Property' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='1' hex='0100000000000000'
    el[1] value='2' hex='0200000000000000')~~" },
    { "array.wrong-size.Int8Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='Int8Property' elemSize=1 innerProp=<prop It> data=<#1>
    el[0] value='1' hex='01'
    el[1] value='2' hex='02')~~" },
    { "array.wrong-size.UInt16Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='UInt16Property' elemSize=2 innerProp=<prop It> data=<#1>
    el[0] value='1' hex='0100'
    el[1] value='2' hex='0200')~~" },
    { "array.wrong-size.UInt32Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='UInt32Property' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='1' hex='01000000'
    el[1] value='2' hex='02000000')~~" },
    { "array.wrong-size.UInt64Property",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000002 00000004' count=2 inner='UInt64Property' elemSize=8 innerProp=<prop It> data=<#1>
    el[0] value='1' hex='0100000000000000'
    el[1] value='2' hex='0200000000000000')~~" },
    { "bool.gone",
      R"~~(It:BoolProperty@30/1 typed='(bool — unreadable at +0x30, not read)')~~" },
    { "bool.native",
      R"~~(It:BoolProperty@30/1 typed='true' hex='01' native)~~" },
    { "bool.native.off",
      R"~~(It:BoolProperty@30/1 typed='false' hex='00' native)~~" },
    { "bool.no-layout",
      R"~~(It:BoolProperty@30/1 typed='true' hex='02')~~" },
    { "bool.packed",
      R"~~(It:BoolProperty@30/1 typed='true (bit 2, mask 0x04)' hex='06' bit=2 mask=4)~~" },
    { "bool.packed.off",
      R"~~(It:BoolProperty@30/1 typed='false (bit 2, mask 0x04)' hex='FB' bit=2 mask=4)~~" },
    { "bool.packed.second-byte",
      R"~~(It:BoolProperty@30/1 typed='true (bit 7, mask 0x80)' hex='80' bit=7 mask=128 byte=2)~~" },
    { "byte.enum",
      R"~~(It:ByteProperty@30/1 typed='EColor::MAX' hex='FF' enum=255 enumName='EColor::MAX' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "byte.enum.gone",
      R"~~(It:ByteProperty@30/1 typed='(byte enum — unreadable at +0x30, not read)' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "byte.enum.unknown",
      R"~~(It:ByteProperty@30/1 typed='3' hex='03' enum=3 enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "call.buffer",
      R"~~(49/49 49/49 256/256 8/8 8/8 8/8 8/8 8/8 28/28 )~~" },
    { "call.fired",
      R"~~(live name='Open' class='BP_Door_C' flags=1024 parms=2 size=24 | ret=16 outer=<BP_Door_C>)~~" },
    { "call.fired.classless",
      R"~~(live name='Open' flags=1024 parms=2 size=24 | ret=16 outer=<BP_Door_C>)~~" },
    { "call.fired.never-read",
      R"~~(live name='Open' class='BP_Door_C' flags=1024 parms=2 size=24 |)~~" },
    { "call.fired.not-a-function",
      R"~~(live name='Open' class='BP_Door_C' flags=1024 parms=2 size=24 widget-known | ret=16 outer=<BP_Door_C>)~~" },
    { "call.fired.not-a-function.never-read",
      R"~~(unnamed |)~~" },
    { "call.fired.other-class",
      R"~~(recycled name='Open' class='BP_Door_C' flags=1024 parms=2 size=24 widget-known | ret=16 outer=<BP_Door_C>)~~" },
    { "call.fired.other-class-number",
      R"~~(recycled name='Open' class='BP_Door_C' flags=1024 parms=2 size=24 widget-known | ret=16 outer=<BP_Door_C>)~~" },
    { "call.fired.renamed",
      R"~~(recycled name='Open' class='BP_Door_C' flags=1024 parms=2 size=24 widget-known | ret=16 outer=<BP_Door_C>)~~" },
    { "call.fired.renumbered",
      R"~~(recycled name='Open' class='BP_Door_C' flags=1024 parms=2 size=24 widget-known | ret=16 outer=<BP_Door_C>)~~" },
    { "call.fired.unloaded",
      R"~~(unloaded name='Open' class='BP_Door_C' flags=1024 parms=2 size=24 widget-known | ret=16 outer=<BP_Door_C>)~~" },
    { "call.fired.unloaded.never-read",
      R"~~(unnamed |)~~" },
    { "call.fired.unloaded.widget",
      R"~~(unloaded name='Open' class='WBP_Menu_C' flags=1024 parms=2 size=24 widget-known widget | ret=16 outer=<WBP_Menu_C>)~~" },
    { "call.kept",
      R"~~(layout ok at=<Deal> name='Deal' class='BP_Door_C' flags=67240960 size=49 parms=5 end=49
    in Amount:IntProperty@0/4 flags=128
    const-ref Where:StructProperty@4/12 flags=134218114 struct='Vector'
      in X:FloatProperty@0/4
      in Y:FloatProperty@4/4
      in Z:FloatProperty@8/4
    in Who:ObjectProperty@16/8 flags=128 class='BP_Hero_C'
    in-out Push:StructProperty@24/12 flags=134218112 struct='Vector'
      in X:FloatProperty@0/4
      in Y:FloatProperty@4/4
      in Z:FloatProperty@8/4
    return ReturnValue:BoolProperty@48/1 flags=1408 native)~~" },
    { "call.kept.edge",
      R"~~(layout ok at=<Ask> name='Ask' flags=1 size=8 parms=1 end=65540
    in Amount:IntProperty@65536/4 flags=128)~~" },
    { "call.kept.enum-unsigned",
      R"~~(layout ok at=<Take> name='Take' class='BP_Hero_C' flags=1 size=2 parms=1 end=2
    in Flags:EnumProperty@0/2 flags=128 enum='EColor' unsigned EColor::Red=0 EColor::Green=1 EColor::MAX=255)~~" },
    { "call.kept.far",
      R"~~(layout why='implausible parameter 'Amount'' at=<Ask> name='Ask' flags=1 size=8 parms=1)~~" },
    { "call.kept.huge",
      R"~~(layout why='implausible parameter 'Amount'' at=<Ask> name='Ask' flags=1 size=8 parms=1)~~" },
    { "call.kept.kinds",
      R"~~(layout ok at=<Take> name='Take' class='BP_Hero_C' flags=1 size=104 parms=7 end=56 cut
    in Sack:StructProperty@0/12 flags=128 struct='Sack'
      in Weave:IntProperty@0/4
      in Bag:StructProperty@4/8 struct='Bag'
        in Open:BoolProperty@0/1 mask=2
        in Amount:IntProperty@4/4
    in Hue:EnumProperty@12/1 flags=128 enum='EColor' EColor::Red=0 EColor::Green=1 EColor::MAX=255
    in Tint:ByteProperty@13/1 flags=128 enum='EColor' EColor::Red=0 EColor::Green=1 EColor::MAX=255
    in Plain:ByteProperty@14/1 flags=128
    in Face:InterfaceProperty@16/16 flags=128 class='BP_Hero_C' interface=<BP_Hero_C>
    in Who:ObjectProperty@32/8 flags=128 class='BP_Hero_C'
    in NotAClass:ObjectProperty@40/8 flags=128
    in NotAStruct:StructProperty@48/8 flags=128)~~" },
    { "call.kept.locals-only",
      R"~~(layout why='no parameters' at=<Open> name='Open' class='BP_Hero_C' flags=1)~~" },
    { "call.kept.members.255",
      R"~~(layout ok at=<Ask> name='Ask' flags=1 size=8 parms=1 end=1020 x256)~~" },
    { "call.kept.members.256",
      R"~~(layout ok at=<Ask> name='Ask' flags=1 size=8 parms=1 end=1024 cut x257)~~" },
    { "call.kept.members.300",
      R"~~(layout ok at=<Ask> name='Ask' flags=1 size=8 parms=1 end=1200 cut x257)~~" },
    { "call.kept.negative",
      R"~~(layout why='implausible parameter 'Amount'' at=<Ask> name='Ask' flags=1 size=8 parms=1)~~" },
    { "call.kept.nested",
      R"~~(layout ok at=<Ask> name='Ask' flags=1 size=8 parms=1 end=4 cut
    in Deep:StructProperty@0/4 flags=128 struct='S5'
      in In:StructProperty@0/4 struct='S4'
        in In:StructProperty@0/4 struct='S3'
          in In:StructProperty@0/4 struct='S2'
            in In:StructProperty@0/4 struct='S1')~~" },
    { "call.kept.nested.just",
      R"~~(layout ok at=<Ask> name='Ask' flags=1 size=8 parms=1 end=4
    in Deep:StructProperty@0/4 flags=128 struct='S3'
      in In:StructProperty@0/4 struct='S2'
        in In:StructProperty@0/4 struct='S1'
          in In:StructProperty@0/4 struct='S0'
            in V:IntProperty@0/4)~~" },
    { "call.kept.no-size",
      R"~~(layout why='implausible parameter 'Amount'' at=<Ask> name='Ask' flags=1 size=8 parms=1)~~" },
    { "call.kept.none",
      R"~~(layout why='no parameters' at=<Open> name='Open' class='BP_Hero_C' flags=1)~~" },
    { "call.kept.not-a-function",
      R"~~(layout why='not a UFunction')~~" },
    { "call.kept.optional",
      R"~~(layout ok at=<Take> name='Take' class='BP_Hero_C' flags=1 size=8 parms=1 end=8
    in Maybe:OptionalProperty@0/8 flags=128 optional=2 optInner='IntProperty' optSize=4)~~" },
    { "call.kept.static-array",
      R"~~(layout ok at=<Take> name='Take' class='BP_Hero_C' flags=1 size=24 parms=1 end=24
    in Four:IntProperty@8/4 dim=4 flags=128)~~" },
    { "call.key",
      R"~~(yes yes 2 <BP_Door_C> 2 its another's another's captured
yes yes 0 0x0 0 another's another's another's captured
yes yes 0 <gone> 0 another's another's another's captured
no no -1 0x1 0 another's another's another's not
no no -1 0x1 0 another's another's another's not
)~~" },
    { "call.list",
      R"~~(function Deal flags=4020400 full='/BP_Door_C/Deal' at=<Deal> parms=5 size=49 ret=48 returns='BoolProperty'
    Amount:IntProperty@0/4 parm
    Where:StructProperty@4/12 parm out struct='Vector' .X:FloatProperty@0/4 .Y:FloatProperty@4/4 .Z:FloatProperty@8/4
    Who:ObjectProperty@16/8 parm class='BP_Hero_C'
    Push:StructProperty@24/12 parm out struct='Vector' .X:FloatProperty@0/4 .Y:FloatProperty@4/4 .Z:FloatProperty@8/4
    ReturnValue:BoolProperty@48/1 parm out return
    Local:IntProperty@52/4
function Open flags=400 full='/BP_Door_C/Open' at=<Open>)~~" },
    { "call.list.4.15 [U]",
      R"~~(function Open flags=400 full='/BP_Door_C/Open' at=<Open> parms=2 size=16 ret=8)~~" },
    { "call.list.cycle",
      R"~~(function Open flags=1 full='/Loop/Open' at=<Open> said 0)~~" },
    { "call.list.gone",
      R"~~(no functions)~~" },
    { "call.list.kinds",
      R"~~(function Take flags=1 full='/Kinds/Take' at=<Take> parms=6 size=96
    Bag:StructProperty@0/8 parm struct='Bag' .Open:BoolProperty@0/1&2 .Amount:IntProperty@4/4
    Odd:StructProperty@8/8 parm
    Path:SoftObjectProperty@16/40 parm class='BP_Hero_C'
    Face:InterfaceProperty@56/16 parm class='BP_Hero_C'
    NotAClass:ObjectProperty@72/8 parm
    Tag:NameProperty@80/8 parm)~~" },
    { "call.list.next-gone",
      R"~~(function Open flags=1 full='/Loop/Open' at=<Open>)~~" },
    { "call.list.no-flags",
      R"~~(function Open flags=0 full='/BP_Door_C/Open' at=<Open>)~~" },
    { "call.list.none",
      R"~~(no functions)~~" },
    { "call.list.other-place",
      R"~~(function Open flags=400 full='/BP_Door_C/Open' at=<Open> parms=3 size=24 ret=16)~~" },
    { "call.list.param-cycle",
      R"~~(function Open flags=1 full='/Loop/Open' at=<Open> parms=1 size=4
    Amount:IntProperty@0/4 parm said 0)~~" },
    { "call.list.zero",
      R"~~(no functions)~~" },
    { "call.one",
      R"~~(function Deal flags=4020400 full='/BP_Door_C/Deal' at=<Deal> parms=5 size=49 ret=48 ok)~~" },
    { "call.one.classless",
      R"~~(no)~~" },
    { "call.one.flags",
      R"~~(ok read, ok unread, ok read, ok unread, )~~" },
    { "call.one.gone",
      R"~~(no)~~" },
    { "call.one.object",
      R"~~(no)~~" },
    { "call.one.zero",
      R"~~(no)~~" },
    { "call.return",
      R"~~(ok 48/1)~~" },
    { "call.return.chain-gone",
      R"~~(no -7/-7)~~" },
    { "call.return.first",
      R"~~(ok 0/4)~~" },
    { "call.return.gone",
      R"~~(no -7/-7)~~" },
    { "call.return.negative",
      R"~~(no -7/-7)~~" },
    { "call.return.no-size",
      R"~~(no -7/-7)~~" },
    { "call.return.none",
      R"~~(no -7/-7)~~" },
    { "call.return.zero",
      R"~~(no -7/-7)~~" },
    { "call.text",
      R"~~(strings
    Filled@16 'out'
    Narrow@32 'narrow'
    ReturnValue@80 'back')~~" },
    { "call.text.empty",
      R"~~(strings
    Filled@16 ''
    Narrow@32 ''
    ReturnValue@80 '')~~" },
    { "call.text.freed",
      R"~~(strings
    Filled@16 ''
    Narrow@32 ''
    ReturnValue@80 '' not read)~~" },
    { "call.text.own",
      R"~~(strings
    Narrow@32 'narrow')~~" },
    { "call.text.short-buffer",
      R"~~(strings
    Filled@16 'out'
    Narrow@32 'narrow')~~" },
    { "call.text.terminator",
      R"~~(strings
    Filled@16 ''
    Narrow@32 ''
    ReturnValue@80 '')~~" },
    { "class.ArrayProperty.byte-enum",
      R"~~(    It:ArrayProperty@48/16 inner='ByteProperty' innerEnum='EColor')~~" },
    { "class.ArrayProperty.class",
      R"~~(    It:ArrayProperty@48/16 inner='ClassProperty' innerClass='Class' innerMeta='BP_Hero_C')~~" },
    { "class.ArrayProperty.enum",
      R"~~(    It:ArrayProperty@48/16 inner='EnumProperty' innerEnum='EColor')~~" },
    { "class.ArrayProperty.int",
      R"~~(    It:ArrayProperty@48/16 inner='IntProperty')~~" },
    { "class.ArrayProperty.list",
      R"~~(    It:ArrayProperty@48/16 inner='ArrayProperty' innerOf='ArrayProperty/16 StructProperty Vector')~~" },
    { "class.ArrayProperty.map",
      R"~~(    It:ArrayProperty@48/16 inner='MapProperty' innerOf='MapProperty/80 NameProperty EnumProperty (EnumProperty/2 EColor Int16Property)')~~" },
    { "class.ArrayProperty.none",
      R"~~(    It:ArrayProperty@48/16)~~" },
    { "class.ArrayProperty.object",
      R"~~(    It:ArrayProperty@48/16 inner='ObjectProperty' innerClass='BP_Hero_C')~~" },
    { "class.ArrayProperty.struct",
      R"~~(    It:ArrayProperty@48/16 inner='StructProperty' innerStruct='Vector')~~" },
    { "class.ArrayProperty.wide-enum",
      R"~~(    It:ArrayProperty@48/16 inner='EnumProperty' innerEnum='EColor' innerOf='EnumProperty/4 EColor UInt32Property')~~" },
    { "class.AssetClassProperty [U]",
      R"~~(    It:AssetClassProperty@48/32 class='Class' meta='BP_Hero_C')~~" },
    { "class.AssetObjectProperty [U]",
      R"~~(    It:AssetObjectProperty@48/32 class='Class')~~" },
    { "class.ClassProperty",
      R"~~(    It:ClassProperty@48/8 class='Class' meta='BP_Hero_C')~~" },
    { "class.ClassProperty.any",
      R"~~(    It:ClassProperty@48/8 class='Class')~~" },
    { "class.ClassProperty.meta-not-a-class",
      R"~~(    It:ClassProperty@48/8 class='Class')~~" },
    { "class.ClassProperty.no-class",
      R"~~(    It:ClassProperty@48/8)~~" },
    { "class.ClassProperty.of-objects",
      R"~~(    It:ClassProperty@48/8 class='BP_Hero_C')~~" },
    { "class.InterfaceProperty",
      R"~~(    It:InterfaceProperty@48/8 class='BP_Hero_C')~~" },
    { "class.LazyObjectProperty",
      R"~~(    It:LazyObjectProperty@48/8 class='BP_Hero_C')~~" },
    { "class.ObjectProperty",
      R"~~(    It:ObjectProperty@48/8 class='BP_Hero_C')~~" },
    { "class.OptionalProperty.byte-enum",
      R"~~(    It:OptionalProperty@48/16 inner='ByteProperty' innerEnum='EColor')~~" },
    { "class.OptionalProperty.class",
      R"~~(    It:OptionalProperty@48/16 inner='ClassProperty' innerClass='Class' innerMeta='BP_Hero_C')~~" },
    { "class.OptionalProperty.enum",
      R"~~(    It:OptionalProperty@48/16 inner='EnumProperty' innerEnum='EColor')~~" },
    { "class.OptionalProperty.int",
      R"~~(    It:OptionalProperty@48/16 inner='IntProperty')~~" },
    { "class.OptionalProperty.list",
      R"~~(    It:OptionalProperty@48/16 inner='ArrayProperty' innerOf='ArrayProperty/16 StructProperty Vector')~~" },
    { "class.OptionalProperty.map",
      R"~~(    It:OptionalProperty@48/16 inner='MapProperty' innerOf='MapProperty/80 NameProperty EnumProperty (EnumProperty/2 EColor Int16Property)')~~" },
    { "class.OptionalProperty.none",
      R"~~(    It:OptionalProperty@48/16)~~" },
    { "class.OptionalProperty.object",
      R"~~(    It:OptionalProperty@48/16 inner='ObjectProperty' innerClass='BP_Hero_C')~~" },
    { "class.OptionalProperty.struct",
      R"~~(    It:OptionalProperty@48/16 inner='StructProperty' innerStruct='Vector')~~" },
    { "class.OptionalProperty.wide-enum",
      R"~~(    It:OptionalProperty@48/16 inner='EnumProperty' innerEnum='EColor' innerOf='EnumProperty/4 EColor UInt32Property')~~" },
    { "class.SetProperty.byte-enum",
      R"~~(    It:SetProperty@48/16 elem='ByteProperty' elemEnum='EColor')~~" },
    { "class.SetProperty.class",
      R"~~(    It:SetProperty@48/16 elem='ClassProperty' elemClass='Class' elemMeta='BP_Hero_C')~~" },
    { "class.SetProperty.enum",
      R"~~(    It:SetProperty@48/16 elem='EnumProperty' elemEnum='EColor')~~" },
    { "class.SetProperty.int",
      R"~~(    It:SetProperty@48/16 elem='IntProperty')~~" },
    { "class.SetProperty.list",
      R"~~(    It:SetProperty@48/16 elem='ArrayProperty' elemOf='ArrayProperty/16 StructProperty Vector')~~" },
    { "class.SetProperty.map",
      R"~~(    It:SetProperty@48/16 elem='MapProperty' elemOf='MapProperty/80 NameProperty EnumProperty (EnumProperty/2 EColor Int16Property)')~~" },
    { "class.SetProperty.none",
      R"~~(    It:SetProperty@48/16)~~" },
    { "class.SetProperty.object",
      R"~~(    It:SetProperty@48/16 elem='ObjectProperty' elemClass='BP_Hero_C')~~" },
    { "class.SetProperty.struct",
      R"~~(    It:SetProperty@48/16 elem='StructProperty' elemStruct='Vector')~~" },
    { "class.SetProperty.wide-enum",
      R"~~(    It:SetProperty@48/16 elem='EnumProperty' elemEnum='EColor' elemOf='EnumProperty/4 EColor UInt32Property')~~" },
    { "class.SoftClassProperty",
      R"~~(    It:SoftClassProperty@48/8 class='Class' meta='BP_Hero_C')~~" },
    { "class.SoftClassProperty.any",
      R"~~(    It:SoftClassProperty@48/8 class='Class')~~" },
    { "class.SoftClassProperty.meta-not-a-class",
      R"~~(    It:SoftClassProperty@48/8 class='Class')~~" },
    { "class.SoftClassProperty.no-class",
      R"~~(    It:SoftClassProperty@48/8)~~" },
    { "class.SoftClassProperty.of-objects",
      R"~~(    It:SoftClassProperty@48/8 class='BP_Hero_C')~~" },
    { "class.SoftObjectProperty",
      R"~~(    It:SoftObjectProperty@48/8 class='BP_Hero_C')~~" },
    { "class.WeakObjectProperty",
      R"~~(    It:WeakObjectProperty@48/8 class='BP_Hero_C')~~" },
    { "class.bare",
      R"~~(class name='Bare' path='/Bare' at=<Bare> size=40)~~" },
    { "class.bool.native",
      R"~~(    It:BoolProperty@48/1 native)~~" },
    { "class.bool.packed",
      R"~~(    It:BoolProperty@48/1 mask=8)~~" },
    { "class.bool.unknown",
      R"~~(    It:BoolProperty@48/1)~~" },
    { "class.byte",
      R"~~(    It:ByteProperty@48/1)~~" },
    { "class.byte.enum",
      R"~~(    It:ByteProperty@48/1 enum='EColor')~~" },
    { "class.cycle",
      R"~~(    It:IntProperty@48/4)~~" },
    { "class.engine-struct.DateTime",
      R"~~(class name='DateTime' path='/DateTime' at=<DateTime> size=8
    Ticks:Int64Property@0/8)~~" },
    { "class.engine-struct.Moment",
      R"~~(class name='Moment' path='/Moment' at=<Moment> size=8)~~" },
    { "class.engine-struct.Timespan",
      R"~~(class name='Timespan' path='/Timespan' at=<Timespan> size=8
    Ticks:Int64Property@0/8)~~" },
    { "class.enum",
      R"~~(    It:EnumProperty@48/1 enum='EColor' under='ByteProperty')~~" },
    { "class.enum.no-under",
      R"~~(    It:EnumProperty@48/1 enum='EColor')~~" },
    { "class.enum.none",
      R"~~(    It:EnumProperty@48/1)~~" },
    { "class.enum.odd-under",
      R"~~(    It:EnumProperty@48/1 enum='EColor')~~" },
    { "class.enum.signed",
      R"~~(    It:EnumProperty@48/1 enum='EColor' under='Int8Property')~~" },
    { "class.enum.unnamed",
      R"~~(    It:EnumProperty@48/1)~~" },
    { "class.find",
      R"~~(Width@72/72 Width@72/72 -/-1 Height@64/64 -/-1 -/-1 -/-1 Team@48/48 -/-1 Id@40/40 -/-1 Id@40/40 )~~" },
    { "class.gone",
      R"~~(classclass name='None' path='/None' at=<gone>)~~" },
    { "class.inherited",
      R"~~(class name='BP_Door_C' path='/BP_Door_C' at=<BP_Door_C> super=<Actor> superName='Actor' size=96 superSize=64 ownFrom=64
    Id:IntProperty@40/4
    Team:IntProperty@48/4 flags=5
    Height:FloatProperty@64/4
    Width:FloatProperty@72/4)~~" },
    { "class.inherited.plain",
      R"~~(class name='BP_Door_C' path='/BP_Door_C' at=<BP_Door_C> super=<Actor> superName='Actor' size=96 superSize=64 ownFrom=64
    Id:IntProperty@40/4
    Team:IntProperty@48/4 flags=5
    Height:FloatProperty@64/4
    Width:FloatProperty@72/4)~~" },
    { "class.inherited.super-first",
      R"~~(class name='BP_Door_C' path='/BP_Door_C' at=<BP_Door_C> super=<Actor> superName='Actor' size=96 superSize=64 ownFrom=64
    Id:IntProperty@40/4
    Team:IntProperty@48/4 flags=5
    Height:FloatProperty@64/4
    Width:FloatProperty@72/4)~~" },
    { "class.map.class-byte",
      R"~~(    It:MapProperty@48/80 key='ClassProperty' keyClass='Class' keyMeta='BP_Hero_C' value='ByteProperty' valueEnum='EColor')~~" },
    { "class.map.enum-object",
      R"~~(    It:MapProperty@48/80 key='EnumProperty' keyEnum='EColor' value='ObjectProperty' valueClass='BP_Hero_C')~~" },
    { "class.map.name-int",
      R"~~(    It:MapProperty@48/80 key='NameProperty' value='IntProperty')~~" },
    { "class.map.no-value",
      R"~~(    It:MapProperty@48/80)~~" },
    { "class.map.object-class",
      R"~~(    It:MapProperty@48/80 key='ObjectProperty' keyClass='BP_Hero_C' value='ClassProperty' valueClass='Class' valueMeta='BP_Hero_C')~~" },
    { "class.map.struct-struct",
      R"~~(    It:MapProperty@48/80 key='StructProperty' keyStruct='Vector' value='StructProperty' valueStruct='Vector')~~" },
    { "class.map.value-not-a-property",
      R"~~(    It:MapProperty@48/80)~~" },
    { "class.negative-size",
      R"~~(class
class name='Odd' path='/Odd' at=<Odd> size=-4 ownFrom=48
    It:IntProperty@48/4)~~" },
    { "class.object.not-a-class",
      R"~~(    It:ObjectProperty@48/8)~~" },
    { "class.outer",
      R"~~(class name='BP_Door_C' path='//Game/Door/BP_Door_C' at=<BP_Door_C> super=<Actor> superName='Actor' size=96 superSize=64 ownFrom=64
    Id:IntProperty@40/4
    Team:IntProperty@48/4 flags=5
    Height:FloatProperty@64/4
    Width:FloatProperty@72/4)~~" },
    { "class.replaced",
      R"~~(class name='BP_Gate_C' path='/BP_Gate_C' at=<BP_Door_C> super=<Actor> superName='Actor' size=96 superSize=64 ownFrom=48
    Id:IntProperty@40/4
    Team:IntProperty@48/4 flags=5
    It:IntProperty@48/4)~~" },
    { "class.replaced.plain",
      R"~~(class name='BP_Gate_C' path='/BP_Gate_C' at=<BP_Door_C> super=<Actor> superName='Actor' size=96 superSize=64 ownFrom=48
    Id:IntProperty@40/4
    Team:IntProperty@48/4 flags=5
    It:IntProperty@48/4)~~" },
    { "class.static-array",
      R"~~(    It:IntProperty@48/4 dim=5)~~" },
    { "class.struct",
      R"~~(    It:StructProperty@48/12 struct='Vector')~~" },
    { "class.struct.not-a-struct",
      R"~~(    It:StructProperty@48/12)~~" },
    { "class.unnamed-property",
      R"~~(class name='BP_Thing_C' path='/BP_Thing_C' at=<BP_Thing_C> size=256)~~" },
    { "class.zero",
      R"~~(classclass)~~" },
    { "definition.AnimBlueprintGeneratedClass",
      R"~~(object at=<Def> name='Def' class='AnimBlueprintGeneratedClass' classAt=<AnimBlueprintGeneratedClass> definition
Where:StructProperty@0/12 typed='Vector'
Who:ObjectProperty@10/8 typed='→ BP_Hero_C'
Hue:EnumProperty@18/1 typed='EColor'
Num:IntProperty@1C/4)~~" },
    { "definition.BlueprintGeneratedClass",
      R"~~(object at=<Def> name='Def' class='BlueprintGeneratedClass' classAt=<BlueprintGeneratedClass> definition
Where:StructProperty@0/12 typed='Vector'
Who:ObjectProperty@10/8 typed='→ BP_Hero_C'
Hue:EnumProperty@18/1 typed='EColor'
Num:IntProperty@1C/4)~~" },
    { "definition.Class",
      R"~~(object at=<Def> name='Def' class='Class' classAt=<Class> definition
Where:StructProperty@0/12 typed='Vector'
Who:ObjectProperty@10/8 typed='→ BP_Hero_C'
Hue:EnumProperty@18/1 typed='EColor'
Num:IntProperty@1C/4)~~" },
    { "definition.DynamicClass",
      R"~~(object at=<Def> name='Def' class='DynamicClass' classAt=<DynamicClass> definition
Where:StructProperty@0/12 typed='Vector'
Who:ObjectProperty@10/8 typed='→ BP_Hero_C'
Hue:EnumProperty@18/1 typed='EColor'
Num:IntProperty@1C/4)~~" },
    { "definition.ScriptStruct",
      R"~~(object at=<Def> name='Def' class='ScriptStruct' classAt=<ScriptStruct> definition
Where:StructProperty@0/12 typed='Vector'
Who:ObjectProperty@10/8 typed='→ BP_Hero_C'
Hue:EnumProperty@18/1 typed='EColor'
Num:IntProperty@1C/4)~~" },
    { "definition.UserDefinedStruct",
      R"~~(object at=<Def> name='Def' class='UserDefinedStruct' classAt=<UserDefinedStruct> definition
Where:StructProperty@0/12 typed='Vector'
Who:ObjectProperty@10/8 typed='→ BP_Hero_C'
Hue:EnumProperty@18/1 typed='EColor'
Num:IntProperty@1C/4)~~" },
    { "definition.WidgetBlueprintGeneratedClass",
      R"~~(object at=<Def> name='Def' class='WidgetBlueprintGeneratedClass' classAt=<WidgetBlueprintGeneratedClass> definition
Where:StructProperty@0/12 typed='Vector'
Who:ObjectProperty@10/8 typed='→ BP_Hero_C'
Hue:EnumProperty@18/1 typed='EColor'
Num:IntProperty@1C/4)~~" },
    { "delegate",
      R"~~(It:DelegateProperty@30/16 typed='Hero::OnHit' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "delegate.checked",
      R"~~(It:DelegateProperty@30/24 typed='Hero::OnHit' hex='0000000000000000 07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> pad=8)~~" },
    { "delegate.dying",
      R"~~(It:DelegateProperty@30/16 typed='Dying::OnHit [garbage]' hex='08000000500000000B00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "delegate.gone",
      R"~~(It:DelegateProperty@30/16 typed='(delegate — unreadable)')~~" },
    { "delegate.half-gone",
      R"~~(It:DelegateProperty@30/16 typed='(delegate — unreadable)')~~" },
    { "delegate.name-gone",
      R"~~(It:DelegateProperty@30/16 typed='(delegate — unreadable)')~~" },
    { "delegate.odd-size",
      R"~~(It:DelegateProperty@30/20 typed='(delegate — unexpected ElementSize 20, not read)')~~" },
    { "delegate.stale",
      R"~~(It:DelegateProperty@30/16 typed='(stale)::OnHit' hex='07000000470000000B00000000000000')~~" },
    { "delegate.unbound",
      R"~~(It:DelegateProperty@30/16 typed='(unbound)' hex='00000000000000000000000000000000')~~" },
    { "enum.1",
      R"~~(It:EnumProperty@30/1 typed='EColor::Green' hex='01' enum=1 enumName='EColor::Green' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "enum.1.max",
      R"~~(It:EnumProperty@30/1 typed='EColor::MAX' hex='FF' enum=255 enumName='EColor::MAX' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "enum.1.unknown",
      R"~~(It:EnumProperty@30/1 typed='9' hex='09' enum=9 enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "enum.2",
      R"~~(It:EnumProperty@30/2 typed='EColor::Green' hex='0100' enum=1 enumName='EColor::Green' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "enum.2.max",
      R"~~(It:EnumProperty@30/2 typed='EHigh::Max' hex='FFFF' enum=65535 enumName='EHigh::Max' enumAt=<EHigh>
    entry EHigh::Low=-2
    entry EHigh::Max=65535
    entry EHigh::All=4294967295)~~" },
    { "enum.2.negative",
      R"~~(It:EnumProperty@30/2 typed='EHigh::Low' hex='FEFF' enum=-2 enumName='EHigh::Low' enumAt=<EHigh>
    entry EHigh::Low=-2
    entry EHigh::Max=65535
    entry EHigh::All=4294967295)~~" },
    { "enum.2.unknown.unsigned",
      R"~~(It:EnumProperty@30/2 typed='32769' hex='0180' enum=32769 enumAt=<EHigh>
    entry EHigh::Low=-2
    entry EHigh::Max=65535
    entry EHigh::All=4294967295)~~" },
    { "enum.4.max",
      R"~~(It:EnumProperty@30/4 typed='EHigh::All' hex='FFFFFFFF' enum=4294967295 enumName='EHigh::All' enumAt=<EHigh>
    entry EHigh::Low=-2
    entry EHigh::Max=65535
    entry EHigh::All=4294967295)~~" },
    { "enum.4.negative",
      R"~~(It:EnumProperty@30/4 typed='EDebt::Owed' hex='FBFFFFFF' enum=-5 enumName='EDebt::Owed' enumAt=<EDebt>
    entry EDebt::Owed=-5)~~" },
    { "enum.4.unknown",
      R"~~(It:EnumProperty@30/4 typed='-7' hex='F9FFFFFF' enum=-7 enumAt=<EHigh>
    entry EHigh::Low=-2
    entry EHigh::Max=65535
    entry EHigh::All=4294967295)~~" },
    { "enum.4.unknown.unsigned",
      R"~~(It:EnumProperty@30/4 typed='2147483649' hex='01000080' enum=2147483649 enumAt=<EHigh>
    entry EHigh::Low=-2
    entry EHigh::Max=65535
    entry EHigh::All=4294967295)~~" },
    { "enum.8",
      R"~~(It:EnumProperty@30/8 typed='EColor::Green' hex='0100000000000000' enum=1 enumName='EColor::Green' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "enum.gone",
      R"~~(It:EnumProperty@30/1 typed='(enum — unreadable at +0x30, not read)' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "enum.huge-size",
      R"~~(It:EnumProperty@30/1 typed='EColor::Green' hex='01' enum=1 enumName='EColor::Green' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "enum.no-size",
      R"~~(It:EnumProperty@30/1 typed='EColor::Green' hex='01' enum=1 enumName='EColor::Green' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::MAX=255)~~" },
    { "enum.not-an-enum",
      R"~~(It:EnumProperty@30/1 typed='1' hex='01' enum=1)~~" },
    { "enum.numbered.1",
      R"~~(It:EnumProperty@30/1 typed='ETier::Tier_1' hex='01' enum=1 enumName='ETier::Tier_1' enumAt=<ETier>
    entry ETier::Tier_1=1
    entry ETier::Tier_2=2
    entry ETier::Tier_0=3
    entry ETier::Tier=4
    entry ETier::ETier_MAX=5)~~" },
    { "enum.numbered.2",
      R"~~(It:EnumProperty@30/1 typed='ETier::Tier_2' hex='02' enum=2 enumName='ETier::Tier_2' enumAt=<ETier>
    entry ETier::Tier_1=1
    entry ETier::Tier_2=2
    entry ETier::Tier_0=3
    entry ETier::Tier=4
    entry ETier::ETier_MAX=5)~~" },
    { "enum.numbered.3",
      R"~~(It:EnumProperty@30/1 typed='ETier::Tier_0' hex='03' enum=3 enumName='ETier::Tier_0' enumAt=<ETier>
    entry ETier::Tier_1=1
    entry ETier::Tier_2=2
    entry ETier::Tier_0=3
    entry ETier::Tier=4
    entry ETier::ETier_MAX=5)~~" },
    { "enum.numbered.4",
      R"~~(It:EnumProperty@30/1 typed='ETier::Tier' hex='04' enum=4 enumName='ETier::Tier' enumAt=<ETier>
    entry ETier::Tier_1=1
    entry ETier::Tier_2=2
    entry ETier::Tier_0=3
    entry ETier::Tier=4
    entry ETier::ETier_MAX=5)~~" },
    { "enum.numbered.5",
      R"~~(It:EnumProperty@30/1 typed='ETier::ETier_MAX' hex='05' enum=5 enumName='ETier::ETier_MAX' enumAt=<ETier>
    entry ETier::Tier_1=1
    entry ETier::Tier_2=2
    entry ETier::Tier_0=3
    entry ETier::Tier=4
    entry ETier::ETier_MAX=5)~~" },
    { "enum.numbered.6",
      R"~~(It:EnumProperty@30/1 typed='6' hex='06' enum=6 enumAt=<ETier>
    entry ETier::Tier_1=1
    entry ETier::Tier_2=2
    entry ETier::Tier_0=3
    entry ETier::Tier=4
    entry ETier::ETier_MAX=5)~~" },
    { "enum.numbered.four-byte-names",
      R"~~(It:EnumProperty@30/1 typed='ETier::Tier' hex='01' enum=1 enumName='ETier::Tier' enumAt=<ETier>
    entry ETier::Tier=1
    entry ETier::Tier=2
    entry ETier::Tier=3
    entry ETier::Tier=4
    entry ETier::ETier_MAX=5)~~" },
    { "enum.numbered.kept",
      R"~~(layout ok at=<Take> name='Take' class='BP_Hero_C' flags=1 size=1 parms=1 end=1
    in Tier:EnumProperty@0/1 flags=128 enum='ETier' ETier::Tier_1=1 ETier::Tier_2=2 ETier::Tier_0=3 ETier::Tier=4 ETier::ETier_MAX=5)~~" },
    { "enum.numbered.preserving",
      R"~~(It:EnumProperty@30/1 typed='ETier::Tier_1' hex='00' enumName='ETier::Tier_1' enumAt=<ETier>
    entry ETier::Tier_1=0)~~" },
    { "fixed.every",
      R"~~(object at=<Shelf> name='Shelf' class='BP_Shelf_C' classAt=<BP_Shelf_C> size=192
Stats:IntProperty@30/4 typed='10' hex='0A000000' of=3
  {
Stats[0]:IntProperty@30/4 typed='10' hex='0A000000'
Stats[1]:IntProperty@34/4 typed='20' hex='14000000'
Stats[2]:IntProperty@38/4 typed='30' hex='1E000000'
  }
Kits:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit' of=2
  {
Kits[0]:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit'
Kits[1]:StructProperty@48/8 typed='{A=77, B=0}' hex='4D00000000000900' structAt=<Shelf+48> structClass=<Kit> struct='Kit'
  }
Slots:ObjectProperty@50/8 hex='0000000000000000' of=2
  {
Slots[0]:ObjectProperty@50/8 hex='0000000000000000'
Slots[1]:ObjectProperty@58/8 hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
  }
Bags:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags> of=2
  {
Bags[0]:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags>
Bags[1]:ArrayProperty@70/16 hex='<#1> 00000002 00000002' count=2 inner='IntProperty' elemSize=4 innerProp=<prop Bags> data=<#1>
    el[0] value='5' hex='05000000'
    el[1] value='6' hex='06000000'
  }
Names:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000' of=2
  {
Names[0]:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000'
Names[1]:StrProperty@90/16 typed='Two' hex='<#3> 00000004' str='Two'
  }
Lines:ArrayProperty@A0/16 hex='<#2> 00000001 00000001' count=1 inner='StructProperty' innerStruct='Kit' elemSize=8 innerProp=<prop Lines> innerStructAt=<Kit> data=<#2>
    el[0] value='{A=0, B[0]=0, B[1]=0, B[2]=3, B[3]=0}' hex='0000000000000300'
      .A:IntProperty@0/4 value='0'
      .B[0]:ByteProperty@4/1 value='0'
      .B[1]:ByteProperty@5/1 value='0'
      .B[2]:ByteProperty@6/1 value='3'
      .B[3]:ByteProperty@7/1 value='0'
Last:IntProperty@B0/4 typed='99' hex='63000000')~~" },
    { "fixed.guess",
      R"~~(object at=<Shelf> name='Shelf' class='BP_Shelf_C' classAt=<BP_Shelf_C> size=192
?0x28_padding:Padding@28/8 hex='0000000000000000' guessed
Stats:IntProperty@30/4 typed='10' hex='0A000000' of=3
  {
Stats[0]:IntProperty@30/4 typed='10' hex='0A000000'
Stats[1]:IntProperty@34/4 typed='20' hex='14000000'
Stats[2]:IntProperty@38/4 typed='30' hex='1E000000'
  }
?0x3C_padding:Padding@3C/4 hex='00000000' guessed
Kits:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit' of=2
  {
Kits[0]:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit'
Kits[1]:StructProperty@48/8 typed='{A=77, B=0}' hex='4D00000000000900' structAt=<Shelf+48> structClass=<Kit> struct='Kit'
  }
Slots:ObjectProperty@50/8 hex='0000000000000000' of=2
  {
Slots[0]:ObjectProperty@50/8 hex='0000000000000000'
Slots[1]:ObjectProperty@58/8 hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
  }
Bags:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags> of=2
  {
Bags[0]:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags>
Bags[1]:ArrayProperty@70/16 hex='<#1> 00000002 00000002' count=2 inner='IntProperty' elemSize=4 innerProp=<prop Bags> data=<#1>
    el[0] value='5' hex='05000000'
    el[1] value='6' hex='06000000'
  }
Names:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000' of=2
  {
Names[0]:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000'
Names[1]:StrProperty@90/16 typed='Two' hex='<#3> 00000004' str='Two'
  }
Lines:ArrayProperty@A0/16 hex='<#2> 00000001 00000001' count=1 inner='StructProperty' innerStruct='Kit' elemSize=8 innerProp=<prop Lines> innerStructAt=<Kit> data=<#2>
    el[0] value='{A=0, B[0]=0, B[1]=0, B[2]=3, B[3]=0}' hex='0000000000000300'
      .A:IntProperty@0/4 value='0'
      .B[0]:ByteProperty@4/1 value='0'
      .B[1]:ByteProperty@5/1 value='0'
      .B[2]:ByteProperty@6/1 value='3'
      .B[3]:ByteProperty@7/1 value='0'
Last:IntProperty@B0/4 typed='99' hex='63000000'
?0xB4_padding:Padding@B4/12 hex='000000000000000000000000' guessed)~~" },
    { "fixed.half-gone",
      R"~~(object at=<Row> name='Row' class='BP_Row_C' classAt=<BP_Row_C> size=64
Stats:IntProperty@30/4 typed='0' hex='00000000' of=4
  {
Stats[0]:IntProperty@30/4 typed='0' hex='00000000'
Stats[1]:IntProperty@34/4 typed='0' hex='00000000'
Stats[2]:IntProperty@38/4 typed='(IntProperty — unreadable at +0x38, not read)'
Stats[3]:IntProperty@3C/4 typed='(IntProperty — unreadable at +0x3C, not read)'
  })~~" },
    { "fixed.limit",
      R"~~(object at=<Shelf> name='Shelf' class='BP_Shelf_C' classAt=<BP_Shelf_C> size=192
Stats:IntProperty@30/4 typed='10' hex='0A000000' of=3
  {
Stats[0]:IntProperty@30/4 typed='10' hex='0A000000'
Stats[1]:IntProperty@34/4 typed='20' hex='14000000'
  }
Kits:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit' of=2
  {
Kits[0]:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit'
Kits[1]:StructProperty@48/8 typed='{A=77, B=0}' hex='4D00000000000900' structAt=<Shelf+48> structClass=<Kit> struct='Kit'
  }
Slots:ObjectProperty@50/8 hex='0000000000000000' of=2
  {
Slots[0]:ObjectProperty@50/8 hex='0000000000000000'
Slots[1]:ObjectProperty@58/8 hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
  }
Bags:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags> of=2
  {
Bags[0]:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags>
Bags[1]:ArrayProperty@70/16 hex='<#1> 00000002 00000002' count=2 inner='IntProperty' elemSize=4 innerProp=<prop Bags> data=<#1>
    el[0] value='5' hex='05000000'
    el[1] value='6' hex='06000000'
  }
Names:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000' of=2
  {
Names[0]:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000'
Names[1]:StrProperty@90/16 typed='Two' hex='<#3> 00000004' str='Two'
  }
Lines:ArrayProperty@A0/16 hex='<#2> 00000001 00000001' count=1 inner='StructProperty' innerStruct='Kit' elemSize=8 innerProp=<prop Lines> innerStructAt=<Kit> data=<#2>
    el[0] value='{A=0, B[0]=0, B[1]=0, B[2]=3, B[3]=0}' hex='0000000000000300'
      .A:IntProperty@0/4 value='0'
      .B[0]:ByteProperty@4/1 value='0'
      .B[1]:ByteProperty@5/1 value='0'
      .B[2]:ByteProperty@6/1 value='3'
      .B[3]:ByteProperty@7/1 value='0'
Last:IntProperty@B0/4 typed='99' hex='63000000'
object at=<Shelf> name='Shelf' class='BP_Shelf_C' classAt=<BP_Shelf_C> size=192
Stats:IntProperty@30/4 typed='10' hex='0A000000' of=3
  {
Stats[0]:IntProperty@30/4 typed='10' hex='0A000000'
  }
Kits:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit' of=2
  {
Kits[0]:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit'
  }
Slots:ObjectProperty@50/8 hex='0000000000000000' of=2
  {
Slots[0]:ObjectProperty@50/8 hex='0000000000000000'
  }
Bags:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags> of=2
  {
Bags[0]:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags>
  }
Names:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000' of=2
  {
Names[0]:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000'
  }
Lines:ArrayProperty@A0/16 hex='<#2> 00000001 00000001' count=1 inner='StructProperty' innerStruct='Kit' elemSize=8 innerProp=<prop Lines> innerStructAt=<Kit> data=<#2>
    el[0] value='{A=0, B[0]=0, B[1]=0, B[2]=3, B[3]=0}' hex='0000000000000300'
      .A:IntProperty@0/4 value='0'
      .B[0]:ByteProperty@4/1 value='0'
      .B[1]:ByteProperty@5/1 value='0'
      .B[2]:ByteProperty@6/1 value='3'
      .B[3]:ByteProperty@7/1 value='0'
Last:IntProperty@B0/4 typed='99' hex='63000000'
object at=<Shelf> name='Shelf' class='BP_Shelf_C' classAt=<BP_Shelf_C> size=192
Stats:IntProperty@30/4 typed='10' hex='0A000000' of=3
  {
Stats[0]:IntProperty@30/4 typed='10' hex='0A000000'
  }
Kits:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit' of=2
  {
Kits[0]:StructProperty@40/8 typed='{A=0, B=0}' hex='0000000000000000' structAt=<Shelf+40> structClass=<Kit> struct='Kit'
  }
Slots:ObjectProperty@50/8 hex='0000000000000000' of=2
  {
Slots[0]:ObjectProperty@50/8 hex='0000000000000000'
  }
Bags:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags> of=2
  {
Bags[0]:ArrayProperty@60/16 hex='0000000000000000 00000000 00000000' count=0 inner='IntProperty' elemSize=4 innerProp=<prop Bags>
  }
Names:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000' of=2
  {
Names[0]:StrProperty@80/16 typed='(empty)' hex='0000000000000000 00000000'
  }
Lines:ArrayProperty@A0/16 hex='<#2> 00000001 00000001' count=1 inner='StructProperty' innerStruct='Kit' elemSize=8 innerProp=<prop Lines> innerStructAt=<Kit> data=<#2>
    el[0] value='{A=0, B[0]=0, B[1]=0, B[2]=3, B[3]=0}' hex='0000000000000300'
      .A:IntProperty@0/4 value='0'
      .B[0]:ByteProperty@4/1 value='0'
      .B[1]:ByteProperty@5/1 value='0'
      .B[2]:ByteProperty@6/1 value='3'
      .B[3]:ByteProperty@7/1 value='0'
Last:IntProperty@B0/4 typed='99' hex='63000000')~~" },
    { "fixed.raw",
      R"~~(object at=<Shelf+48> name='None' class='Kit' classAt=<Kit> size=8
A:IntProperty@0/4 typed='77' hex='4D000000'
B:ByteProperty@4/1 typed='0' hex='00' of=4
  {
B[0]:ByteProperty@4/1 typed='0' hex='00'
B[1]:ByteProperty@5/1 typed='0' hex='00'
B[2]:ByteProperty@6/1 typed='9' hex='09'
B[3]:ByteProperty@7/1 typed='0' hex='00'
  })~~" },
    { "gap.doubles",
      R"~~(?0x0_double:Double@0/8 typed='100' hex='0000000000005940' guessed
?0x8_double:Double@8/8 typed='12.5' hex='0000000000002940' guessed
?0x10_double:Double?@10/8 typed='0.1' hex='9A9999999999B93F' guessed
?0x18_double:Double?@18/8 typed='-123456.789' hex='C976BE9F0C24FEC0' guessed
?0x20_i32:Int32?@20/4 typed='0' hex='00000000' guessed
?0x24_float:Float?@24/4 typed='1.84375' hex='0000EC3F' guessed
?0x28_double:Double?@28/8 typed='1000000000' hex='0000000065CDCD41' guessed
?0x30_float:Float@30/4 typed='-2' hex='000000C0' guessed
?0x34_float:Float?@34/4 typed='26.0489' hex='2A64D041' guessed
?0x38_double:Double?@38/8 typed='1000.1' hex='CDCCCCCCCC408F40' guessed)~~" },
    { "gap.doubles.not",
      R"~~(?0x0_i32:Int32?@0/4 typed='1' hex='01000000' guessed
?0x4_i32:Int32?@4/4 typed='2146435072' hex='0000F07F' guessed
?0x8_i32:Int32?@8/4 typed='1' hex='01000000' guessed
?0xC_i32:Int32?@C/4 typed='-524288' hex='0000F8FF' guessed
?0x10_i32:Int32?@10/4 typed='-18103648' hex='A0C2EBFE' guessed
?0x14_i32:Int32?@14/4 typed='968116299' hex='4B48B439' guessed
?0x18_i32:Int32?@18/4 typed='-673750438' hex='5A62D7D7' guessed
?0x1C_i32:Int32?@1C/4 typed='1769269016' hex='18E77469' guessed)~~" },
    { "gap.floats",
      R"~~(?0x0_float:Float@0/4 typed='1.5' hex='0000C03F' guessed
?0x4_float:Float@4/4 typed='-1000' hex='00007AC4' guessed
?0x8_float:Float?@8/4 typed='1000.5' hex='00207A44' guessed
?0xC_float:Float?@C/4 typed='0.1' hex='CDCCCC3D' guessed
?0x10_float:Float?@10/4 typed='123457' hex='6520F147' guessed
?0x14_float:Float?@14/4 typed='1e+06' hex='00247449' guessed
?0x18_i32:Int32?@18/4 typed='1240736768' hex='0024F449' guessed
?0x1C_float:Float?@1C/4 typed='0.001' hex='6F12833A' guessed
?0x20_i32:Int32?@20/4 typed='980151802' hex='FAED6B3A' guessed
?0x24_i32:Int32?@24/4 typed='1301220632' hex='180D8F4D' guessed)~~" },
    { "gap.floats.not",
      R"~~(?0x0_i32:Int32?@0/4 typed='2139095040' hex='0000807F' guessed
?0x4_i32:Int32?@4/4 typed='2143289344' hex='0000C07F' guessed
?0x8_i32:Int32?@8/4 typed='1' hex='01000000' guessed
?0xC_i32:Int32?@C/4 typed='-2147483648' hex='00000080' guessed
?0x10_i32:Int32?@10/4 typed='730643660' hex='CCBC8C2B' guessed
?0x14_i32:Int32?@14/4 typed='1621981420' hex='EC78AD60' guessed)~~" },
    { "gap.ints",
      R"~~(?0x0_i32:Int32?@0/4 typed='1' hex='01000000' guessed
?0x4_i32:Int32?@4/4 typed='-1' hex='FFFFFFFF' guessed
?0x8_i32:Int32?@8/4 typed='10000' hex='10270000' guessed
?0xC_i32:Int32?@C/4 typed='-10000' hex='F0D8FFFF' guessed
?0x10_i32:Int32?@10/4 typed='1065353300' hex='5400803F' guessed
?0x14_i32:Int32?@14/4 typed='100000' hex='A0860100' guessed
?0x18_float:Float?@18/4 typed='0.2' hex='CDCC4C3E' guessed
?0x1C_i32:Int32?@1C/4 typed='1036831900' hex='9CCCCC3D' guessed)~~" },
    { "gap.none",
      R"~~()~~" },
    { "gap.pointer",
      R"~~(?0x0_ptr:Pointer?@0/8 typed='<Hero>' hex='<Hero>' guessed
?0x8_ptr:Pointer?@8/8 typed='<BP_Hero_C>' hex='<BP_Hero_C>' guessed)~~" },
    { "gap.pointer.dead",
      R"~~(?0x0_i32:Int32?@0/4 typed='4096' hex='00100000' guessed
?0x4_i32:Int32?@4/4 typed='26214' hex='66660000' guessed)~~" },
    { "gap.small",
      R"~~(?0x0_i32:Int32?@0/4 typed='67305985' hex='01020304' guessed
?0x4_i16:Int16?@4/2 typed='1541' hex='0506' guessed
?0x6_byte:Byte?@6/1 typed='7' hex='07' guessed)~~" },
    { "gap.small.1",
      R"~~(?0x0_byte:Byte?@0/1 typed='200' hex='C8' guessed)~~" },
    { "gap.small.2",
      R"~~(?0x0_i16:Int16?@0/2 typed='-2' hex='FEFF' guessed)~~" },
    { "gap.start.odd",
      R"~~(?0x1_byte:Byte?@1/1 typed='1' hex='01' guessed
?0x2_i16:Int16?@2/2 typed='0' hex='0000' guessed
?0x4_i32:Int32?@4/4 typed='0' hex='00000000' guessed
?0x8_i32:Int32?@8/4 typed='151587072' hex='00090909' guessed)~~" },
    { "gap.tail-gone",
      R"~~(?0x0_double:Double?@0/8 typed='0.125' hex='050000000000C03F' guessed
?0x8_ptr:Pointer?@8/8 typed='<Hero>' hex='<Hero>' guessed
?0x10_i32:Int32?@10/4 typed='6' hex='06000000' guessed)~~" },
    { "gap.zeros",
      R"~~(?0x0_padding:Padding@0/8 hex='0000000000000000' guessed)~~" },
    { "gap.zeros.24",
      R"~~(?0x0_padding:Padding@0/24 hex='00000000000000000000000000000000...' guessed)~~" },
    { "gap.zeros.3",
      R"~~(?0x0_i16:Int16?@0/2 typed='0' hex='0000' guessed
?0x2_byte:Byte?@2/1 typed='0' hex='00' guessed)~~" },
    { "gap.zeros.300",
      R"~~(?0x0_padding:Padding@0/256 hex='00000000000000000000000000000000...' guessed
?0x100_padding:Padding@100/44 hex='00000000000000000000000000000000...' guessed)~~" },
    { "gap.zeros.4",
      R"~~(?0x0_padding:Padding@0/4 hex='00000000' guessed)~~" },
    { "gap.zeros.double",
      R"~~(?0x0_padding:Padding@0/24 hex='00000000000000000000000000000000...' guessed
?0x18_double:Double@18/8 typed='1' hex='000000000000F03F' guessed)~~" },
    { "gap.zeros.double.88",
      R"~~(?0x0_padding:Padding@0/16 hex='00000000000000000000000000000000' guessed
?0x10_double:Double@10/8 typed='88' hex='0000000000005640' guessed)~~" },
    { "gap.zeros.double.start4",
      R"~~(?0x4_i32:Int32?@4/4 typed='7' hex='07000000' guessed
?0x8_padding:Padding@8/16 hex='00000000000000000000000000000000' guessed
?0x18_float:Float?@18/4 typed='1.875' hex='0000F03F' guessed)~~" },
    { "gap.zeros.float",
      R"~~(?0x0_padding:Padding@0/12 hex='000000000000000000000000' guessed
?0xC_float:Float@C/4 typed='1.5' hex='0000C03F' guessed
?0x10_i32:Int32?@10/4 typed='0' hex='00000000' guessed
?0x14_float:Float?@14/4 typed='0.3' hex='9A99993E' guessed)~~" },
    { "gap.zeros.int",
      R"~~(?0x0_padding:Padding@0/12 hex='000000000000000000000000' guessed
?0xC_i32:Int32?@C/4 typed='5' hex='05000000' guessed)~~" },
    { "gap.zeros.uneven",
      R"~~(?0x0_padding:Padding@0/8 hex='0000000000000000' guessed
?0x8_i32:Int32?@8/4 typed='327680' hex='00000500' guessed)~~" },
    { "guess",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> outer=<Hero> outerName='Hero' outerClass='BP_Hero_C' size=96
?0x28_i32:Int32?@28/4 typed='40' hex='28000000' guessed
?0x2C_i32:Int32?@2C/4 typed='44' hex='2C000000' guessed
Num:IntProperty@30/4 typed='48' hex='30000000'
?0x34_i32:Int32?@34/4 typed='52' hex='34000000' guessed
?0x38_i32:Int32?@38/4 typed='56' hex='38000000' guessed
?0x3C_i32:Int32?@3C/4 typed='60' hex='3C000000' guessed
?0x40_i32:Int32?@40/4 typed='64' hex='40000000' guessed
?0x44_i32:Int32?@44/4 typed='68' hex='44000000' guessed
Yes:BoolProperty@48/1 typed='true' hex='48'
?0x49_byte:Byte?@49/1 typed='0' hex='00' guessed
?0x4A_i16:Int16?@4A/2 typed='0' hex='0000' guessed
?0x4C_i32:Int32?@4C/4 typed='76' hex='4C000000' guessed
?0x50_i32:Int32?@50/4 typed='80' hex='50000000' guessed
?0x54_i32:Int32?@54/4 typed='84' hex='54000000' guessed
?0x58_i32:Int32?@58/4 typed='88' hex='58000000' guessed
?0x5C_i32:Int32?@5C/4 typed='92' hex='5C000000' guessed)~~" },
    { "guess.at-most",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> size=1048576
?0x28_padding:Padding@28/16 hex='00000000000000000000000000000000' guessed
Rest:IntProperty@38/4 typed='0' hex='00000000')~~" },
    { "guess.fieldless",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> size=64
?0x28_padding:Padding@28/24 hex='00000000000000000000000000000000...' guessed)~~" },
    { "guess.off",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> size=96)~~" },
    { "guess.raw",
      R"~~(object at=<#1> name='Odd' class='Odd' classAt=<Odd> size=24
?0x0_i32:Int32?@0/4 typed='1' hex='01000000' guessed
?0x4_i32:Int32?@4/4 typed='5' hex='05000000' guessed
Num:IntProperty@8/4 typed='9' hex='09000000'
?0xC_i32:Int32?@C/4 typed='13' hex='0D000000' guessed
?0x10_i32:Int32?@10/4 typed='17' hex='11000000' guessed
?0x14_i32:Int32?@14/4 typed='21' hex='15000000' guessed)~~" },
    { "guess.static-array",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> size=64
Ints:IntProperty@28/4 typed='40' hex='28000000' of=4
  {
Ints[0]:IntProperty@28/4 typed='40' hex='28000000'
Ints[1]:IntProperty@2C/4 typed='44' hex='2C000000'
Ints[2]:IntProperty@30/4 typed='48' hex='30000000'
Ints[3]:IntProperty@34/4 typed='52' hex='34000000'
  }
?0x38_i32:Int32?@38/4 typed='56' hex='38000000' guessed
?0x3C_i32:Int32?@3C/4 typed='60' hex='3C000000' guessed)~~" },
    { "guess.too-large",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> size=1048584 gapFillSkipped
Num:IntProperty@30/4 typed='0' hex='00000000'
object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> size=1048584
Num:IntProperty@30/4 typed='0' hex='00000000')~~" },
    { "layout.array.BoolProperty",
      R"~~(layout elemSize=1 setStride=12)~~" },
    { "layout.array.DoubleProperty",
      R"~~(layout elemSize=8 setStride=16)~~" },
    { "layout.array.FloatProperty",
      R"~~(layout elemSize=4 setStride=12)~~" },
    { "layout.array.Int16Property",
      R"~~(layout elemSize=2 setStride=12)~~" },
    { "layout.array.InterfaceProperty",
      R"~~(layout elemSize=16 setStride=24)~~" },
    { "layout.array.NameProperty",
      R"~~(layout elemSize=8 setStride=16)~~" },
    { "layout.array.ObjectProperty",
      R"~~(layout elemSize=8 setStride=16)~~" },
    { "layout.array.OddProperty",
      R"~~(layout elemSize=16 setStride=24)~~" },
    { "layout.array.StrProperty",
      R"~~(layout elemSize=16 setStride=24)~~" },
    { "layout.array.WeakObjectProperty",
      R"~~(layout elemSize=8 setStride=16)~~" },
    { "layout.array.lazy",
      R"~~(layout elemSize=24 setStride=32)~~" },
    { "layout.array.lazy [U]",
      R"~~(layout elemSize=28 setStride=36)~~" },
    { "layout.array.lazy.no-size",
      R"~~(layout elemSize=24 setStride=32)~~" },
    { "layout.array.lazy.no-size [U]",
      R"~~(layout elemSize=28 setStride=36)~~" },
    { "layout.array.no-size",
      R"~~(layout)~~" },
    { "layout.array.struct",
      R"~~(layout elemSize=12 setStride=20 elemStruct=<Vector>)~~" },
    { "layout.array.struct.65536",
      R"~~(layout elemSize=65536 setStride=65544 elemStruct=<Huge>)~~" },
    { "layout.array.struct.huge",
      R"~~(layout elemStruct=<Huge>)~~" },
    { "layout.array.struct.no-size",
      R"~~(layout elemSize=12 setStride=20 elemStruct=<Vector>)~~" },
    { "layout.array.struct.none",
      R"~~(layout)~~" },
    { "layout.inner-not-a-property",
      R"~~(layout)~~" },
    { "layout.map.align16-byte",
      R"~~(layout elemSize=32 setStride=48 elemStruct=<Quat> map key=32 value=1 valueAt=32 stride=64 keyStruct=<Quat> pairStride=64)~~" },
    { "layout.map.byte-double",
      R"~~(layout elemSize=1 setStride=12 map key=1 value=8 valueAt=8 stride=24 pairStride=24)~~" },
    { "layout.map.int-delegate",
      R"~~(layout elemSize=4 setStride=12 map key=4 value=16 valueAt=4 stride=28 pairStride=28)~~" },
    { "layout.map.int-delegate.4.21 [U]",
      R"~~(layout elemSize=4 setStride=12 map key=4 value=16 valueAt=8 stride=32 pairStride=32)~~" },
    { "layout.map.int-struct",
      R"~~(layout elemSize=4 setStride=12 map key=4 value=12 valueAt=4 stride=24 valueStruct=<Vector> pairStride=24)~~" },
    { "layout.map.name-int",
      R"~~(layout elemSize=8 setStride=16 map key=8 value=4 valueAt=8 stride=20 pairStride=20)~~" },
    { "layout.map.name-int.4.21 [U]",
      R"~~(layout elemSize=8 setStride=16 map key=8 value=4 valueAt=8 stride=24 pairStride=24)~~" },
    { "layout.map.no-key",
      R"~~(layout elemSize=4 setStride=12)~~" },
    { "layout.map.no-size",
      R"~~(layout elemSize=4 setStride=12)~~" },
    { "layout.map.no-value",
      R"~~(layout elemSize=4 setStride=12)~~" },
    { "layout.map.struct-gone",
      R"~~(layout elemSize=4 setStride=12)~~" },
    { "layout.map.struct-object",
      R"~~(layout elemSize=12 setStride=20 elemStruct=<Vector> map key=12 value=8 valueAt=16 stride=32 keyStruct=<Vector> pairStride=32)~~" },
    { "layout.map.value-not-a-property",
      R"~~(layout elemSize=4 setStride=12)~~" },
    { "layout.no-inner",
      R"~~(layout)~~" },
    { "layout.nothing",
      R"~~(layout)~~" },
    { "layout.set.byte",
      R"~~(layout elemSize=1 setStride=12)~~" },
    { "layout.set.object",
      R"~~(layout elemSize=8 setStride=16)~~" },
    { "layout.set.struct.align16",
      R"~~(layout elemSize=32 setStride=48 elemStruct=<Quat>)~~" },
    { "limit.0",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000014 00000016' count=20 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='00000000')~~" },
    { "limit.1",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000014 00000016' count=20 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='00000000')~~" },
    { "limit.20",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000014 00000016' count=20 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='00000000'
    el[1] value='1' hex='01000000'
    el[2] value='2' hex='02000000'
    el[3] value='3' hex='03000000'
    el[4] value='4' hex='04000000'
    el[5] value='5' hex='05000000'
    el[6] value='6' hex='06000000'
    el[7] value='7' hex='07000000'
    el[8] value='8' hex='08000000'
    ... el x20
    el[19] value='19' hex='13000000')~~" },
    { "limit.huge",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000014 00000016' count=20 inner='IntProperty' elemSize=4 innerProp=<prop It> data=<#1>
    el[0] value='0' hex='00000000'
    el[1] value='1' hex='01000000'
    el[2] value='2' hex='02000000'
    el[3] value='3' hex='03000000'
    el[4] value='4' hex='04000000'
    el[5] value='5' hex='05000000'
    el[6] value='6' hex='06000000'
    el[7] value='7' hex='07000000'
    el[8] value='8' hex='08000000'
    ... el x20
    el[19] value='19' hex='13000000')~~" },
    { "map.bool-double",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='BoolProperty' val='DoubleProperty' keySize=1 valSize=8 mapData=<#1> valAt=8 stride=24
    pair[0] key='true' keyHex='01' value='2.500000000000000' valueHex='0000000000000440'
    pair[1] key='false' keyHex='00' value='0' valueHex='0000000000000000')~~" },
    { "map.compact",
      R"~~(It:MapProperty@30/32 typed='(compact TMap: 3 pair(s), not decoded)' mapCount=3 key='IntProperty' val='FloatProperty' keySize=4 valSize=4)~~" },
    { "map.compact.empty",
      R"~~(It:MapProperty@30/32 typed='(compact TMap: 0 pair(s), not decoded)' mapCount=0 key='IntProperty' val='FloatProperty' keySize=4 valSize=4)~~" },
    { "map.compact.gone",
      R"~~(It:MapProperty@30/32 typed='(compact TMap — unreadable at +0x30, not read)' mapCount=0 key='IntProperty' val='FloatProperty' keySize=4 valSize=4)~~" },
    { "map.compact.nonsense",
      R"~~(It:MapProperty@30/32 typed='(compact TMap — implausible header, not read)' mapCount=0 key='IntProperty' val='FloatProperty' keySize=4 valSize=4)~~" },
    { "map.cut-short",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000005 00000001' mapCount=4 key='IntProperty' val='IntProperty' keySize=4 valSize=4 mapData=<#1> valAt=4 stride=16
    pair[1] key='1' keyHex='01000000' value='0' valueHex='00000000'
    pair[2] key='2' keyHex='02000000' value='0' valueHex='00000000')~~" },
    { "map.elements-gone",
      R"~~(It:MapProperty@30/80 hex='<gone> 00000003 00000000' mapCount=3 key='IntProperty' val='FloatProperty' keySize=4 valSize=4 mapData=<gone> valAt=4 stride=16
    pair[0] key='5' keyHex='05000000' value='0' valueHex='00000000'
    pair[1] key='0' keyHex='00000000' value='???'
    pair[2] key='???' value='???')~~" },
    { "map.empty",
      R"~~(It:MapProperty@30/80 hex='0000000000000000 00000000 00000000' mapCount=0 key='IntProperty' val='FloatProperty' keySize=4 valSize=4)~~" },
    { "map.enum-enum",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='EnumProperty' val='ByteProperty' keySize=1 valSize=1 mapData=<#1> valAt=1 stride=12
    pair[0] key='EColor::Green' keyHex='01' value='EColor::MAX' valueHex='FF'
    pair[1] key='9' keyHex='09' value='8' valueHex='08')~~" },
    { "map.gone",
      R"~~(It:MapProperty@30/80 typed='(TMap — unreadable at +0x30, not read)' mapCount=0 key='IntProperty' val='FloatProperty' keySize=4 valSize=4)~~" },
    { "map.half-gone",
      R"~~(It:MapProperty@30/80 typed='(TMap — unreadable at +0x30, not read)' mapCount=0 key='IntProperty' val='FloatProperty' keySize=4 valSize=4)~~" },
    { "map.int-float",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000003 00000001' mapCount=2 key='IntProperty' val='FloatProperty' keySize=4 valSize=4 mapData=<#1> valAt=4 stride=16
    pair[0] key='5' keyHex='05000000' value='1.5000000000' valueHex='0000C03F'
    pair[2] key='6' keyHex='06000000' value='2.5000000000' valueHex='00002040')~~" },
    { "map.int-object",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000001 00000000' mapCount=1 key='IntProperty' val='ClassProperty' keySize=4 valSize=8 mapData=<#1> valAt=8 stride=24
    pair[0] key='5' keyHex='05000000' valueHex='<BP_Hero_C>' valuePtr=<BP_Hero_C> valuePtrName='BP_Hero_C' valuePtrClass='Class')~~" },
    { "map.int-struct-unread",
      R"~~(It:MapProperty@30/80 typed='(TMap - FStructProperty::Struct unread, pairs not read)' hex='<#1> 00000001 00000000' mapCount=1 key='IntProperty' val='StructProperty' keySize=4 valSize=12 mapData=<#1>)~~" },
    { "map.int-struct16",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='IntProperty' val='StructProperty' keySize=4 valSize=32 mapData=<#1> valStructAt=<Quat> valStruct='Quat' valAt=16 stride=64
    pair[0] key='1' keyHex='01000000' value='{X=1.5, W=2.5}' valueHex='000000000000F83F0000000000000000'
    pair[1] key='2' keyHex='02000000' value='{X=3.5, W=0}' valueHex='0000000000000C400000000000000000')~~" },
    { "map.interface-lazy",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='InterfaceProperty' val='LazyObjectProperty' keySize=16 valSize=24 mapData=<#1> valAt=16 stride=48
    pair[0] keyHex='<Hero>0000000000000000' valueHex='07000000460000000000000000000000'
    pair[1] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000')~~" },
    { "map.interface-lazy [U]",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='InterfaceProperty' val='LazyObjectProperty' keySize=16 valSize=28 mapData=<#1> valAt=16 stride=56
    pair[0] keyHex='<Hero>0000000000000000' valueHex='07000000460000000000000000000000'
    pair[1] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000')~~" },
    { "map.many",
      R"~~(It:MapProperty@30/80 hex='<#1> 000000C8 00000003' mapCount=197 key='IntProperty' val='IntProperty' keySize=4 valSize=4 mapData=<#1> valAt=4 stride=16
    pair[0] key='0' keyHex='00000000' value='0' valueHex='00000000'
    pair[1] key='1' keyHex='01000000' value='0' valueHex='00000000'
    pair[2] key='2' keyHex='02000000' value='0' valueHex='00000000'
    pair[4] key='4' keyHex='04000000' value='0' valueHex='00000000'
    pair[5] key='5' keyHex='05000000' value='0' valueHex='00000000'
    pair[6] key='6' keyHex='06000000' value='0' valueHex='00000000'
    pair[7] key='7' keyHex='07000000' value='0' valueHex='00000000'
    pair[8] key='8' keyHex='08000000' value='0' valueHex='00000000'
    pair[9] key='9' keyHex='09000000' value='0' valueHex='00000000'
    ... pair x197
    pair[198] key='198' keyHex='C6000000' value='0' valueHex='00000000')~~" },
    { "map.name-object",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000003 00000000' mapCount=3 key='NameProperty' val='ObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24
    pair[0] key='A' keyHex='0A00000000000000' valueHex='<Hero>' valuePtr=<Hero> valuePtrName='Hero' valuePtrClass='BP_Hero_C'
    pair[1] key='B' keyHex='0B00000000000000' valueHex='0000000000000000'
    pair[2] key='C' keyHex='0C00000000000000' valueHex='<None>' valuePtr=<None> valuePtrName='None' valuePtrClass='BP_Hero_C')~~" },
    { "map.no-key",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000001 00000000' mapCount=1 mapData=<#1>)~~" },
    { "map.no-size",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000001 00000000' mapCount=1 key='IntProperty' val='OddProperty' keySize=4 mapData=<#1>)~~" },
    { "map.no-value",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000001 00000000' mapCount=1 mapData=<#1>)~~" },
    { "map.nonsense",
      R"~~(It:MapProperty@30/80 typed='(TMap — implausible header, not read)' mapCount=0 key='IntProperty' val='FloatProperty' keySize=4 valSize=4)~~" },
    { "map.object-int64",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='ObjectProperty' val='Int64Property' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24
    pair[0] keyHex='<Hero>' keyPtr=<Hero> keyPtrName='Hero' keyPtrClass='BP_Hero_C' value='-2' valueHex='FEFFFFFFFFFFFFFF'
    pair[1] keyHex='0000000000000000' value='0' valueHex='0000000000000000')~~" },
    { "map.odd-values",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000001 00000000' mapCount=1 key='IntProperty' val='OddProperty' keySize=4 valSize=40 mapData=<#1> valAt=8 stride=56
    pair[0] key='5' keyHex='05000000' valueHex='01000000000000000000000000000002')~~" },
    { "map.soft-soft",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='SoftObjectProperty' val='SoftClassProperty' keySize=40 valSize=40 mapData=<#1> valAt=40 stride=88
    pair[0] keyHex='00000000000000000400000000000000' valueHex='00000000000000000A00000000000000'
    pair[1] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000')~~" },
    { "map.soft-soft [U]",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='SoftObjectProperty' val='SoftClassProperty' keySize=40 valSize=40 mapData=<#1> valAt=40 stride=88
    pair[0] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000'
    pair[1] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000')~~" },
    { "map.string-text",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='StrProperty' val='TextProperty' keySize=16 valSize=24 mapData=<#1> valAt=16 stride=48
    pair[0] key='key' keyHex='<#2>0400000004000000' value='value' valueHex='<#3>0000000000000000'
    pair[1] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000')~~" },
    { "map.struct-struct",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='StructProperty' val='StructProperty' keySize=12 valSize=12 mapData=<#1> keyStructAt=<Vector> keyStruct='Vector' valStructAt=<Vector> valStruct='Vector' valAt=12 stride=32
    pair[0] key='{X=1, Y=0, Z=0}' keyHex='0000803F0000000000000000' value='{X=2, Y=0, Z=0}' valueHex='000000400000000000000000'
    pair[1] key='{X=0, Y=0, Z=0}' keyHex='000000000000000000000000' value='{X=0, Y=0, Z=0}' valueHex='000000000000000000000000')~~" },
    { "map.struct-unread-int",
      R"~~(It:MapProperty@30/80 typed='(TMap - FStructProperty::Struct unread, pairs not read)' hex='<#1> 00000001 00000000' mapCount=1 key='StructProperty' val='IntProperty' keySize=12 valSize=4 mapData=<#1>)~~" },
    { "map.utf8-ansi",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='Utf8StrProperty' val='AnsiStrProperty' keySize=16 valSize=16 mapData=<#1> valAt=16 stride=40
    pair[0] key='key' keyHex='<#2>0400000004000000' value='value' valueHex='<#3>0600000006000000'
    pair[1] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000')~~" },
    { "map.weak-weak",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='WeakObjectProperty' val='WeakObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24
    pair[0] keyHex='0700000046000000' valueHex='0800000050000000'
    pair[1] keyHex='0700000047000000' valueHex='0000000000000000')~~" },
    { "map.wrong-sizes",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000001 00000000' mapCount=1 key='IntProperty' val='ObjectProperty' keySize=4 valSize=8 mapData=<#1> valAt=8 stride=24
    pair[0] key='5' keyHex='05000000' valueHex='<Hero>' valuePtr=<Hero> valuePtrName='Hero' valuePtrClass='BP_Hero_C')~~" },
    { "measure.faces",
      R"~~(measured 208 <Interface_Other>+0 by a Blueprint <Interface_AssetUserData>+40)~~" },
    { "measure.faces.data-gone",
      R"~~(not measured -1)~~" },
    { "measure.faces.far-pointer",
      R"~~(measured 208 <Interface_AssetUserData>+65536)~~" },
    { "measure.faces.functions",
      R"~~(measured 208 <Interface_AssetUserData>+0
function Pull flags=1 full='/Interface_Pull/Pull' at=<Pull> via=<Interface_Pull>
function Use flags=1 full='/Interface_Use/Use' at=<Use> via=<Interface_Use>
of a struct: 0, of nothing: 0)~~" },
    { "measure.faces.later-loaded",
      R"~~(open measured 208 <Interface_AssetUserData>+0)~~" },
    { "measure.faces.max-below-num",
      R"~~(not measured -1)~~" },
    { "measure.faces.max-huge",
      R"~~(not measured -1)~~" },
    { "measure.faces.negative-pointer",
      R"~~(not measured -1)~~" },
    { "measure.faces.none",
      R"~~(not measured -1)~~" },
    { "measure.faces.not-it",
      R"~~(not measured -1)~~" },
    { "measure.faces.odd-flag",
      R"~~(not measured -1)~~" },
    { "measure.faces.one-odd",
      R"~~(not measured -1)~~" },
    { "measure.faces.too-far-pointer",
      R"~~(not measured -1)~~" },
    { "measure.name-align.CollisionProfileName",
      R"~~(8, kept 8)~~" },
    { "measure.name-align.GameplayTag",
      R"~~(8, kept 8)~~" },
    { "measure.name-align.PrimaryAssetType",
      R"~~(8, kept 8)~~" },
    { "measure.name-align.a-class",
      R"~~(4, kept 0 warned)~~" },
    { "measure.name-align.a-second-one",
      R"~~(8, kept 8)~~" },
    { "measure.name-align.first-wins",
      R"~~(8, kept 8)~~" },
    { "measure.name-align.next-best",
      R"~~(4, kept 4)~~" },
    { "measure.name-align.none",
      R"~~(4, kept 0 warned)~~" },
    { "measure.name-size.4",
      R"~~(8 then 8, kept 0 probed warned)~~" },
    { "measure.name-size.5",
      R"~~(8 then 4, kept 4 probed)~~" },
    { "measure.name-size.8",
      R"~~(8 then 8, kept 8 probed)~~" },
    { "measure.name-size.most",
      R"~~(8 then 4, kept 4 probed)~~" },
    { "measure.name-size.none",
      R"~~(8 then 8, kept 0 probed warned)~~" },
    { "measure.name-size.odd",
      R"~~(8 then 8, kept 0 probed warned)~~" },
    { "measure.name-size.on-structs",
      R"~~(4)~~" },
    { "measure.name-size.preserving",
      R"~~(12 then 12, kept 12 probed)~~" },
    { "measure.name-size.split",
      R"~~(8 then 8, kept 0 probed warned)~~" },
    { "measure.name-size.unready",
      R"~~(8 not probed)~~" },
    { "measure.override",
      R"~~(415 contradicts 178/176 noted; 417 contradicts 178/176 noted; 418 fits 176/176; 422 fits 176/176; 427 fits 176/176; 500 fits 176/176; 504 fits 176/176; )~~" },
    { "measure.override [U]",
      R"~~(415 contradicts 154/152 noted; 417 contradicts 154/152 noted; 418 fits 152/152; 422 fits 152/152; 427 fits 152/152; 500 fits 152/152; 504 fits 152/152; )~~" },
    { "measure.override.4.15 [U]",
      R"~~(415 fits 138/138; 418 contradicts 136/138 noted; 422 contradicts 136/138 noted; 504 contradicts 136/138 noted; )~~" },
    { "measure.override.held",
      R"~~(415 contradicts 178/176 noted; 504 fits 176/176; )~~" },
    { "measure.override.held [U]",
      R"~~(415 contradicts 154/152 noted; 504 fits 152/152; )~~" },
    { "measure.override.loaded-later",
      R"~~(-1 decided 415 contradicts 138/176 noted; 504 fits 176/176; )~~" },
    { "measure.override.loaded-later [U]",
      R"~~(-1 decided 415 contradicts 138/152 noted; 504 contradicts 176/152 noted; )~~" },
    { "measure.override.measured",
      R"~~(415 contradicts 178/176 noted; 417 contradicts 178/176 noted; 418 fits 176/176; 422 fits 176/176; 427 fits 176/176; 500 fits 176/176; 504 fits 176/176; )~~" },
    { "measure.override.measured [U]",
      R"~~(415 contradicts 154/152 noted; 417 contradicts 154/152 noted; 418 fits 152/152; 422 fits 152/152; 427 fits 152/152; 500 fits 152/152; 504 fits 152/152; )~~" },
    { "measure.override.too-few",
      R"~~(415 unmeasured 138/-1; 504 unmeasured 176/-1; )~~" },
    { "measure.override.unready",
      R"~~(415 unmeasured -1/-1; 504 unmeasured -1/-1; )~~" },
    { "measure.path.a-class",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000A00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top -1 size 0 sub -1/-1 probed warned)~~" },
    { "measure.path.after-eight",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000C00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top -1 size 0 sub -1/-1 probed warned)~~" },
    { "measure.path.eighth",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map' hex='000000000000000004000000000000000C00000000000000<#2>...' str='/Game/Map'
    top 0 size 32 sub -1/-1 probed)~~" },
    { "measure.path.first-one",
      R"~~(It:SoftObjectProperty@30/40 typed='Map:Sub' hex='000000000000000004000000000000000C00000000000000<#2>...' str='Map:Sub'
    top 0 size 24 sub -1/-1 probed)~~" },
    { "measure.path.flat",
      R"~~(It:SoftObjectProperty@30/32 typed='/Game/Map' hex='000000000000000004000000000000000C00000000000000<#2>' str='/Game/Map'
    top 0 size 24 sub 8/2 probed)~~" },
    { "measure.path.flat-by-version",
      R"~~(It:SoftObjectProperty@30/32 typed='/Game/Map' hex='000000000000000004000000000000000A00000000000000<#2>' str='/Game/Map'
    top -1 size 0 sub -1/-1 probed warned)~~" },
    { "measure.path.no-members",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000A00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top -1 size 0 sub -1/-1 probed warned)~~" },
    { "measure.path.no-sub",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000B00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top 1 size 32 sub -1/-1 probed)~~" },
    { "measure.path.sub-at.0",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000C00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top 1 size 32 sub -1/2 probed)~~" },
    { "measure.path.sub-at.17",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000C00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top 1 size 32 sub -1/2 probed)~~" },
    { "measure.path.sub-at.48",
      R"~~(It:SoftObjectProperty@30/88 typed='/Game/Map.Map' str='/Game/Map.Map'
    top 1 size 80 sub 48/2 probed)~~" },
    { "measure.path.sub-at.49",
      R"~~(It:SoftObjectProperty@30/88 typed='/Game/Map.Map:Sub' str='/Game/Map.Map:Sub'
    top 1 size 80 sub -1/2 probed)~~" },
    { "measure.path.sub-first",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000C00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top 1 size 32 sub 16/2 probed)~~" },
    { "measure.path.top",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000C00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top 1 size 32 sub 16/2 probed)~~" },
    { "measure.path.unready",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Sub' hex='000000000000000004000000000000000B00000000000000<#2>...' str='/Game/Map.Map:Sub'
    top -1 size 0 sub -1/-1)~~" },
    { "measure.path.utf8",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:S' hex='000000000000000004000000000000000C00000000000000<#2>...' str='/Game/Map.Map:S'
    top 1 size 32 sub 16/1 probed)~~" },
    { "measure.shapes",
      R"~~(<F40> 3 to 16; <F45> 1 to 131072; of one: 1)~~" },
    { "measure.tail.4.15 [U]",
      R"~~(flags +88 extra 0 tail 138 decided)~~" },
    { "measure.tail.4.15-is-4.22 [U]",
      R"~~(flags +0 extra 0 tail 152 decided inconclusive)~~" },
    { "measure.tail.eight",
      R"~~(flags +B0 extra 0 tail 176 decided)~~" },
    { "measure.tail.eight [U]",
      R"~~(flags +98 extra 0 tail 152 decided)~~" },
    { "measure.tail.eight.measured",
      R"~~(flags +B0 extra 0 tail 176 decided)~~" },
    { "measure.tail.eight.measured [U]",
      R"~~(flags +98 extra 0 tail 152 decided)~~" },
    { "measure.tail.extra",
      R"~~(flags +B0 extra 4 tail 180 decided)~~" },
    { "measure.tail.extra [U]",
      R"~~(flags +98 extra 4 tail 156 decided)~~" },
    { "measure.tail.later",
      R"~~(flags +B8 extra 0 tail 184 decided)~~" },
    { "measure.tail.later [U]",
      R"~~(flags +A0 extra 0 tail 160 decided)~~" },
    { "measure.tail.no-functions",
      R"~~(flags +0 extra 0 tail -1 decided inconclusive)~~" },
    { "measure.tail.no-functions.measured",
      R"~~(flags +B0 extra 0 tail -1 decided inconclusive)~~" },
    { "measure.tail.no-functions.measured [U]",
      R"~~(flags +98 extra 0 tail -1 decided inconclusive)~~" },
    { "measure.tail.of-twenty.eight-lie",
      R"~~(flags +B0 extra 0 tail 176 decided)~~" },
    { "measure.tail.of-twenty.eight-lie [U]",
      R"~~(flags +98 extra 0 tail 152 decided)~~" },
    { "measure.tail.of-twenty.nine-lie",
      R"~~(flags +0 extra 0 tail -1 decided inconclusive)~~" },
    { "measure.tail.reset",
      R"~~(flags +B0 extra 0 tail 176 decided then 0/0/-1 open)~~" },
    { "measure.tail.reset [U]",
      R"~~(flags +98 extra 0 tail 152 decided then 0/0/-1 open)~~" },
    { "measure.tail.seven",
      R"~~(flags +0 extra 0 tail -1 decided inconclusive)~~" },
    { "measure.tail.three-lie",
      R"~~(flags +0 extra 0 tail -1 decided inconclusive)~~" },
    { "measure.tail.two-lie",
      R"~~(flags +B0 extra 0 tail 176 decided)~~" },
    { "measure.tail.two-lie [U]",
      R"~~(flags +98 extra 0 tail 152 decided)~~" },
    { "measure.tail.unready",
      R"~~(0 open)~~" },
    { "memo.compact.MapProperty.16",
      R"~~(compact)~~" },
    { "memo.compact.MapProperty.16 [U]",
      R"~~(not compact)~~" },
    { "memo.compact.MapProperty.80",
      R"~~(not compact)~~" },
    { "memo.compact.SetProperty.16",
      R"~~(compact)~~" },
    { "memo.compact.SetProperty.16 [U]",
      R"~~(not compact)~~" },
    { "memo.compact.SetProperty.80",
      R"~~(not compact)~~" },
    { "multicast.MulticastDelegateProperty",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(1 binding) [Hero::On0]' hex='<#1> 00000001' count=1 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.MulticastDelegateProperty.10",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(10 bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, Hero::On3, Hero::On4, Hero::On5, Hero::On6, Hero::On7, ...]' hex='<#1> 0000000A' count=10 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' hex='08000000500000000C00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[2] value='(stale)::On2' hex='07000000470000000D00000000000000'
    el[3] value='Hero::On3' hex='07000000460000000E00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[4] value='Hero::On4' hex='07000000460000000F00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[5] value='Hero::On5' hex='07000000460000001000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[6] value='Hero::On6' hex='07000000460000001100000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[7] value='Hero::On7' hex='07000000460000001200000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[8] value='Hero::On8' hex='07000000460000001300000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[9] value='Hero::On9' hex='07000000460000001400000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.MulticastDelegateProperty.3",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(3 bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2]' hex='<#1> 00000003' count=3 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' hex='08000000500000000C00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[2] value='(stale)::On2' hex='07000000470000000D00000000000000')~~" },
    { "multicast.MulticastDelegateProperty.blank",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(2 bindings)' hex='<#1> 00000002' count=2 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='(unbound)' hex='00000000000000000000000000000000'
    el[1] value='(unbound)' hex='00000000000000000000000000000000')~~" },
    { "multicast.MulticastDelegateProperty.checked",
      R"~~(It:MulticastDelegateProperty@30/24 typed='(2 bindings) [Hero::On0, Dying::On1 [garbage]]' hex='<#1> 00000002' count=2 inner='DelegateProperty' elemSize=16 data=<#1> pad=8
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' hex='08000000500000000C00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C')~~" },
    { "multicast.MulticastDelegateProperty.empty",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(0 bindings)' hex='0000000000000000 00000000' count=0 inner='DelegateProperty' elemSize=16)~~" },
    { "multicast.MulticastDelegateProperty.gone",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(multicast — unreadable)')~~" },
    { "multicast.MulticastDelegateProperty.limited",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(10 bindings) [Hero::On0, Dying::On1 [garbage], ...]' hex='<#1> 0000000A' count=10 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' hex='08000000500000000C00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C')~~" },
    { "multicast.MulticastDelegateProperty.list-gone",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(3 bindings)' hex='<gone> 00000003' count=3 inner='DelegateProperty' elemSize=16 data=<gone>
    el[0] value='(unbound)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "multicast.MulticastDelegateProperty.negative",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(multicast — implausible InvocationList Num, not read)')~~" },
    { "multicast.MulticastDelegateProperty.no-data",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(2 bindings)' hex='0000000000000000 00000002' count=2 inner='DelegateProperty' elemSize=16)~~" },
    { "multicast.MulticastDelegateProperty.nonsense",
      R"~~(It:MulticastDelegateProperty@30/16 typed='(multicast — implausible InvocationList Num, not read)')~~" },
    { "multicast.MulticastDelegateProperty.odd-size",
      R"~~(It:MulticastDelegateProperty@30/20 typed='(multicast — unexpected ElementSize 20, not read)')~~" },
    { "multicast.MulticastInlineDelegateProperty",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(1 binding) [Hero::On0]' hex='<#1> 00000001' count=1 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.MulticastInlineDelegateProperty.10",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(10 bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, Hero::On3, Hero::On4, Hero::On5, Hero::On6, Hero::On7, ...]' hex='<#1> 0000000A' count=10 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' hex='08000000500000000C00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[2] value='(stale)::On2' hex='07000000470000000D00000000000000'
    el[3] value='Hero::On3' hex='07000000460000000E00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[4] value='Hero::On4' hex='07000000460000000F00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[5] value='Hero::On5' hex='07000000460000001000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[6] value='Hero::On6' hex='07000000460000001100000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[7] value='Hero::On7' hex='07000000460000001200000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[8] value='Hero::On8' hex='07000000460000001300000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[9] value='Hero::On9' hex='07000000460000001400000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.MulticastInlineDelegateProperty.3",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(3 bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2]' hex='<#1> 00000003' count=3 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' hex='08000000500000000C00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[2] value='(stale)::On2' hex='07000000470000000D00000000000000')~~" },
    { "multicast.MulticastInlineDelegateProperty.blank",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(2 bindings)' hex='<#1> 00000002' count=2 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='(unbound)' hex='00000000000000000000000000000000'
    el[1] value='(unbound)' hex='00000000000000000000000000000000')~~" },
    { "multicast.MulticastInlineDelegateProperty.checked",
      R"~~(It:MulticastInlineDelegateProperty@30/24 typed='(2 bindings) [Hero::On0, Dying::On1 [garbage]]' hex='<#1> 00000002' count=2 inner='DelegateProperty' elemSize=16 data=<#1> pad=8
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' hex='08000000500000000C00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C')~~" },
    { "multicast.MulticastInlineDelegateProperty.empty",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(0 bindings)' hex='0000000000000000 00000000' count=0 inner='DelegateProperty' elemSize=16)~~" },
    { "multicast.MulticastInlineDelegateProperty.gone",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(multicast — unreadable)')~~" },
    { "multicast.MulticastInlineDelegateProperty.limited",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(10 bindings) [Hero::On0, Dying::On1 [garbage], ...]' hex='<#1> 0000000A' count=10 inner='DelegateProperty' elemSize=16 data=<#1>
    el[0] value='Hero::On0' hex='07000000460000000B00000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' hex='08000000500000000C00000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C')~~" },
    { "multicast.MulticastInlineDelegateProperty.list-gone",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(3 bindings)' hex='<gone> 00000003' count=3 inner='DelegateProperty' elemSize=16 data=<gone>
    el[0] value='(unbound)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "multicast.MulticastInlineDelegateProperty.negative",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(multicast — implausible InvocationList Num, not read)')~~" },
    { "multicast.MulticastInlineDelegateProperty.no-data",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(2 bindings)' hex='0000000000000000 00000002' count=2 inner='DelegateProperty' elemSize=16)~~" },
    { "multicast.MulticastInlineDelegateProperty.nonsense",
      R"~~(It:MulticastInlineDelegateProperty@30/16 typed='(multicast — implausible InvocationList Num, not read)')~~" },
    { "multicast.MulticastInlineDelegateProperty.odd-size",
      R"~~(It:MulticastInlineDelegateProperty@30/20 typed='(multicast — unexpected ElementSize 20, not read)')~~" },
    { "multicast.sparse.1",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(1 sparse binding) [Hero::On0]' hex='01' count=1 inner='DelegateProperty' elemSize=16
    el[0] value='Hero::On0' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.sparse.10",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(10 sparse bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, None::On3, Hero::On4, Hero::On5, Hero::On6, Hero::On7, ...]' hex='01' count=10 inner='DelegateProperty' elemSize=16
    el[0] value='Hero::On0' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[2] value='(stale)::On2'
    el[3] value='None::On3' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[4] value='Hero::On4' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[5] value='Hero::On5' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[6] value='Hero::On6' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[7] value='Hero::On7' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[8] value='Hero::On8' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[9] value='Hero::On9' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.sparse.5",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(5 sparse bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, None::On3, Hero::On4]' hex='01' count=5 inner='DelegateProperty' elemSize=16
    el[0] value='Hero::On0' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[2] value='(stale)::On2'
    el[3] value='None::On3' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[4] value='Hero::On4' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.sparse.bound",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — FSparseDelegateStorage AOB not found)' hex='01')~~" },
    { "multicast.sparse.checked",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(9 sparse bindings) [Hero::On0, Dying::On1 [garbage], (stale)::On2, None::On3, Hero::On4, Hero::On5, Hero::On6, Hero::On7, ...]' hex='01' count=9 inner='DelegateProperty' elemSize=16
    el[0] value='Hero::On0' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C'
    el[2] value='(stale)::On2'
    el[3] value='None::On3' ptr=<None> ptrName='None' ptrClass='BP_Hero_C'
    el[4] value='Hero::On4' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[5] value='Hero::On5' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[6] value='Hero::On6' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[7] value='Hero::On7' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[8] value='Hero::On8' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.sparse.compact",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — storage layout not decoded on this build)' hex='01')~~" },
    { "multicast.sparse.empty-map",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — owner not in storage)' hex='01')~~" },
    { "multicast.sparse.gone",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse delegate — unreadable at +0x30, not read)')~~" },
    { "multicast.sparse.keys-no-objects",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — storage layout not decoded on this build)' hex='01')~~" },
    { "multicast.sparse.limit.0",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(2 sparse bindings) [Hero::On0, ...]' hex='01' count=2 inner='DelegateProperty' elemSize=16
    el[0] value='Hero::On0' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "multicast.sparse.limited",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(5 sparse bindings) [Hero::On0, Dying::On1 [garbage], ...]' hex='01' count=5 inner='DelegateProperty' elemSize=16
    el[0] value='Hero::On0' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C')~~" },
    { "multicast.sparse.list-half-gone",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(3 sparse bindings) [Hero::On0, ...]' hex='01' count=3 inner='DelegateProperty' elemSize=16
    el[0] value='Hero::On0' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='???'
    el[2] value='???')~~" },
    { "multicast.sparse.no-list",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — invocation list unreadable)' hex='01' count=0 inner='DelegateProperty' elemSize=16)~~" },
    { "multicast.sparse.no-listeners",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — invocation list unreadable)' hex='01' count=0 inner='DelegateProperty' elemSize=16)~~" },
    { "multicast.sparse.nonsense",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — invocation list unreadable)' hex='01' count=0 inner='DelegateProperty' elemSize=16)~~" },
    { "multicast.sparse.other-name",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — function name not in storage)' hex='01')~~" },
    { "multicast.sparse.other-number",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — function name not in storage)' hex='01')~~" },
    { "multicast.sparse.other-owner",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — owner not in storage)' hex='01')~~" },
    { "multicast.sparse.twelve",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(2 sparse bindings) [Hero::On0, Dying::On1 [garbage]]' hex='01' count=2 inner='DelegateProperty' elemSize=20
    el[0] value='Hero::On0' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[1] value='Dying::On1 [garbage]' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C')~~" },
    { "multicast.sparse.unbound",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, unbound)' hex='00')~~" },
    { "name.four-byte-names",
      R"~~(Tag:NameProperty@30/4 typed='Sword' hex='0C000000'
Kind:NameProperty@34/4 typed='Blade' hex='0D000000')~~" },
    { "object",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> outer=<Hero> outerName='Hero' outerClass='BP_Hero_C' size=64
Old:IntProperty@30/4 typed='3' hex='03000000'
New:IntProperty@38/4 typed='4' hex='04000000')~~" },
    { "object.address-0",
      R"~~(object)~~" },
    { "object.class-gone",
      R"~~(object at=<Thing> classAt=<gone> noHeader)~~" },
    { "object.fieldless",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> size=64)~~" },
    { "object.gone",
      R"~~(object at=<gone> unreadable)~~" },
    { "object.half-gone",
      R"~~(object at=<gone> unreadable)~~" },
    { "object.no-class",
      R"~~(object at=<#1> noHeader)~~" },
    { "object.outer-gone",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> outer=<gone> size=64)~~" },
    { "object.stale",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> stale)~~" },
    { "object.stale.negative",
      R"~~(object at=<Thing> name='Thing' class='BP_Thing_C' classAt=<BP_Thing_C> stale)~~" },
    { "optional.array.blank",
      R"~~(It:OptionalProperty@30/24 typed='(set)' hex='000000000000000000000000000000000100000000000000')~~" },
    { "optional.array.gone",
      R"~~(It:OptionalProperty@30/24 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.array.intrusive",
      R"~~(It:OptionalProperty@30/16 typed='(set)' hex='<#1>0300000004000000')~~" },
    { "optional.array.intrusive.blank",
      R"~~(It:OptionalProperty@30/16 typed='(set)' hex='00000000000000000000000000000000')~~" },
    { "optional.array.set",
      R"~~(It:OptionalProperty@30/24 typed='(set)' hex='<#1>03000000040000000100000000000000')~~" },
    { "optional.array.unset",
      R"~~(It:OptionalProperty@30/24 typed='(unset)' hex='<#1>03000000040000000000000000000000')~~" },
    { "optional.big-struct",
      R"~~(It:OptionalProperty@30/320 typed='{First=0}' structAt=<Thing+30> structClass=<Wide> struct='Wide')~~" },
    { "optional.bool.blank",
      R"~~(It:OptionalProperty@30/2 typed='false' hex='0001')~~" },
    { "optional.bool.gone",
      R"~~(It:OptionalProperty@30/2 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.bool.intrusive",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive BoolProperty is not decoded)' hex='01')~~" },
    { "optional.bool.intrusive.blank",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive BoolProperty is not decoded)' hex='00')~~" },
    { "optional.bool.set",
      R"~~(It:OptionalProperty@30/2 typed='true' hex='0101')~~" },
    { "optional.bool.unset",
      R"~~(It:OptionalProperty@30/2 typed='(unset)' hex='0100')~~" },
    { "optional.byte-enum.blank",
      R"~~(It:OptionalProperty@30/2 typed='EColor::Red' hex='0001')~~" },
    { "optional.byte-enum.gone",
      R"~~(It:OptionalProperty@30/2 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.byte-enum.intrusive",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive ByteProperty is not decoded)' hex='FF')~~" },
    { "optional.byte-enum.intrusive.blank",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive ByteProperty is not decoded)' hex='00')~~" },
    { "optional.byte-enum.set",
      R"~~(It:OptionalProperty@30/2 typed='EColor::MAX' hex='FF01')~~" },
    { "optional.byte-enum.unset",
      R"~~(It:OptionalProperty@30/2 typed='(unset)' hex='FF00')~~" },
    { "optional.byte.blank",
      R"~~(It:OptionalProperty@30/2 typed='0' hex='0001')~~" },
    { "optional.byte.gone",
      R"~~(It:OptionalProperty@30/2 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.byte.intrusive",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive ByteProperty is not decoded)' hex='C8')~~" },
    { "optional.byte.intrusive.blank",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive ByteProperty is not decoded)' hex='00')~~" },
    { "optional.byte.set",
      R"~~(It:OptionalProperty@30/2 typed='200' hex='C801')~~" },
    { "optional.byte.unset",
      R"~~(It:OptionalProperty@30/2 typed='(unset)' hex='C800')~~" },
    { "optional.class.blank",
      R"~~(It:OptionalProperty@30/16 typed='(set: null)' hex='00000000000000000100000000000000')~~" },
    { "optional.class.gone",
      R"~~(It:OptionalProperty@30/16 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.class.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='BP_Hero_C (Class)' hex='<BP_Hero_C>' ptr=<BP_Hero_C> ptrName='BP_Hero_C' ptrClass='Class' ptrClassAt=<Class>)~~" },
    { "optional.class.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='(unset)' hex='0000000000000000')~~" },
    { "optional.class.set",
      R"~~(It:OptionalProperty@30/16 typed='BP_Hero_C (Class)' hex='<BP_Hero_C>0100000000000000' ptr=<BP_Hero_C> ptrName='BP_Hero_C' ptrClass='Class' ptrClassAt=<Class>)~~" },
    { "optional.class.unset",
      R"~~(It:OptionalProperty@30/16 typed='(unset)' hex='<BP_Hero_C>0000000000000000')~~" },
    { "optional.delegate.blank",
      R"~~(It:OptionalProperty@30/20 typed='(set)' hex='0000000000000000000000000000000001000000')~~" },
    { "optional.delegate.gone",
      R"~~(It:OptionalProperty@30/20 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.delegate.intrusive",
      R"~~(It:OptionalProperty@30/16 typed='(optional: the unset state of an intrusive DelegateProperty is not decoded)' hex='07000000460000000C00000000000000')~~" },
    { "optional.delegate.intrusive.blank",
      R"~~(It:OptionalProperty@30/16 typed='(optional: the unset state of an intrusive DelegateProperty is not decoded)' hex='00000000000000000000000000000000')~~" },
    { "optional.delegate.set",
      R"~~(It:OptionalProperty@30/20 typed='(set)' hex='07000000460000000C0000000000000001000000')~~" },
    { "optional.delegate.unset",
      R"~~(It:OptionalProperty@30/20 typed='(unset)' hex='07000000460000000C0000000000000000000000')~~" },
    { "optional.double.blank",
      R"~~(It:OptionalProperty@30/16 typed='0' hex='00000000000000000100000000000000')~~" },
    { "optional.double.gone",
      R"~~(It:OptionalProperty@30/16 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.double.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive DoubleProperty is not decoded)' hex='0000000000000440')~~" },
    { "optional.double.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive DoubleProperty is not decoded)' hex='0000000000000000')~~" },
    { "optional.double.set",
      R"~~(It:OptionalProperty@30/16 typed='2.500000000000000' hex='00000000000004400100000000000000')~~" },
    { "optional.double.unset",
      R"~~(It:OptionalProperty@30/16 typed='(unset)' hex='00000000000004400000000000000000')~~" },
    { "optional.enum.blank",
      R"~~(It:OptionalProperty@30/2 typed='EColor::Red' hex='0001')~~" },
    { "optional.enum.gone",
      R"~~(It:OptionalProperty@30/2 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.enum.intrusive",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive EnumProperty is not decoded)' hex='01')~~" },
    { "optional.enum.intrusive.blank",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive EnumProperty is not decoded)' hex='00')~~" },
    { "optional.enum.set",
      R"~~(It:OptionalProperty@30/2 typed='EColor::Green' hex='0101')~~" },
    { "optional.enum.unknown.blank",
      R"~~(It:OptionalProperty@30/2 typed='EColor::Red' hex='0001')~~" },
    { "optional.enum.unknown.gone",
      R"~~(It:OptionalProperty@30/2 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.enum.unknown.intrusive",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive EnumProperty is not decoded)' hex='09')~~" },
    { "optional.enum.unknown.intrusive.blank",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive EnumProperty is not decoded)' hex='00')~~" },
    { "optional.enum.unknown.set",
      R"~~(It:OptionalProperty@30/2 typed='9' hex='0901')~~" },
    { "optional.enum.unknown.unset",
      R"~~(It:OptionalProperty@30/2 typed='(unset)' hex='0900')~~" },
    { "optional.enum.unset",
      R"~~(It:OptionalProperty@30/2 typed='(unset)' hex='0100')~~" },
    { "optional.int.blank",
      R"~~(It:OptionalProperty@30/8 typed='0' hex='0000000001000000')~~" },
    { "optional.int.gone",
      R"~~(It:OptionalProperty@30/8 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.int.intrusive",
      R"~~(It:OptionalProperty@30/4 typed='(optional: the unset state of an intrusive IntProperty is not decoded)' hex='F7FFFFFF')~~" },
    { "optional.int.intrusive.blank",
      R"~~(It:OptionalProperty@30/4 typed='(optional: the unset state of an intrusive IntProperty is not decoded)' hex='00000000')~~" },
    { "optional.int.set",
      R"~~(It:OptionalProperty@30/8 typed='-9' hex='F7FFFFFF01000000')~~" },
    { "optional.int.unset",
      R"~~(It:OptionalProperty@30/8 typed='(unset)' hex='F7FFFFFF00000000')~~" },
    { "optional.interface.blank",
      R"~~(It:OptionalProperty@30/24 typed='(set: null)' hex='000000000000000000000000000000000100000000000000')~~" },
    { "optional.interface.gone",
      R"~~(It:OptionalProperty@30/24 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.interface.intrusive",
      R"~~(It:OptionalProperty@30/16 typed='(optional: the unset state of an intrusive InterfaceProperty is not decoded)' hex='<Hero>0000000000000000')~~" },
    { "optional.interface.intrusive.blank",
      R"~~(It:OptionalProperty@30/16 typed='(optional: the unset state of an intrusive InterfaceProperty is not decoded)' hex='00000000000000000000000000000000')~~" },
    { "optional.interface.set",
      R"~~(It:OptionalProperty@30/24 typed='Hero (BP_Hero_C)' hex='<Hero>00000000000000000100000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "optional.interface.unset",
      R"~~(It:OptionalProperty@30/24 typed='(unset)' hex='<Hero>00000000000000000000000000000000')~~" },
    { "optional.lazy.blank",
      R"~~(It:OptionalProperty@30/28 typed='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000000000000000000001000000')~~" },
    { "optional.lazy.gone",
      R"~~(It:OptionalProperty@30/28 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.lazy.intrusive",
      R"~~(It:OptionalProperty@30/24 typed='(optional: the unset state of an intrusive LazyObjectProperty is not decoded)' hex='000000000000000001000000020000000300000004000000')~~" },
    { "optional.lazy.intrusive.blank",
      R"~~(It:OptionalProperty@30/24 typed='(optional: the unset state of an intrusive LazyObjectProperty is not decoded)' hex='000000000000000000000000000000000000000000000000')~~" },
    { "optional.lazy.set",
      R"~~(It:OptionalProperty@30/28 typed='{00000001-00000002-00000003-00000004}' hex='00000000000000000100000002000000030000000400000001000000')~~" },
    { "optional.lazy.unset",
      R"~~(It:OptionalProperty@30/28 typed='(unset)' hex='00000000000000000100000002000000030000000400000000000000')~~" },
    { "optional.map.blank",
      R"~~(It:OptionalProperty@30/88 typed='(set)')~~" },
    { "optional.map.gone",
      R"~~(It:OptionalProperty@30/88 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.map.intrusive",
      R"~~(It:OptionalProperty@30/80 typed='(optional: the unset state of an intrusive MapProperty is not decoded)')~~" },
    { "optional.map.intrusive.blank",
      R"~~(It:OptionalProperty@30/80 typed='(optional: the unset state of an intrusive MapProperty is not decoded)')~~" },
    { "optional.map.set",
      R"~~(It:OptionalProperty@30/88 typed='(set)')~~" },
    { "optional.map.unset",
      R"~~(It:OptionalProperty@30/88 typed='(unset)')~~" },
    { "optional.name.blank",
      R"~~(It:OptionalProperty@30/12 typed='None' hex='000000000000000001000000' str='None')~~" },
    { "optional.name.gone",
      R"~~(It:OptionalProperty@30/12 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.name.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='Sword_1' hex='0C00000002000000' str='Sword_1')~~" },
    { "optional.name.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='None' hex='0000000000000000' str='None')~~" },
    { "optional.name.intrusive.unset",
      R"~~(It:OptionalProperty@30/8 typed='(unset)' hex='FFFFFFFFFFFFFFFF')~~" },
    { "optional.name.set",
      R"~~(It:OptionalProperty@30/12 typed='Sword_1' hex='0C0000000200000001000000' str='Sword_1')~~" },
    { "optional.name.unset",
      R"~~(It:OptionalProperty@30/12 typed='(unset)' hex='0C0000000200000000000000')~~" },
    { "optional.no-inner",
      R"~~(It:OptionalProperty@30/8 typed='(optional layout not recognised: size 8, value 0)' hex='0500000000000000')~~" },
    { "optional.no-size",
      R"~~(It:OptionalProperty@30/0 typed='(optional layout not recognised: size 0, value 4)')~~" },
    { "optional.object.blank",
      R"~~(It:OptionalProperty@30/16 typed='(set: null)' hex='00000000000000000100000000000000')~~" },
    { "optional.object.gone",
      R"~~(It:OptionalProperty@30/16 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.object.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "optional.object.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='(unset)' hex='0000000000000000')~~" },
    { "optional.object.no-name.blank",
      R"~~(It:OptionalProperty@30/16 typed='(set: null)' hex='00000000000000000100000000000000')~~" },
    { "optional.object.no-name.gone",
      R"~~(It:OptionalProperty@30/16 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.object.no-name.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='None (BP_Hero_C)' hex='<None>' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "optional.object.no-name.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='(unset)' hex='0000000000000000')~~" },
    { "optional.object.no-name.set",
      R"~~(It:OptionalProperty@30/16 typed='None (BP_Hero_C)' hex='<None>0100000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "optional.object.no-name.unset",
      R"~~(It:OptionalProperty@30/16 typed='(unset)' hex='<None>0000000000000000')~~" },
    { "optional.object.set",
      R"~~(It:OptionalProperty@30/16 typed='Hero (BP_Hero_C)' hex='<Hero>0100000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "optional.object.unset",
      R"~~(It:OptionalProperty@30/16 typed='(unset)' hex='<Hero>0000000000000000')~~" },
    { "optional.odd-size",
      R"~~(It:OptionalProperty@30/40 typed='(optional layout not recognised: size 40, value 4)' hex='05000000000000000000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "optional.odd.blank",
      R"~~(It:OptionalProperty@30/12 typed='(optional layout not recognised: size 12, value 8)' hex='000000000000000001000000')~~" },
    { "optional.odd.gone",
      R"~~(It:OptionalProperty@30/12 typed='(optional layout not recognised: size 12, value 8)')~~" },
    { "optional.odd.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive OddProperty is not decoded)' hex='8877665544332211')~~" },
    { "optional.odd.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive OddProperty is not decoded)' hex='0000000000000000')~~" },
    { "optional.odd.set",
      R"~~(It:OptionalProperty@30/12 typed='(optional layout not recognised: size 12, value 8)' hex='887766554433221101000000')~~" },
    { "optional.odd.unset",
      R"~~(It:OptionalProperty@30/12 typed='(optional layout not recognised: size 12, value 8)' hex='887766554433221100000000')~~" },
    { "optional.soft-class.blank",
      R"~~(It:OptionalProperty@30/48 typed='(none)' hex='000000000000000000000000000000000000000000000000000000000000000000000000000000000100000000000000')~~" },
    { "optional.soft-class.gone",
      R"~~(It:OptionalProperty@30/48 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.soft-class.intrusive",
      R"~~(It:OptionalProperty@30/40 typed='(optional: the unset state of an intrusive SoftClassProperty is not decoded)' hex='07000000460000000000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "optional.soft-class.intrusive.blank",
      R"~~(It:OptionalProperty@30/40 typed='(optional: the unset state of an intrusive SoftClassProperty is not decoded)' hex='00000000000000000000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "optional.soft-class.set",
      R"~~(It:OptionalProperty@30/48 typed='Hero (BP_Hero_C)' hex='070000004600000000000000000000000000000000000000000000000000000000000000000000000100000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> viaHandle)~~" },
    { "optional.soft-class.unset",
      R"~~(It:OptionalProperty@30/48 typed='(unset)' hex='070000004600000000000000000000000000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "optional.soft.blank",
      R"~~(It:OptionalProperty@30/48 typed='(none)' hex='000000000000000000000000000000000000000000000000000000000000000000000000000000000100000000000000')~~" },
    { "optional.soft.gone",
      R"~~(It:OptionalProperty@30/48 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.soft.intrusive",
      R"~~(It:OptionalProperty@30/40 typed='(optional: the unset state of an intrusive SoftObjectProperty is not decoded)' hex='00000000000000000400000000000000000000000000000000000000000000000000000000000000')~~" },
    { "optional.soft.intrusive.blank",
      R"~~(It:OptionalProperty@30/40 typed='(optional: the unset state of an intrusive SoftObjectProperty is not decoded)' hex='00000000000000000000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "optional.soft.set",
      R"~~(It:OptionalProperty@30/48 typed='/Game/Map' hex='000000000000000004000000000000000000000000000000000000000000000000000000000000000100000000000000')~~" },
    { "optional.soft.unset",
      R"~~(It:OptionalProperty@30/48 typed='(unset)' hex='000000000000000004000000000000000000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "optional.string.blank",
      R"~~(It:OptionalProperty@30/24 typed='""' hex='000000000000000000000000000000000100000000000000')~~" },
    { "optional.string.gone",
      R"~~(It:OptionalProperty@30/24 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.string.intrusive",
      R"~~(It:OptionalProperty@30/16 typed='"hello"' hex='<#1>0600000006000000' str='hello')~~" },
    { "optional.string.intrusive.blank",
      R"~~(It:OptionalProperty@30/16 typed='""' hex='00000000000000000000000000000000')~~" },
    { "optional.string.intrusive.unset",
      R"~~(It:OptionalProperty@30/16 typed='(unset)' hex='000000000000000000000000FFFFFFFF')~~" },
    { "optional.string.set",
      R"~~(It:OptionalProperty@30/24 typed='"hello"' hex='<#1>06000000060000000100000000000000' str='hello')~~" },
    { "optional.string.unset",
      R"~~(It:OptionalProperty@30/24 typed='(unset)' hex='<#1>06000000060000000000000000000000')~~" },
    { "optional.struct.beyond-object",
      R"~~(It:OptionalProperty@30/16 typed='{X=1.5, Y=0, ...}' hex='0000C03F000000000000000001000000' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "optional.struct.blank",
      R"~~(It:OptionalProperty@30/16 typed='{X=0, Y=0, ...}' hex='00000000000000000000000001000000' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "optional.struct.gone",
      R"~~(It:OptionalProperty@30/16 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.struct.intrusive",
      R"~~(It:OptionalProperty@30/12 typed='(optional: the unset state of an intrusive StructProperty is not decoded)' hex='0000C03F0000000000002040')~~" },
    { "optional.struct.intrusive.blank",
      R"~~(It:OptionalProperty@30/12 typed='(optional: the unset state of an intrusive StructProperty is not decoded)' hex='000000000000000000000000')~~" },
    { "optional.struct.moved.-8",
      R"~~(It:OptionalProperty@30/16 typed='{X=1.5, Y=0, ...}' hex='0000C03F000000000000000001000000' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "optional.struct.moved.8",
      R"~~(It:OptionalProperty@30/16 typed='{X=1.5, Y=0, ...}' hex='0000C03F000000000000000001000000' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "optional.struct.none.blank",
      R"~~(It:OptionalProperty@30/16 typed='(optional layout not recognised: size 16, value 12)' hex='00000000000000000000000001000000')~~" },
    { "optional.struct.none.gone",
      R"~~(It:OptionalProperty@30/16 typed='(optional layout not recognised: size 16, value 12)')~~" },
    { "optional.struct.none.intrusive",
      R"~~(It:OptionalProperty@30/12 typed='(optional: the unset state of an intrusive StructProperty is not decoded)' hex='0000C03F0000000000000000')~~" },
    { "optional.struct.none.intrusive.blank",
      R"~~(It:OptionalProperty@30/12 typed='(optional: the unset state of an intrusive StructProperty is not decoded)' hex='000000000000000000000000')~~" },
    { "optional.struct.none.set",
      R"~~(It:OptionalProperty@30/16 typed='(optional layout not recognised: size 16, value 12)' hex='0000C03F000000000000000001000000')~~" },
    { "optional.struct.none.unset",
      R"~~(It:OptionalProperty@30/16 typed='(optional layout not recognised: size 16, value 12)' hex='0000C03F000000000000000000000000')~~" },
    { "optional.struct.not-a-struct.blank",
      R"~~(It:OptionalProperty@30/16 typed='(optional layout not recognised: size 16, value 12)' hex='00000000000000000000000001000000')~~" },
    { "optional.struct.not-a-struct.gone",
      R"~~(It:OptionalProperty@30/16 typed='(optional layout not recognised: size 16, value 12)')~~" },
    { "optional.struct.not-a-struct.intrusive",
      R"~~(It:OptionalProperty@30/12 typed='(optional: the unset state of an intrusive StructProperty is not decoded)' hex='0000C03F0000000000000000')~~" },
    { "optional.struct.not-a-struct.intrusive.blank",
      R"~~(It:OptionalProperty@30/12 typed='(optional: the unset state of an intrusive StructProperty is not decoded)' hex='000000000000000000000000')~~" },
    { "optional.struct.not-a-struct.set",
      R"~~(It:OptionalProperty@30/16 typed='(optional layout not recognised: size 16, value 12)' hex='0000C03F000000000000000001000000')~~" },
    { "optional.struct.not-a-struct.unset",
      R"~~(It:OptionalProperty@30/16 typed='(optional layout not recognised: size 16, value 12)' hex='0000C03F000000000000000000000000')~~" },
    { "optional.struct.nothing-to-show",
      R"~~(It:OptionalProperty@30/16 typed='{Bare}' hex='00000000000000000000000001000000' structAt=<Thing+30> structClass=<Bare> struct='Bare')~~" },
    { "optional.struct.set",
      R"~~(It:OptionalProperty@30/16 typed='{X=1.5, Y=0, ...}' hex='0000C03F000000000000204001000000' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "optional.struct.size.0.0",
      R"~~(It:OptionalProperty@30/24 typed='(optional layout not recognised: size 24, value 0)' hex='4D0000000000000000000000000000000100000000000000')~~" },
    { "optional.struct.size.0.16",
      R"~~(It:OptionalProperty@30/24 typed='{First=77}' hex='4D0000000000000000000000000000000100000000000000' structAt=<Thing+30> structClass=<Wide> struct='Wide')~~" },
    { "optional.struct.size.1024.1024",
      R"~~(It:OptionalProperty@30/1032 typed='{First=77}' structAt=<Thing+30> structClass=<Wide> struct='Wide')~~" },
    { "optional.struct.size.1032.1032",
      R"~~(It:OptionalProperty@30/1040 typed='{Wide}' structAt=<Thing+30> structClass=<Wide> struct='Wide')~~" },
    { "optional.struct.size.1032.16",
      R"~~(It:OptionalProperty@30/1040 typed='{First=77}' structAt=<Thing+30> structClass=<Wide> struct='Wide')~~" },
    { "optional.struct.unset",
      R"~~(It:OptionalProperty@30/16 typed='(unset)' hex='0000C03F000000000000204000000000')~~" },
    { "optional.text.blank",
      R"~~(It:OptionalProperty@30/24 typed='""' hex='000000000000000000000000000000000100000000000000')~~" },
    { "optional.text.gone",
      R"~~(It:OptionalProperty@30/24 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.text.intrusive",
      R"~~(It:OptionalProperty@30/16 typed='"hello"' hex='<#1>0000000000000000' str='hello')~~" },
    { "optional.text.intrusive.blank",
      R"~~(It:OptionalProperty@30/16 typed='(unset)' hex='00000000000000000000000000000000')~~" },
    { "optional.text.set",
      R"~~(It:OptionalProperty@30/24 typed='"hello"' hex='<#1>00000000000000000100000000000000' str='hello')~~" },
    { "optional.text.unset",
      R"~~(It:OptionalProperty@30/24 typed='(unset)' hex='<#1>00000000000000000000000000000000')~~" },
    { "optional.unsized",
      R"~~(It:OptionalProperty@30/8 typed='(optional layout not recognised: size 8, value 0)' hex='FFFFFFFFFFFFFFFF')~~" },
    { "optional.utf8.blank",
      R"~~(It:OptionalProperty@30/24 typed='""' hex='000000000000000000000000000000000100000000000000')~~" },
    { "optional.utf8.gone",
      R"~~(It:OptionalProperty@30/24 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.utf8.intrusive",
      R"~~(It:OptionalProperty@30/16 typed='"hello"' hex='<#1>0600000006000000' str='hello')~~" },
    { "optional.utf8.intrusive.blank",
      R"~~(It:OptionalProperty@30/16 typed='""' hex='00000000000000000000000000000000')~~" },
    { "optional.utf8.set",
      R"~~(It:OptionalProperty@30/24 typed='"hello"' hex='<#1>06000000060000000100000000000000' str='hello')~~" },
    { "optional.utf8.unset",
      R"~~(It:OptionalProperty@30/24 typed='(unset)' hex='<#1>06000000060000000000000000000000')~~" },
    { "optional.weak.blank",
      R"~~(It:OptionalProperty@30/12 typed='null' hex='000000000000000001000000')~~" },
    { "optional.weak.dying.blank",
      R"~~(It:OptionalProperty@30/12 typed='null' hex='000000000000000001000000')~~" },
    { "optional.weak.dying.gone",
      R"~~(It:OptionalProperty@30/12 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.weak.dying.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive WeakObjectProperty is not decoded)' hex='0800000050000000')~~" },
    { "optional.weak.dying.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive WeakObjectProperty is not decoded)' hex='0000000000000000')~~" },
    { "optional.weak.dying.set",
      R"~~(It:OptionalProperty@30/12 typed='Dying (BP_Hero_C) [garbage]' hex='080000005000000001000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> viaHandle)~~" },
    { "optional.weak.dying.unset",
      R"~~(It:OptionalProperty@30/12 typed='(unset)' hex='080000005000000000000000')~~" },
    { "optional.weak.gone",
      R"~~(It:OptionalProperty@30/12 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.weak.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive WeakObjectProperty is not decoded)' hex='0700000046000000')~~" },
    { "optional.weak.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive WeakObjectProperty is not decoded)' hex='0000000000000000')~~" },
    { "optional.weak.no-name",
      R"~~(It:OptionalProperty@30/12 typed='None (BP_Hero_C)' hex='090000005A00000001000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> viaHandle)~~" },
    { "optional.weak.set",
      R"~~(It:OptionalProperty@30/12 typed='Hero (BP_Hero_C)' hex='070000004600000001000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> viaHandle)~~" },
    { "optional.weak.stale.blank",
      R"~~(It:OptionalProperty@30/12 typed='null' hex='000000000000000001000000')~~" },
    { "optional.weak.stale.gone",
      R"~~(It:OptionalProperty@30/12 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.weak.stale.intrusive",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive WeakObjectProperty is not decoded)' hex='0700000047000000')~~" },
    { "optional.weak.stale.intrusive.blank",
      R"~~(It:OptionalProperty@30/8 typed='(optional: the unset state of an intrusive WeakObjectProperty is not decoded)' hex='0000000000000000')~~" },
    { "optional.weak.stale.set",
      R"~~(It:OptionalProperty@30/12 typed='null (stale)' hex='070000004700000001000000')~~" },
    { "optional.weak.stale.unset",
      R"~~(It:OptionalProperty@30/12 typed='(unset)' hex='070000004700000000000000')~~" },
    { "optional.weak.unset",
      R"~~(It:OptionalProperty@30/12 typed='(unset)' hex='070000004600000000000000')~~" },
    { "page.delegate.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='(unbound)' hex='00000000000000000000000000000000'
    el[1] value='Hero::OnHit' hex='07000000460000000800000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.delegate.empty",
      R"~~(read ok)~~" },
    { "page.delegate.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='(unbound)' hex='00000000000000000000000000000000'
    el[1] value='Hero::OnHit' hex='07000000460000000800000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.delegate.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='(unbound)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "page.delegate.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.delegate.last",
      R"~~(read ok total=5 read=1
    el[4] value='(unbound)' hex='00000000000000000000000000000000')~~" },
    { "page.delegate.middle",
      R"~~(read ok total=5 read=2
    el[2] value='(unbound)' hex='00000000000000000000000000000000'
    el[3] value='Hero::OnHit' hex='07000000460000000800000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.delegate.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.delegate.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.delegate.null",
      R"~~(read ok total=3)~~" },
    { "page.delegate.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.delegate.size-huge",
      R"~~(read error='unexpected FScriptDelegate element size 70000')~~" },
    { "page.delegate.size-negative",
      R"~~(read error='unexpected FScriptDelegate element size -1')~~" },
    { "page.fieldpath.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='(unset)' hex='0000000000000000000000000000000000000000000000000000000000000000'
    el[1] value='Health.Hero' hex='00000000000000000000000000000000<#3>0200000002000000')~~" },
    { "page.fieldpath.empty",
      R"~~(read ok)~~" },
    { "page.fieldpath.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='(unset)' hex='0000000000000000000000000000000000000000000000000000000000000000'
    el[1] value='Health.Hero' hex='00000000000000000000000000000000<#3>0200000002000000')~~" },
    { "page.fieldpath.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='(unset)' hex='0000000000000000000000000000000000000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "page.fieldpath.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.fieldpath.last",
      R"~~(read ok total=5 read=1
    el[4] value='(unset)' hex='0000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "page.fieldpath.middle",
      R"~~(read ok total=5 read=2
    el[2] value='(unset)' hex='0000000000000000000000000000000000000000000000000000000000000000'
    el[3] value='Health.Hero' hex='00000000000000000000000000000000<#4>0200000002000000')~~" },
    { "page.fieldpath.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.fieldpath.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.fieldpath.null",
      R"~~(read ok total=3)~~" },
    { "page.fieldpath.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.fieldpath.size-negative",
      R"~~(read error='FieldPath ElementSize -1 is too small to hold a path')~~" },
    { "page.interface.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='null' hex='00000000000000000000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='<Hero>0000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.interface.empty",
      R"~~(read ok)~~" },
    { "page.interface.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='null' hex='00000000000000000000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='<Hero>0000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.interface.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='00000000000000000000000000000000'
    el[1] value='???' hex='????????????????????????????????'
    el[2] value='???' hex='????????????????????????????????')~~" },
    { "page.interface.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.interface.last",
      R"~~(read ok total=5 read=1
    el[4] value='null' hex='00000000000000000000000000000000')~~" },
    { "page.interface.middle",
      R"~~(read ok total=5 read=2
    el[2] value='null' hex='00000000000000000000000000000000'
    el[3] value='Hero (BP_Hero_C)' hex='<Hero>0000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.interface.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.interface.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.interface.null",
      R"~~(read ok total=3)~~" },
    { "page.interface.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.interface.size-huge",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='00000000000000000000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='<Hero>0000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='null' hex='00000000000000000000000000000000')~~" },
    { "page.interface.size-negative",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='00000000000000000000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='<Hero>0000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='null' hex='00000000000000000000000000000000')~~" },
    { "page.lazy.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[1] value='{00000000-00000000-00000000-00000000} Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.lazy.empty",
      R"~~(read ok)~~" },
    { "page.lazy.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[1] value='{00000000-00000000-00000000-00000000} Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.lazy.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[1] value='???' hex='????????????????????????????????'
    el[2] value='???' hex='????????????????????????????????')~~" },
    { "page.lazy.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.lazy.last",
      R"~~(read ok total=5 read=1
    el[4] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000')~~" },
    { "page.lazy.middle",
      R"~~(read ok total=5 read=2
    el[2] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[3] value='{00000000-00000000-00000000-00000000} Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.lazy.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.lazy.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.lazy.null",
      R"~~(read ok total=3)~~" },
    { "page.lazy.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.lazy.size-huge",
      R"~~(read ok total=3 read=3
    el[0] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[1] value='{00000000-00000000-00000000-00000000} Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000')~~" },
    { "page.lazy.size-huge [U]",
      R"~~(read ok total=3 read=3
    el[0] value='{00000000-00000000-00000000-00000007}' hex='00000000000000000000000000000000'
    el[1] value='{00000000-00000000-00000000-00000000}' hex='46000000000000000000000000000000'
    el[2] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000')~~" },
    { "page.lazy.size-negative",
      R"~~(read ok total=3 read=3
    el[0] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000'
    el[1] value='{00000000-00000000-00000000-00000000} Hero (BP_Hero_C)' hex='07000000460000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000')~~" },
    { "page.lazy.size-negative [U]",
      R"~~(read ok total=3 read=3
    el[0] value='{00000000-00000000-00000000-00000007}' hex='00000000000000000000000000000000'
    el[1] value='{00000000-00000000-00000000-00000000}' hex='46000000000000000000000000000000'
    el[2] value='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000')~~" },
    { "page.multicast.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='(0 bindings)' hex='00000000000000000000000000000000'
    el[1] value='(1 binding) [Hero::OnHit]' hex='<#3>0100000001000000')~~" },
    { "page.multicast.empty",
      R"~~(read ok)~~" },
    { "page.multicast.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='(0 bindings)' hex='00000000000000000000000000000000'
    el[1] value='(1 binding) [Hero::OnHit]' hex='<#3>0100000001000000')~~" },
    { "page.multicast.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='(0 bindings)' hex='00000000000000000000000000000000'
    el[1] value='???' hex='????????????????????????????????'
    el[2] value='???' hex='????????????????????????????????')~~" },
    { "page.multicast.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.multicast.last",
      R"~~(read ok total=5 read=1
    el[4] value='(0 bindings)' hex='00000000000000000000000000000000')~~" },
    { "page.multicast.middle",
      R"~~(read ok total=5 read=2
    el[2] value='(0 bindings)' hex='00000000000000000000000000000000'
    el[3] value='(1 binding) [Hero::OnHit]' hex='<#4>0100000001000000')~~" },
    { "page.multicast.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.multicast.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.multicast.null",
      R"~~(read ok total=3)~~" },
    { "page.multicast.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.multicast.size-huge",
      R"~~(read error='unexpected multicast element size 70000')~~" },
    { "page.multicast.size-negative",
      R"~~(read error='unexpected multicast element size -1')~~" },
    { "page.name.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='Sword' hex='0800000000000000' raw=8
    el[1] value='Sword_0' hex='0800000001000000' raw=8)~~" },
    { "page.name.empty",
      R"~~(read ok)~~" },
    { "page.name.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='Sword' hex='0800000000000000' raw=8
    el[1] value='Sword_0' hex='0800000001000000' raw=8)~~" },
    { "page.name.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='Sword' hex='0800000000000000' raw=8
    el[1] value='???' hex='??'
    el[2] value='???' hex='??')~~" },
    { "page.name.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.name.last",
      R"~~(read ok total=5 read=1
    el[4] value='Sword_3' hex='0800000004000000' raw=8)~~" },
    { "page.name.middle",
      R"~~(read ok total=5 read=2
    el[2] value='Sword_1' hex='0800000002000000' raw=8
    el[3] value='Sword_2' hex='0800000003000000' raw=8)~~" },
    { "page.name.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.name.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.name.null",
      R"~~(read ok total=3)~~" },
    { "page.name.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.name.size-huge",
      R"~~(read error='Invalid element size')~~" },
    { "page.name.size-negative",
      R"~~(read error='Invalid element size')~~" },
    { "page.number.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='100' hex='64000000'
    el[1] value='101' hex='65000000')~~" },
    { "page.number.empty",
      R"~~(read ok)~~" },
    { "page.number.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='100' hex='64000000'
    el[1] value='101' hex='65000000')~~" },
    { "page.number.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='100' hex='64000000'
    el[1] value='???' hex='??'
    el[2] value='???' hex='??')~~" },
    { "page.number.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.number.last",
      R"~~(read ok total=5 read=1
    el[4] value='104' hex='68000000')~~" },
    { "page.number.middle",
      R"~~(read ok total=5 read=2
    el[2] value='102' hex='66000000'
    el[3] value='103' hex='67000000')~~" },
    { "page.number.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.number.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.number.null",
      R"~~(read ok total=3)~~" },
    { "page.number.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.number.size-huge",
      R"~~(read error='Invalid element size')~~" },
    { "page.number.size-negative",
      R"~~(read error='Invalid element size')~~" },
    { "page.object.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='null' hex='0000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.object.empty",
      R"~~(read ok)~~" },
    { "page.object.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='null' hex='0000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.object.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='0000000000000000'
    el[1] value='???' hex='????????????????'
    el[2] value='???' hex='????????????????')~~" },
    { "page.object.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.object.last",
      R"~~(read ok total=5 read=1
    el[4] value='null' hex='0000000000000000')~~" },
    { "page.object.middle",
      R"~~(read ok total=5 read=2
    el[2] value='null' hex='0000000000000000'
    el[3] value='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.object.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.object.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.object.null",
      R"~~(read ok total=3)~~" },
    { "page.object.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.object.size-huge",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='0000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='null' hex='0000000000000000')~~" },
    { "page.object.size-negative",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='0000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='null' hex='0000000000000000')~~" },
    { "page.soft.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map' hex='00000000000000000400000000000000' raw=4)~~" },
    { "page.soft.before-the-start [U]",
      R"~~(read ok total=5 read=2
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map' hex='00000000000000000000000000000000' raw=4)~~" },
    { "page.soft.empty",
      R"~~(read ok)~~" },
    { "page.soft.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map' hex='00000000000000000400000000000000' raw=4)~~" },
    { "page.soft.first-two [U]",
      R"~~(read ok total=5 read=2
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map' hex='00000000000000000000000000000000' raw=4)~~" },
    { "page.soft.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "page.soft.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.soft.last",
      R"~~(read ok total=5 read=1
    el[4] value='(none)' hex='00000000000000000000000000000000')~~" },
    { "page.soft.middle",
      R"~~(read ok total=5 read=2
    el[2] value='(none)' hex='00000000000000000000000000000000'
    el[3] value='/Game/Map' hex='00000000000000000400000000000000' raw=4)~~" },
    { "page.soft.middle [U]",
      R"~~(read ok total=5 read=2
    el[2] value='(none)' hex='00000000000000000000000000000000'
    el[3] value='/Game/Map' hex='00000000000000000000000000000000' raw=4)~~" },
    { "page.soft.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.soft.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.soft.null",
      R"~~(read ok total=3)~~" },
    { "page.soft.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.soft.size-huge",
      R"~~(read ok total=3 read=3
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map' hex='00000000000000000400000000000000' raw=4
    el[2] value='(none)' hex='00000000000000000000000000000000')~~" },
    { "page.soft.size-huge [U]",
      R"~~(read ok total=3 read=3
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map' hex='00000000000000000000000000000000' raw=4
    el[2] value='(none)' hex='00000000000000000000000000000000')~~" },
    { "page.soft.size-negative",
      R"~~(read ok total=3 read=3
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map' hex='00000000000000000400000000000000' raw=4
    el[2] value='(none)' hex='00000000000000000000000000000000')~~" },
    { "page.soft.size-negative [U]",
      R"~~(read ok total=3 read=3
    el[0] value='(none)' hex='00000000000000000000000000000000'
    el[1] value='/Game/Map' hex='00000000000000000000000000000000' raw=4
    el[2] value='(none)' hex='00000000000000000000000000000000')~~" },
    { "page.string.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Hello' hex='<#3>0600000006000000')~~" },
    { "page.string.empty",
      R"~~(read ok)~~" },
    { "page.string.first-two",
      R"~~(read ok total=5 read=2
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Hello' hex='<#3>0600000006000000')~~" },
    { "page.string.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "page.string.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.string.last",
      R"~~(read ok total=5 read=1
    el[4] hex='00000000000000000000000000000000')~~" },
    { "page.string.middle",
      R"~~(read ok total=5 read=2
    el[2] hex='00000000000000000000000000000000'
    el[3] value='Hello' hex='<#4>0600000006000000')~~" },
    { "page.string.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.string.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.string.null",
      R"~~(read ok total=3)~~" },
    { "page.string.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.string.size-huge",
      R"~~(read ok total=3 read=3
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Hello' hex='<#3>0600000006000000'
    el[2] hex='00000000000000000000000000000000')~~" },
    { "page.string.size-negative",
      R"~~(read ok total=3 read=3
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Hello' hex='<#3>0600000006000000'
    el[2] hex='00000000000000000000000000000000')~~" },
    { "page.struct.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='{Kind=0, Amount=100}' hex='0000000064000000'
      .Kind:IntProperty@0/4 value='0'
      .Amount:IntProperty@4/4 value='100'
    el[1] value='{Kind=0, Amount=101}' hex='0000000065000000'
      .Kind:IntProperty@0/4 value='0'
      .Amount:IntProperty@4/4 value='101')~~" },
    { "page.struct.empty",
      R"~~(read ok)~~" },
    { "page.struct.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='{Kind=0, Amount=100}' hex='0000000064000000'
      .Kind:IntProperty@0/4 value='0'
      .Amount:IntProperty@4/4 value='100'
    el[1] value='{Kind=0, Amount=101}' hex='0000000065000000'
      .Kind:IntProperty@0/4 value='0'
      .Amount:IntProperty@4/4 value='101')~~" },
    { "page.struct.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='{Kind=0, Amount=100}' hex='0000000064000000'
      .Kind:IntProperty@0/4 value='0'
      .Amount:IntProperty@4/4 value='100'
    el[1] value='???'
    el[2] value='???')~~" },
    { "page.struct.header-gone",
      R"~~(read error='Failed to read TArray header')~~" },
    { "page.struct.last",
      R"~~(read ok total=5 read=1
    el[4] value='{Kind=0, Amount=104}' hex='0000000068000000'
      .Kind:IntProperty@0/4 value='0'
      .Amount:IntProperty@4/4 value='104')~~" },
    { "page.struct.middle",
      R"~~(read ok total=5 read=2
    el[2] value='{Kind=0, Amount=102}' hex='0000000066000000'
      .Kind:IntProperty@0/4 value='0'
      .Amount:IntProperty@4/4 value='102'
    el[3] value='{Kind=0, Amount=103}' hex='0000000067000000'
      .Kind:IntProperty@0/4 value='0'
      .Amount:IntProperty@4/4 value='103')~~" },
    { "page.struct.most",
      R"~~(read ok total=5000 read=4900)~~" },
    { "page.struct.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.struct.null",
      R"~~(read ok total=3)~~" },
    { "page.struct.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.struct.size-huge",
      R"~~(read error='Invalid struct element size' total=3)~~" },
    { "page.struct.size-negative",
      R"~~(read error='Invalid struct element size' total=3)~~" },
    { "page.utf8.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Hello' hex='<#3>0600000006000000')~~" },
    { "page.utf8.empty",
      R"~~(read ok)~~" },
    { "page.utf8.first-two",
      R"~~(read ok total=5 read=2
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Hello' hex='<#3>0600000006000000')~~" },
    { "page.utf8.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] hex='00000000000000000000000000000000'
    el[1] value='???'
    el[2] value='???')~~" },
    { "page.utf8.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.utf8.last",
      R"~~(read ok total=5 read=1
    el[4] hex='00000000000000000000000000000000')~~" },
    { "page.utf8.middle",
      R"~~(read ok total=5 read=2
    el[2] hex='00000000000000000000000000000000'
    el[3] value='Hello' hex='<#4>0600000006000000')~~" },
    { "page.utf8.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.utf8.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.utf8.null",
      R"~~(read ok total=3)~~" },
    { "page.utf8.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.utf8.size-huge",
      R"~~(read ok total=3 read=3
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Hello' hex='<#3>0600000006000000'
    el[2] hex='00000000000000000000000000000000')~~" },
    { "page.utf8.size-negative",
      R"~~(read ok total=3 read=3
    el[0] hex='00000000000000000000000000000000'
    el[1] value='Hello' hex='<#3>0600000006000000'
    el[2] hex='00000000000000000000000000000000')~~" },
    { "page.weak.before-the-start",
      R"~~(read ok total=5 read=2
    el[0] value='null' hex='0000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='0000000700000046' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.weak.empty",
      R"~~(read ok)~~" },
    { "page.weak.first-two",
      R"~~(read ok total=5 read=2
    el[0] value='null' hex='0000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='0000000700000046' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.weak.gone-from-one",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='0000000000000000'
    el[1] value='???' hex='????????????????'
    el[2] value='???' hex='????????????????')~~" },
    { "page.weak.header-gone",
      R"~~(read error='TArray read failed')~~" },
    { "page.weak.last",
      R"~~(read ok total=5 read=1
    el[4] value='null' hex='0000000000000000')~~" },
    { "page.weak.middle",
      R"~~(read ok total=5 read=2
    el[2] value='null' hex='0000000000000000'
    el[3] value='Hero (BP_Hero_C)' hex='0000000700000046' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C')~~" },
    { "page.weak.most",
      R"~~(read ok total=5000 read=4096)~~" },
    { "page.weak.none-asked",
      R"~~(read ok total=5)~~" },
    { "page.weak.null",
      R"~~(read ok total=3)~~" },
    { "page.weak.past-the-end",
      R"~~(read ok total=5)~~" },
    { "page.weak.size-huge",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='0000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='0000000700000046' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='null' hex='0000000000000000')~~" },
    { "page.weak.size-negative",
      R"~~(read ok total=3 read=3
    el[0] value='null' hex='0000000000000000'
    el[1] value='Hero (BP_Hero_C)' hex='0000000700000046' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C'
    el[2] value='null' hex='0000000000000000')~~" },
    { "preview.-1",
      R"~~(It:StructProperty@30/32 typed='f:[0.0000, 0.0000, 0.0000, 0.0000, 0.0000, 0.0000, 0.0000, 0.0000]' hex='0100000002000000030000000400000005000000060000000700000008000000' structAt=<Thing+30> structClass=<Eight> struct='Eight')~~" },
    { "preview.0",
      R"~~(It:StructProperty@30/32 typed='f:[0.0000, 0.0000, 0.0000, 0.0000, 0.0000, 0.0000, 0.0000, 0.0000]' hex='0100000002000000030000000400000005000000060000000700000008000000' structAt=<Thing+30> structClass=<Eight> struct='Eight')~~" },
    { "preview.1",
      R"~~(It:StructProperty@30/32 typed='{A=1, ...}' hex='0100000002000000030000000400000005000000060000000700000008000000' structAt=<Thing+30> structClass=<Eight> struct='Eight')~~" },
    { "preview.6",
      R"~~(It:StructProperty@30/32 typed='{A=1, B=2, C=3, D=4, E=5, F=6, ...}' hex='0100000002000000030000000400000005000000060000000700000008000000' structAt=<Thing+30> structClass=<Eight> struct='Eight')~~" },
    { "preview.9",
      R"~~(It:StructProperty@30/32 typed='{A=1, B=2, C=3, D=4, E=5, F=6, ...}' hex='0100000002000000030000000400000005000000060000000700000008000000' structAt=<Thing+30> structClass=<Eight> struct='Eight')~~" },
    { "raw",
      R"~~(object at=<#1> name='Vector' class='Vector' classAt=<Vector> size=12
X:FloatProperty@0/4 typed='1' hex='0000803F'
Y:FloatProperty@4/4 typed='2' hex='00000040'
Z:FloatProperty@8/4 typed='0' hex='00000000')~~" },
    { "raw.class-gone",
      R"~~(object at=<#1> classAt=<gone> stale)~~" },
    { "raw.nameless",
      R"~~(object at=<#1> name='Vector' class='Vector' classAt=<Vector> size=12
X:FloatProperty@0/4 typed='0' hex='00000000'
Y:FloatProperty@4/4 typed='0' hex='00000000'
Z:FloatProperty@8/4 typed='0' hex='00000000')~~" },
    { "raw.odd-bytes",
      R"~~(object at=<#1> name='Vector' class='Vector' classAt=<Vector> size=12
X:FloatProperty@0/4 typed='0' hex='00000000'
Y:FloatProperty@4/4 typed='0' hex='00000000'
Z:FloatProperty@8/4 typed='0' hex='00000000')~~" },
    { "ref.AssetClassProperty [U]",
      R"~~(It:AssetClassProperty@30/32 typed='/Game/Map.Map' hex='07000000460000000000000000000000<#1>0E0000000E000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='/Game/Map.Map')~~" },
    { "ref.AssetClassProperty.gone [U]",
      R"~~(It:AssetClassProperty@30/32 typed='(soft reference — unreadable at +0x30, not read)')~~" },
    { "ref.AssetClassProperty.null [U]",
      R"~~(It:AssetClassProperty@30/32 typed='(none)' hex='0000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "ref.AssetClassProperty.pathless [U]",
      R"~~(It:AssetClassProperty@30/32 typed='Hero (BP_Hero_C)' hex='0700000046000000000000000000000000000000000000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.AssetObjectProperty [U]",
      R"~~(It:AssetObjectProperty@30/32 typed='/Game/Map.Map' hex='07000000460000000000000000000000<#1>0E0000000E000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='/Game/Map.Map')~~" },
    { "ref.AssetObjectProperty.gone [U]",
      R"~~(It:AssetObjectProperty@30/32 typed='(soft reference — unreadable at +0x30, not read)')~~" },
    { "ref.AssetObjectProperty.null [U]",
      R"~~(It:AssetObjectProperty@30/32 typed='(none)' hex='0000000000000000000000000000000000000000000000000000000000000000')~~" },
    { "ref.AssetObjectProperty.pathless [U]",
      R"~~(It:AssetObjectProperty@30/32 typed='Hero (BP_Hero_C)' hex='0700000046000000000000000000000000000000000000000000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.ClassProperty",
      R"~~(It:ClassProperty@30/8 hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.ClassProperty.gone",
      R"~~(It:ClassProperty@30/8 typed='(object pointer — unreadable at +0x30, not read)')~~" },
    { "ref.ClassProperty.no-class",
      R"~~(It:ClassProperty@30/8 hex='<Orphan>' ptr=<Orphan> ptrName='Orphan')~~" },
    { "ref.ClassProperty.no-name",
      R"~~(It:ClassProperty@30/8 hex='<None>' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.ClassProperty.null",
      R"~~(It:ClassProperty@30/8 hex='0000000000000000')~~" },
    { "ref.ClassProperty.wild",
      R"~~(It:ClassProperty@30/8 hex='00007FFFFFFF1230' ptr=0x7FFFFFFF1230)~~" },
    { "ref.InterfaceProperty",
      R"~~(It:InterfaceProperty@30/16 hex='<Hero> 0000000000000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.InterfaceProperty.gone",
      R"~~(It:InterfaceProperty@30/16 typed='(interface — unreadable at +0x30, not read)')~~" },
    { "ref.InterfaceProperty.half-gone",
      R"~~(It:InterfaceProperty@30/16 typed='(interface — unreadable at +0x30, not read)')~~" },
    { "ref.InterfaceProperty.implementation",
      R"~~(It:InterfaceProperty@30/16 hex='<Hero> <Hero+48>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.InterfaceProperty.no-class",
      R"~~(It:InterfaceProperty@30/16 hex='<Orphan> 0000000000000000' ptr=<Orphan> ptrName='Orphan')~~" },
    { "ref.InterfaceProperty.no-name",
      R"~~(It:InterfaceProperty@30/16 hex='<None> 0000000000000000' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.InterfaceProperty.null",
      R"~~(It:InterfaceProperty@30/16 hex='0000000000000000 0000000000000000')~~" },
    { "ref.InterfaceProperty.wild",
      R"~~(It:InterfaceProperty@30/16 hex='00007FFFFFFF1230 0000000000000000' ptr=0x7FFFFFFF1230)~~" },
    { "ref.LazyObjectProperty.4.22 [U]",
      R"~~(It:LazyObjectProperty@30/28 typed='{00000001-00000002-00000003-ABCDEF01}' hex='00000000000000000000000001000000020000000300000001EFCDAB' str='{00000001-00000002-00000003-ABCDEF01}')~~" },
    { "ref.LazyObjectProperty.5.4",
      R"~~(It:LazyObjectProperty@30/24 typed='{00000001-00000002-00000003-ABCDEF01} Hero (BP_Hero_C)' hex='070000004600000001000000020000000300000001EFCDAB' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='{00000001-00000002-00000003-ABCDEF01}')~~" },
    { "ref.LazyObjectProperty.dying",
      R"~~(It:LazyObjectProperty@30/24 typed='{00000000-00000000-00000000-00000000} Dying (BP_Hero_C) [garbage]' hex='080000005000000000000000000000000000000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='{00000000-00000000-00000000-00000000}')~~" },
    { "ref.LazyObjectProperty.dying [U]",
      R"~~(It:LazyObjectProperty@30/28 typed='{00000000-00000000-00000000-00000000} Dying (BP_Hero_C) [garbage]' hex='08000000500000000000000000000000000000000000000000000000' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='{00000000-00000000-00000000-00000000}')~~" },
    { "ref.LazyObjectProperty.gone",
      R"~~(It:LazyObjectProperty@30/24 typed='(lazy reference — unreadable at +0x30, not read)')~~" },
    { "ref.LazyObjectProperty.half-gone",
      R"~~(It:LazyObjectProperty@30/24 typed='(lazy reference — unreadable at +0x30, not read)')~~" },
    { "ref.LazyObjectProperty.no-size",
      R"~~(It:LazyObjectProperty@30/0 typed='{00000002-00000003-00000004-00000005}' str='{00000002-00000003-00000004-00000005}')~~" },
    { "ref.LazyObjectProperty.no-size [U]",
      R"~~(It:LazyObjectProperty@30/0 typed='{00000003-00000004-00000005-00000006}' str='{00000003-00000004-00000005-00000006}')~~" },
    { "ref.LazyObjectProperty.null",
      R"~~(It:LazyObjectProperty@30/24 typed='{00000000-00000000-00000000-00000000}' hex='000000000000000000000000000000000000000000000000' str='{00000000-00000000-00000000-00000000}')~~" },
    { "ref.LazyObjectProperty.null [U]",
      R"~~(It:LazyObjectProperty@30/28 typed='{00000000-00000000-00000000-00000000}' hex='00000000000000000000000000000000000000000000000000000000' str='{00000000-00000000-00000000-00000000}')~~" },
    { "ref.ObjectProperty",
      R"~~(It:ObjectProperty@30/8 hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.ObjectProperty.gone",
      R"~~(It:ObjectProperty@30/8 typed='(object pointer — unreadable at +0x30, not read)')~~" },
    { "ref.ObjectProperty.no-class",
      R"~~(It:ObjectProperty@30/8 hex='<Orphan>' ptr=<Orphan> ptrName='Orphan')~~" },
    { "ref.ObjectProperty.no-name",
      R"~~(It:ObjectProperty@30/8 hex='<None>' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.ObjectProperty.null",
      R"~~(It:ObjectProperty@30/8 hex='0000000000000000')~~" },
    { "ref.ObjectProperty.wild",
      R"~~(It:ObjectProperty@30/8 hex='00007FFFFFFF1230' ptr=0x7FFFFFFF1230)~~" },
    { "ref.SoftClassProperty.4.22 [U]",
      R"~~(It:SoftClassProperty@30/40 typed='/Game/Map.Map:Inside' hex='070000004600000000000000000000000B00000000000000<#1>...' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='/Game/Map.Map:Inside')~~" },
    { "ref.SoftClassProperty.5.0",
      R"~~(It:SoftClassProperty@30/40 typed='/Game/Map.Map' hex='000000000000000000000000000000000B000000000000000000000000000000...' str='/Game/Map.Map')~~" },
    { "ref.SoftClassProperty.5.2",
      R"~~(It:SoftClassProperty@30/48 typed='/Game/Map.Map' hex='0000000000000000000000000000000004000000000000000B00000000000000...' str='/Game/Map.Map')~~" },
    { "ref.SoftClassProperty.5.4",
      R"~~(It:SoftClassProperty@30/40 typed='/Game/Map.Map' hex='070000004600000004000000000000000B000000000000000000000000000000...' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='/Game/Map.Map')~~" },
    { "ref.SoftClassProperty.5.4.inside",
      R"~~(It:SoftClassProperty@30/40 typed='/Game/Map.Map:PersistentLevel.Door' hex='000000000000000004000000000000000B00000000000000<#1>...' str='/Game/Map.Map:PersistentLevel.Door')~~" },
    { "ref.SoftClassProperty.gone",
      R"~~(It:SoftClassProperty@30/40 typed='(soft reference — unreadable at +0x30, not read)')~~" },
    { "ref.SoftClassProperty.half-gone",
      R"~~(It:SoftClassProperty@30/40 typed='(soft reference — unreadable at +0x30, not read)')~~" },
    { "ref.SoftClassProperty.no-size",
      R"~~(It:SoftClassProperty@30/0 typed='/Game/Map./Game/Other' str='/Game/Map./Game/Other')~~" },
    { "ref.SoftClassProperty.no-size [U]",
      R"~~(It:SoftClassProperty@30/0 typed='/Game/Other' str='/Game/Other')~~" },
    { "ref.SoftClassProperty.null",
      R"~~(It:SoftClassProperty@30/40 typed='(none)' hex='0000000000000000000000000000000000000000000000000000000000000000...')~~" },
    { "ref.SoftClassProperty.pathless",
      R"~~(It:SoftClassProperty@30/40 typed='Hero (BP_Hero_C)' hex='0700000046000000000000000000000000000000000000000000000000000000...' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.SoftClassProperty.pathless.dying",
      R"~~(It:SoftClassProperty@30/40 typed='Dying (BP_Hero_C) [garbage]' hex='0800000050000000000000000000000000000000000000000000000000000000...' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.SoftClassProperty.pathless.no-name",
      R"~~(It:SoftClassProperty@30/40 typed='None (BP_Hero_C)' hex='090000005A000000000000000000000000000000000000000000000000000000...' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.SoftClassProperty.pathless.stale",
      R"~~(It:SoftClassProperty@30/40 typed='(none)' hex='0700000047000000000000000000000000000000000000000000000000000000...')~~" },
    { "ref.SoftObjectProperty.4.22 [U]",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:Inside' hex='070000004600000000000000000000000B00000000000000<#1>...' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='/Game/Map.Map:Inside')~~" },
    { "ref.SoftObjectProperty.5.0",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map' hex='000000000000000000000000000000000B000000000000000000000000000000...' str='/Game/Map.Map')~~" },
    { "ref.SoftObjectProperty.5.2",
      R"~~(It:SoftObjectProperty@30/48 typed='/Game/Map.Map' hex='0000000000000000000000000000000004000000000000000B00000000000000...' str='/Game/Map.Map')~~" },
    { "ref.SoftObjectProperty.5.4",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map' hex='070000004600000004000000000000000B000000000000000000000000000000...' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> str='/Game/Map.Map')~~" },
    { "ref.SoftObjectProperty.5.4.inside",
      R"~~(It:SoftObjectProperty@30/40 typed='/Game/Map.Map:PersistentLevel.Door' hex='000000000000000004000000000000000B00000000000000<#1>...' str='/Game/Map.Map:PersistentLevel.Door')~~" },
    { "ref.SoftObjectProperty.gone",
      R"~~(It:SoftObjectProperty@30/40 typed='(soft reference — unreadable at +0x30, not read)')~~" },
    { "ref.SoftObjectProperty.half-gone",
      R"~~(It:SoftObjectProperty@30/40 typed='(soft reference — unreadable at +0x30, not read)')~~" },
    { "ref.SoftObjectProperty.no-size",
      R"~~(It:SoftObjectProperty@30/0 typed='/Game/Map./Game/Other' str='/Game/Map./Game/Other')~~" },
    { "ref.SoftObjectProperty.no-size [U]",
      R"~~(It:SoftObjectProperty@30/0 typed='/Game/Other' str='/Game/Other')~~" },
    { "ref.SoftObjectProperty.null",
      R"~~(It:SoftObjectProperty@30/40 typed='(none)' hex='0000000000000000000000000000000000000000000000000000000000000000...')~~" },
    { "ref.SoftObjectProperty.pathless",
      R"~~(It:SoftObjectProperty@30/40 typed='Hero (BP_Hero_C)' hex='0700000046000000000000000000000000000000000000000000000000000000...' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.SoftObjectProperty.pathless.dying",
      R"~~(It:SoftObjectProperty@30/40 typed='Dying (BP_Hero_C) [garbage]' hex='0800000050000000000000000000000000000000000000000000000000000000...' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.SoftObjectProperty.pathless.no-name",
      R"~~(It:SoftObjectProperty@30/40 typed='None (BP_Hero_C)' hex='090000005A000000000000000000000000000000000000000000000000000000...' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.SoftObjectProperty.pathless.stale",
      R"~~(It:SoftObjectProperty@30/40 typed='(none)' hex='0700000047000000000000000000000000000000000000000000000000000000...')~~" },
    { "ref.WeakObjectProperty",
      R"~~(It:WeakObjectProperty@30/8 hex='0000000700000046' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.WeakObjectProperty.dying",
      R"~~(It:WeakObjectProperty@30/8 typed='Dying (BP_Hero_C) [garbage]' hex='0000000800000050' ptr=<Dying> ptrName='Dying' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.WeakObjectProperty.gone",
      R"~~(It:WeakObjectProperty@30/8 typed='(FWeakObjectPtr — unreadable at +0x30, not read)')~~" },
    { "ref.WeakObjectProperty.half-gone",
      R"~~(It:WeakObjectProperty@30/8 typed='(FWeakObjectPtr — unreadable at +0x30, not read)')~~" },
    { "ref.WeakObjectProperty.no-name",
      R"~~(It:WeakObjectProperty@30/8 hex='000000090000005A' ptr=<None> ptrName='None' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "ref.WeakObjectProperty.null",
      R"~~(It:WeakObjectProperty@30/8 typed='null' hex='0000000000000000')~~" },
    { "ref.WeakObjectProperty.stale",
      R"~~(It:WeakObjectProperty@30/8 typed='null (stale)' hex='0000000700000047')~~" },
    { "scalar.byte",
      R"~~(It:ByteProperty@30/1 typed='200' hex='C8')~~" },
    { "scalar.double",
      R"~~(It:DoubleProperty@30/8 typed='0.100000000000000' hex='9A9999999999B93F')~~" },
    { "scalar.double.whole",
      R"~~(It:DoubleProperty@30/8 typed='12345678901' hex='0000A8E1E0FE0642')~~" },
    { "scalar.float",
      R"~~(It:FloatProperty@30/4 typed='1.5000000000' hex='0000C03F')~~" },
    { "scalar.float.whole",
      R"~~(It:FloatProperty@30/4 typed='-300' hex='000096C3')~~" },
    { "scalar.gone",
      R"~~(It:FloatProperty@30/4 typed='(FloatProperty — unreadable at +0x30, not read)')~~" },
    { "scalar.int",
      R"~~(It:IntProperty@30/4 typed='-7' hex='F9FFFFFF')~~" },
    { "scalar.int.wrong-size",
      R"~~(It:IntProperty@30/4 typed='5' hex='05000000')~~" },
    { "scalar.int16",
      R"~~(It:Int16Property@30/2 typed='-300' hex='D4FE')~~" },
    { "scalar.int64",
      R"~~(It:Int64Property@30/8 typed='-9000000000' hex='00E68EE7FDFFFFFF')~~" },
    { "scalar.int8",
      R"~~(It:Int8Property@30/1 typed='-3' hex='FD')~~" },
    { "scalar.name",
      R"~~(It:NameProperty@30/8 typed='Sword' hex='0B00000000000000')~~" },
    { "scalar.name.none",
      R"~~(It:NameProperty@30/8 typed='None' hex='0000000000000000')~~" },
    { "scalar.name.numbered",
      R"~~(It:NameProperty@30/8 typed='Sword_3' hex='0B00000004000000')~~" },
    { "scalar.uint16",
      R"~~(It:UInt16Property@30/2 typed='65000' hex='E8FD')~~" },
    { "scalar.uint32",
      R"~~(It:UInt32Property@30/4 typed='4000000000' hex='00286BEE')~~" },
    { "scalar.uint64",
      R"~~(It:UInt64Property@30/8 typed='18446744073709551615' hex='FFFFFFFFFFFFFFFF')~~" },
    { "scalar.unknown",
      R"~~(It:OddProperty@30/6 hex='010203040506')~~" },
    { "scalar.unknown.256",
      R"~~(It:OddProperty@30/256 hex='00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000009')~~" },
    { "scalar.unknown.257",
      R"~~(It:OddProperty@30/257)~~" },
    { "scalar.unknown.empty",
      R"~~(It:OddProperty@30/0)~~" },
    { "scalar.unknown.gone",
      R"~~(It:OddProperty@30/16 typed='(OddProperty — unreadable at +0x30, not read)')~~" },
    { "search.address.bag",
      R"~~(found
    Chest.Bags:ArrayProperty@64 [1] +4 of 2 x 8 StructProperty )~~" },
    { "search.address.map",
      R"~~(found
    Chest.Prices:MapProperty@272 [2] +8 of 2 x 20 NameProperty → IntProperty )~~" },
    { "search.address.numbers",
      R"~~(found
    Chest.Numbers:ArrayProperty@48 [2] +0 of 3 x 4 IntProperty )~~" },
    { "search.address.sockets",
      R"~~(found
    Chest.Sockets:SetProperty@112 [2] +0 of 2 x 12 IntProperty )~~" },
    { "search.object",
      R"~~(found 4
    Friends:ArrayProperty@80 [1] of ObjectProperty
    Seen:ArrayProperty@96 [1] of WeakObjectProperty
    Owners.Value:MapProperty@352 [2] of IntProperty → ObjectProperty
    Party:SetProperty@192 [2] of ObjectProperty)~~" },
    { "search.value",
      R"~~(found 4
    Numbers:IntProperty@48 [2] of 3 at <#1+8>
    Bags[].Amount:IntProperty@64 [1] of 2 at <#2+C>
    Sockets:IntProperty@112 [2] of 3 at <#5+18>
    Prices.Value:IntProperty@272 [2] of 3 at <#7+30>)~~" },
    { "set.compact",
      R"~~(It:SetProperty@30/32 typed='(compact TSet: 3 element(s), not decoded)' setCount=3 elem='IntProperty' setElemSize=4)~~" },
    { "set.compact.empty",
      R"~~(It:SetProperty@30/32 typed='(compact TSet: 0 element(s), not decoded)' setCount=0 elem='IntProperty' setElemSize=4)~~" },
    { "set.cut-short",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000005 00000000' setCount=5 elem='IntProperty' setElemSize=4 setStride=12 setData=<#1>
    pair[0] key='0' keyHex='00000000'
    pair[1] key='1' keyHex='01000000')~~" },
    { "set.elements-gone",
      R"~~(It:SetProperty@30/80 hex='<gone> 00000003 00000000' setCount=3 elem='IntProperty' setElemSize=4 setStride=12 setData=<gone>
    pair[0] key='5' keyHex='05000000'
    pair[1] key='???'
    pair[2] key='???')~~" },
    { "set.empty",
      R"~~(It:SetProperty@30/80 hex='0000000000000000 00000000 00000000' setCount=0 elem='IntProperty' setElemSize=4)~~" },
    { "set.enum",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='EnumProperty' setElemSize=1 setStride=12 setData=<#1>
    pair[0] key='EColor::Green' keyHex='01'
    pair[1] key='9' keyHex='09')~~" },
    { "set.gone",
      R"~~(It:SetProperty@30/80 typed='(TSet — unreadable at +0x30, not read)' setCount=0 elem='IntProperty' setElemSize=4)~~" },
    { "set.int",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000003 00000001' setCount=2 elem='IntProperty' setElemSize=4 setStride=12 setData=<#1>
    pair[0] key='5' keyHex='05000000'
    pair[2] key='7' keyHex='07000000')~~" },
    { "set.name",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='NameProperty' setElemSize=8 setStride=16 setData=<#1>
    pair[0] key='A_1' keyHex='0900000002000000'
    pair[1] key='B' keyHex='0A00000000000000')~~" },
    { "set.no-elem",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 setData=<#1>)~~" },
    { "set.no-size",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000001 00000000' setCount=1 elem='OddProperty' setData=<#1>)~~" },
    { "set.object",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000003 00000000' setCount=3 elem='ObjectProperty' setElemSize=8 setStride=16 setData=<#1>
    pair[0] keyHex='<Hero>' keyPtr=<Hero> keyPtrName='Hero' keyPtrClass='BP_Hero_C'
    pair[1] keyHex='0000000000000000'
    pair[2] keyHex='<None>' keyPtr=<None> keyPtrName='None' keyPtrClass='BP_Hero_C')~~" },
    { "set.odd",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000001 00000000' setCount=1 elem='OddProperty' setElemSize=24 setStride=32 setData=<#1>
    pair[0] keyHex='01000000000000000000000000000002')~~" },
    { "set.soft",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000001 00000000' setCount=1 elem='SoftObjectProperty' setElemSize=40 setStride=48 setData=<#1>
    pair[0] keyHex='00000000000000000400000000000000')~~" },
    { "set.soft [U]",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000001 00000000' setCount=1 elem='SoftObjectProperty' setElemSize=40 setStride=48 setData=<#1>
    pair[0] keyHex='00000000000000000000000000000000')~~" },
    { "set.string",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StrProperty' setElemSize=16 setStride=24 setData=<#1>
    pair[0] key='one' keyHex='<#2>0400000004000000'
    pair[1] key='two' keyHex='<#3>0400000004000000')~~" },
    { "set.struct",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setElemSize=12 setStride=20 setData=<#1> elemStructAt=<Vector> elemStruct='Vector'
    pair[0] key='{X=1, Y=0, Z=0}' keyHex='0000803F0000000000000000'
    pair[1] key='{X=2, Y=0, Z=0}' keyHex='000000400000000000000000')~~" },
    { "set.struct-no-size.-4",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setData=<#1> elemStructAt=<Vector> elemStruct='Vector')~~" },
    { "set.struct-no-size.0",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setData=<#1> elemStructAt=<Vector> elemStruct='Vector')~~" },
    { "set.struct-no-size.12",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setElemSize=12 setStride=20 setData=<#1> elemStructAt=<Vector> elemStruct='Vector'
    pair[0] key='{X=1}' keyHex='0000803F0000000000000000'
    pair[1] key='{X=2}' keyHex='000000400000000000000000')~~" },
    { "set.struct-no-size.65536",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setElemSize=65536 setStride=65544 setData=<#1> elemStructAt=<Vector> elemStruct='Vector'
    pair[0] key='{X=1}' keyHex='0000803F000000000000000000000000'
    pair[1] key='{X=0}' keyHex='00000000000000000000000000000000')~~" },
    { "set.struct-no-size.65537",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setData=<#1> elemStructAt=<Vector> elemStruct='Vector')~~" },
    { "set.struct-no-size.gone",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setData=<#1> elemStructAt=<gone> elemStruct='None')~~" },
    { "set.struct-unread",
      R"~~(It:SetProperty@30/80 typed='(TSet - FStructProperty::Struct unread, elements not read)' hex='<#1> 00000001 00000000' setCount=1 elem='StructProperty' setElemSize=12 setData=<#1>)~~" },
    { "set.struct16",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setElemSize=32 setStride=48 setData=<#1> elemStructAt=<Quat> elemStruct='Quat'
    pair[0] key='{X=1.5, W=0}' keyHex='000000000000F83F0000000000000000'
    pair[1] key='{X=2.5, W=3.5}' keyHex='00000000000004400000000000000000')~~" },
    { "set.utf8",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000001 00000000' setCount=1 elem='Utf8StrProperty' setElemSize=16 setStride=24 setData=<#1>
    pair[0] key='one' keyHex='<#2>0400000004000000')~~" },
    { "set.weak",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000003 00000000' setCount=3 elem='WeakObjectProperty' setElemSize=8 setStride=16 setData=<#1>
    pair[0] keyHex='0700000046000000'
    pair[1] keyHex='0700000047000000'
    pair[2] keyHex='0000000000000000')~~" },
    { "shown.AssetClassProperty.dying",
      R"~~('Dying [garbage]')~~" },
    { "shown.AssetClassProperty.loaded",
      R"~~('Hero')~~" },
    { "shown.AssetClassProperty.null",
      R"~~('(none)')~~" },
    { "shown.AssetClassProperty.path",
      R"~~('/Game/A.A')~~" },
    { "shown.AssetObjectProperty.dying",
      R"~~('Dying [garbage]')~~" },
    { "shown.AssetObjectProperty.loaded",
      R"~~('Hero')~~" },
    { "shown.AssetObjectProperty.null",
      R"~~('(none)')~~" },
    { "shown.AssetObjectProperty.path",
      R"~~('/Game/A.A')~~" },
    { "shown.ClassProperty.hero",
      R"~~('Hero')~~" },
    { "shown.ClassProperty.nameless",
      R"~~('<None>')~~" },
    { "shown.ClassProperty.null",
      R"~~('null')~~" },
    { "shown.InterfaceProperty.hero",
      R"~~('Hero')~~" },
    { "shown.InterfaceProperty.nameless",
      R"~~('<None>')~~" },
    { "shown.InterfaceProperty.null",
      R"~~('null')~~" },
    { "shown.LazyObjectProperty.bound",
      R"~~('Hero')~~" },
    { "shown.LazyObjectProperty.dying",
      R"~~('Dying [garbage]')~~" },
    { "shown.LazyObjectProperty.nameless",
      R"~~('(loaded)')~~" },
    { "shown.LazyObjectProperty.null",
      R"~~('{00000000-00000000-00000000-00000000}')~~" },
    { "shown.LazyObjectProperty.stale",
      R"~~('{00000001-00000002-00000003-00000004}')~~" },
    { "shown.LazyObjectProperty.stale [U]",
      R"~~('{00000000-00000000-00000000-00000000}')~~" },
    { "shown.ObjectProperty.hero",
      R"~~('Hero')~~" },
    { "shown.ObjectProperty.nameless",
      R"~~('<None>')~~" },
    { "shown.ObjectProperty.null",
      R"~~('null')~~" },
    { "shown.SoftClassProperty.dying",
      R"~~('Dying [garbage]')~~" },
    { "shown.SoftClassProperty.loaded",
      R"~~('Hero')~~" },
    { "shown.SoftClassProperty.null",
      R"~~('(none)')~~" },
    { "shown.SoftClassProperty.path",
      R"~~('/Game/A.A')~~" },
    { "shown.SoftObjectProperty.dying",
      R"~~('Dying [garbage]')~~" },
    { "shown.SoftObjectProperty.loaded",
      R"~~('Hero')~~" },
    { "shown.SoftObjectProperty.null",
      R"~~('(none)')~~" },
    { "shown.SoftObjectProperty.path",
      R"~~('/Game/A.A')~~" },
    { "shown.VCellProperty",
      R"~~('(Verse)')~~" },
    { "shown.VRestValueProperty",
      R"~~('(Verse)')~~" },
    { "shown.VValueProperty",
      R"~~('(Verse)')~~" },
    { "shown.VerseStringProperty",
      R"~~('(Verse)')~~" },
    { "shown.WeakObjectProperty.bound",
      R"~~('Hero')~~" },
    { "shown.WeakObjectProperty.dying",
      R"~~('Dying [garbage]')~~" },
    { "shown.WeakObjectProperty.nameless",
      R"~~('(loaded)')~~" },
    { "shown.WeakObjectProperty.null",
      R"~~('null')~~" },
    { "shown.WeakObjectProperty.stale",
      R"~~('null (stale)')~~" },
    { "shown.array",
      R"~~('[3 x IntProperty]')~~" },
    { "shown.array.empty",
      R"~~('[0 x ?]')~~" },
    { "shown.array.nonsense",
      R"~~('')~~" },
    { "shown.bool",
      R"~~('true')~~" },
    { "shown.bool.off",
      R"~~('false')~~" },
    { "shown.bool.packed",
      R"~~('true')~~" },
    { "shown.bool.packed.off",
      R"~~('false')~~" },
    { "shown.byte",
      R"~~('200')~~" },
    { "shown.delegate",
      R"~~('')~~" },
    { "shown.double",
      R"~~('2.250000000000000')~~" },
    { "shown.enum.1",
      R"~~('EColor::Green')~~" },
    { "shown.enum.2",
      R"~~('EColor::Green')~~" },
    { "shown.enum.3",
      R"~~('')~~" },
    { "shown.enum.4",
      R"~~('EColor::Green')~~" },
    { "shown.enum.8",
      R"~~('EColor::Green')~~" },
    { "shown.enum.max",
      R"~~('EHigh::Max')~~" },
    { "shown.enum.negative",
      R"~~('-5')~~" },
    { "shown.enum.unknown",
      R"~~('9')~~" },
    { "shown.enum.unknown.unsigned",
      R"~~('32769')~~" },
    { "shown.float",
      R"~~('1.5000000000')~~" },
    { "shown.gone.ArrayProperty.16",
      R"~~('')~~" },
    { "shown.gone.AssetObjectProperty.32",
      R"~~('')~~" },
    { "shown.gone.BoolProperty.1",
      R"~~('')~~" },
    { "shown.gone.EnumProperty.1",
      R"~~('')~~" },
    { "shown.gone.EnumProperty.8",
      R"~~('')~~" },
    { "shown.gone.FloatProperty.4",
      R"~~('')~~" },
    { "shown.gone.InterfaceProperty.16",
      R"~~('')~~" },
    { "shown.gone.LazyObjectProperty.24",
      R"~~('')~~" },
    { "shown.gone.MapProperty.80",
      R"~~('')~~" },
    { "shown.gone.ObjectProperty.8",
      R"~~('')~~" },
    { "shown.gone.SetProperty.80",
      R"~~('')~~" },
    { "shown.gone.SoftObjectProperty.40",
      R"~~('')~~" },
    { "shown.gone.StrProperty.16",
      R"~~('')~~" },
    { "shown.gone.StructProperty.12",
      R"~~('{Vector}')~~" },
    { "shown.gone.Utf8StrProperty.16",
      R"~~('')~~" },
    { "shown.gone.WeakObjectProperty.8",
      R"~~('')~~" },
    { "shown.int",
      R"~~('-7')~~" },
    { "shown.int.no-size",
      R"~~('')~~" },
    { "shown.int.wrong-size",
      R"~~('')~~" },
    { "shown.int16",
      R"~~('-7')~~" },
    { "shown.int64",
      R"~~('-7')~~" },
    { "shown.int8",
      R"~~('-7')~~" },
    { "shown.lazy.half-gone",
      R"~~('')~~" },
    { "shown.map",
      R"~~('{Map: 3, Name→Property}')~~" },
    { "shown.map.compact",
      R"~~('{Map: 3, ?→?}')~~" },
    { "shown.map.empty",
      R"~~('{Map: 0, ?→?}')~~" },
    { "shown.map.nonsense",
      R"~~('')~~" },
    { "shown.name",
      R"~~('Sword_2')~~" },
    { "shown.nested",
      R"~~('')~~" },
    { "shown.no-instance",
      R"~~('')~~" },
    { "shown.set",
      R"~~('{Set: 3}')~~" },
    { "shown.set.nonsense",
      R"~~('')~~" },
    { "shown.string",
      R"~~('"Hello"')~~" },
    { "shown.string.ansi",
      R"~~('"Hello"')~~" },
    { "shown.string.empty",
      R"~~('(empty)')~~" },
    { "shown.string.long",
      R"~~('"一二三四五六七八九十一二三四五六…"')~~" },
    { "shown.string.text-gone",
      R"~~('')~~" },
    { "shown.string.utf8",
      R"~~('"Hello"')~~" },
    { "shown.struct",
      R"~~('f:[1.0000, 2.0000, 3.0000]')~~" },
    { "shown.struct.big",
      R"~~('{Vector}')~~" },
    { "shown.struct.members",
      R"~~('{X=1.5, Y=-20, Z=3.25}')~~" },
    { "shown.struct.no-type",
      R"~~('')~~" },
    { "shown.struct.not-a-struct",
      R"~~('{Vector}')~~" },
    { "shown.struct.zero",
      R"~~('{Vector}')~~" },
    { "shown.text",
      R"~~('(FText)')~~" },
    { "shown.uint16",
      R"~~('65000')~~" },
    { "shown.uint32",
      R"~~('4294967295')~~" },
    { "shown.uint64",
      R"~~('18446744073709551615')~~" },
    { "snap.AnsiStrProperty",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.AnsiStrProperty.empty",
      R"~~('Num=0 (Data 0x0)' (header))~~" },
    { "snap.ArrayProperty",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.ArrayProperty.empty",
      R"~~('Num=0 (Data 0x0)' (header))~~" },
    { "snap.AssetClassProperty [U]",
      R"~~('<asset path, 19 chars, not copied>' (header))~~" },
    { "snap.AssetClassProperty.no-data [U]",
      R"~~('null')~~" },
    { "snap.AssetClassProperty.null [U]",
      R"~~('null')~~" },
    { "snap.AssetClassProperty.terminator-only [U]",
      R"~~('null')~~" },
    { "snap.AssetObjectProperty [U]",
      R"~~('<asset path, 19 chars, not copied>' (header))~~" },
    { "snap.AssetObjectProperty.no-data [U]",
      R"~~('null')~~" },
    { "snap.AssetObjectProperty.null [U]",
      R"~~('null')~~" },
    { "snap.AssetObjectProperty.terminator-only [U]",
      R"~~('null')~~" },
    { "snap.ByteProperty.1.-1",
      R"~~('MAX (255)')~~" },
    { "snap.ByteProperty.1.1",
      R"~~('Green (1)')~~" },
    { "snap.ByteProperty.1.7",
      R"~~('7 (not in EColor)')~~" },
    { "snap.ByteProperty.2.-1",
      R"~~('Less (-1)')~~" },
    { "snap.ByteProperty.2.1",
      R"~~('Green (1)')~~" },
    { "snap.ByteProperty.2.7",
      R"~~('7 (not in EColor)')~~" },
    { "snap.ByteProperty.8.-1",
      R"~~('Less (-1)')~~" },
    { "snap.ByteProperty.8.1",
      R"~~('Green (1)')~~" },
    { "snap.ByteProperty.8.7",
      R"~~('7 (not in EColor)')~~" },
    { "snap.ByteProperty.unnamed",
      R"~~('7')~~" },
    { "snap.ClassProperty",
      R"~~('Hero (BP_Hero_C)' (now))~~" },
    { "snap.ClassProperty.gone",
      R"~~('0x123456789A0 (no longer a live object)' (gone))~~" },
    { "snap.ClassProperty.null",
      R"~~('null')~~" },
    { "snap.ClassProperty.unasked",
      R"~~('<Hero> (no longer a live object)' (gone))~~" },
    { "snap.EnumProperty.1.-1",
      R"~~('MAX (255)')~~" },
    { "snap.EnumProperty.1.1",
      R"~~('Green (1)')~~" },
    { "snap.EnumProperty.1.7",
      R"~~('7 (not in EColor)')~~" },
    { "snap.EnumProperty.2.-1",
      R"~~('Less (-1)')~~" },
    { "snap.EnumProperty.2.1",
      R"~~('Green (1)')~~" },
    { "snap.EnumProperty.2.7",
      R"~~('7 (not in EColor)')~~" },
    { "snap.EnumProperty.2.max",
      R"~~('Max (65535)')~~" },
    { "snap.EnumProperty.2.unsigned",
      R"~~('32769 (not in EHigh)')~~" },
    { "snap.EnumProperty.8.-1",
      R"~~('Less (-1)')~~" },
    { "snap.EnumProperty.8.1",
      R"~~('Green (1)')~~" },
    { "snap.EnumProperty.8.7",
      R"~~('7 (not in EColor)')~~" },
    { "snap.EnumProperty.unnamed",
      R"~~('07' (raw))~~" },
    { "snap.InterfaceProperty",
      R"~~('Hero (BP_Hero_C)' (now))~~" },
    { "snap.InterfaceProperty.gone",
      R"~~('0x123456789A0 (no longer a live object)' (gone))~~" },
    { "snap.InterfaceProperty.null",
      R"~~('null')~~" },
    { "snap.InterfaceProperty.unasked",
      R"~~('<Hero> (no longer a live object)' (gone))~~" },
    { "snap.MapProperty",
      R"~~('Num=3 (Data 0x1000)' (header))~~" },
    { "snap.MapProperty.compact",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.MapProperty.small",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.MulticastDelegateProperty",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.MulticastDelegateProperty.checked",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.MulticastDelegateProperty.empty",
      R"~~('Num=0 (Data 0x0)' (header))~~" },
    { "snap.MulticastDelegateProperty.odd-size",
      R"~~('(multicast — unexpected ElementSize 20, not read) 00 10 00 00 00 00 00 00 05 00 00 00 08 00 00 00 00 00 00 00' (raw))~~" },
    { "snap.MulticastInlineDelegateProperty",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.MulticastInlineDelegateProperty.checked",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.MulticastInlineDelegateProperty.empty",
      R"~~('Num=0 (Data 0x0)' (header))~~" },
    { "snap.MulticastInlineDelegateProperty.odd-size",
      R"~~('(multicast — unexpected ElementSize 20, not read) 00 10 00 00 00 00 00 00 05 00 00 00 08 00 00 00 00 00 00 00' (raw))~~" },
    { "snap.ObjectProperty",
      R"~~('Hero (BP_Hero_C)' (now))~~" },
    { "snap.ObjectProperty.gone",
      R"~~('0x123456789A0 (no longer a live object)' (gone))~~" },
    { "snap.ObjectProperty.null",
      R"~~('null')~~" },
    { "snap.ObjectProperty.unasked",
      R"~~('<Hero> (no longer a live object)' (gone))~~" },
    { "snap.SetProperty",
      R"~~('Num=3 (Data 0x1000)' (header))~~" },
    { "snap.SetProperty.compact",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.SetProperty.small",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.SoftClassProperty",
      R"~~('/Game/Map.Map')~~" },
    { "snap.SoftClassProperty.4.22 [U]",
      R"~~('/Game/Map.Map:<sub-path, 24 chars, not copied>' (header))~~" },
    { "snap.SoftClassProperty.no-asset",
      R"~~('/Game/Map')~~" },
    { "snap.SoftClassProperty.null",
      R"~~('null')~~" },
    { "snap.SoftClassProperty.one-name",
      R"~~('/Game/Map.Map:<sub-path, 24 chars, not copied>' (header))~~" },
    { "snap.SoftClassProperty.sub-path",
      R"~~('/Game/Map.Map:<sub-path, 24 chars, not copied>' (header))~~" },
    { "snap.SoftClassProperty.terminator-only",
      R"~~('/Game/Map.Map')~~" },
    { "snap.SoftClassProperty.too-small-for-a-sub-path",
      R"~~('/Game/Map.Map')~~" },
    { "snap.SoftClassProperty.unasked",
      R"~~('4.8')~~" },
    { "snap.SoftClassProperty.wider-names",
      R"~~('/Game/Map.Map:<sub-path, 8 chars, not copied>' (header))~~" },
    { "snap.SoftObjectProperty",
      R"~~('/Game/Map.Map')~~" },
    { "snap.SoftObjectProperty.4.22 [U]",
      R"~~('/Game/Map.Map:<sub-path, 24 chars, not copied>' (header))~~" },
    { "snap.SoftObjectProperty.no-asset",
      R"~~('/Game/Map')~~" },
    { "snap.SoftObjectProperty.null",
      R"~~('null')~~" },
    { "snap.SoftObjectProperty.one-name",
      R"~~('/Game/Map.Map:<sub-path, 24 chars, not copied>' (header))~~" },
    { "snap.SoftObjectProperty.sub-path",
      R"~~('/Game/Map.Map:<sub-path, 24 chars, not copied>' (header))~~" },
    { "snap.SoftObjectProperty.terminator-only",
      R"~~('/Game/Map.Map')~~" },
    { "snap.SoftObjectProperty.too-small-for-a-sub-path",
      R"~~('/Game/Map.Map')~~" },
    { "snap.SoftObjectProperty.unasked",
      R"~~('4.8')~~" },
    { "snap.SoftObjectProperty.wider-names",
      R"~~('/Game/Map.Map:<sub-path, 8 chars, not copied>' (header))~~" },
    { "snap.StrProperty",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.StrProperty.empty",
      R"~~('Num=0 (Data 0x0)' (header))~~" },
    { "snap.Utf8StrProperty",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.Utf8StrProperty.empty",
      R"~~('Num=0 (Data 0x0)' (header))~~" },
    { "snap.arm",
      R"~~(0: state 1 '' its layout '9'
1: state 4 '' its layout '9'
2: state 0 'no such arm' none
5: state 5 'no parameters' none
9: state 0 'no such arm' none
)~~" },
    { "snap.array",
      R"~~('[0, 1, 2, 3, 4, 5, 6, 7]' <'0'> <'1'> <'2'> <'3'> <'4'> <'5'> <'6'> <'7'>)~~" },
    { "snap.array.cut",
      R"~~('' (missing))~~" },
    { "snap.array.nine",
      R"~~('[0, 1, 2, 3, 4, 5, 6, 7, ...]' <'0'> <'1'> <'2'> <'3'> <'4'> <'5'> <'6'> <'7'>)~~" },
    { "snap.array.no-size",
      R"~~('' (missing))~~" },
    { "snap.array.of-structs",
      R"~~('[{Amount=7, Who=null, Far=?, Before=?, Across=524288}, {Amount=8, Who=Hero (BP_Hero_C), Far=?, Before=?, Across=?}]' <'{Amount=7, Who=null, Far=?, Before=?, Across=524288}' <'7'> <'null'> <'' (missing)> <'' (missing)> <'524288'>> <'{Amount=8, Who=Hero (BP_Hero_C), Far=?, Before=?, Across=?}' <'8'> <'Hero (BP_Hero_C)' (now)> <'' (missing)> <'' (missing)> <'' (missing)>>)~~" },
    { "snap.array.whole",
      R"~~('[0, 0, 0, 0, 0, 0, 0, 0, ...]' <'0'> <'0'> <'0'> <'0'> <'0'> <'0'> <'0'> <'0'>)~~" },
    { "snap.bool.native.0",
      R"~~('false')~~" },
    { "snap.bool.native.2",
      R"~~('true')~~" },
    { "snap.bool.native.4",
      R"~~('true')~~" },
    { "snap.bool.packed.0",
      R"~~('false')~~" },
    { "snap.bool.packed.2",
      R"~~('false')~~" },
    { "snap.bool.packed.4",
      R"~~('true')~~" },
    { "snap.bool.unknown.0",
      R"~~('false (layout unresolved)')~~" },
    { "snap.bool.unknown.2",
      R"~~('true (layout unresolved)')~~" },
    { "snap.bool.unknown.4",
      R"~~('true (layout unresolved)')~~" },
    { "snap.cut",
      R"~~('' (missing))~~" },
    { "snap.delegate",
      R"~~('Hero::OnHit' (now))~~" },
    { "snap.delegate.checked",
      R"~~('Hero::OnHit' (now))~~" },
    { "snap.delegate.dying",
      R"~~('Dying::OnHit [garbage]' (now))~~" },
    { "snap.delegate.odd-size",
      R"~~('(delegate — unexpected ElementSize 20, not read) 07 00 00 00 46 00 00 00 08 00 00 00 00 00 00 00 00 00 00 00' (raw))~~" },
    { "snap.delegate.stale",
      R"~~('(stale)::OnHit' (gone))~~" },
    { "snap.delegate.unasked",
      R"~~('(stale)::OnHit' (gone))~~" },
    { "snap.delegate.unbound",
      R"~~('(unbound)')~~" },
    { "snap.lazy",
      R"~~('{00000001-00000002-00000003-00000004}')~~" },
    { "snap.lazy.asked",
      R"~~('{00000001-00000002-00000003-00000004}')~~" },
    { "snap.name",
      R"~~('Sword_2')~~" },
    { "snap.name.number-at-8",
      R"~~('Sword_2')~~" },
    { "snap.name.unasked",
      R"~~('8_3')~~" },
    { "snap.name.unnumbered",
      R"~~('Sword')~~" },
    { "snap.negative",
      R"~~('' (missing))~~" },
    { "snap.no-copy",
      R"~~('' (missing))~~" },
    { "snap.no-size",
      R"~~('' (missing))~~" },
    { "snap.optional.int",
      R"~~('7')~~" },
    { "snap.optional.int.unset",
      R"~~('unset')~~" },
    { "snap.optional.name",
      R"~~('Sword')~~" },
    { "snap.optional.name.unset",
      R"~~('unset')~~" },
    { "snap.optional.object",
      R"~~('Hero (BP_Hero_C)' (now))~~" },
    { "snap.optional.odd",
      R"~~('07 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00' (raw))~~" },
    { "snap.optional.string",
      R"~~('Num=5 (Data 0x1000)' (header))~~" },
    { "snap.optional.string.unset",
      R"~~('unset')~~" },
    { "snap.optional.text",
      R"~~('TextData 0x1000' (header))~~" },
    { "snap.optional.text.unset",
      R"~~('unset')~~" },
    { "snap.sparse",
      R"~~('sparse (1)')~~" },
    { "snap.starts-past",
      R"~~('' (missing))~~" },
    { "snap.struct",
      R"~~('{Amount=7, Who=Hero (BP_Hero_C), Far=?, Before=?, Across=?}' <'7'> <'Hero (BP_Hero_C)' (now)> <'' (missing)> <'' (missing)> <'' (missing)>)~~" },
    { "snap.struct.bare",
      R"~~('07 00 00 00' (raw))~~" },
    { "snap.text",
      R"~~('TextData 0x1000' (header))~~" },
    { "snap.text.empty",
      R"~~('(empty)' (header))~~" },
    { "snap.unknown",
      R"~~('01 02 03 04' (raw))~~" },
    { "snap.unknown.32",
      R"~~('00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 AB' (raw))~~" },
    { "snap.unknown.33",
      R"~~('00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 AB ...' (raw))~~" },
    { "snap.weak",
      R"~~('Hero (BP_Hero_C)' (now))~~" },
    { "snap.weak.dying",
      R"~~('Dying (BP_Hero_C)' (now))~~" },
    { "snap.weak.null",
      R"~~('null')~~" },
    { "snap.weak.stale",
      R"~~('null (stale)' (gone))~~" },
    { "snap.weak.unasked",
      R"~~('null (stale)' (gone))~~" },
    { "snap.which-way.after",
      R"~~('' (missing) '' (missing) '9' '9' '9' )~~" },
    { "snap.which-way.before",
      R"~~('9' '9' '9' '9' '—' (missing) )~~" },
    { "sparse.refs.4.22",
      R"~~(0)~~" },
    { "sparse.refs.4.23",
      R"~~(1, 1 without a list
    Bell#12 BP_Bell_C.It[0]@0:MulticastSparseDelegateProperty)~~" },
    { "sparse.refs.5",
      R"~~(2, 1 without a list
    Bell#12 BP_Bell_C.It[0]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[4]@0:MulticastSparseDelegateProperty)~~" },
    { "sparse.refs.5 [U]",
      R"~~(0)~~" },
    { "sparse.refs.5.at-most-2",
      R"~~(2, 1 without a list, at the limit
    Bell#12 BP_Bell_C.It[0]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[4]@0:MulticastSparseDelegateProperty)~~" },
    { "sparse.refs.5.at-most-2 [U]",
      R"~~(0)~~" },
    { "sparse.refs.5.at-most-3",
      R"~~(2, 1 without a list
    Bell#12 BP_Bell_C.It[0]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[4]@0:MulticastSparseDelegateProperty)~~" },
    { "sparse.refs.5.at-most-3 [U]",
      R"~~(0)~~" },
    { "sparse.refs.5.dying",
      R"~~(0, 1 without a list)~~" },
    { "sparse.refs.5.dying [U]",
      R"~~(0)~~" },
    { "sparse.refs.5.nobody",
      R"~~(0, 1 without a list)~~" },
    { "sparse.refs.5.nobody [U]",
      R"~~(0)~~" },
    { "sparse.refs.checked",
      R"~~(6, 1 without a list
    Bell#12 BP_Bell_C.It[0]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[4]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[5]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[6]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[7]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[8]@0:MulticastSparseDelegateProperty)~~" },
    { "sparse.refs.checked [U]",
      R"~~(0)~~" },
    { "sparse.refs.compact",
      R"~~(0, not read)~~" },
    { "sparse.refs.empty-map",
      R"~~(0)~~" },
    { "sparse.refs.its-own",
      R"~~(0)~~" },
    { "sparse.refs.keys-gone",
      R"~~(0, 2 without a list)~~" },
    { "sparse.refs.keys-gone [U]",
      R"~~(0)~~" },
    { "sparse.refs.keys-no-objects",
      R"~~(0, not read)~~" },
    { "sparse.refs.keys-no-objects [U]",
      R"~~(0)~~" },
    { "sparse.refs.list-half-gone",
      R"~~(1, 1 without a list
    Bell#12 BP_Bell_C.It[0]@0:MulticastSparseDelegateProperty)~~" },
    { "sparse.refs.list-half-gone [U]",
      R"~~(0)~~" },
    { "sparse.refs.names-gone",
      R"~~(0, 2 without a list)~~" },
    { "sparse.refs.names-gone [U]",
      R"~~(0)~~" },
    { "sparse.refs.names-nonsense",
      R"~~(0, 1 without a list)~~" },
    { "sparse.refs.names-nonsense [U]",
      R"~~(0)~~" },
    { "sparse.refs.no-list",
      R"~~(0, 1 without a list)~~" },
    { "sparse.refs.no-list [U]",
      R"~~(0)~~" },
    { "sparse.refs.no-listeners",
      R"~~(0, 2 without a list)~~" },
    { "sparse.refs.no-listeners [U]",
      R"~~(0)~~" },
    { "sparse.refs.no-version",
      R"~~(1, 1 without a list
    Bell#12 BP_Bell_C.It[0]@0:MulticastSparseDelegateProperty)~~" },
    { "sparse.refs.nonsense",
      R"~~(0, 2 without a list)~~" },
    { "sparse.refs.nonsense [U]",
      R"~~(0)~~" },
    { "sparse.refs.numbered",
      R"~~(1, 1 without a list
    Bell#12 BP_Bell_C.It_2[0]@0:MulticastSparseDelegateProperty)~~" },
    { "sparse.refs.numbered [U]",
      R"~~(0)~~" },
    { "sparse.refs.too-many",
      R"~~(0, not read)~~" },
    { "sparse.refs.too-many [U]",
      R"~~(0)~~" },
    { "sparse.refs.twelve",
      R"~~(2, 1 without a list
    Bell#12 BP_Bell_C.It[0]@0:MulticastSparseDelegateProperty
    Bell#12 BP_Bell_C.It[4]@0:MulticastSparseDelegateProperty)~~" },
    { "string.AnsiStrProperty",
      R"~~(It:AnsiStrProperty@30/16 typed='Plain ü' hex='<#1> 00000009' str='Plain ü')~~" },
    { "string.AnsiStrProperty.gone",
      R"~~(It:AnsiStrProperty@30/16 typed='(string — unreadable at +0x30, not read)')~~" },
    { "string.AnsiStrProperty.null",
      R"~~(It:AnsiStrProperty@30/16 typed='(empty)' hex='0000000000000000 00000000')~~" },
    { "string.Utf8StrProperty",
      R"~~(It:Utf8StrProperty@30/16 typed='Plain ü' hex='<#1> 00000009' str='Plain ü')~~" },
    { "string.Utf8StrProperty.gone",
      R"~~(It:Utf8StrProperty@30/16 typed='(string — unreadable at +0x30, not read)')~~" },
    { "string.Utf8StrProperty.null",
      R"~~(It:Utf8StrProperty@30/16 typed='(empty)' hex='0000000000000000 00000000')~~" },
    { "string.wide",
      R"~~(It:StrProperty@30/16 typed='Grüße 你好' hex='<#1> 00000009' str='Grüße 你好')~~" },
    { "string.wide.freed",
      R"~~(It:StrProperty@30/16 typed='(string — unreadable at +0x30, not read)' hex='<gone> 00000005')~~" },
    { "string.wide.gone",
      R"~~(It:StrProperty@30/16 typed='(string — unreadable at +0x30, not read)')~~" },
    { "string.wide.half-gone",
      R"~~(It:StrProperty@30/16 typed='(string — unreadable at +0x30, not read)')~~" },
    { "string.wide.null",
      R"~~(It:StrProperty@30/16 typed='(empty)' hex='0000000000000000 00000000')~~" },
    { "struct",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.1024",
      R"~~(It:StructProperty@30/1024 typed='{Last=7}' structAt=<Thing+30> structClass=<Big> struct='Big')~~" },
    { "struct.1025",
      R"~~(It:StructProperty@30/1028 structAt=<Thing+30> structClass=<Big> struct='Big')~~" },
    { "struct.beyond-object",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=0, ...}' hex='0000C03F0000000000000000' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.fieldless",
      R"~~(It:StructProperty@30/12 hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Bare> struct='Bare')~~" },
    { "struct.gone",
      R"~~(It:StructProperty@30/12 typed='(struct — unreadable at +0x30, not read)' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.half-gone",
      R"~~(It:StructProperty@30/12 typed='(struct — unreadable at +0x30, not read)' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.kit",
      R"~~(It:StructProperty@30/632 typed='{Count=3, Weight=2.5, bOn=true, bRaw=true, Shade=255, Plain=6, ...}' structAt=<Thing+30> structClass=<Kit> struct='Kit')~~" },
    { "struct.moved.-16",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.moved.-4",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.moved.-8",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.moved.16",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.moved.4",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.moved.8",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.names-and-pointers",
      R"~~(It:StructProperty@30/56 typed='{Tag=Tag_2, NoTag=None, Owner=Hero, Nobody=null, Kind=BP_Hero_C, NoName=None, ...}' hex='08000000030000000000000000000000<Hero>0000000000000000<BP_Hero_C><None>0000000000000000' structAt=<Thing+30> structClass=<Links> struct='Links')~~" },
    { "struct.no-size",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.none",
      R"~~(It:StructProperty@30/12 typed='f:[1.5000, -2.0000, 90.0000]' hex='0000C03F000000C00000B442')~~" },
    { "struct.not-a-struct",
      R"~~(It:StructProperty@30/12 typed='f:[1.5000, -2.0000, 90.0000]' hex='0000C03F000000C00000B442')~~" },
    { "struct.preview.-1",
      R"~~(It:StructProperty@30/12 typed='f:[1.5000, -2.0000, 90.0000]' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.preview.0",
      R"~~(It:StructProperty@30/12 typed='f:[1.5000, -2.0000, 90.0000]' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.preview.1",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, ...}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.preview.3",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, Z=90}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.preview.6",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, Z=90}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "struct.preview.7",
      R"~~(It:StructProperty@30/12 typed='{X=1.5, Y=-2, Z=90}' hex='0000C03F000000C00000B442' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
    { "subsystem",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
(SubsystemCollection):MapProperty@40/80 hex='<#1> 00000003 00000001' mapCount=2 key='ClassProperty' val='ObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24 synthetic
    pair[0] keyHex='<QuestSubsystem>' keyPtr=<QuestSubsystem> keyPtrName='QuestSubsystem' keyPtrClass='Class' valueHex='<Quests>' valuePtr=<Quests> valuePtrName='Quests' valuePtrClass='QuestSubsystem'
    pair[2] keyHex='<SaveSubsystem>' keyPtr=<SaveSubsystem> keyPtrName='SaveSubsystem' keyPtrClass='Class' valueHex='<Saves>' valuePtr=<Saves> valuePtrName='Saves' valuePtrClass='SaveSubsystem'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "subsystem.Actor",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "subsystem.Engine",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
(SubsystemCollection):MapProperty@40/80 hex='<#1> 00000003 00000001' mapCount=2 key='ClassProperty' val='ObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24 synthetic
    pair[0] keyHex='<QuestSubsystem>' keyPtr=<QuestSubsystem> keyPtrName='QuestSubsystem' keyPtrClass='Class' valueHex='<Quests>' valuePtr=<Quests> valuePtrName='Quests' valuePtrClass='QuestSubsystem'
    pair[2] keyHex='<SaveSubsystem>' keyPtr=<SaveSubsystem> keyPtrName='SaveSubsystem' keyPtrClass='Class' valueHex='<Saves>' valuePtr=<Saves> valuePtrName='Saves' valuePtrClass='SaveSubsystem'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "subsystem.LocalPlayer",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
(SubsystemCollection):MapProperty@40/80 hex='<#1> 00000003 00000001' mapCount=2 key='ClassProperty' val='ObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24 synthetic
    pair[0] keyHex='<QuestSubsystem>' keyPtr=<QuestSubsystem> keyPtrName='QuestSubsystem' keyPtrClass='Class' valueHex='<Quests>' valuePtr=<Quests> valuePtrName='Quests' valuePtrClass='QuestSubsystem'
    pair[2] keyHex='<SaveSubsystem>' keyPtr=<SaveSubsystem> keyPtrName='SaveSubsystem' keyPtrClass='Class' valueHex='<Saves>' valuePtr=<Saves> valuePtrName='Saves' valuePtrClass='SaveSubsystem'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "subsystem.World",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
(SubsystemCollection):MapProperty@40/80 hex='<#1> 00000003 00000001' mapCount=2 key='ClassProperty' val='ObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24 synthetic
    pair[0] keyHex='<QuestSubsystem>' keyPtr=<QuestSubsystem> keyPtrName='QuestSubsystem' keyPtrClass='Class' valueHex='<Quests>' valuePtr=<Quests> valuePtrName='Quests' valuePtrClass='QuestSubsystem'
    pair[2] keyHex='<SaveSubsystem>' keyPtr=<SaveSubsystem> keyPtrName='SaveSubsystem' keyPtrClass='Class' valueHex='<Saves>' valuePtr=<Saves> valuePtrName='Saves' valuePtrClass='SaveSubsystem'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "subsystem.emptied",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "subsystem.guess",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
?0x28_padding:Padding@28/8 hex='0000000000000000' guessed
Before:IntProperty@30/4 typed='0' hex='00000000'
?0x34_padding:Padding@34/12 hex='000000000000000000000000' guessed
(SubsystemCollection):MapProperty@40/80 hex='<#1> 00000003 00000001' mapCount=2 key='ClassProperty' val='ObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24 synthetic
    pair[0] keyHex='<QuestSubsystem>' keyPtr=<QuestSubsystem> keyPtrName='QuestSubsystem' keyPtrClass='Class' valueHex='<Quests>' valuePtr=<Quests> valuePtrName='Quests' valuePtrClass='QuestSubsystem'
    pair[2] keyHex='<SaveSubsystem>' keyPtr=<SaveSubsystem> keyPtrName='SaveSubsystem' keyPtrClass='Class' valueHex='<Saves>' valuePtr=<Saves> valuePtrName='Saves' valuePtrClass='SaveSubsystem'
?0x90_padding:Padding@90/32 hex='00000000000000000000000000000000...' guessed
After:IntProperty@B0/4 typed='0' hex='00000000'
?0xB4_padding:Padding@B4/12 hex='000000000000000000000000' guessed)~~" },
    { "subsystem.limit",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
(SubsystemCollection):MapProperty@40/80 hex='<#1> 00000003 00000001' mapCount=2 key='ClassProperty' val='ObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24 synthetic
    pair[0] keyHex='<QuestSubsystem>' keyPtr=<QuestSubsystem> keyPtrName='QuestSubsystem' keyPtrClass='Class' valueHex='<Quests>' valuePtr=<Quests> valuePtrName='Quests' valuePtrClass='QuestSubsystem'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "subsystem.of-another",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "subsystem.wrong-key",
      R"~~(object at=<Owner> name='Owner' class='BP_Owner_C' classAt=<BP_Owner_C> size=192
Before:IntProperty@30/4 typed='0' hex='00000000'
After:IntProperty@B0/4 typed='0' hex='00000000')~~" },
    { "table.address-0",
      R"~~(table error='null address')~~" },
    { "table.all-free",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.claimed",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.declared-map-first",
      R"~~(table ok rows=3 mapAt=104 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.delegates",
      R"~~(table ok rows=1 mapAt=48 struct=<Calls> structName='Calls' fname=8 stride=24
  row[0] 'One' at <#2>
OnPicked:DelegateProperty@0/24 hex='000000000000000007000000460000001400000000000000' pad=8
OnPlain:DelegateProperty@18/16 hex='00000000000000000000000000000000'
OnMany:MulticastInlineDelegateProperty@28/24 hex='000000000000000000000000000000000000000000000000' pad=8
OnOld:MulticastDelegateProperty@40/16 hex='00000000000000000000000000000000'
OnOdd:DelegateProperty@50/20 hex='0000000000000000000000000000000000000000')~~" },
    { "table.elements-gone",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.elsewhere",
      R"~~(table ok rows=3 mapAt=96 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.field.negative-size",
      R"~~(table ok rows=1 mapAt=48 struct=<Odd> structName='Odd' fname=8 stride=24
  row[0] 'One' at <#2>
Strange:OddProperty@0/-8
Near:IntProperty@4/4 typed='1' hex='01000000')~~" },
    { "table.fieldless",
      R"~~(table error='DataTable class has no reflected fields')~~" },
    { "table.fieldless-struct",
      R"~~(table error='RowStruct has no fields (name=Bare)' struct=<Bare> structName='Bare')~~" },
    { "table.first-free",
      R"~~(table ok rows=2 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.first-row-null",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.first-unnamed",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.fixed",
      R"~~(table ok rows=1 mapAt=48 struct=<Levels> structName='Levels' fname=8 stride=24
  row[0] 'First' at <#2>
Costs:IntProperty@0/4 typed='10' hex='0A000000' of=3
  {
Costs[0]:IntProperty@0/4 typed='10' hex='0A000000'
Costs[1]:IntProperty@4/4 typed='11' hex='0B000000'
Costs[2]:IntProperty@8/4 typed='12' hex='0C000000'
  }
Tier:IntProperty@C/4 typed='13' hex='0D000000'
Spots:StructProperty@10/12 typed='{X=0, Y=0, Z=0}' hex='000000000000000000000000' structAt=<#2+10> structClass=<Vector> struct='Vector' of=2
  {
Spots[0]:StructProperty@10/12 typed='{X=0, Y=0, Z=0}' hex='000000000000000000000000' structAt=<#2+10> structClass=<Vector> struct='Vector'
Spots[1]:StructProperty@1C/12 typed='{X=7.5, Y=0, Z=0}' hex='0000F0400000000000000000' structAt=<#2+1C> structClass=<Vector> struct='Vector'
  }
Notes:StrProperty@28/16 hex='00000000000000000000000000000000' of=2
  {
Notes[0]:StrProperty@28/16 hex='00000000000000000000000000000000'
Notes[1]:StrProperty@38/16 hex='<#3>0400000004000000' str='two'
  }
Gear:ObjectProperty@48/8 hex='0000000000000000' of=2
  {
Gear[0]:ObjectProperty@48/8 hex='0000000000000000'
Gear[1]:ObjectProperty@50/8 hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
  }
Blob:ByteProperty@58/1 typed='0' hex='00' of=70
  {
Blob[0]:ByteProperty@58/1 typed='0' hex='00'
Blob[1]:ByteProperty@59/1 typed='0' hex='00'
Blob[2]:ByteProperty@5A/1 typed='0' hex='00'
Blob[3]:ByteProperty@5B/1 typed='0' hex='00'
Blob[4]:ByteProperty@5C/1 typed='0' hex='00'
Blob[5]:ByteProperty@5D/1 typed='0' hex='00'
Blob[6]:ByteProperty@5E/1 typed='0' hex='00'
Blob[7]:ByteProperty@5F/1 typed='0' hex='00'
Blob[8]:ByteProperty@60/1 typed='0' hex='00'
Blob[9]:ByteProperty@61/1 typed='0' hex='00'
Blob[10]:ByteProperty@62/1 typed='0' hex='00'
Blob[11]:ByteProperty@63/1 typed='0' hex='00'
Blob[12]:ByteProperty@64/1 typed='0' hex='00'
Blob[13]:ByteProperty@65/1 typed='0' hex='00'
Blob[14]:ByteProperty@66/1 typed='0' hex='00'
Blob[15]:ByteProperty@67/1 typed='0' hex='00'
Blob[16]:ByteProperty@68/1 typed='0' hex='00'
Blob[17]:ByteProperty@69/1 typed='0' hex='00'
Blob[18]:ByteProperty@6A/1 typed='0' hex='00'
Blob[19]:ByteProperty@6B/1 typed='0' hex='00'
Blob[20]:ByteProperty@6C/1 typed='0' hex='00'
Blob[21]:ByteProperty@6D/1 typed='0' hex='00'
Blob[22]:ByteProperty@6E/1 typed='0' hex='00'
Blob[23]:ByteProperty@6F/1 typed='0' hex='00'
Blob[24]:ByteProperty@70/1 typed='0' hex='00'
Blob[25]:ByteProperty@71/1 typed='0' hex='00'
Blob[26]:ByteProperty@72/1 typed='0' hex='00'
Blob[27]:ByteProperty@73/1 typed='0' hex='00'
Blob[28]:ByteProperty@74/1 typed='0' hex='00'
Blob[29]:ByteProperty@75/1 typed='0' hex='00'
Blob[30]:ByteProperty@76/1 typed='0' hex='00'
Blob[31]:ByteProperty@77/1 typed='0' hex='00'
Blob[32]:ByteProperty@78/1 typed='0' hex='00'
Blob[33]:ByteProperty@79/1 typed='0' hex='00'
Blob[34]:ByteProperty@7A/1 typed='0' hex='00'
Blob[35]:ByteProperty@7B/1 typed='0' hex='00'
Blob[36]:ByteProperty@7C/1 typed='0' hex='00'
Blob[37]:ByteProperty@7D/1 typed='0' hex='00'
Blob[38]:ByteProperty@7E/1 typed='0' hex='00'
Blob[39]:ByteProperty@7F/1 typed='0' hex='00'
Blob[40]:ByteProperty@80/1 typed='0' hex='00'
Blob[41]:ByteProperty@81/1 typed='0' hex='00'
Blob[42]:ByteProperty@82/1 typed='0' hex='00'
Blob[43]:ByteProperty@83/1 typed='0' hex='00'
Blob[44]:ByteProperty@84/1 typed='0' hex='00'
Blob[45]:ByteProperty@85/1 typed='0' hex='00'
Blob[46]:ByteProperty@86/1 typed='0' hex='00'
Blob[47]:ByteProperty@87/1 typed='0' hex='00'
Blob[48]:ByteProperty@88/1 typed='0' hex='00'
Blob[49]:ByteProperty@89/1 typed='0' hex='00'
Blob[50]:ByteProperty@8A/1 typed='0' hex='00'
Blob[51]:ByteProperty@8B/1 typed='0' hex='00'
Blob[52]:ByteProperty@8C/1 typed='0' hex='00'
Blob[53]:ByteProperty@8D/1 typed='0' hex='00'
Blob[54]:ByteProperty@8E/1 typed='0' hex='00'
Blob[55]:ByteProperty@8F/1 typed='0' hex='00'
Blob[56]:ByteProperty@90/1 typed='0' hex='00'
Blob[57]:ByteProperty@91/1 typed='0' hex='00'
Blob[58]:ByteProperty@92/1 typed='0' hex='00'
Blob[59]:ByteProperty@93/1 typed='0' hex='00'
Blob[60]:ByteProperty@94/1 typed='0' hex='00'
Blob[61]:ByteProperty@95/1 typed='0' hex='00'
Blob[62]:ByteProperty@96/1 typed='0' hex='00'
Blob[63]:ByteProperty@97/1 typed='0' hex='00'
  }
Beyond:IntProperty@190/4 typed='5' hex='05000000')~~" },
    { "table.freed",
      R"~~(table ok rows=1 mapAt=48 struct=<Texts> structName='Texts' fname=8 stride=24
  row[0] 'One' at <#2>
Text:StrProperty@0/16 typed='(string — unreadable at +0x0, not read)' hex='<gone>0500000005000000'
Utf8:Utf8StrProperty@10/16 typed='(string — unreadable at +0x10, not read)' hex='<gone>0500000005000000'
Caption:TextProperty@20/24 typed='(text — unreadable at +0x20, not read)' hex='<gone>05000000050000000000000000000000'
None:StrProperty@38/16 hex='00000000000000000000000000000000')~~" },
    { "table.holes",
      R"~~(table ok rows=2 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.kinds",
      R"~~(table ok rows=1 mapAt=48 struct=<Kinds> structName='Kinds' fname=8 stride=24
  row[0] 'One' at <#2>
Num:IntProperty@0/4 typed='7' hex='07000000'
Packed:BoolProperty@4/1 typed='true (bit 2, mask 0x04)' hex='04' bit=2 mask=4 byte=1
Yes:BoolProperty@6/1 typed='true' hex='01' native
Who:ObjectProperty@8/8 hex='<Hero>' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>
What:ClassProperty@10/8 hex='<BP_Hero_C>' ptr=<BP_Hero_C> ptrName='BP_Hero_C' ptrClass='Class' ptrClassAt=<Class>
Nobody:ObjectProperty@18/8 hex='0000000000000000'
Where:StructProperty@20/12 typed='{X=1, Y=0, Z=3}' hex='0000803F0000000000004040' structAt=<#2+20> structClass=<Vector> struct='Vector'
Text:StrProperty@30/16 hex='<#3>0600000006000000' str='Hello'
Utf8:Utf8StrProperty@40/16 hex='<#4>0600000006000000' str='Eight'
Ansi:AnsiStrProperty@50/16 hex='<#5>0500000005000000' str='Ansi'
Caption:TextProperty@60/24 typed='Caption' hex='<#6>00000000000000000000000000000000' str='Caption'
NoCaption:TextProperty@78/24 typed='(empty)' hex='000000000000000000000000000000000000000000000000'
Hue:EnumProperty@90/1 hex='01' enum=1 enumName='EColor::Green' enumAt=<EColor>
Tint:ByteProperty@91/1 typed='1' hex='01' enum=1 enumName='EColor::Green' enumAt=<EColor>
Plain:ByteProperty@92/1 typed='9' hex='09'
Tag:NameProperty@94/8 typed='Sword_1' hex='2A00000002000000'
Beyond:IntProperty@AE/4)~~" },
    { "table.last-place",
      R"~~(table ok rows=3 mapAt=104 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.negative-free",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.no-map",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.no-struct",
      R"~~(table error='RowStruct not found or null')~~" },
    { "table.other-class",
      R"~~(table error='not a DataTable (class=BP_Hero_C)')~~" },
    { "table.padded-names",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=16 stride=32
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.page",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041')~~" },
    { "table.page.none",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24)~~" },
    { "table.page.past-the-end",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24)~~" },
    { "table.past-the-object",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.row.5000",
      R"~~(table ok rows=1 mapAt=48 struct=<Wide> structName='Wide' fname=8 stride=24
  row[0] 'One' at <#2>
Near:IntProperty@C8/4 typed='1' hex='01000000'
Far:IntProperty@1380/4 typed='2' hex='02000000')~~" },
    { "table.row.no-size",
      R"~~(table ok rows=1 mapAt=48 struct=<Odd> structName='Odd' fname=8 stride=24
  row[0] 'One' at <#2>
Near:IntProperty@4/4 typed='1' hex='01000000')~~" },
    { "table.rows",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.second-row-gone",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <gone>
Price:IntProperty@0/4 typed='(row — unreadable at +0x0, not read)'
Weight:FloatProperty@4/4 typed='(row — unreadable at +0x4, not read)'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.second-row-half-gone",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <gone>
Price:IntProperty@0/4 typed='(row — unreadable at +0x0, not read)'
Weight:FloatProperty@4/4 typed='(row — unreadable at +0x4, not read)'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.second-row-null",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield (null)' at 0x0
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.second-unnamed",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] '(unnamed)' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.struct-as-a-class",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.struct-as-a-number",
      R"~~(table error='RowStruct not found or null')~~" },
    { "table.subclass",
      R"~~(table ok rows=3 mapAt=48 struct=<Item> structName='Item' fname=8 stride=24
  row[0] 'Sword' at <#2>
Price:IntProperty@0/4 typed='10' hex='0A000000'
Weight:FloatProperty@4/4 typed='5' hex='0000A040'
  row[1] 'Shield' at <#3>
Price:IntProperty@0/4 typed='20' hex='14000000'
Weight:FloatProperty@4/4 typed='10' hex='00002041'
  row[2] 'Potion' at <#4>
Price:IntProperty@0/4 typed='30' hex='1E000000'
Weight:FloatProperty@4/4 typed='15' hex='00007041')~~" },
    { "table.subclass.its-own-map",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.tiny",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
    { "table.wide-enum",
      R"~~(table ok rows=2 mapAt=48 struct=<Wide> structName='Wide' fname=8 stride=24
  row[0] 'One' at <#2>
Kind:EnumProperty@0/2 hex='FFFF' enum=65535 enumName='EHigh::Max' enumAt=<EHigh>
Num:IntProperty@4/4 typed='0' hex='00000000'
  row[1] 'Two' at <#3>
Kind:EnumProperty@0/2 hex='0180' enum=32769 enumAt=<EHigh>
Num:IntProperty@4/4 typed='0' hex='00000000')~~" },
    { "text",
      R"~~(It:TextProperty@30/24 typed='Press Start' hex='<#1>' str='Press Start')~~" },
    { "text.behind-pointer",
      R"~~(It:TextProperty@30/24 typed='Press Start' hex='<#1>' str='Press Start')~~" },
    { "text.gone",
      R"~~(It:TextProperty@30/24 typed='(text — unreadable at +0x30, not read)')~~" },
    { "text.none",
      R"~~(It:TextProperty@30/24 typed='(empty)' hex='<#1>')~~" },
    { "text.null",
      R"~~(It:TextProperty@30/24 typed='(empty)' hex='0000000000000000')~~" },
    { "twelve.array",
      R"~~(It:ArrayProperty@30/16 hex='<#1> 00000003 00000005' count=3 inner='NameProperty' elemSize=12 innerProp=<prop It> data=<#1>
    el[0] value='Sword_0' hex='080000000100000008000000' raw=8
    el[1] value='Sword_1' hex='080000000200000008000000' raw=8
    el[2] value='Shield' hex='090000000000000009000000' raw=9)~~" },
    { "twelve.delegate",
      R"~~(It:DelegateProperty@30/20 typed='Hero::OnOpen_1' hex='07000000460000000B000000020000000B000000' ptr=<Hero> ptrName='Hero' ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C>)~~" },
    { "twelve.map",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='NameProperty' val='IntProperty' keySize=12 valSize=4 mapData=<#1> valAt=12 stride=24
    pair[0] key='Sword_0' keyHex='0D000000010000000D000000' value='10' valueHex='0A000000'
    pair[1] key='Sword_1' keyHex='0D000000020000000D000000' value='20' valueHex='14000000')~~" },
    { "twelve.name",
      R"~~(It:NameProperty@30/12 typed='Sword_2' hex='0B000000030000000B000000')~~" },
    { "twelve.set",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='NameProperty' setElemSize=12 setStride=20 setData=<#1>
    pair[0] key='Sword_0' keyHex='0B000000010000000B000000'
    pair[1] key='Sword_1' keyHex='0B000000020000000B000000')~~" },
    { "twelve.soft",
      R"~~(It:SoftObjectProperty@30/48 typed='/Game/Map.Map' hex='FFFFFFFF000000000400000000000000040000000B000000000000000B000000...' str='/Game/Map.Map')~~" },
    { "twelve.soft [U]",
      R"~~(It:SoftObjectProperty@30/48 typed='/Game/Map.Map' hex='FFFFFFFF0000000000000000000000000B000000000000000B00000000000000...' str='/Game/Map.Map')~~" },
    { "unread.compact-set",
      R"~~(It:SetProperty@30/16 typed='(compact TSet — unreadable at +0x30, not read)' setCount=0 elem='IntProperty' setElemSize=4)~~" },
    { "unread.map.name-key",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='NameProperty' val='IntProperty' keySize=8 valSize=4 mapData=<#1> valAt=8 stride=20
    pair[0] key='FFFF7F00FFFF7F00' keyHex='FFFF7F00FFFF7F00' value='8388607' valueHex='FFFF7F00'
    pair[1] key='FFFF7F00FFFF7F00' keyHex='FFFF7F00FFFF7F00' value='8388607' valueHex='FFFF7F00')~~" },
    { "unread.map.name-value",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='IntProperty' val='NameProperty' keySize=4 valSize=8 mapData=<#1> valAt=4 stride=20
    pair[0] key='8388607' keyHex='FFFF7F00' valueHex='FFFF7F00FFFF7F00'
    pair[1] key='8388607' keyHex='FFFF7F00' valueHex='FFFF7F00FFFF7F00')~~" },
    { "unread.optional.lazy.half",
      R"~~(It:OptionalProperty@30/24 typed='(optional: the unset state of an intrusive LazyObjectProperty is not decoded)')~~" },
    { "unread.optional.weak.no-name",
      R"~~(It:OptionalProperty@30/12 typed='(set)' hex='090000005A00000001000000' ptr=<Nameless> ptrClass='BP_Hero_C' ptrClassAt=<BP_Hero_C> viaHandle)~~" },
    { "unread.property-class [U]",
      R"~~(class name='BP_Odd_C' path='/BP_Odd_C' at=<BP_Odd_C> size=64 ownFrom=44
    First:IntProperty@44/4
    Last:IntProperty@52/4)~~" },
    { "unread.set.name",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='NameProperty' setElemSize=8 setStride=16 setData=<#1>
    pair[0] keyHex='FFFF7F00FFFF7F00'
    pair[1] keyHex='FFFF7F00FFFF7F00')~~" },
    { "verse.VCellProperty",
      R"~~(It:VCellProperty@30/8 typed='(Verse: VCellProperty)' hex='000000000000ABCD')~~" },
    { "verse.VCellProperty.gone",
      R"~~(It:VCellProperty@30/8 typed='(VCellProperty — unreadable at +0x30, not read)')~~" },
    { "verse.VRestValueProperty",
      R"~~(It:VRestValueProperty@30/8 typed='(Verse: VRestValueProperty)' hex='000000000000ABCD')~~" },
    { "verse.VRestValueProperty.gone",
      R"~~(It:VRestValueProperty@30/8 typed='(VRestValueProperty — unreadable at +0x30, not read)')~~" },
    { "verse.VValueProperty",
      R"~~(It:VValueProperty@30/8 typed='(Verse: VValueProperty)' hex='000000000000ABCD')~~" },
    { "verse.VValueProperty.gone",
      R"~~(It:VValueProperty@30/8 typed='(VValueProperty — unreadable at +0x30, not read)')~~" },
    { "verse.VerseStringProperty",
      R"~~(It:VerseStringProperty@30/8 typed='(Verse: VerseStringProperty)' hex='000000000000ABCD')~~" },
    { "verse.VerseStringProperty.gone",
      R"~~(It:VerseStringProperty@30/8 typed='(VerseStringProperty — unreadable at +0x30, not read)')~~" },
    { "word.enum.byte-values",
      R"~~(3: EOld::A=0 EOld::B_0=100 EOld::C_1=200)~~" },
    { "word.enum.kept",
      R"~~(3: EColor::Red=0 EColor::Green=1 EColor::MAX=255 then 3: EColor::Red=0 EColor::Green=1 EColor::MAX=255 of nothing 0:)~~" },
    { "word.enum.none",
      R"~~(0: 0: 0: warned 0)~~" },
    { "word.enum.not-located",
      R"~~(0: warned 0 | 0: warned 0 open | 3: EColor::Red=0 EColor::Green=1 EColor::MAX=255)~~" },
    { "word.enum.packed.12",
      R"~~(3: ENew::A=-1 ENew::B_0=0 ENew::C_1=1)~~" },
    { "word.enum.packed.8",
      R"~~(3: ENew::A=-1 ENew::B_0=0 ENew::C_1=1)~~" },
    { "word.enum.short",
      R"~~(It:EnumProperty@30/1 typed='EColor::Green' hex='01' enum=1 enumName='EColor::Green' enumAt=<EColor>
It:EnumProperty@30/1 typed='2' hex='02' enum=2 enumAt=<EColor>
0: warned 3
then It:EnumProperty@30/1 typed='EColor::Blue' hex='02' enum=2 enumName='EColor::Blue' enumAt=<EColor>
    entry EColor::Red=0
    entry EColor::Green=1
    entry EColor::Blue=2
3: EColor::Red=0 EColor::Green=1 EColor::Blue=2)~~" },
    { "word.full",
      R"~~('/Pkg' '/Pkg/Map' '/Pkg/Map.Level' '/Pkg/Map/Level.Door' '/Lost' '/InOdd' '' '' loop of 64)~~" },
    { "word.kept-classes",
      R"~~(classes +1 fields +2 more bytes parked +0 stopped +0)~~" },
    { "word.name",
      R"~~('Sword' 'Sword_0' 'Sword_11' 'None_2' '' 'None' | of nothing '')~~" },
    { "word.name.edge",
      R"~~('Sword' '')~~" },
    { "word.name.preserving",
      R"~~('SWORD_2' 'Sword_4')~~" },
    { "word.object",
      R"~~('Sword' again 'Sword' then 'Shield_3' of nothing '' gone '' index 321 of nothing -1 gone -1)~~" },
    { "word.object.four-byte-names",
      R"~~('Sword')~~" },
    { "word.preview",
      R"~~(-1 
0 
1 {I=7, ...}
2 {I=7, F=1.5, ...}
99 {I=7, F=1.5, N=Sword_2, O=Hero, C=null, B=true, NotB=false, D=2.25, Wrong=7, None=None, Small=Hero}
to the end of I {I=7, Wrong=7}, nothing 
{Odd=None}
{I0=7, I1=1069547520, I2=8, I3=3, I4=0, I5=0, I6=0, I7=0, I8=4, I9=0, I10=0, I11=1073872896, I12=0, I13=0, I14=0, I15=0, I16=0, I17=0, I18=0, I19=0}
{I0=7, I1=1069547520, I2=8, I3=3, I4=0, I5=0, I6=0, I7=0, I8=4, I9=0, I10=0, I11=1073872896, I12=0, I13=0, I14=0, I15=0, I16=0, I17=0, I18=0, I19=0})~~" },
    { "word.property",
      R"~~(one yes 'Level' 'IntProperty'
nothing no '' ''
another object no '' 'Package'
gone no '' 'Unknown'
a name that is no name no '' 'IntProperty'
a digit first yes '3D' 'IntProperty'
no name no '' 'IntProperty'
)~~" },
    { "word.property [U]",
      R"~~(one yes 'Level' 'IntProperty'
nothing no '' ''
another object no '' 'Package'
gone no '' ''
a name that is no name no '' 'IntProperty'
a digit first yes '3D' 'IntProperty'
no name no '' 'IntProperty'
)~~" },
    { "word.size.AnsiStrProperty",
      R"~~(-8:16 0:16 1:16 3:16 8:16 12:16 16:16 28:16 40:16 65536:16 65537:16)~~" },
    { "word.size.BoolProperty",
      R"~~(-8:1 0:1 1:1 3:1 8:1 12:1 16:1 28:1 40:1 65536:1 65537:1)~~" },
    { "word.size.ByteProperty",
      R"~~(-8:1 0:1 1:1 3:1 8:1 12:1 16:1 28:1 40:1 65536:1 65537:1)~~" },
    { "word.size.ClassProperty",
      R"~~(-8:8 0:8 1:8 3:8 8:8 12:8 16:8 28:8 40:8 65536:8 65537:8)~~" },
    { "word.size.DelegateProperty",
      R"~~(-8:0 0:0 1:1 3:3 8:8 12:12 16:16 28:28 40:40 65536:65536 65537:0)~~" },
    { "word.size.DoubleProperty",
      R"~~(-8:8 0:8 1:8 3:8 8:8 12:8 16:8 28:8 40:8 65536:8 65537:8)~~" },
    { "word.size.EnumProperty",
      R"~~(-8:0 0:0 1:1 3:3 8:8 12:12 16:16 28:28 40:40 65536:65536 65537:0)~~" },
    { "word.size.FloatProperty",
      R"~~(-8:4 0:4 1:4 3:4 8:4 12:4 16:4 28:4 40:4 65536:4 65537:4)~~" },
    { "word.size.Int16Property",
      R"~~(-8:2 0:2 1:2 3:2 8:2 12:2 16:2 28:2 40:2 65536:2 65537:2)~~" },
    { "word.size.Int64Property",
      R"~~(-8:8 0:8 1:8 3:8 8:8 12:8 16:8 28:8 40:8 65536:8 65537:8)~~" },
    { "word.size.Int8Property",
      R"~~(-8:1 0:1 1:1 3:1 8:1 12:1 16:1 28:1 40:1 65536:1 65537:1)~~" },
    { "word.size.IntProperty",
      R"~~(-8:4 0:4 1:4 3:4 8:4 12:4 16:4 28:4 40:4 65536:4 65537:4)~~" },
    { "word.size.InterfaceProperty",
      R"~~(-8:16 0:16 1:16 3:16 8:16 12:16 16:16 28:16 40:16 65536:16 65537:16)~~" },
    { "word.size.LazyObjectProperty",
      R"~~(-8:24 0:24 1:24 3:24 8:24 12:24 16:24 28:28 40:28 65536:28 65537:28)~~" },
    { "word.size.LazyObjectProperty [U]",
      R"~~(-8:28 0:28 1:28 3:28 8:28 12:28 16:28 28:28 40:28 65536:28 65537:28)~~" },
    { "word.size.NameProperty",
      R"~~(-8:8 0:8 1:8 3:8 8:8 12:8 16:8 28:8 40:8 65536:8 65537:8)~~" },
    { "word.size.ObjectProperty",
      R"~~(-8:8 0:8 1:8 3:8 8:8 12:8 16:8 28:8 40:8 65536:8 65537:8)~~" },
    { "word.size.OddProperty",
      R"~~(-8:0 0:0 1:1 3:3 8:8 12:12 16:16 28:28 40:40 65536:65536 65537:0)~~" },
    { "word.size.SoftObjectProperty",
      R"~~(-8:0 0:0 1:1 3:3 8:8 12:12 16:16 28:28 40:40 65536:65536 65537:0)~~" },
    { "word.size.StrProperty",
      R"~~(-8:16 0:16 1:16 3:16 8:16 12:16 16:16 28:16 40:16 65536:16 65537:16)~~" },
    { "word.size.TextProperty",
      R"~~(-8:0 0:0 1:1 3:3 8:8 12:12 16:16 28:28 40:40 65536:65536 65537:0)~~" },
    { "word.size.UInt16Property",
      R"~~(-8:2 0:2 1:2 3:2 8:2 12:2 16:2 28:2 40:2 65536:2 65537:2)~~" },
    { "word.size.UInt32Property",
      R"~~(-8:4 0:4 1:4 3:4 8:4 12:4 16:4 28:4 40:4 65536:4 65537:4)~~" },
    { "word.size.UInt64Property",
      R"~~(-8:8 0:8 1:8 3:8 8:8 12:8 16:8 28:8 40:8 65536:8 65537:8)~~" },
    { "word.size.Utf8StrProperty",
      R"~~(-8:16 0:16 1:16 3:16 8:16 12:16 16:16 28:16 40:16 65536:16 65537:16)~~" },
    { "word.size.WeakObjectProperty",
      R"~~(-8:8 0:8 1:8 3:8 8:8 12:8 16:8 28:8 40:8 65536:8 65537:8)~~" },
    { "word.string.AnsiStrProperty",
      R"~~(zero '' readable
zero, no data '' readable
one '' readable
two 'a' readable
negative '' unreadable
longest 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa...' x8191 readable
too long '' unreadable
no data '' unreadable
data gone '' unreadable
data half gone '' unreadable
data to the last byte '' readable
ends early 'aaa' readable
no header '' unreadable of nothing '' unreadable)~~" },
    { "word.string.StrProperty",
      R"~~(zero '' readable
zero, no data '' readable
one '' readable
two 'a' readable
negative '' unreadable
longest 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa...' x8191 readable
too long '' unreadable
no data '' unreadable
data gone '' unreadable
data half gone '' unreadable
data to the last byte '' readable
ends early 'aaa' readable
no header '' unreadable of nothing '' unreadable)~~" },
    { "word.string.Utf8StrProperty",
      R"~~(zero '' readable
zero, no data '' readable
one '' readable
two 'a' readable
negative '' unreadable
longest 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa...' x8191 readable
too long '' unreadable
no data '' unreadable
data gone '' unreadable
data half gone '' unreadable
data to the last byte '' readable
ends early 'aaa' readable
no header '' unreadable of nothing '' unreadable)~~" },
    { "word.string.other",
      R"~~(as int '' unreadable, name '' readable, name gone '' unreadable, text '' readable, text null '' readable, text's data gone '' unreadable, text gone '' unreadable, wide 'Hello''Hello''', text 'Press Start''')~~" },
    { "word.struct-slot",
      R"~~(0:0=Pair 4:4=Pair -4:-4=Pair 8:8=Pair -8:-8=Pair 12:12=Pair -12:-12=Pair 16:0)~~" },
    { "word.struct-slot [U]",
      R"~~(0:0=Pair 4:0 -4:0 8:0 -8:0 12:0 -12:0 16:0)~~" },
    { "word.text.first",
      R"~~('Source' 'Later')~~" },
    { "word.text.formatted",
      R"~~('3 left' with room '3 left')~~" },
    { "word.text.formatted.empty",
      R"~~('' '' )~~" },
    { "word.text.generated.4",
      R"~~(date '1 May' cost '$5.00' persisted '5,00 $')~~" },
    { "word.text.header",
      R"~~(one ''
two 'a'
longest 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa...' x8191
too long ''
max below num ''
much room 'aaaaaaaa'
too much room ''
low data ''
data gone ''
narrow at the end of memory 'Start'
Hi, said to be 3 'Hi'
Hi, said to be 17 'Hi'
Hi, said to be 18 ''
Hi, said to be 40 ''
Hi, said to be 200 ''
)~~" },
    { "word.text.neighbour",
      R"~~(empty '' a pointer's bytes '')~~" },
    { "word.text.table",
      R"~~(5.6 'Angriff' not asked for yet 'Attack' 5.0 'Angriff' not asked for yet 'Attack' 5.8 not asked for yet 'Attack' 'Angriff' 4.27 'Angriff' 4.21 'Angriff' unloaded '' 4.18 'Attack' unloaded '')~~" },
    { "word.text.transformed",
      R"~~('SAVE')~~" },
    { "word.text.translated",
      R"~~(5.6 'Speichern' 5.5 'Speichern' 5.4 'Speichern' 5.0 'Speichern' no namespace 'Speichern''Speichern''Speichern''Speichern' stale 'Speichern''Speichern' 4.27 'Speichern' untranslated 'SAVE''SAVE' gone 'SAVE' no source 'Speichern')~~" },
    { "word.text.where",
      R"~~(inline: 8 10 18 20 28 30 38 40 48 50 58 60 68 70 78 80 88 90
behind a pointer: 8:0 8:8 8:10 8:18 10:0 10:8 10:10 10:18 18:0 18:8 18:10 18:18 20:0 20:8 20:10 20:18 28:0 28:8 28:10 28:18 30:0 30:8 30:10 30:18 38:0 38:8 38:10 38:18 40:0 40:8 40:10 40:18 48:0 48:8 48:10 48:18 50:0 50:8 50:10 50:18 58:0 58:8 58:10 58:18 60:0 60:8 60:10 60:18 68:0 68:8 68:10 68:18 70:0 70:8 70:10 70:18 78:0 78:8 78:10 78:18 80:0 80:8 80:10 80:18 88:0 88:8 88:10 88:18 90:0 90:8 90:10 90:18)~~" },
    { "-", "" },
};
