#pragma once
// Written by solitar_god_test.cpp (see `Is` in reflection_world.h), read by eye. Not by hand.
static constexpr std::pair<const char*, const char*> kRows[] = {
    { "actor.flag",
      R"~~(
  bHidden: 1, off 0: FD 00, on 1: FF 00, on 1: FF 00
  bInvincible: 0, off 0: FF 00, on 1: FF 01, on 1: FF 01
  Hidden: 1, off 0: FD 01, on 1: FF 01, on 1: FF 01
  bNoSuchFlag: -4, off -4: FF 01, on -4: FF 01, on -4: FF 01)~~" },
    { "actor.ill-asked",
      R"~~(
  no object: -4 -4
  no class: -4 -4
  no name: -4 -4
  no layout: -4 -4
  no flag: -4 -4
  not to be read: -4 -4
  FF 00 00)~~" },
    { "actor.refused",
      R"~~(1 -10 1)~~" },
    { "reach.a-game-without-the-field",
      R"~~(ON -3, reads -3, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -3, reads -3, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -3, 0)~~" },
    { "reach.a-pawn-without-a-class",
      R"~~(ON -4, reads -4, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -4, reads -4, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -4, 0)~~" },
    { "reach.a-world-without-the-field",
      R"~~(ON -3, reads -3, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -3, reads -3, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -3, 0)~~" },
    { "reach.no-controller",
      R"~~(ON -3, reads -3, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -3, reads -3, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -3, 0)~~" },
    { "reach.no-game",
      R"~~(ON -3, reads -3, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -3, reads -3, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -3, 0)~~" },
    { "reach.no-pawn",
      R"~~(ON -3, reads -3, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -3, reads -3, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -3, 0)~~" },
    { "reach.no-pawn-but-one-acknowledged",
      R"~~(ON 1, reads 1, state 0: wanted 1 live 1, wanted: FB 01
     OFF 0, reads 0, state 0: wanted 0 live 0: FF 00
  trainer 0, 2
     bCanBeDamaged +64 mask 4 protected at 0
     bInvincible +72 mask 1 protected at 1)~~" },
    { "reach.no-player",
      R"~~(ON -3, reads -3, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -3, reads -3, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -3, 0)~~" },
    { "reach.no-players",
      R"~~(ON -3, reads -3, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -3, reads -3, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -3, 0)~~" },
    { "reach.no-players-but-room",
      R"~~(ON -3, reads -3, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -3, reads -3, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -3, 0)~~" },
    { "reach.no-world",
      R"~~(ON -1, reads -1, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -1, reads -1, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -1, 0)~~" },
    { "reach.no-world-pointer",
      R"~~(ON -1, reads -1, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -1, reads -1, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -1, 0)~~" },
    { "reach.pawn",
      R"~~(ON 1, reads 1, state 0: wanted 1 live 1, wanted: FB 01
     OFF 0, reads 0, state 0: wanted 0 live 0: FF 00
  trainer 0, 2
     bCanBeDamaged +64 mask 4 protected at 0
     bInvincible +72 mask 1 protected at 1)~~" },
    { "reach.world-pointer-unreadable",
      R"~~(ON -1, reads -1, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -1, reads -1, state 0: wanted 0 live -1 unresolved: FF 00
  trainer -1, 0)~~" },
    { "writes.half-unreadable",
      R"~~(ON 1, reads 1, state 0: wanted 1 live 1, wanted: FB
     OFF 0, reads 0, state 0: wanted 0 live 0: FF)~~" },
    { "writes.many",
      R"~~(ON 1, reads -4, state 0: wanted 1 live -1 unresolved, wanted: FF 01 01 00 00
     OFF 0, reads -4, state 0: wanted 0 live -1 unresolved: 00 00 00 00 00
  trainer 0, 16)~~" },
    { "writes.names",
      R"~~(ON 1, reads 1, state 0: wanted 1 live 1, wanted: 29 00
     OFF 0, reads 0, state 0: wanted 0 live 0: AA 00
  trainer 0, 3
     bIsInvulnerable +64 mask 1 protected at 1
     bCanTakeDamage +64 mask 2 protected at 0
     bCanBeDamaged +64 mask 128 protected at 0)~~" },
    { "writes.no-usual-one",
      R"~~(ON 1, reads -4, state 0: wanted 1 live -1 unresolved, wanted: FF 01
     OFF 0, reads -4, state 0: wanted 0 live -1 unresolved: FF 00
  trainer 0, 1
     bInvincible +72 mask 1 protected at 1)~~" },
    { "writes.none",
      R"~~(ON -4, reads -4, state 0: wanted 1 live -1 unresolved, wanted: FF 00
     OFF -4, reads -4, state 0: wanted 0 live -1 unresolved: FF 00
  trainer 0, 0)~~" },
    { "writes.refused",
      R"~~(ON -10, reads 0, state 0: wanted 1 live 0, wanted: FF
     OFF 0, reads 0, state 0: wanted 0 live 0: FF)~~" },
    { "writes.refused.another-name",
      R"~~(ON -10, reads -4, state 0: wanted 1 live -1 unresolved, wanted: FB
     OFF 0, reads -4, state 0: wanted 0 live -1 unresolved: FB)~~" },
    { "writes.refused.another-name.is-so-already",
      R"~~(ON 1, reads -4, state 0: wanted 1 live -1 unresolved, wanted: FF
     OFF -10, reads -4, state 0: wanted 0 live -1 unresolved: FF)~~" },
    { "writes.refused.is-so-already",
      R"~~(ON 1, reads 1, state 0: wanted 1 live 1, wanted: FB
     OFF -10, reads 1, state 0: wanted 0 live 1: FB)~~" },
    { "writes.unreadable",
      R"~~(ON -4, reads -4, state 0: wanted 1 live -1 unresolved, wanted: 00
     OFF -4, reads -4, state 0: wanted 0 live -1 unresolved: 00)~~" },
    { "-", "" },
};
