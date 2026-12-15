# Rules for working on this firmware (learnt the hard way)

FM1 Open betas 1 and 2 (November 2026) left two FM-1s unable to start: they restarted before USB came up, so no
installer, the Workbench or a UBOOT rescue script could reach them; only the FM-1 Transporter (an RP2040 on the USB
lines) gets them back. Before anything goes onto an FM-1:

- **Never publish a build that changes the platform layer without it having run on hardware first.** Host tests
  passing says nothing about start-up, RAM or flash behaviour on the device. A beta goes to the user as a file to
  try on one FM-1 that has a Transporter at hand, never straight onto an install page.
- **On M-VAVE's FM1 SDK, keep the runtime heap near what M-VAVE's own app leaves (~250 KB), not Build.ps1's
  48 KB minimum.** The SDK's Bluetooth and USB stacks allocate from it at start-up; the betas left ~52 KB.
- **Follow the SDK's rules literally:** everything the audio interrupt runs, in internal SRAM (FM1_AUDIO_CODE); no
  memory regions M-VAVE's app does not use (the D-cache RAM ways); no code executing from the user flash until
  that has been proven on a device.
- **A safety net has to cover the platform's own start-up, not only our code.** A boot counter in our code did not
  help: the crash was before USB, in the SDK's part.
- **Say plainly what is untested and what a failure costs** (here: a Transporter, a few euros and a week) before
  the user installs, and recommend trying on one unit only.
- Recovery tools (in github.com/Plieuw/hawk-chua): `open/rescue/` (UBOOT script, the SDK's update SysEx
  F0 22 24 35 7D F7 helper page), M-VAVE's FM1 Open built unchanged (release `fm1-open-rescue`);
  github.com/kurogedelic/FM-1-transporter.

# VOYNICH CODEX

- This firmware is VOYNICH CODEX (repo Plieuw/voynich-codex), started from LIMINAL beta v0.2.0 (Dec 2026); the user
  fills in its direction. Package: `voynich-codex.fwsc` / `voynich-codex-ble.fwsc`. Manual (Dutch): `docs/HANDLEIDING.md`.
- Only VOYNICH CODEX's own work is in (the user's choice, 7 Dec): LIMINAL's seven characters and PM voice, its play
  models (keys.c is a plain keyboard), its modes (notes always follow the knobs, gliding), its visual worlds (ui.c
  draws the voices) and SYNAPTIC are gone. BLE MIDI stays. The settings record keeps its layout (unused_* fields).
- The folios are the only sounds: synth.c `OSC_*`, PRESETS, CHAR_BOOT = 0 = HERBARIUM: HERBARIUM (generative spectral: six rays at
  f(1 + kS), S and accent from a 4-step sequence of the last four played notes, eighths on the tempo; `synth_seed()`
  from events.c), ASTRA (entropy to harmony: a jittered clock at D x the note counting a
  divider, D 2..256, a staircase; ENTROPY/DRIFT), ROSETTA (a 24-mode string struck at k/24 and its mirror;
  POSITION/MIRROR/PLUCK), BALNEA (a bloodstream: two true-morph oscs sine->tri->saw, phase-distortion cross-mod,
  hard sync, four all-passes; a lub-dub heart on the tempo; knobs = SIZE THICK MERIDIAN TENSION, ui.c `zone_name()`).
  Tests: `folio_tests()` in `tests/liminal_test.c`. Hardware: untested.
- The oscillator architecture (the user's design, 7 Dec; v0.1.4): 17 more models, each its own algorithm
  (`osc_models.c`: model_setup / model_sample, its own state in voice_t pa pb pc ms[] bloom tw[]; TUBE's delay lines
  in .pool), the shared small functions in `dsp_prim.h` (phase, the ten folds with ADAA on the sine fold, Chebyshev,
  soft clip). CHARACTERS: the four first models, then the families' new ones, VOYNICH COMPLEX last (21). The knobs are
  the model's (no vibrato, gate or pan). ROSETTA CROSS-MOD and CROSS FOLD read xbus, the last block's sum (written on
  core 0 after the voices: two cores stay equal). FOLD module: sys.fold, page MOD_FOLD on EDIT, applied per voice
  after the oscillator. Drawings: `folio_models_ui.c`. Tests: osc_model_tests() (SURVEY=1 prints the levels).
- Hardware: v0.1.4 runs on an FM-1 (the user, 8 Dec), the first confirmed; CPU per model not measured.
- The filter and the ORGANISM (the user's design, 8 Dec; v0.1.5): `filter.c`. Five worlds (sys.filt_world, sys.filt):
  LIVING (Simper SVF), PIPE (two combs, lines in .pool), CASCADE (four one-poles), FORMANT (three SVF band-passes),
  per voice after the FOLD; COLLECTIVE on the sum (core 0, before the FX). ORGANISM (sys.org): filter B (Chamberlin
  band-pass at a harmonic), VCM, A <-> B, the filtered sound back into the oscillator's increment (voice fl[13]) and
  the filters. Pages MOD_FILTER, MOD_ORGAN on SCL; PRESETS picks the world. Tests: filter_tests().
- Every model owns its four knobs (the user, 8 Dec; v0.1.6): no couplings, vibrato, RHYTHM gate or SPACE pan for any;
  character_t kn[4] names them; turning a knob shows its name a moment (ui.c knob_name: models, MOD_KNOB, FX_KNOB,
  FW_KNOB), never a number. HERBARIUM: REACH WIND SEQ DEPTH STEP RATE; ASTRA: + SERIES SUB; ROSETTA: + DECAY.
- PRESETS (the user, 8 Dec; v0.1.8): 128 composed sounds, `patches.c` / `patches.h` (written by tools/gen_patches.py:
  eight books of 16, fixed seed; levelled with `--levels` from tests/patch_levels.c, target ~1800 mean |x|; VCA LEVEL
  above 100 boosts up to 4 x). A sound sets model, knobs, ADSR, VCA, LFO, FOLD, filter, ORGANISM, FX; since v0.3.0
  (the user, 11 Dec) also the reverb layer, the SLOPE and the players (SEQ, ARP, their engines): 49 play by
  themselves. Not tempo, octave. patch_levels measures at VCA 100 (two passes: generate, measure, generate
  --levels). MIDI program change the same. Since v0.3.7 (the user: new presets with every new function, "no cheating": all of it made
  again on the instrument) patch_t also holds matrix[12] and logic[6], and FOLD / FX are stored in their pages' order
  (DRY DRIVE BIAS TYPE; MIX first); book 8 is SERGE CODEX. Exact pr_div127 (synth.c) for the knobs' / 127 in setup. ALGORITHM: the model (FX page: the hybrid; FILTER page: the world;
  SEQ, ARP, SLOPE pages: their engine); HOME + ALGORITHM: the tempo. Tests: patch_tests(), preset_player_tests().
- The players' engines (the user, 11 Dec; v0.2.9): SEQ = CODEX / CUBE DANCE / TONNETZ, ARP = CIRCLE / DUAL (negative
  harmony), keys.c; the player sounds up to four notes (chords) through events.c. Tests: walker_tests().
- The SLOPE (the user, 11 Dec; v0.3.0): a second envelope, Serge-like (GATE TRIGGER CYCLE FOLLOW), RISE FALL DEPTH
  DEST, synth.c slope_advance on core 0, handed to both cores in blk; readers take filter A/B, FX A/B/C/MIX, FOLD
  drive, ORGANISM feedback through slope_knob(_q8). ENV twice opens it. Tests: slope_tests().
- MIDI (the user, 11 Dec; v0.3.1): GLO cycles NETWORK -> MIDI page (TRS IN, USB MIDI, RX, TX; ALGORITHM the tempo;
  saved). An external MIDI clock (USB/TRS/BLE, input on) always has the tempo: keys.c clk_realtime, 24 ticks a beat,
  ext_beat_inc / sys.bpm_ext, the beat's phase set each beat, START restarts; tempo() everywhere a tempo is read.
  CCs as Yamaha XG where the FM-1 has the thing (keys.c midi_cc; 64 SUSTAIN on MIDI in). Tests: clock_cc_tests().
- The HAND meter (the user, 11 Dec; v0.3.2): step 1 of steering by a hand through BLE RSSI: ble_app_meter_select /
  ble_app_meter (ble_app.c, read only: the chosen scanned device's RSSI words while HOST scans), drawn on the NETWORK
  page (ui.c draw_meter). Next, once measured on hardware: a HAND source (auto range, smoothing, dead zone) to two
  destinations like the SLOPE's; connection-event RSSI needs a BLE stack change and a hardware test first.
  Step 2 (the user, 13 Dec; v0.3.7): the HAND controller to two MIDI CCs: ui.c hand_service (main loop; auto range,
  smoothing, dead zone, sent on a change of 2, at most every 15 ms) queues CCs as MIDI source 4; keys.c midi_in_block
  applies them (midi_cc, the XG map) and sends them out (USB / BLE when MIDI out is on). sys.hand_on, hand_cc[2]
  (default 120 = MODEL: ui.c HAND_MAP, per model two of its knobs and their ranges, as CC 16..19; 0..119 a fixed CC),
  hand_inv; saved (HAND_MARK). NETWORK page: PLAY on / off, SELECT CC A, PRESETS CC B, REC
  inversions. Test: ui_shot (SHOT_BLE) "HAND".
  v0.3.8 (the user, 13 Dec: no device, the hand in the air; the page on the screen; HOST hangs the whole FM-1):
  ble_app.c AIR (ba_air_report: every advertiser against its own learnt level; ble_app_air) unless a device is chosen;
  ble_app_hand: HOST never connects while the HAND is on; ui.c HAND_PAGE (two knobs per module page, the folio
  HAND_MAP) written directly as the knobs are; hand_page = the last module page shown. ba_crumb (.noinit): the BLE
  step (BA_ST_*) and fm1_ble_bc.stop kept over the watchdog's restart, shown on NETWORK ("LAST RUN STOPPED ...").
  HOST / scanning has never run on an FM-1; the hang is unexplained until the user reads the step.
- The chipset (the user, 12 Dec; v0.3.3): docs/CHIPSET_DSP.md. The PI32v2 backend takes the hardware divider for
  every division, constants and powers of two included: in sample paths use dsp_prim.h pr_div3/5/6/27/32767/2k (exact,
  from the 64-bit multiply; div_tests()). tools/chipset_probe.py (workflow chipset-probe, log only: artifacts are not
  reachable from here) compares flags and counts divides. GLO a third time: the CHIP page, the FM-1 timing itself.
  -O2 / -mcpu=r3 / FPU / HW FFT / DSP in .ram_text: not without a hardware test (they touch the platform).
  v0.3.5 experiment (branch experiment/dsp-sram, artifact only, never a release until it ran on an FM-1):
  FELUCCA_AUDIO_RAM=1: build.py sets section .c1_text.<fn> on voice_render, model_sample, pf_fold, c1_voices in the
  optimised IR (SRAM after the core-1 loop, inside the PC guard window; + -pi32v2-large-program for the far calls).
  The audio path is ~47 KB, larger than the 32 KB I-cache. Lookup tables (v0.3.5): SINE, NOTE_INC in .data (SRAM);
  svf_tan, slope_tab made once by tables_init (synth_kill).
  polyBLEP (v0.3.6): synth.c blep_step/blep_frac on ASTRA's staircase steps and BALNEA's hard sync (one sample late).
  The self-calibrating guard (v0.3.7, the user: heavy model + FX combinations stuttered): synth_render times core 0's
  voices (cg_voice, ticks a voice) and its work after them (cg_post: collective, FX, reverb, master) with SYNTH_TICKS
  (fm1_ticks; host: 0, estimates set by tests); cg_split gives core 1 more voices so both end together (bit for bit
  the same sum); cg_fit / synth_fit: voices within 70 % of a block (3..8, down at once, up after ~0.5 s); synth_limit()
  = min(synth_max (audio.c's reactive guard), synth_fit); over it the oldest go with a quick release (voice.quick).
  Tests: guard_tests(). pr_ang now a 32-bit product (the same low bits); MODAL's link gains made in setup.
  v0.3.9 (the user, 13 Dec: equal volume per model; clicks in the FX): synth.c MODEL_TRIM (Q8 per character, target
  ~1000 mean |x|, folded into the velocity gain g, now Q12; the VCA product in 64 bits; build/survey style); fx.c
  fx_gl (every tap's delay glided per sample, slots 0..33, reset in fx_layout) and fxfdn_t.size_q16 (the FDN size
  glided; rev_reset clears it); the wet through fx_soft (no hard clamp); the master a soft knee over 24576. Presets
  re-levelled; osc test bounds 600..1700.
- v0.4.0 (the user, 13 Dec: "a red screen without text" with the HAND; "on by default, no menu"): ui.c hand_autostart:
  every power-on the HAND turns on and HOST starts 1.5 s into the main loop, only after a clean boot (ui_boot_clean from
  main.c: no crash, WDT or failed boot), else it waits for PLAY. The crash record (hal fm1_crash, .noinit) is shown after
  the restart on the NETWORK page (draw_last_crash; ui_boot_crashed): a red screen without text = a second fault while
  reporting (likely an overflowed stack: guard1 is write-limited). stacks_paint (main.c, first) / stack_used_u/_s: the
  CHIP page's U.. S.. % (deepest use since power-on). BLE IRQs are prio 2: the audio ISR (3) and TIMER5 (4) nest into
  them on the 7.9 KB interrupt stack. Cause not found yet; untested on hardware.
  v0.4.1 (the user's photos, 13 Dec): the crash came at the radio's start right after power-on with core 2 working;
  after it (one core) HOST + HAND ran but the audio did not fit (45 % with one voice, peak 4.9 ms > the 2.9 ms half):
  one core is not an answer. synth.c synth_c1_hold / C1_USE(): core 1 gets no work; ui.c ble_mode_safe sets it 8 ms
  before every radio start (autostart, PLAY, knob 1) and c1_hold_service lets go 4 s after. Stacks measured fine (S 23 %).
  The crash's numbers also on the CHIP page (ui_crash_card). Untested on hardware.
- v0.4.2 (the user, 13 Dec: clicks with PHYLLOTAXIS FOLD): synth.c Q_RAMP (q_ramp_mask per model): the new models'
  continuous q[0..3] glide from the last block's to this one's a sample at a time (voice qprev / qprev_ok, cleared at
  note start and model_clear); the HAND (always on, the AIR jitters) stepped them. Measured: max |2nd diff| 422 -> 21.
  The HAND calmer (the user: baseline high, slew it, less modulation): ui.c hand_service: a dead floor of 3/8 of the
  learnt range, span >= 10 << 8, smoothing >> 4, hand_tgt_q8 -> hand_out_q8 slewed 1.5 positions a frame, depth 96/127.
  ui_shot's HAND test sets hand_auto = 0 and expects 3/4 ranges.
- v0.4.3 (the user, 14 Dec: "the new UI" from the GitHub pages): PR #8 (feature/folio-input-ink-clean-2026-12-13, base
  v0.4.1) merged on v0.4.2: folio_ui.c page layouts by source folio (FU_LAYOUT, fu_page_layout: herbal, bath, round,
  pharma, recipe, zodiac; ADSR LFO SEQ ARP pages), FX atlas rosettes, reverb worlds, fu_input_ink (knobs and the HAND as
  ink; ui.c folio_hand_pos / folio_hand_live, AIR freshness via hand_t_seen). Left out: its NETWORK/MIDI/CHIP redraw
  (ui_folio_frame; text through lines) and the f82v scan page (FU_YALE_SCAN 0: 96 x 96 enlarged read as blotches).
  Yale tooling (tools/*yale*, tests/yale_manifest_test.py, build/gen/yale_folios.h made by build.py and run_tests.sh).
- v0.4.4 (the user, 14 Dec: v0.4.3 froze within 4 s and rebooted a few times until it ran): the radio's start hung now
  and then, the watchdog restarted, and the HAND started it again. ui.c hand_autostart: 6 s into the main loop (USB,
  settings, audio settled); no start by itself when ba_crumb's last step was BA_ST_RADIO or BA_ST_ROLE
  (hand_last_start_hung; "BLUETOOTH HUNG LAST TIME: PLAY"). The hang's cause (an RF group, XIP; hal/fm1_ble_rf.h) is
  unmeasured: the NETWORK page's LAST RUN STOPPED line has the step and the stop word. Untested on hardware.
- v0.4.5 (the user's photo, 14 Dec: the start ran only with core 2 never started, "CORE 2 WAIT"; "start like this, but
  with both cores"): main.c c2_stop (fm1_cpu1_hold, only if it ran) before every radio start (ui.c ble_mode_safe) and
  c2_start 4 s later (c1_hold_service: top of RAM unlocked, PC limits open, fm1_cpu1_start, the guards back); no answer:
  one core, "CORE 2 STAYS OFF". A late core-1 start has never run on an FM-1 (main.c's boot note says it did not). The
  seal (fu_folio_seal, the layouts' seal_x/y now unused) removed: the user saw an eye on every page. Untested on hardware.
  The opening from PR #8's later commits: folio_ui.c ui_splash_yale_page (f82v at 144 x 144, y 47..191), ui.c
  splash_scene: VOYNICH CODEX one AF_M line at y 21, "plieuwski" (the user: not PLIEUWSK) AF_S at y 200, the vine at 216.
- v0.4.6 (the user, 14 Dec: "the eye is still there, the Bluetooth's output: remove it"): folio_ui.c fu_input_ink
  draws no HAND mark any more (folio_hand_pos / live kept, unused there); the four knob anchors a dot, no ring.
- v0.4.7 (the user, 14 Dec: BLOOM MULTIPLIER buffer clicks; MODAL ARCHITECTURE "hangs", not yet understood): Q_RAMP
  widened to q[0..9] (voice qprev[10]): BLOOM q0 q1 (SPREAD is a phase offset per tier: 461 -> 280, its still level at
  80), CHEBY all ten (0x3FF; q_ramp_mask returns uint32_t), FRACTAL q0. MODAL "hung": its two-pole modes' >> 24 / >> 30
  floored, a zero-input limit cycle held a buzz for ever (held note: 160 a second, constant); now rounded towards zero
  (osc_models.c, model_sample OSC_MODAL): it decays to 0..2. Other integer resonators may share it; none reported.
- v0.4.8 (the user, 14 Dec: harmonic modulators, a bigger SEQ, every model checked for crackle, friendlier values):
  osc_models.c MO_HARM / mo_harm (18 ratios 1/4..8; every second oscillator's ratio snapped; ORBFM whole, DRIFT sways the
  index; ZODIAC SCALE = 1/2 1 2 3 x ZOD_MUS, ZOD_INH gone; TRIPLE 5/3; FRACTAL 2 3/2 3). mo_frac_count: stage counts
  (PHYLLO, BLOOM, CASCADE, WAVEMULT) with a fading last stage; synth.c q_frac_slot re-aims its glide when the count
  moves; Q_RAMP masks for most models; TUBE / TRIPLE lengths in q5..7 (glided); ROSETTA strike point in Q8 and its mode
  amplitudes glided (voice rmamp, osc_t dmamp); SOFT_MODELS: a ~11 kHz one-pole per voice (voice soft). Survey harness
  idea: per model and knob, max |2nd diff| stepping vs still. folio_ui.c LAY_SEQ at full scale. Presets re-levelled;
  MODEL_TRIM re-measured (SURVEY=1); BOTANICAL ECHO's FX_GAIN 470; ROSETTA's position rests on each k/24 for 3/4 of a
  step (the tests' nodes exact); the ROSETTA tests read the target (rm_ok = 0).
- v0.4.9 (the user, 14 Dec: "the presets timeless, with an acoustic touch, within the current scope"):
  tools/gen_patches.py BOOKS per book acoustic models and envelope families (ENV pluck struck bowed blown pad bass, by
  i), knobs around LVL +-22 within 12..112, folds only in SERGE CODEX (gentle), LIVING without its second filter, real
  rooms (wet by family), FX mix 15..40, SLOPE TRIG on filter A, a velocity -> FILTER A lane on most, 33 players at
  slower rates. Names and books kept; re-levelled.
- v0.5.0 (the user, 14 Dec: SEQ / ARP start in a loop, at a logical interval between PLAY and the BPM): keys.c LOOP
  (pl_loop, pl_phys, pl_org_beat; keys_loop_toggle): PLAY outside NETWORK (ui.c) latches the player from the next beat,
  positions counted from that beat; the chord stays (a new one after all keys up replaces it; none: KEY_BASE_NOTE + 7 +
  12 octave); PLAY again stops; MIDI START sets the origin to 0. Tests: loop_tests(). PLAY's red LED: flicker while
  waiting, a flash each beat over the mid glow while running (green, core 2, off meanwhile).
- v0.5.1 (the user, 14 Dec: a dark spot in the background moving per preset, its place reused for small DSP
  deviations): folio_ui.c fu_skin seeded by sys.patch (fu_skin_seed), re-baked when the preset changes (fu_skin_for);
  the darkest stain off the rim -> synth.c synth_spot_dx (new notes' inc x (4096 + dx) / 4096, -5..+5 cents) and
  synth_spot_dt (TIMBRE -3..+3 via blk.spot_dt). Main loop writes, the audio reads.
- v0.5.2 SYNC (the user, 14 Dec: "as much DSP as possible synced to the note gate and the BPM"): synth.c beat_shr /
  beat_m192 / sync_pll (phase from the beat, pulled over ~50 ms); LFO RATE = LFO_M192 (16 steps, 64 beats .. 6 a
  beat), SPREAD whole multiples x1..x4 (lfo_base); SLOPE CYCLE retriggers on a 2^j-beat grid (slope_grid / slope_gj);
  fx.c fx.mod locked to 2^j beats nearest the free rate; synth_note_on restarts the beat (synth_beat = beat_count = 0)
  on the first note out of silence (no external clock, no player); synth_kill resets synth_beat. Tests: sync_tests().
  Left free: TAPE / HARMONIC / MIRROR delay times (ms).
- v0.5.3 (the user, 15 Dec: "continue v0.5.2: the groups, buttons as in 2.0, the DSP blocks in order, no duplicate
  FX or folders/shapers"): ui.c one button per chain step (HOME folio; SCL FILTER ORGANISM FOLD; ENV ADSR VCA; EDIT
  BINAURAL; FX FX REVERB; LFO LFO SLOPE MATRIX; ARP; SEQ), SELECT no longer walks pages (FOLD folios, MATRIX lanes
  only), HOME no longer toggles the MATRIX. synth.c CHAR_ORDER (20 of 32, groups SPECTRA BODIES WAVES FOLDS,
  char_pos / char_group), fx.c FX_ORDER (12 + OFF, by world; MIDI CC 24 through it), dsp_prim.h FOLD_ORDER /
  fold_type_of (8 of 12). The rest's code stays for old saves. The sum: COLLECTIVE, DRIVE (matter_drive, before the
  space), FX, REVERB, BINAURAL (ear_block, Hilbert all-pass pair), UIT (from wip/binaural-0.5.3). folio_ui.c mod_ear.
  tools/gen_patches.py BOOKS only from the lists; presets regenerated and levelled.
- The branch experiment/serge-cross-multiply (the user's, 12 Dec) merged in v0.3.6: six SERGE models after RELIGION
  (osc_models.c, folio_models_ui.c mo_serge_*), five FX after VOYNICH ORGANISM (fx.c; MIX stays knob 1), FOLD
  HALF/FULL RECTIFY (twelve types, no OFF; voice fold_dc), the VOYNICH MATRIX (sys.matrix[12], matrix_logic[6]; blk.mod
  / mod_src in synth_settle; HOME let go on the folio, not after HOME + ALGORITHM; folio_ui.c folio_matrix, its own
  page; default depths 64 = none), SEQ+ARP phrase with 46 logic profiles (keys.c player_logic_*; SEQ knob 4 FORM /
  EVOLVE; ARP MODE 1..15 new modes, 0 off; pl_arp_note keeps DUAL), CC 11 expression (sys.midi_expr; CC 74 stays XG
  FILTER A), ADAA in ORGANIC's drive. Left out: the interlinear layer (FU_INTERLINEAR, off). AHAE (ahae.h) unwired.
- The screen (the user's wish, 7 Dec): each folio a living drawing over the whole screen after the manuscript's pages
  (`firmware/src/folio_ui.c`), no numbers or bars: every knob has a place in the drawing; the numbers only on the GLO
  page. Drawn in two strips (the canvas is 240 x 124 at most), each keeping its own band hashes.
  Since v0.1.7 (the user, 8 Dec) drawn like the manuscript: palette VELLUM (UI_PALETTE 10), fu_line a nib (long
  strokes bowed by where they lie, every stroke twice), fu_vellum flecks and a worn rim, fu_wash for blue water and
  green leaves (FU_BLUE).
  Since v0.3.7 (the user, 13 Dec: "sheepskin") the ground is a skin: fu_skin (two value-noise grids, a darker rim, two
  tide lines) baked once into fu_skin_map (4 bits per 2 x 2 px, .pool), drawn by fu_skin_ground under the flecks;
  VELLUM's ground 236 222 184.
- The modules (the user's design, 7 Dec; the folio pages are their choice): ADSR (synth.c ST_DEC, blk.sus), VCA
  (curve, velocity, level, drive at the master), LFO (four on the folio's knobs, lfo_settle/lfo_advance on core 0),
  ARP and SEQ (keys.c player_block: notes held are taken, generated ones go through events.c as SRC_GEN, which does
  not seed HERBARIUM). Pages: SELECT through FOLIO ADSR VCA SEQ ARP LFO, or ENV/SEQ/ARP/LFO; drawings in folio_ui.c.
  Settings: mods[20] appended to the record. Tests: module_tests(). tools/build.py refuses constants in the chip ROM's
  range (0xFFC00000..): angle steps of 2^22 can become such masks, and hex like 0x02000000u trips the MMIO check.
- The FX atlas (the user's design, 7 Dec, after the Ensoniq DP/4): fx.c, ONE hybrid at a time on ONE shared delay
  memory (fxbuf, 160 KiB in .pool): blocks = lines, pitch shifter, FDN4, taps, grains, combs, SVF, soft drive; nine
  hybrids in seven worlds (TIME PITCH SPACE MATTER MUTATION TEXTURE RHYTHM). Runs on core 0 after the voices; a
  switch fades, clears in steps, fades in; FX_GAIN levels each with the dry. FX page: B_FX / SELECT, PRESETS picks
  the hybrid, KNOB 4 = MIX; drawings fx_* in folio_ui.c. MIDI CC 16..19 folio knobs, 20..23 FX, 24 the hybrid.
  Not yet: ADSR/LFO/SEQ routing to FX params, multi-state FX presets. Tests: fx_tests().

# LIMINAL (the basis)

- The concept: `LIMINAL_WORKDOCUMENT_v2.0.md` (and the first `docs/LIMINAL_Morphic_Keyboard_Werkdocument.pdf`); the plan: `docs/VOLGENDE-STAPPEN.md`; BLE: `docs/ble/`. Follow its order: hardware inventory, zone model,
  shared event layer, coupling, modes, screen, playability. Check what the FM-1 really has before assuming it.
- Every note goes through `firmware/src/events.c`; nothing else calls the synth. (The LIMINAL documents describe
  much that is no longer here: play models, modes, SYNAPTIC.)
- The second core is always on (`sys.cpu2`); its fallback to one core must keep working (`tests/liminal_test.c`).
- Do not touch `firmware/hal/` or `firmware/loader/` without a hardware test; the platform is HAWK CHUA's, which runs.
- The user wants routine checks (test runs, verification) done with a lighter model.
