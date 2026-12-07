# Mutable Instruments Plaits (vendored)

Plaits DSP by Emilie Gillet / Mutable Instruments, from https://github.com/pichenettes/eurorack
(commit f4cfa7697095a28d292bff758beb51deb49b5a86), with the parts of stmlib it needs from https://github.com/pichenettes/stmlib
(commit d18def816c51d1da0c108236928b2bbd25c17481). Both are released under the MIT licence; every source file carries the full notice,
and stmlib/LICENSE is included.

Changes for TinyStudio:
- plaits/user_data.h is replaced by a stub (no STM32 flash), so the 6-op FM models use their
  built-in DX7 patch banks.
- Built with TEST defined so stmlib uses portable C++ instead of Cortex-M assembly.
- Only plaits/dsp, plaits/resources.* and the needed stmlib files are kept.
