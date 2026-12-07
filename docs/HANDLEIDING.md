# VOYNICH CODEX — handleiding (beta)

VOYNICH CODEX maakt van de M-VAVE FM-1 een instrument dat je door de bladen van het Voynich-manuscript laat spelen.
Elke sectie van het manuscript is een **folio** met een eigen oscillator: de planten, de sterren, de rozetten en de
baden. Het manuscript is hier een inspiratiebron. Er wordt niets "vertaald" of "ontcijferd".

De basis is LIMINAL beta 0.2 (de Morphic-engine, de speelmodellen en BLE MIDI). Daarop komen de folio's.

## Installeren

- Download `voynich-codex.fwsc` of `voynich-codex-ble.fwsc` van de GitHub-release (pre-release) of uit een
  Actions-run.
- `voynich-codex.fwsc` is zonder Bluetooth. `voynich-codex-ble.fwsc` heeft BLE MIDI en SYNAPTIC (bij het aanzetten
  staat de radio uit).
- Installeren gaat met `python3 tools/fm1_install.py voynich-codex.fwsc`, of via de installatiepagina met "Een VOYNICH
  CODEX-bestand van jezelf".
- **Probeer een beta eerst op één FM-1, met een FM-1 Transporter bij de hand.** Start hij daarna niet meer, dan krijg
  je hem alleen met de Transporter terug.
- Update-modus: houd OCT- en OCT+ samen 5 seconden vast.

## De folio's (PRESETS)

Na het aanzetten speelt **HERBARIUM**, behalve als er iets bewaard is. Met PRESETS blader je naar ASTRA, ROSETTA en
BALNEA. Daarna komen de basisklanken van LIMINAL: BASIS, MATRIX, ORGANISM, PULSE, DREAM, CHAOS en RESONANCE (een
gewone FM-stem met twee operators).

Bij elke folio gelden dezelfde regels: **KNOB 1 TIMBRE** vormt de oscillator, **KNOB 2 MOTION** beweegt hem,
**KNOB 3 RHYTHM** laat hem pulseren op het tempo en **KNOB 4 SPACE** zet hem links of rechts.

### HERBARIUM — de planten (generatief, spectraal)

Een spectrale oscillator met zes **stralen** (deeltonen). Straal k klinkt op de noot × (1 + k × S). De **ray spacing
S** bepaalt hoe ver de stralen uit elkaar liggen:

| Spacing | Klank |
| --- | --- |
| 1 (prime) | de gewone boventonenreeks: vol en warm |
| 1,5 (kwint) | stralen tussen de boventonen in: een inharmonische glans |
| 2 (octaaf) | alleen de oneven stralen: hol, als een klarinet |

**De sequence van 4 noten.** De oscillator onthoudt de laatste vier noten die jij speelt: op het klavier, via USB,
TRS of BLE. Echo's en noten van andere FM-1's tellen niet mee. Daaruit groeit een sequence van vier stappen, één stap
per 1/8 op het tempo (ALGORITHM). Elke stap moduleert de oscillator:

- **interval → spacing**: het interval van die noot boven de laagste van de vier wordt de spacing (prime = 1,
  kwint = 1,5, octaaf = 2, tot twee octaven = 4);
- **aanslag → helderheid**: hoe harder je die noot speelde, hoe verder de stralen reiken.

Na elke ronde van vier stappen **groeit de volgorde** naar de volgende vorm: vooruit (1 2 3 4), vertakt (1 3 2 4),
achteruit (4 3 2 1) en spiraal (1 4 2 3). Daarna begint het weer van voren.

Zo speel je het: speel vier noten, bijvoorbeeld C3, G3, C4 en E4. Houd daarna één noot vast en hoor de stralen op het
tempo verspringen. Speel je nieuwe noten, dan verandert de sequence mee. Heb je nog niets gespeeld, dan klinkt de
gewone boventonenreeks.

- **TIMBRE**: hoe ver de stralen reiken (0: bijna alleen de grondtoon, 127: alle zes). Het volume blijft gelijk.
- **MOTION**: vibrato.
- Stralen boven de helft van de samplefrequentie blijven donker, dus hoge noten vouwen niet terug.

### ASTRA — de sterren en de dierenriem

Twee **planeten** moduleren de toon: een in verhouding 1:1 en een in verhouding 3:2. Elk draait in een eigen baan, en
de tweede baan gaat 1,618 keer zo snel (de gulden snede). Daardoor staan ze soms samen (helder), lopen ze uit elkaar
en komen ze weer samen. Twee keer dezelfde stand komt bijna nooit voor.

- **TIMBRE**: hoe ver de planeten reiken (helderheid).
- **MOTION**: de omloopsnelheid, van 0,15 tot 2 omlopen per seconde.

### ROSETTA — de rozetten (mathematisch)

Een **veelhoek** die rond de cirkel wordt getekend: de toon is de schaduw van de figuur.

- **TIMBRE**: het aantal hoeken, van 12 (bijna een sinus, zacht) naar 3 (een driehoek, scherp). Tussen twee hele
  getallen in mengt hij de twee figuren.
- **MOTION**: de figuur draait (tot ongeveer 0,4 omwenteling per seconde).
- Hogere noten krijgen minder hoeken, dus blijven ze zuiver.

### BALNEA — de mens (anatomie)

Een oscillator die de **bloedbaan van een mens** nadoet, met een **kloppend hart op de BPM**.

**De bron: twee oscillatoren die echt morphen** van sinus via driehoek naar zaagtand. Het is geen crossfade tussen
golfvormen, de vorm zelf verandert:

- van sinus naar driehoek trekt de kromming van de golf langzaam recht;
- van driehoek naar zaagtand schuift de top van de driehoek naar het einde van de periode.

**De bloedsomloop.** De twee oscillatoren vervormen elkaars fase (**kruismodulatie via phase distortion**). De tweede
is **hard gesynct** aan de eerste, als bloed dat door een vat wordt geperst. Daarna gaat het signaal door **vier
all-pass-filters** (de vaten), gemengd met het droge signaal. Dat geeft bewegende holtes in de klank.

**Het hart** klopt op het tempo (ALGORITHM): elke tel een lub-dub. Bij elke slag pompt het in de kruismodulatie, rekt
het de sync op, schuiven de all-pass-filters mee en zwelt het volume een beetje.

**De knoppen worden het lichaam.** Het scherm toont dan SIZE, THICK, MERID en TENSE:

| Knop | Wat |
| --- | --- |
| KNOB 1 SIZE | de mens **vergroten** (lager, trager, wijde vaten) of **verkleinen** (hoger, helderder, kleine vaten) |
| KNOB 2 THICK | **verdunnen** (naar zaagtand: scherp) of **verdikken** (naar sinus: rond). In het midden een driehoek |
| KNOB 3 MERIDIAN | de klank **volgt de meridianen**: in een liggende acht door het lichaam, links-rechts (stereo) en boven-onder (de vaten), één rondgang per 4 tellen. 0 is stil in het hart, 127 is het hele lichaam rond |
| KNOB 4 TENSION | de **spieren aanspannen**: het hart klopt harder, meer kruismodulatie, nauwere vaten |

Bij BALNEA zijn er geen RHYTHM-pulsen, geen vibrato en geen SPACE-knop: die knoppen zijn hier het lichaam. Het hart
geeft het ritme. De modus is MORPH, dus klinkende noten volgen de knoppen.

## Bediening

| Knop | Wat |
| --- | --- |
| Toetsen | spelen (via het speelmodel) |
| OCT- / OCT+ | octaaf (-3 .. +3) |
| PRESETS | de folio of basisklank |
| SELECT | de modus: MATRIX (vast bij de aanslag), MORPH (klinkende noten volgen de knoppen), ECOSYSTEM (noten beïnvloeden elkaar) |
| KNOB 1 .. 4 | TIMBRE, MOTION, RHYTHM, SPACE |
| ALGORITHM | tempo, 40 .. 240 BPM (ook de stappen van HERBARIUM) |
| HOME + ALGORITHM | hoe sterk de koppelingen tussen de dimensies werken |
| HOME + PRESETS | het speelmodel: KEYS, ORBIT, MYCELIUM, FLUX, TOTEM |
| HOME + SELECT | de beeldwereld: CONSTELLATION, ORGANISM, TERRAIN |
| SAVE | bewaart octaaf, folio, modus, niveaus, tempo, koppeling, speelmodel en beeldwereld |
| GLO | 1× NETWORK (BLE MIDI), 2× SYNAPTIC, 3× terug |
| MASTER | volume |

**Het scherm.** Boven zie je CODEX met het speelmodel, de modus, de naam van de folio en de vijf dimensies. De bogen
ertussen zijn de koppelingen. Onder zie je de beeldwereld met de klinkende stemmen, en daaronder noot, octaaf,
stemmen, tempo, de tweede core en de CPU-belasting.

**Speelmodellen.** KEYS: een gewoon klavier. ORBIT: de kwintencirkel. MYCELIUM: na elke aanslag groeien drie takken
(tertsen en kwinten); die tellen niet mee in de sequence van HERBARIUM. FLUX: één glijdende stem. TOTEM: toetsen
worden blijvende objecten (drone, ritmecel, akkoord).

## BLE MIDI (voynich-codex-ble.fwsc, GLO 1×)

| Knop | Wat |
| --- | --- |
| KNOB 1 BLE MODE | OFF, DEVICE (de FM-1 adverteert als "Optimist XXXX"), HOST (de FM-1 zoekt) |
| KNOB 2 SCAN | zoeken starten (HOST) |
| KNOB 3 DEVICE | een gevonden apparaat kiezen |
| KNOB 4 LINK | verbinden of verbreken |

Het rode PLAY-lampje brandt als er een BLE-peer verbonden is. Noten via BLE spelen gewoon mee en voeden ook de
sequence van HERBARIUM. SYNAPTIC (GLO 2×) laat twee FM-1's samenspelen, met dezelfde modi als in LIMINAL beta 0.2.

## Getest en niet getest

- **Op de computer getest**: alle folio's klinken zonder te clippen, de sequence van HERBARIUM pakt de vier gespeelde
  noten en stapt per 1/8 op het tempo. Het hart van BALNEA klopt lub-dub op de tel, de morph is aan de uiteinden een
  echte sinus en driehoek, MERIDIAN beweegt de klank door het stereobeeld en de filters blijven begrensd. Twee cores
  geven bit voor bit hetzelfde als één.
- **Nog niet op de FM-1 getest**: deze hele beta. Let op de CPU-belasting onderin het scherm. De folio's rekenen meer
  dan de gewone FM-stem (HERBARIUM is de zwaarste, met zes stralen per stem). Bij overbelasting laat de CPU-bewaking
  minder stemmen toe (minimaal 4).
- **Ongewijzigd ten opzichte van beta 0.2**: het platform (opstarten, USB, flash, BLE).
