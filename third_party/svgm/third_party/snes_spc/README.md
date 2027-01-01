# snes_spc SPC_DSP (blargg, LGPL 2.1)

Cycle-accurate S-DSP from snes_spc 0.9.0 by Shay Green (blargg), taken from the copy kept in
bsnes (`bsnes/sfc/dsp/`). Local change: bsnes's optional cubic-interpolation hack is disabled
(`if(0)` in `SPC_DSP::interpolate`), so the DSP uses the console's gaussian interpolation.
bsnes's `init(ram, echo)` takes a separate echo pointer; SVGM passes ARAM for both (echo writes
land in ARAM, as on the console).
