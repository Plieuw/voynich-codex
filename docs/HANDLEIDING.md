# LIMINAL — handleiding (beta)

LIMINAL maakt van de M-VAVE FM-1 een experimenteel instrument: het klavier is een **Morphic Keyboard** (één aanslag
stuurt toonhoogte, klank, beweging, ritme en ruimte tegelijk) en meerdere FM-1's spelen via **SYNAPTIC** samen als
één instrument. Achtergrond: `LIMINAL_WORKDOCUMENT_v2.0.md` en `docs/LIMINAL_Morphic_Keyboard_Werkdocument.pdf`.

## Installeren

- **https://plieuw.github.io/LIMINAL-FM1/** in Chrome of Edge, FM-1 via een USB-datakabel: Installeren. Dat is de
  laatste release die op een FM-1 getest is.
- **Een beta** (zoals deze): download `liminal.fwsc` of `liminal-ble.fwsc` van de GitHub-release (pre-release) of uit
  een Actions-run, open de pagina met `?beta` erachter en kies het bestand bij "Een LIMINAL-bestand van jezelf".
- `liminal.fwsc`: zonder Bluetooth. `liminal-ble.fwsc`: met BLE MIDI en SYNAPTIC (radio uit bij het aanzetten).
- Een beta eerst op één FM-1, met een FM-1 Transporter bij de hand voor het geval hij niet meer start.
- Update-modus: OCT- en OCT+ samen 5 seconden vasthouden.

## Het scherm

Boven: het speelmodel (KEYS, ORBIT ...), het karakter, de modus en de vijf zones met hun niveau. De bogen tussen de
zones zijn de koppelingen (een hoge boog: sterk; de kleur: versterkend of tegenwerkend). Onder: de **visuele wereld**
met de klinkende stemmen, daaronder noot, octaaf, stemmen, tempo, de tweede core en de CPU-belasting.

## Bediening

| Knop | Wat |
| --- | --- |
| Toetsen | spelen via het speelmodel |
| OCT- / OCT+ | octaaf (-3 .. +3) |
| PRESETS | het karakter: BASIS, MATRIX, ORGANISM, PULSE, DREAM, CHAOS, RESONANCE, en de werelden HERBARIUM, TESLA, MYCELIUM |
| SELECT | de modus: MATRIX, MORPH, ECOSYSTEM |
| KNOB 1 .. 4 | TIMBRE, MOTION, RHYTHM, SPACE |
| ALGORITHM | tempo (40 .. 240 BPM) |
| HOME + ALGORITHM | hoe sterk de koppelingen werken |
| HOME + PRESETS | het speelmodel |
| HOME + SELECT | de visuele wereld |
| SAVE | bewaart alles (octaaf, karakter, modus, niveaus, tempo, koppeling, speelmodel, wereld, node-ID) |
| GLO | 1× NETWORK (BLE MIDI), 2× SYNAPTIC, 3× DIAG (meetwaarden), 4× terug |
| MASTER | volume |

## De vijf dimensies

- **PITCH**: de noot.
- **TIMBRE**: de klankkleur van een FM-stem (twee operators): 0 is een zuivere sinus, hoger is helderder en rijker.
- **MOTION**: vibrato (tot een halve toon); bij CHAOS een onvoorspelbare dwaling.
- **RHYTHM**: de noot pulseert op het gedeelde ritmeraster (1/4 .. 1/32 van de tel bij oplopende waarde).
- **SPACE**: links .. rechts.

Een karakter bepaalt de niveaus, de **koppelingen** (bijv. bij ORGANISM: hogere noten helderder, helderheid geeft
beweging), de verhouding van de operators, de envelope, de modus en welke toetsen welke dimensies sturen (MATRIX: lage
toetsen klank, midden beweging en plaats, hoog ritme).

**Werelden als Species** (blauwdruk §3.3): HERBARIUM (groei: noten vertakken, toonhoogte opent het spectrum, getoond
als ORGANISM), TESLA (gekoppelde elektrische resonantie: een inharmonische operatorverhouding, helder en onrustig,
klank en beweging drijven elkaar aan), MYCELIUM (verdeelde interactie: ECOSYSTEM, het klavier als harmonisch netwerk
via ORBIT, getoond als TERRAIN). Een wereld zet ook speelmodel, visuele wereld en een vaste seed: dezelfde wereld
groeit elke keer op dezelfde manier. Daarna kun je alles weer zelf veranderen.

**Modi.** MATRIX: een noot ligt vast bij de aanslag. MORPH: klinkende noten glijden mee met de knoppen. ECOSYSTEM:
noten beïnvloeden elkaar (een nieuwe noot trekt de klank van de andere naar zich toe en duwt ze opzij) en de niveaus
dwalen langzaam uit zichzelf.

## Speelmodellen (HOME + PRESETS)

- **KEYS**: een gewoon klavier.
- **ORBIT**: de kwintencirkel: naast elkaar liggende toetsen klinken een kwint uit elkaar; elke twee buren klinken
  samen.
- **MYCELIUM**: een noot groeit: na elke aanslag volgen drie takken (tertsen en kwinten), elk zachter en korter.
- **FLUX**: één doorlopende stem: een nieuwe toets laat de klinkende noot ernaartoe glijden, loslaten glijdt terug.
- **TOTEM**: toetsen zijn objecten die blijven: lage toetsen (F3..C#4) een drone, middelste (D4..A#4) een ritmecel,
  hoge (B4..G5) een akkoord. Nog een keer drukken stopt het object. De lampjes van lopende objecten branden.

## Visuele werelden (HOME + SELECT)

- **CONSTELLATION**: elke stem een punt: links-rechts SPACE, hoogte de noot, een ring voor TIMBRE.
- **ORGANISM**: één levend lichaam: elke stem een lob, TIMBRE de diepte, MOTION het ademen, SPACE de leuning.
- **TERRAIN**: de noten als plaatsen: elke stem een heuvel (hoogte: het niveau, breedte: TIMBRE); de ingedrukte
  toetsen onderaan.

## BLE MIDI (liminal-ble.fwsc, GLO 1×)

Aansluiten zoals op HAWK CHUA's BLE MIDI-pagina:

| Knop | Wat |
| --- | --- |
| KNOB 1 BLE MODE | OFF, DEVICE (de FM-1 adverteert; een telefoon, computer of andere FM-1 als HOST verbindt), HOST (de FM-1 zoekt) |
| KNOB 2 SCAN | zoeken starten (HOST) |
| KNOB 3 DEVICE | een gevonden apparaat kiezen |
| KNOB 4 LINK | verbinden of verbreken |

Rood PLAY-lampje: er is een BLE-peer verbonden. Noten van BLE spelen zoals USB en TRS; de toetsen gaan ook via BLE
uit. Valt de verbinding weg, dan worden de noten van de peer losgelaten.

## SYNAPTIC (GLO 2×)

FM-1's met LIMINAL vinden elkaar over de BLE MIDI-verbinding. Het scherm toont deze node (met zijn ID), de andere
nodes en hoe ze bereikt worden (lijn: direct, stippellijn: via een andere node). PRESETS kiest een peer:

| Knop | Wat |
| --- | --- |
| KNOB 1 MODE | PLAY, ECHO, CALL, MUTATION, GRAFT, FUSION, COLLECTIVE, CASCADE |
| KNOB 2 SEND | wat de peer van hier krijgt: NONE, NOTES, LEVELS, ALL |
| KNOB 3 RECEIVE | wat van de peer wordt aangenomen |
| KNOB 4 INFL. | hoe sterk de peer hier invloed heeft |

- **PLAY**: zijn noten klinken hier.
- **ECHO**: zijn noten klinken, en een tel later nog eens een kwint hoger en zachter.
- **CALL**: call & response: zijn frase wordt gehoord en na een pauze hier beantwoord, gespiegeld rond de eerste noot;
  het antwoord gaat ook naar hem.
- **MUTATION**: zijn zone-niveaus trekken aan de jouwe (sterkte: INFLUENCE).
- **GRAFT**: deze FM-1 neemt zijn karakter en niveaus over; zet je GRAFT uit, dan komen de jouwe terug.
- **FUSION**: zijn noten voegen zich in de harmonie die hier klinkt (naar de dichtstbijzijnde toon die hier klinkt).
- **COLLECTIVE**: één tel voor de groep: tempo en ritmeraster volgen de node met het laagste ID (alleen technisch:
  hij bepaalt niets aan de muziek).
- **CASCADE**: zijn noten klinken hier en gaan een kwart hoger door naar de andere peers.

Een DUET: de ene FM-1 op DEVICE, de andere op HOST en LINK naar "LIMINAL FM-1". Meer dan twee: het protocol stuurt
door via tussenliggende nodes, maar de BLE-stack van de FM-1 kan nu één verbinding tegelijk (zie docs/SYNAPTIC.md).

## DIAG (GLO 3×)

De meetwaarden voor de hardware-audit (`docs/engineering/FM1_HARDWARE_PROFILE.md`): de flashchip (JEDEC-ID), welke
opgeslagen toestand gevonden is, hoe lang een audioblok duurt (nu en maximaal, van de 2.901 µs), underruns (LATE),
CPU-piek, stemmen en de laagste CPU-limiet, de tweede core, RAM, gebruikte stack, tekenkosten van het scherm en
SYNAPTIC-verlies. KNOB 1 wist de pieken. Fotografeer het scherm na elke test uit de testmatrix.

## Veiligheid en grenzen

- **CPU-bewaking**: loopt de audio achter of de belasting boven 90 %, dan mogen er minder stemmen klinken (tot 4); na
  10 s onder 50 % komt er weer een bij.
- **Tweede core**: rekent elke tweede stem; valt hij uit, dan neemt de eerste het over (CORE 2 OFF op het scherm).
- **Note-off gaat voor**: een volle wachtrij laat nooit een noot hangen; een weggevallen peer laat zijn noten los.
  Per MIDI-bron (USB, TRS, BLE) wordt bijgehouden welke noten hij vasthoudt: een herhaalde note-on houdt één keer
  vast, een note-off van een andere bron beëindigt hem niet.
- **Opslaan**: SAVE schrijft één record met versie en CRC (LIM3). Een beschadigd record wordt genegeerd (de
  standaardwaarden klinken), instellingen van v0.1/v0.2 worden overgenomen.
- **Nog niet getest op de FM-1** (deze beta): de Morphic-engine (CPU), de speelmodellen, de werelden, SYNAPTIC tussen
  twee FM-1's. BLE zelf is dezelfde code die op HAWK CHUA werkt.
- **Nog niet gebouwd**: Collective Memory, synchronisatie van externe MIDI-klok, meerdere BLE-verbindingen tegelijk.
