# Ports library (decomp and recomp ports)

PC ports of console games rebuilt from their code, such as Ship of Harkinian
(Ocarina of Time) or Ghostship (Super Mario 64), show under **Ports** on the
handhelds even before they are installed.

- **Starting one that isn't installed** downloads it in the background from
  PortMaster's own lists (PortMaster-New, and PortMaster-MV where the Nintendo
  decompilations are), checks it against PortMaster's checksum and unpacks it
  into `ports/`. PortMaster itself comes first if it isn't there yet. Needs
  Wi-Fi.
- **The game's files come from your own ROM.** Ember never downloads them. It
  looks in the `n64` folder of both cards for the right cartridge (by the game
  code in the ROM header, any byte order, also inside .zip), converts it to
  .z64 and copies it to where the port wants it (`ports/soh/baseroms/`, ...).
  The port builds its files (`oot.o2r`, ...) from it on the first start.
- If the ROM isn't there, Ember says which one is needed; starting the port
  again after copying it in is enough.

The list is `launcher/ports.cfg` (format at its top). `ember-ports list` shows
the state on a device. After changing the list, `EMBER_PORTS_CFG=launcher/ports.cfg
launcher/ember-ports stubs launcher/ports-get` writes the placeholders.

Ports in the list (Dec 2026): Ship of Harkinian, 2 Ship 2 Harkinian
(PortMaster calls it Ship of Harkinian 2), Starship, Ghostship, Super Mario 64
Co-op DX, SpaghettiKart, Lighthouse (Banjo-Kazooie), Perfect Dark. All are
listed by PortMaster for H700 devices; how well each runs with 1 GB of memory
is untested.

Not yet: Ember's computer apps (ports from each project's GitHub releases),
the N64 recompilations (Zelda64Recomp, Banjo: Recompiled: no ARM handheld
builds), and ports that need files a ROM can't give (Sonic's Data.rsdk).
