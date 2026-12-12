# The AC791N as a DSP: what it has, what VOYNICH CODEX uses (v0.3.3)

The user's question on 12 Dec 2026 was how the chipset works with DSP, and how to do more with it. This file
records what is known, what was measured, and what follows from it. "Measured" means on the build host (the JieLi
toolchain in CI, `tools/chipset_probe.py`) unless it says FM-1.

## What the chip is

- JieLi AC791N (WL82): two 32-bit DSP cores (PI32v2, "q32DSP"), up to 320 MHz. JieLi's documentation lists
  single-precision floating point and a "math acceleration engine": hardware FFT/IFFT and matrix operations, plus
  AES, SHA, CRC16 and a random-number generator.
- 32 KB I-cache and 32 KB D-cache, both 8-way. Our code runs from the SPI flash through the I-cache (XIP). The SDK's
  own rule puts everything the audio interrupt runs into internal SRAM; HAWK CHUA's platform (ours) does not, and runs.
  `.ram_text` is 24 KB (0x01C00000) and holds only the flash routines.
- The hardware FFT is driven by the SDK's `vc_hw_fft()` (JL_HW_FFT_V = 4 on WL82: real 512/1024-point transforms,
  N + 2 ints out). Its register sequence is not public (the body is not in the documentation), so it is not used.

## The compiler and the instruction set (what the probe saw)

- Toolchain: JieLi clang 4.0.1, target `pi32v2`. Our flags: `-Os` (UI and main loop `minsize`, `tools/size_fns.py`).
  M-VAVE's FM1 SDK (`hawk-chua/open/sdk/Build.ps1`) uses `-mcpu=r3 -mfprev1 -O2`, LTO with `-pi32v2-enable-simd=true`
  and `-pi32v2-enable-rep-memop`.
- `-mcpu=r3` and `-pi32v2-enable-simd` change nothing in our code at the compile stage. `-mfprev1` turns on the FPU
  for float code; we have none. `-pi32v2-enable-rep-memop` adds the hardware loop (`rep N { }`) to memory copies only.
  No dual-issue pairs are emitted under any of these flags.
- Instructions the DSP code does use: a 32 x 32 -> 64 multiply in one instruction (`r1_r0 = r2 * r3 (s)`), the
  hardware divider (`r0 = r1 / r2 (s)`), `smin` / `smax` / `abs`, bit-field `uextra` / `sextra` / `insert`, and
  predicated blocks (`ifs (...) { }`).
- The backend lowers every division to the hardware divider, including divisions by constants and by powers of two
  (`x / 2`, `x / 256`, `x * 4 / 27`, `x / 32767`). At -Os it does this always. Taking `optsize` off the DSP functions
  does not change it either: the target treats division as cheap. The probe counted about 250 hardware divides in
  the audio functions: `voice_render` 97, `model_sample` 28, `synth_render` 53. Dozens of them run on every sample.

## What v0.3.3 does with this

1. **Divisions by constants without the divider.** In every sample path, the constant divisions now use the chip's
   one-instruction 64-bit multiply and shifts (`dsp_prim.h`: `pr_div3`, `pr_div5`, `pr_div6`, `pr_div27`,
   `pr_div32767`, `pr_div2k`). The magic numbers are from Hacker's Delight. They give C's own quotient, bit for bit,
   so the sound does not change: `div_tests()` compares them with `/` over 400 000 values and the edges, and the
   two-core tests stay bit-exact. This covers:
   - the soft clips (`pr_sat`, `fx_soft`: 18 per FX sample, the master drive);
   - the folds, the filter worlds and ORGANISM's VCM;
   - the models' mixes and level matches (/3, /6, /256);
   - the de-click blend, and the FX and reverb glides.

   The divides that remain are by a signal (ADAA's step, polyBLEP's increment, CASCADE's stage count) or are per
   block.
2. **A bug found on the way.** HERBARIUM divided its signed Serge ring by `6u`, an unsigned division: a negative sum
   became about 7 x 10^8 and pushed the output to the rail at that moment, whenever TIMBRE was up. It is now a signed
   division by 6. HERBARIUM sounds cleaner. The five presets built on it were levelled again.
3. **The CHIP page** (GLO a third time): the FM-1 times its own add, multiply, 64-bit multiply, divide (by a
   variable and by 27), the same division by multiplication, and a table read from flash and from SRAM, in
   nanoseconds and as a multiple of an add. This turns the open question (how slow is the divider? how much does a
   flash table cost against SRAM?) into a number from this chip.

## v0.3.4

- `mo_div_small` (the per-sample division by a model's stage or mode count, 1..9) uses a table of magic numbers
  instead of the divider. CASCADE's mean uses it too.
- The CHIP page shows the audio's own load live: the load %, the peak block time in us and the voices against the
  CPU guard's limit. PRESETS steps the model there, which gives per-model cost on the device.
- The two cores are already balanced for how the work is laid out. Core 1 renders every other voice. The FX and the
  reverb (each about one voice's work on the host) run on core 0 after both cores have finished their voices, so
  giving core 1 more voices would not shorten the block. A real gain would pipeline them: the FX and reverb of block
  n-1 on core 1 while block n's voices render, at the cost of one block of latency (0.73 ms). That puts `fx` state
  on another core while the main loop changes presets: it needs a careful handover and a hardware test.

## The SRAM experiment (FELUCCA_AUDIO_RAM=1, branch experiment/dsp-sram; not a release)

- The audio path's code is about 47 KB at -Os, larger than the 32 KB I-cache. The breakdown (bytes): `synth_render`
  19 892 (with the FX and reverb inlined), `voice_render` 9 442, `model_sample` 9 432, the audio ISR 4 754,
  `filter_a` 1 446, `pf_fold` 792, `fdn_run` 522. So with the UI and BLE code also passing through the I-cache, every
  block fetches code again from the SPI flash. M-VAVE's SDK puts the audio interrupt's code in SRAM for this reason.
- The experiment puts the voices' inner loop (`voice_render`, `model_sample`, `filter_a`, `pf_fold`, `c1_voices`;
  ~21 KB) in `.audio_text`, after the second core's waiting loop in `.c1_text` (RAMTEXT, 24 KB). That code is copied
  with it at start (main.c) and lies inside the PC guard's RAM window (`_c1_end`), so `hal/` is unchanged. The linker
  script and `build.py`'s `.c1_text` check change.
- CI builds it on `experiment/**` only, as the artifact `voynich-codex-ble-SRAM-TEST`. The CHIP page says
  "DSP IN SRAM". To compare: one FM-1 with a Transporter at hand, the same model and chord, AUDIO % and PEAK on the
  CHIP page with v0.3.4 and with this file.
- If it holds up on the device, next is `synth_render` (the FX and reverb) in the 8 KB above RAMTEXT or in the RAM
  region. That means a wider PC window: a `hal/` change with its own hardware test.

## Not done, and why

- **-O2 / -mcpu=r3 for the audio code.** This changes the code of the whole translation unit, the platform layer
  included (one TU: `felucca.c`). The CLAUDE.md rule is that a platform change runs on hardware first. It also gives
  no instruction that -Os lacks here (see above), only more inlining, which means more code through a 32 KB I-cache.
- **Float (FPU).** The audio interrupt (`hal/fm1_isr.S`) saves only r0-r3, psr, rets and reti. FPU registers used in
  both the main loop and the interrupt would need saving there: a platform change.
- **The hardware FFT.** Its registers are not documented publicly. A spectral FX (freeze, blur, vocoder) would need
  the sequence from the SDK's library and a hardware test with a Transporter at hand.
- **DSP code in SRAM (`.ram_text`).** This is the SDK's own rule, and it could cut I-cache misses from the flash.
  But it moves the platform's RAM code, and `.ram_text` may not call into the flash. It is worth trying only once the
  CHIP page shows what a flash read costs on the device.

## Next, once the CHIP page has numbers from an FM-1

- If the divider costs many adds: the variable divisions left in the sample loops (polyBLEP, ADAA, CASCADE) get
  reciprocals per block.
- If a flash table read costs much more than SRAM: SINE (514 bytes) and the other per-sample tables go to SRAM
  (`.data`), which is not a platform change.
- Per-model CPU: DIAG's CPU while each model plays, against the host timings of v0.2.7.
