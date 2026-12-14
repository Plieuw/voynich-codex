# VOYNICH CODEX 2: het concept opnieuw, en het plan

Branch `rewrite/codex-2`, gestart 14 december 2026 vanaf v0.5.2. Het onafgemaakte werk van v0.5.3 (BINAURAL) is
bewaard op de branch `wip/binaural-0.5.3`.

## Het concept in één alinea

VOYNICH CODEX is een akoestisch-klinkend, tijdloos instrument op de M-VAVE FM-1. Het speelt acht stemmen op twee
kernen. Elke klank komt uit een fysiek of spectraal model: een snaar, een buis, een staaf, water, een golf of een
spectrum. Die klank loopt door één heldere keten van vijf stappen. Alles wat langzaam beweegt staat op de tel, en de
eerste noot uit stilte zet die tel. Het scherm is een levende manuscriptpagina: wat je draait, zie je in de
tekening, niet als getal.

## De keten (vaste volgorde)

| Stap | Waar | Wat |
|---|---|---|
| 1 BRON | per stem | model → zachte rand (band-begrensd) |
| 2 VORM | per stem | fold → filter (+ORGANISM) → VCA (ADSR, velocity) → pan |
| 3 MATERIE | som, core 0 | COLLECTIVE → DRIVE |
| 4 RUIMTE | som | FX (tijd, toonhoogte, textuur) → reverb (vier ruimtes) |
| 5 OOR | som | BINAURAL (Hilbert all-pass paar, ±Δf/2 per oor, op de tel) |
| UIT | som | volume, expressie, soft knee |

## Wat er gaande weg scheef groeide (en hoe het nu wordt)

1. **Drie wegen naar dezelfde pagina** (ENV 2×, FX 3×, SCL 2×, SELECT rond, HOME).
   - Nu: één knop per stap van de keten (BRON, VORM, MATERIE, RUIMTE, OOR) plus SPELEN (SEQ/ARP/LOOP).
   - Opnieuw drukken = de tweede pagina van die stap. HOME = terug.
2. **LIMINAL-resten**: zones TIMBRE/MOTION/RHYTHM/SPACE, couplings, `unused_*`-velden, PITCH-dimensie.
   - Nu: elk model heeft gewoon vier eigen knoppen; er is geen dimensielaag meer.
3. **Reparaties achteraf** (Q_RAMP-maskers per model, q_frac_slot, SOFT_MODELS, MODEL_TRIM, BLEP erbij geplakt).
   - Nu: één parameter-glijder voor elk model (per sample), band-begrensd van ontwerp, en volume gelijk van ontwerp.
4. **31 modellen, waarvan veel varianten van elkaar** (vijf folds, vier FM/ringmod, zes SERGE).
   - Nu: 12 modellen in vier families, elk een eigen algoritme.
5. **27 FX-hybrides + een aparte reverb met een eigen FDN** (dubbel werk, dubbel geheugen).
   - Nu: 8 FX die bouwstenen delen (lijn, pitch, korrel, kam), en 4 ruimtes op één FDN.
6. **Modulatie op zes plekken** (LFO ×4, SLOPE, MATRIX 12 banen, 46 LOGIC-profielen, HAND, de vlek).
   - Nu: vier bronnen (LFO, SLOPE, velocity/toonhoogte, tel) op acht banen. Alles op de tel.
7. **UI stuurt DSP** (de donkere vlek die de stemming verschuift).
   - Nu: de DSP stuurt de tekening, nooit andersom.
8. **Spelers**: SEQ met 3 engines, ARP met 2, 46 logic-profielen, LOOP er later bij.
   - Nu: één SEQ en één ARP, LOOP vanaf het begin. Alles start op de volgende tel.
9. **Belastingsbewakers op elkaar** (cg_split, synth_max, synth_fit, quick release).
   - Nu: één budget: een vaste kost per model (eenmalig gemeten), plus het aantal stemmen dat past.
10. **Bluetooth-HAND met autostart, crumbs en core-2 stop/start rond de radio.**
    - Nu: BLE MIDI blijft; de HAND vervalt (hij liet de FM-1 hangen en vroeg om omwegen).
11. **Deelfuncties (`pr_div*`) door het audiopad.**
    - Nu: het audiopad rekent alleen met vermenigvuldigen en schuiven; delen gebeurt één keer per blok.
12. **Instellingenrecord met merktekens per versie.**
    - Nu: één nieuw record met een versienummer. Oude saves laden niet; de standaardwaarden gelden.

## De 12 modellen (vier families, akoestisch en tijdloos)

| Familie | Modellen |
|---|---|
| SNAAR | ROSETTA (modale snaar, aangeslagen/getokkeld), HARP (snaar met lichaam, Karplus) |
| ADEM | TUBE (buis met gat en riet), HYDROPHONE (water, bellen) |
| SLAG | MODAL (staaf, klok, gong), MEMBRANE (vel, trom) |
| GOLF | BALNEA (morph + sync), ORBIT (harmonische 2-op FM), FOLD (Serge-fold), ZODIAC (ringmod op schaal) |
| SPECTRUM | HERBARIUM (stralen op de tel), ASTRA (entropie → harmonie) |

## Wat blijft zoals het is (bewezen op hardware)

- `firmware/hal/`, `firmware/loader/`, `usb.c`, de BLE-stack, `storage*.c`, `ota*.c` en de opstartvolgorde in `main.c`.
- De platformregels uit CLAUDE.md gelden onverkort: de eerste build van CODEX 2 gaat als bestand naar één FM-1 met een
  Transporter bij de hand, nooit direct op de installatiepagina.

## Volgorde van bouwen (elke fase host-getest, daarna een beta voor één FM-1)

1. **Kern**: stem, keten, parameter-glijder, budget, de 12 modellen, filter, ADSR/VCA. Tests: niveau, klikken,
   twee kernen bit-gelijk.
2. **Som**: MATERIE, FX (8), reverb (4), BINAURAL, UIT.
3. **Modulatie en spelen**: LFO, SLOPE, 8 banen, SEQ, ARP, LOOP, MIDI (klok, CC's als XG).
4. **Scherm**: één pagina per stap, de tekeningen uit de folio's.
5. **Presets**: 128 nieuwe klanken, akoestisch en tijdloos, gelijk van niveau. Nieuw instellingenrecord.

## Stand

- **Fase 1, kern (14 dec)**: `firmware/codex2/` (c2.h, c2_models.c, c2_voice.c, c2_tables.h van
  tools/c2_gen_tables.py, c2_unit.c). De 12 modellen, de zachte rand, fold, SVF (LP/BP/HP), ADSR, VCA, spreiding,
  budget en de tel die bij de eerste noot uit stilte start. Tests: `sh tests/c2_tests.sh`. Die testen:
  - elk model klinkt, ongeveer even luid, begrensd, van noot 24 tot 108, en wordt stil na de release;
  - geen klikken bij draaiende knoppen;
  - twee kernen bit-gelijk, en elke run gelijk;
  - geen 64-bits deling.
  - Nog niet aangesloten op de firmware: er is nog niets te installeren.
  - De kosten per model en het budget (44) zijn op de host gemeten. Op de FM-1 moeten ze opnieuw gemeten worden.
- **Fase 2, de som (14 dec)**: `firmware/codex2/c2_sum.c`.
  - **MATERIE**: TONE (kantelfilter) en DRIVE, op het niveau van de stemmen; zo veranderen de FX niet mee met het
    volume.
  - **RUIMTE**: 8 FX (ECHO, TAPE, CHORUS, HARMONIZER, SHIMMER, GRAINS, RESONATOR, REVERSE) in één geheugen van
    128 KiB, en 4 ruimtes (VESSEL, HALL, PLATE, CATHEDRAL) op één FDN van 36 KiB. Alle tijden en snelheden staan
    op de tel.
  - **OOR**: BINAURAL.
  - **UIT**: volume, expressie en de soft knee.
  - **Getest** (host): elke FX verandert de klank, blijft begrensd (ook met alle knoppen open) en wordt stil. Elke
    ruimte galmt langer met DECAY en wordt stil. Wisselen van FX en draaien aan FX-knoppen klikt niet. BINAURAL
    zet 32 Hz tussen de oren. Elke run is gelijk.
  - **Geleerd**: lussen ronden af naar nul, anders bleef een korte ruimte hangen op een DC-rest. Een vertraging
    glijdt hooguit een kwart sample per sample. Fasen op de tel halen de tel in zonder te springen.
- **Fase 3, modulatie, spelers en MIDI (14 dec)**: `c2_mod.c`, `c2_play.c`, `c2_midi.c`.
  - **Modulatie**: twee LFO's op de tel (12 snelheden: 16 tellen tot 16 per tel; zes vormen), de SLOPE (GATE,
    TRIGGER, CYCLE op een telraster, FOLLOW), velocity, toonhoogte, de tel en een willekeurige stap per tel. Die gaan
    naar acht banen, elk naar één van veertien bestemmingen. Bron 0 = geen, dus een lege preset moduleert niets.
  - **Spelers**: ARP (UP, DOWN, UP-DOWN, PLAYED, RANDOM, CHORD over 1..4 octaven, GATE) en SEQ (een Euclidisch ritme
    van 1..16 stappen over de vastgehouden noten, in acht vormen). Beide stappen 1, 2, 3, 4, 6 of 8 keer per tel.
    LOOP (PLAY) begint op de volgende tel. Een speler herstart de tel niet.
  - **MIDI**: running status, CC's volgens XG (1 vibrato, 7, 11, 64 sustain, 71..75, 91, 93, 16..23), pitch bend
    ±2, program change (een haak voor de presets), en de klok (tempo en fase per tel; START; na een halve seconde
    stilte geldt het eigen tempo weer).
  - **Getest** (host): elke bestemming beweegt de klank en blijft begrensd. De LFO zit op de tel. De SLOPE en
    ARP/SEQ/LOOP lopen in de tijd die ze moeten. Getest is ook de MIDI-parser met sustain, bend en klok.
