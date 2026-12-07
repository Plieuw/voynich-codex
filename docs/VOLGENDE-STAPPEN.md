# LIMINAL — volgende stappen

> **Nieuw uitgangspunt (5 dec. 2026, avond):** `docs/engineering/LIMINAL_FM1_FEASIBILITY_IMPLEMENTATION_BLUEPRINT.md`.
> Wat gebouwd is en hoe ver het getest is: `docs/engineering/FEATURE_MATRIX.md`. De hardware-audit:
> `docs/engineering/FM1_HARDWARE_PROFILE.md` (meten met de DIAG-view, GLO 3×). Onderstaande tekst is de eerdere stand.

## Sprint 1 van de blauwdruk (§15), stand v0.3.0

1. Hardware-audit: DIAG-view en profieldocument met testmatrix (meten op de FM-1: open).
2. Regressietest note-lifecycle: lifecycle-fuzz over alle bronnen; vond en repareerde drie manieren waarop noten
   konden blijven hangen (herhaalde note-on per bron, FLUX zonder glide, opgeruimde late note-offs).
3. World/Species-schema: velden in `character_t` (speelmodel, visuele wereld, seed, versie in de opslag).
4. HERBARIUM, TESLA, MYCELIUM als parameterconfiguraties op de bestaande synth, zonder nieuwe DSP.
5. Meten, daarna pas één DSP-primitive: wacht op de DIAG-metingen.
Daarbij Memory MVP (fase 5): het opgeslagen record met versie en CRC.


Stand 5 december 2026. Dit document legt de LIMINAL-basis (deze repo) naast het werkdocument v2.0
(`LIMINAL_WORKDOCUMENT_v2.0.md`) en het BLE-MIDI-werk in HAWK CHUA (`docs/ble/`, gekopieerd van de branch
`feature/ble-midi-felucca`, commit 70519e9). Feiten uit code en documenten staan als feit; aannames zijn gemarkeerd.

## 1. Wat er nu is

| Onderdeel | Stand |
| --- | --- |
| Platform | Felucca zoals HAWK CHUA het draait; `hal/` en `loader/` ongewijzigd |
| Tweede core | altijd aan, rendert elke tweede stem; terugval naar één core getest op de host |
| Flashchips | één `.fwsc` voor beide (JEDEC 85 60 14 en B3 60 14) |
| Eventlaag | `firmware/src/events.c`: elke noot (toetsen, USB, TRS) als event met toets-DNA (vijf zones); alleen PITCH leeft |
| Klank | 8 sinusstemmen (plaatshouder voor de MUSICAL ENGINE) |
| Installatie | https://plieuw.github.io/LIMINAL-FM1/ — alleen volledige releases; zonder release alleen een eigen bestand (beta) |
| Morphic | vijf dimensies per noot, koppelingen, MATRIX / MORPH / ECOSYSTEM, zeven karakters (`synth.c`) |
| BLE | stack, WL82-driver en HAL van HAWK CHUA byte voor byte (daar werkt BLE MIDI op de FM-1, volgens de gebruiker, 5 dec.); aparte build `liminal-ble.fwsc`, radio uit bij opstarten; aansluiten zoals op HAWK CHUA's BLE MIDI-pagina (NETWORK-view, GLO: KNOB 1 modus, 2 scan, 3 apparaat, 4 link) |

## 2. Fase 0 — hardware-audit: wat al bekend is

Antwoorden op de open vragen uit werkdocument §5.2 en §11, uit de HAWK CHUA-BLE-branch:

| Vraag | Antwoord (bron) | Zeker? |
| --- | --- | --- |
| BLE-chipset en stack | de radio in de AC79 (WL82) zelf; stack: Optimist (via FOMA, GPL-3.0-only OR MPL-2.0), eigen WL82-baseband-driver (`ble_hw_wl82.c`, `hal/fm1_ble*.h`) | code: ja; radio op hardware: **nee** |
| Rollen | Device (peripheral, adverteert BLE MIDI) en Host (central, scant en verbindt) | gebouwd, niet op hardware getest |
| Beide rollen tegelijk | nee: Device en Host sluiten elkaar uit | ontwerpkeuze van de stack |
| Aantal verbindingen | **één link tegelijk** (`ble_hw.h`: "one link only") | code |
| Pairing | Host is gebouwd met `BLE_CENTRAL=3`: geen pairing, geen versleuteling | code |
| Interrupts | BLE-event IRQ 45 en RX IRQ 29, prioriteit 2, onder audio en TIMER5 | code |
| RF-opstart | werkt op HAWK CHUA (gebruiker, 5 dec.); de window-D-kalibratie ontbreekt nog steeds en de trims zijn fallbackwaarden, dus bereik en betrouwbaarheid zijn niet gemeten | hardware: ja (HAWK CHUA) |
| Latency, jitter, throughput | niet gemeten | open |
| Klok | USB/TRS/BLE-klok via één tijdgestempelde queue met eigenaarschap (eerste F8 wint, 0,5 s time-out, geen interne terugval) | host-getest |

**Gevolg voor SYNAPTIC (§4, logical full mesh):** met één link tegelijk en geen gelijktijdige rollen kan een FM-1
geen relay zijn (een relay heeft minstens twee links nodig). Met de huidige stack zijn dus haalbaar:

- **DUET** (2 nodes): FM-1 A als Host, FM-1 B als Device. Dit is de eerste mijlpaal uit het werkdocument (§9 fase 1).
- **3+ nodes** vragen óf meerdere links per FM-1 (stack en baseband uitbreiden: onbekend of de WL82 dat aankan),
  óf time-sharing (links op- en afbouwen: latency in seconden, ongeschikt voor spelen), óf een bridge. Het werkdocument
  staat een bridge alleen als optie toe, niet als vereiste voor DUET. **Dit is de grootste open technische vraag.**

## 3. Voorgestelde volgorde

Elke stap eindigt met een build die eerst op één FM-1 met Transporter wordt geprobeerd (CLAUDE.md).

1. **(gedaan, 5 dec.) BLE-code overnemen, standaard UIT.** Stack, WL82-driver, HAL en `ble_app.c` uit `feature/ble-midi-felucca` naar
   LIMINAL, achter `FELUCCA_BLE` (0 = niet ingebouwd). BLE-noten als bron `SRC_BLE` door `events.c`; noten van een
   weggevallen peer worden losgelaten. Zonder BLE moet de build bit voor bit hetzelfde gedrag houden.
2. **(BLE werkt op HAWK CHUA) Radio-test in LIMINAL (Device).** Aparte, duidelijk gemarkeerde testbuild. Eerst: start de FM-1 nog normaal met
   BLE Uit? Dan Device aanzetten, verbinden met een telefoon (bijv. een BLE-MIDI-app), noten heen en terug,
   loskoppelen, opnieuw verbinden, audio zonder haperingen. Pas daarna verder.
3. **Host-test.** FM-1 als Host naar een BLE-MIDI-keyboard of de telefoon.
4. **DUET.** Twee FM-1's: één Host, één Device. Beide spelen, beide horen elkaar; per peer SEND/RECEIVE.
   Rol kiezen op het scherm, zonder virtuele knoppen (een knop + het canvas).
5. **(gedaan, 5 dec.: docs/SYNAPTIC.md) SYNAPTIC-protocol over de ene link.** Plus DUET-interactie (fase 3):
   ECHO, CALL & RESPONSE, MUTATION, GRAFT, per peer SEND/RECEIVE/INFLUENCE. Node-ID, event-ID, TTL en deduplicatie (werkdocument §6), in eerste instantie
   als SysEx binnen BLE MIDI (geen extra GATT-service nodig); later eventueel een eigen GATT-characteristic.
   Met ID's en TTL vanaf het begin werkt het protocol ongewijzigd zodra er ooit relay mogelijk is.
6. **Onderzoek meerdere links.** Wat de WL82-baseband en Optimist nodig hebben voor 2 links (één als Host, één als
   Device). Pas na meting beslissen of TRIALOGUE/ECOSYSTEM op de FM-1 zelf kan.

Parallel aan BLE, zonder radio en zonder risico:

- **Morphic Keyboard fase 1–2:** wat de FM-1 aan input heeft staat in `firmware/hal/fm1_input.h` en `panel.c`:
  27 toetsen **zonder velocity** (vaste 100), 14 knoppen, 7 encoders (SELECT, ALGORITHM, PRESETS, KNOB 1–4), de
  MASTER-pot. Expressie moet dus uit timing (hoe snel na elkaar), combinaties en de encoders komen, niet uit aanslag.
- **Zones configureerbaar maken** (toets-DNA uit `events.c` met meer dan PITCH) en de eerste koppeling
  (bijv. PITCH + TIMBRE) met een klankmotor die timbre heeft.

## 4. Bronnen

- `LIMINAL_WORKDOCUMENT_v2.0.md` — productspecificatie (Morphic + SYNAPTIC)
- `docs/LIMINAL_Morphic_Keyboard_Werkdocument.pdf` — eerste werkdocument (Morphic Keyboard)
- `docs/ble/BLE-MIDI-FELUCCA.md` — het BLE-MIDI-werk, status en poorten (HAWK CHUA)
- `docs/ble/ble-stack-README.md` — herkomst en licentie van de BLE-stack
- github.com/Plieuw/hawk-chua/tree/feature/ble-midi-felucca — de code (`firmware/src/ble/`, `firmware/src/ble_app.c`,
  `firmware/hal/fm1_ble*.h`, `fm1_rf_cal.h`, `ble_rf_tables.h`)

## Stand 5 december, beta v0.2.0

Gebouwd en op de host getest: Morphic-engine (5 dimensies, koppelingen, 3 modi, 7 karakters), speelmodellen (KEYS,
ORBIT, MYCELIUM, FLUX, TOTEM), visuele werelden (CONSTELLATION, ORGANISM, TERRAIN), CPU-bewaking, BLE MIDI (HAWK
CHUA's code), SYNAPTIC (router, DUET, PLAY/ECHO/CALL/MUTATION/GRAFT/FUSION/COLLECTIVE/CASCADE). Op de FM-1 te testen:
alles behalve de basis v0.1.0. Open: Collective Memory, externe MIDI-klok, meerdere BLE-verbindingen.
