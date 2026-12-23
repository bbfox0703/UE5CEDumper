#pragma once
// Written by ubel_walk_test.cpp (see `Is` there), read by eye. Not by hand.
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
    el[0] value='{Count=3, Weight=2.5000000000, bOn=true, bRaw=true, Tint=EColor::Green, Shade=EColor::MAX, Plain=6, Place={Vector}, Lost={Struct}, Weak=Hero, Stale=null (stale), Dying=Dying [garbage], NoName=None, Owner=Hero, Nobody=null, Kind=BP_Hero_C, NoName2=None, Iface=Hero, Soft=/Game/Map.Map, SoftNull=(none), Asset=/Game/Map.Map, AssetNull=(none), Lazy={00000001-00000002-00000003-00000004}, Title=Title, TitleNull=(empty), Note=Note, NoteNull=(empty), Note8=Note8, NoteA=NoteA, List=(Array), Table=(Map), Bag=(Set), Tag=Tag_2, Call=0700000046000000, Odd=AA00BB, Nothing=, WrongSize=Hero, WrongWeak=Hero, WrongInt=42}' hex='0300000000002040020101FF06000000'
      .Count:IntProperty@0/4 value='3'
      .Weight:FloatProperty@4/4 value='2.5000000000'
      .bOn:BoolProperty@8/1 value='true'
      .bRaw:BoolProperty@9/1 value='true'
      .Tint:EnumProperty@10/1 value='EColor::Green'
      .Shade:ByteProperty@11/1 value='EColor::MAX'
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
    el[0] value='{Count=3, Weight=2.5000000000, bOn=true, bRaw=true, Tint=EColor::Green, Shade=EColor::MAX, Plain=6, Place={Vector}, Lost={Struct}, Weak=Hero, Stale=null (stale), Dying=Dying [garbage], NoName=None, Owner=Hero, Nobody=null, Kind=BP_Hero_C, NoName2=None, Iface=Hero, Soft=/Game/Map.Map, SoftNull=(none), Asset=/Game/Map.Map, AssetNull=(none), Lazy={00000001-00000002-00000003-00000004}, Title=Title, TitleNull=(empty), Note=Note, NoteNull=(empty), Note8=Note8, NoteA=NoteA, List=(Array), Table=(Map), Bag=(Set), Tag=Tag_2, Call=0700000046000000, Odd=AA00BB, Nothing=, WrongSize=Hero, WrongWeak=Hero, WrongInt=42}' hex='0300000000002040020101FF06000000'
      .Count:IntProperty@0/4 value='3'
      .Weight:FloatProperty@4/4 value='2.5000000000'
      .bOn:BoolProperty@8/1 value='true'
      .bRaw:BoolProperty@9/1 value='true'
      .Tint:EnumProperty@10/1 value='EColor::Green'
      .Shade:ByteProperty@11/1 value='EColor::MAX'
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
    { "enum.4.negative",
      R"~~(It:EnumProperty@30/4 typed='EDebt::Owed' hex='FBFFFFFF' enum=-5 enumName='EDebt::Owed' enumAt=<EDebt>
    entry EDebt::Owed=-5)~~" },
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
?0x4_i32:Int32?@4/4 typed='4369' hex='11110000' guessed)~~" },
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
Ints:IntProperty@28/4 typed='40' hex='28000000'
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
    pair[0] keyHex='01' value='255' valueHex='FF'
    pair[1] keyHex='09' value='8' valueHex='08')~~" },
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
    pair[0] keyHex='<#2>0400000004000000' valueHex='<#3>0000000000000000'
    pair[1] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000')~~" },
    { "map.struct-struct",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='StructProperty' val='StructProperty' keySize=12 valSize=12 mapData=<#1> keyStructAt=<Vector> keyStruct='Vector' valStructAt=<Vector> valStruct='Vector' valAt=12 stride=32
    pair[0] key='{X=1, Y=0, Z=0}' keyHex='0000803F0000000000000000' value='{X=2, Y=0, Z=0}' valueHex='000000400000000000000000'
    pair[1] key='{X=0, Y=0, Z=0}' keyHex='000000000000000000000000' value='{X=0, Y=0, Z=0}' valueHex='000000000000000000000000')~~" },
    { "map.struct-unread-int",
      R"~~(It:MapProperty@30/80 typed='(TMap - FStructProperty::Struct unread, pairs not read)' hex='<#1> 00000001 00000000' mapCount=1 key='StructProperty' val='IntProperty' keySize=12 valSize=4 mapData=<#1>)~~" },
    { "map.utf8-ansi",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='Utf8StrProperty' val='AnsiStrProperty' keySize=16 valSize=16 mapData=<#1> valAt=16 stride=40
    pair[0] keyHex='<#2>0400000004000000' valueHex='<#3>0600000006000000'
    pair[1] keyHex='00000000000000000000000000000000' valueHex='00000000000000000000000000000000')~~" },
    { "map.weak-weak",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000002 00000000' mapCount=2 key='WeakObjectProperty' val='WeakObjectProperty' keySize=8 valSize=8 mapData=<#1> valAt=8 stride=24
    pair[0] keyHex='0700000046000000' valueHex='0800000050000000'
    pair[1] keyHex='0700000047000000' valueHex='0000000000000000')~~" },
    { "map.wrong-sizes",
      R"~~(It:MapProperty@30/80 hex='<#1> 00000001 00000000' mapCount=1 key='IntProperty' val='ObjectProperty' keySize=4 valSize=8 mapData=<#1> valAt=8 stride=24
    pair[0] key='5' keyHex='05000000' valueHex='<Hero>' valuePtr=<Hero> valuePtrName='Hero' valuePtrClass='BP_Hero_C')~~" },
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
    { "multicast.sparse.bound",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, bound — FSparseDelegateStorage AOB not found)' hex='01')~~" },
    { "multicast.sparse.gone",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse delegate — unreadable at +0x30, not read)')~~" },
    { "multicast.sparse.unbound",
      R"~~(It:MulticastSparseDelegateProperty@30/1 typed='(sparse, unbound)' hex='00')~~" },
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
      R"~~(It:OptionalProperty@30/2 typed='0' hex='0001')~~" },
    { "optional.byte-enum.gone",
      R"~~(It:OptionalProperty@30/2 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.byte-enum.intrusive",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive ByteProperty is not decoded)' hex='FF')~~" },
    { "optional.byte-enum.intrusive.blank",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive ByteProperty is not decoded)' hex='00')~~" },
    { "optional.byte-enum.set",
      R"~~(It:OptionalProperty@30/2 typed='255' hex='FF01')~~" },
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
      R"~~(It:OptionalProperty@30/2 typed='(set)' hex='0001')~~" },
    { "optional.enum.gone",
      R"~~(It:OptionalProperty@30/2 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.enum.intrusive",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive EnumProperty is not decoded)' hex='01')~~" },
    { "optional.enum.intrusive.blank",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive EnumProperty is not decoded)' hex='00')~~" },
    { "optional.enum.set",
      R"~~(It:OptionalProperty@30/2 typed='(set)' hex='0101')~~" },
    { "optional.enum.unknown.blank",
      R"~~(It:OptionalProperty@30/2 typed='(set)' hex='0001')~~" },
    { "optional.enum.unknown.gone",
      R"~~(It:OptionalProperty@30/2 typed='(optional — unreadable at +0x30, not read)')~~" },
    { "optional.enum.unknown.intrusive",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive EnumProperty is not decoded)' hex='09')~~" },
    { "optional.enum.unknown.intrusive.blank",
      R"~~(It:OptionalProperty@30/1 typed='(optional: the unset state of an intrusive EnumProperty is not decoded)' hex='00')~~" },
    { "optional.enum.unknown.set",
      R"~~(It:OptionalProperty@30/2 typed='(set)' hex='0901')~~" },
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
    { "optional.struct.set",
      R"~~(It:OptionalProperty@30/16 typed='{X=1.5, Y=0, ...}' hex='0000C03F000000000000204001000000' structAt=<Thing+30> structClass=<Vector> struct='Vector')~~" },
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
      R"~~(It:ClassProperty@30/8 hex='0000123456789ABC' ptr=0x123456789ABC)~~" },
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
      R"~~(It:InterfaceProperty@30/16 hex='0000123456789ABC 0000000000000000' ptr=0x123456789ABC)~~" },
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
      R"~~(It:ObjectProperty@30/8 hex='0000123456789ABC' ptr=0x123456789ABC)~~" },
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
    pair[0] keyHex='01'
    pair[1] keyHex='09')~~" },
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
    pair[0] keyHex='<#2>0400000004000000'
    pair[1] keyHex='<#3>0400000004000000')~~" },
    { "set.struct",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setElemSize=12 setStride=20 setData=<#1> elemStructAt=<Vector> elemStruct='Vector'
    pair[0] key='{X=1, Y=0, Z=0}' keyHex='0000803F0000000000000000'
    pair[1] key='{X=2, Y=0, Z=0}' keyHex='000000400000000000000000')~~" },
    { "set.struct-unread",
      R"~~(It:SetProperty@30/80 typed='(TSet - FStructProperty::Struct unread, elements not read)' hex='<#1> 00000001 00000000' setCount=1 elem='StructProperty' setElemSize=12 setData=<#1>)~~" },
    { "set.struct16",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000002 00000000' setCount=2 elem='StructProperty' setElemSize=32 setStride=48 setData=<#1> elemStructAt=<Quat> elemStruct='Quat'
    pair[0] key='{X=1.5, W=0}' keyHex='000000000000F83F0000000000000000'
    pair[1] key='{X=2.5, W=3.5}' keyHex='00000000000004400000000000000000')~~" },
    { "set.utf8",
      R"~~(It:SetProperty@30/80 hex='<#1> 00000001 00000000' setCount=1 elem='Utf8StrProperty' setElemSize=16 setStride=24 setData=<#1>
    pair[0] keyHex='<#2>0400000004000000')~~" },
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
    { "shown.enum.negative",
      R"~~('-5')~~" },
    { "shown.enum.unknown",
      R"~~('9')~~" },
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
    { "table.tiny",
      R"~~(table error='RowMap not found by probing' struct=<Item> structName='Item')~~" },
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
    { "-", "" },
};
