# Sound cores

UltimaChip R plays its music on emulated chips. A *core* is the program that plays one chip. The game does not know which one it uses; a machine names its own in its pack.

| chip | core | what it is |
|---|---|---|
| ym2608 | ymfm | exact, from libsvgm; the default |
| ym2608 | fmgen | about 2.6 times lighter; `ym2608_fmgen.cpp` |
| dmg | libvgm | exact, from libsvgm; the default |
| dmg | direct | lighter; `dmg_direct.cpp` |
| sdsp | blargg | the only one so far |

**Choosing.** A console has its cores for good: `Traits::cores` in `platforms/<name>/`, with `coresChoice = false`. Machines that differ from one another (PC, phones, the browser) use the exact ones, and the player has OPTIONS > AUDIO > ULTIMACHIP R SOUND: *auto* (changes to `Traits::coresLight` from the next tune on when the sound takes more than 80 % of its time), *exact* or *light*.

**Adding one.** Put a single `.cpp` in this folder: fill a `svgm_chip_ops` and end with `static cores::Add me("ym2608", "name", &ops);`. Every build script compiles all files of this folder (`tools/sound_libs.py`), so nothing else changes.

**Checking one.** `tools/cores_test.cpp` plays all tunes with the cores you name, tells what they cost and how far they are from an earlier recording.

`no_modules/` has a `<dlfcn.h>` for machines without loadable modules.
