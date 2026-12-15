# VOYNICH CODEX — handleiding (beta)

VOYNICH CODEX maakt van de M-VAVE FM-1 een instrument dat je door de bladen van het Voynich-manuscript laat spelen.
Elke sectie van het manuscript is een **folio** met een eigen oscillator: de planten, de sterren, de rozetten en de
baden. Het manuscript is hier een inspiratiebron. Er wordt niets "vertaald" of "ontcijferd".

De basis is LIMINAL beta 0.2 (het platform, de klankmotor en BLE MIDI). Daarop komen de folio's; de rest van LIMINAL
(zijn klanken, speelmodellen, modi, beeldwerelden en SYNAPTIC) is eruit.

## Installeren

- Download `voynich-codex.fwsc` of `voynich-codex-ble.fwsc` van de GitHub-release (pre-release) of uit een
  Actions-run.
- `voynich-codex.fwsc` is zonder Bluetooth. `voynich-codex-ble.fwsc` heeft BLE MIDI (bij het aanzetten staat de
  radio uit).
- Installeren gaat met `python3 tools/fm1_install.py voynich-codex.fwsc`, of via de installatiepagina met "Een VOYNICH
  CODEX-bestand van jezelf".
- **Probeer een beta eerst op één FM-1, met een FM-1 Transporter bij de hand.** Start hij daarna niet meer, dan krijg
  je hem alleen met de Transporter terug.
- Update-modus: houd OCT- en OCT+ samen 5 seconden vast.

## De folio's (ALGORITHM)

Er zijn vier families, de vier folio's: HERBARIUM, ASTRA, ROSETTA en BALNEA. Elke familie begint met zijn eerste
model (hieronder beschreven) en heeft sinds v0.1.4 nieuwe modellen erbij, plus de VOYNICH COMPLEX (zie "De
oscillator-architectuur"). Na het aanzetten speelt **HERBARIUM**, behalve als er iets bewaard is. Met **ALGORITHM**
blader je door alle 21 modellen (sinds v0.1.8; daarvoor was dat PRESETS): eerst de vier eerste modellen, dan de nieuwe
per familie, als laatste VOYNICH COMPLEX. **PRESETS** kiest een van de 128 samengestelde klanken (zie "PRESETS").

**Elk model heeft vier eigen knoppen** (sinds v0.1.6): er is geen algemeen vibrato, geen RHYTHM-puls, geen
SPACE-pan en geen koppeling meer, de vier knoppen zijn helemaal van het model. De stemmen staan vanzelf een beetje
verspreid in het stereobeeld. **Draai je een knop, dan staat zijn naam even onderin** (zonder getal: de tekening laat
de stand zien). Dat geldt op elke pagina: folio, modules, FX, FILTER en ORGANISM.

### HERBARIUM — de planten (generatief, spectraal)

Een spectrale oscillator met zes **stralen** (deeltonen). Straal k klinkt op de noot × (1 + k × S). De **ray spacing
S** bepaalt hoe ver de stralen uit elkaar liggen:

| Spacing | Klank |
| --- | --- |
| 1 (prime) | de gewone boventonenreeks: vol en warm |
| 1,5 (kwint) | stralen tussen de boventonen in: een inharmonische glans |
| 2 (octaaf) | alleen de oneven stralen: hol, als een klarinet |

**De sequence van 4 noten.** De oscillator onthoudt de laatste vier noten die jij speelt: op het klavier, via USB,
TRS of BLE. Daaruit groeit een sequence van vier stappen, één stap
per 1/8 op het tempo (HOME + ALGORITHM). Elke stap moduleert de oscillator:

- **interval → spacing**: het interval van die noot boven de laagste van de vier wordt de spacing (prime = 1,
  kwint = 1,5, octaaf = 2, tot twee octaven = 4);
- **aanslag → helderheid**: hoe harder je die noot speelde, hoe verder de stralen reiken.

Na elke ronde van vier stappen **groeit de volgorde** naar de volgende vorm: vooruit (1 2 3 4), vertakt (1 3 2 4),
achteruit (4 3 2 1) en spiraal (1 4 2 3). Daarna begint het weer van voren.

Zo speel je het: speel vier noten, bijvoorbeeld C3, G3, C4 en E4. Houd daarna één noot vast en hoor de stralen op het
tempo verspringen. Speel je nieuwe noten, dan verandert de sequence mee. Heb je nog niets gespeeld, dan klinkt de
gewone boventonenreeks.

| Knop | Wat |
| --- | --- |
| KNOB 1 REACH | hoe ver de stralen reiken (0: bijna alleen de grondtoon, 127: alle zes). Het volume blijft gelijk |
| KNOB 2 WIND | de stralen glinsteren: elke straal schommelt een beetje in stemming, elk in zijn eigen tempo (0: stil) |
| KNOB 3 SEQ DEPTH | hoe sterk de sequence de spacing beweegt: 0 altijd de boventonenreeks, 64 zoals gespeeld, 127 dubbel zo ver |
| KNOB 4 STEP RATE | het tempo van de stappen: kwarten, achtsten (midden) of zestienden |

- Stralen boven de helft van de samplefrequentie blijven donker, dus hoge noten vouwen niet terug.

### ASTRA — de sterren (van entropie naar harmonie)

ASTRA begint bij **ruis** en wordt, door **klokdeling in serie**, steeds **harmonischer**.

- **De bron** is een klok die D keer zo snel loopt als de noot. Elke tik van die klok **wiebelt door ruis** (jitter).
- **De delers**: elke tik telt een deler op en de stand van de deler wordt een trap, één trede per tik. D loopt van
  2 tot 256, als 1 tot 8 delers achter elkaar.
- **Het effect**: hoe meer delers in serie, hoe meer de willekeur uitmiddelt. De toonhoogte is gemiddeld altijd de
  noot.

| Knop | Wat |
| --- | --- |
| KNOB 1 ENTROPY | 127: bovenaan, ruis. Maar 2 delingen, een wild wiebelende klok, elke trede een willekeurige hoogte (sample & hold). Draai je naar 0, dan komen er delers bij, wiebelt de klok minder en worden minder treden willekeurig. Bij 0: een zuivere zaagtand op de noot |
| KNOB 2 DRIFT | de entropie dwaalt langzaam uit zichzelf, als een twinkelende ster (0: stil) |
| KNOB 3 SERIES | hoeveel delers er hoogstens in serie mogen (127: tot 256, de hele weg naar harmonie; lager: het blijft grover en trapsgewijzer) |
| KNOB 4 SUB | een blokgolf een octaaf lager, uit de laatste deler (0: uit) |

Hoge noten krijgen minder delers, omdat de klok niet sneller mag dan de helft van de
samplefrequentie. Daardoor blijft daar iets meer ruis over.

### ROSETTA — de rozetten (een wiskundige snaar)

Een **wiskundig snaarmodel**: de klank is de som van de eerste **24 harmonischen** van een snaar. Elke harmonische
sterft vanzelf uit, de hogere eerder dan de lage. Zo hoor je hoe harmonischen zich tot elkaar verhouden.

**De snaar is in 24 delen verdeeld.** Je slaat hem aan op punt k/24. Elke harmonische die op dat punt een knoop
heeft, zwijgt:

| POSITION | Wat er zwijgt |
| --- | --- |
| 12/24 (het midden) | alle even harmonischen (2, 4, 6 ...): hol, als een klarinet |
| 8/24 (een derde) | elke derde harmonische (3, 6, 9 ...) |
| 6/24 (een kwart) | elke vierde (4, 8, 12 ...) |
| 1/24 (vlak bij de kam) | bijna niets: helder en rijk |

**De spiegeling**: de snaar wordt ook aangeslagen op het gespiegelde punt (1 − k/24):

- **dezelfde kant op** (MIRROR 127): de even harmonischen heffen elkaar op, alleen de oneven klinken;
- **tegengesteld** (MIRROR 0): de oneven heffen elkaar op, alleen de even klinken. Je hoort de grondtoon dan niet,
  de toon springt een octaaf omhoog;
- **64**: geen spiegeling.

| Knop | Wat |
| --- | --- |
| KNOB 1 POSITION | het aanslagpunt in 24 stappen (op het scherm: de lichtende streep op het medaillon) |
| KNOB 2 MIRROR | de spiegeling: 0 even, 64 uit, 127 oneven |
| KNOB 3 PLUCK | slaat de snaar opnieuw aan op het tempo (1/4 tot 1/32); 0: één aanslag per noot |
| KNOB 4 DECAY | hoe lang de snaar naklinkt (64: zoals voorheen; 0 kort, 127 lang) |

Positie en spiegeling werken ook op de snaar die al klinkt, dus je kunt harmonischen tijdens het spelen laten
verdwijnen en terugkomen. Harmonischen boven de helft van de samplefrequentie blijven stil.

### BALNEA — de mens (anatomie)

Een oscillator die de **bloedbaan van een mens** nadoet, met een **kloppend hart op de BPM**.

**De bron: twee oscillatoren die echt morphen** van sinus via driehoek naar zaagtand. Het is geen crossfade tussen
golfvormen, de vorm zelf verandert:

- van sinus naar driehoek trekt de kromming van de golf langzaam recht;
- van driehoek naar zaagtand schuift de top van de driehoek naar het einde van de periode.

**De bloedsomloop.** De twee oscillatoren vervormen elkaars fase (**kruismodulatie via phase distortion**). De tweede
is **hard gesynct** aan de eerste, als bloed dat door een vat wordt geperst. Daarna gaat het signaal door **vier
all-pass-filters** (de vaten), gemengd met het droge signaal. Dat geeft bewegende holtes in de klank.

**Het hart** klopt op het tempo (HOME + ALGORITHM): elke tel een lub-dub. Bij elke slag pompt het in de kruismodulatie, rekt
het de sync op, schuiven de all-pass-filters mee en zwelt het volume een beetje.

**De knoppen worden het lichaam:**

| Knop | Wat |
| --- | --- |
| KNOB 1 SIZE | de mens **vergroten** (lager, trager, wijde vaten) of **verkleinen** (hoger, helderder, kleine vaten) |
| KNOB 2 THICK | **verdunnen** (naar zaagtand: scherp) of **verdikken** (naar sinus: rond). In het midden een driehoek |
| KNOB 3 MERIDIAN | de klank **volgt de meridianen**: in een liggende acht door het lichaam, links-rechts (stereo) en boven-onder (de vaten), één rondgang per 4 tellen. 0 is stil in het hart, 127 is het hele lichaam rond |
| KNOB 4 TENSION | de **spieren aanspannen**: het hart klopt harder, meer kruismodulatie, nauwere vaten |

Het hart geeft het ritme.

## De oscillator-architectuur (v0.1.4): 17 nieuwe modellen

Elk model heeft een eigen DSP-algoritme en een eigen signaalvolgorde; alleen kleine wiskundige functies (fase,
folds, Chebyshev, saturatie) worden gedeeld (`firmware/src/dsp_prim.h`, de modellen in `osc_models.c`). Bij deze
modellen zijn de vier knoppen helemaal van het model: geen vibrato, geen RHYTHM-poort en geen SPACE-pan. De stemmen
staan vanzelf een beetje verspreid in het stereobeeld. Elk model heeft een eigen tekening naar zijn folio.

| Model | Folio | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- | --- |
| **HERBARIUM-familie** | | | | | |
| PHYLLOTAXIS FOLD: 1–6 parallelle foldtrappen, elk een blad | f17v | STAGES | SYMMETRY | LEAF SPACING | CROSS-MOD (de ene trap stuurt de diepte van de volgende) |
| ROOT DISTORTION: phase distortion + asymmetrische fold, bewogen door een wortel een octaaf lager | f49r | CURVATURE | POS/NEG FOLD | ROOT MOD | ASYM SATURATION |
| BLOOM MULTIPLIER: golfvermenigvuldiging in trappen, bij elke noot opengebloeid | f9v | STAGES | BLOOM DEPTH | SPREAD | BLOOM TIME |
| CHEBYSHEV BLOOM: Chebyshev-polynomen T1–T8 gewogen, dan gefold, de drive bloeit open | f53r | HARMONICS | ODD/EVEN | FOLD | BLOOM |
| ROOT CHAOS: twee oscillatoren die elkaars frequentie sturen via niet-lineaire feedback | f49v | COUPLING | RATIO | FEEDBACK | TAME |
| **ASTRA-familie** | | | | | |
| ASTRA DUAL PHASE: twee fasebanen, door hun verschil vervormd; sync; cross-PM | f68r | RATIO | PHASE DISTORTION | SYNC | CROSS-PM |
| ORBITAL FM: draaggolf en modulator in een driftende ratio, wel of niet vergrendeld op hele getallen | f69r | RATIO | INDEX (lineair, dan exponentieel) | DRIFT | FEEDBACK |
| ZODIAC RINGMOD: ringmodulatie die op het tempo door de ratio's van een schaal stapt; zijbanden | f71r | SCALE (muzikaal → inharmonisch) | RING → AM | STEP RATE | SIDEBAND (onder → boven) |
| VECTOR PHASE TERRAIN: twee oscillatoren bewegen een punt over een 2D-faseoppervlak | f68v3 | RATIO | TERRAIN | ORBIT | MOTION |
| **ROSETTA-familie** | | | | | |
| ROSETTA HARMONIC FOLD: 16 partialen in drie groepen gefold, opgeteld en opnieuw gefold | f85v–86r, midden | FOLD | PHASE OFFSET | SYMMETRY (oneven/even) | REFOLD |
| ROSETTA CROSS-MOD: elke stem fasegemoduleerd door de andere (het geluid van het vorige blok) | f85v–86r, de acht | CROSS-PM | FEEDBACK | SPREAD (stereo) | TONE |
| MODAL ARCHITECTURE: acht gekoppelde modi, harmonisch → staaf → klok, aangeslagen | f85v–86r, torens | STRUCTURE | COUPLING | DECAY | EXCITATION |
| FRACTAL PHASE: phase distortion op zichzelf, niveau na niveau, langzaam veranderend | f86v | DEPTH | AMOUNT | EVOLVE | SCALE (2, gulden, 3) |
| **BALNEA-familie** | | | | | |
| HYDROPHONE: druk (adem en toon) in twee gekoppelde resonanties die als water bewegen | f76v | PRESSURE | RESONANCE | FLUID | COUPLING |
| TUBE NETWORK: drie golfgeleiders van verschillende lengte, kruisgekoppeld | f82v | TUBE LENGTHS | COUPLING | REFLECTION | EXCITATION |
| MERIDIAN PULSE: twee fasecycli op een liggende acht; waar ze kruisen slaat een puls resonatoren aan | f68v3 | ORBIT RATE (op het tempo) | PULSE | RESONANCE | PHASE |
| **VOYNICH COMPLEX** (Buchla 259 / Serge): twee gelijke oscillatoren, A → B FM, B → A PM, elk stuurt de fold van de ander | — | RATIO (B, −2 .. +3 oct.) | MOD | FOLD | MATRIX: A, A+B, A−B, ring, crossfold, phase warp, spectral blend |

**Anti-aliasing en CPU**: de sine fold van de FOLD-module heeft ADAA (minder aliasing bij veel drive). Partialen en
modi boven de halve samplefrequentie zwijgen; FM-ratio's worden begrensd. Er is geen oversampling: dat kost te veel
voor 8 stemmen. Op de computer zijn de nieuwe modellen even zwaar als of lichter dan ROSETTA (het zwaarste
bestaande model); de CPU-bewaking laat zo nodig minder stemmen toe.

## FOLD-module (EDIT)

Een fold na de oscillator, voor elk model. **EDIT** opent de pagina (nog eens: terug), of SELECT.

| Knop | Wat |
| --- | --- |
| KNOB 1 TYPE | uit, SINE FOLD (met ADAA), LOCKHART FOLD, BUCHLA FOLD (parallelle trappen), SERGE MULTIPLY, WAVE WRAP, PHASE FOLD, ASYMMETRIC FOLD, SPECTRAL FOLD, CROSS FOLD, FEEDBACK FOLD; de naam staat even onderin |
| KNOB 2 DRIVE | hoe vaak de golf terugvouwt (1 .. ~15×) |
| KNOB 3 BIAS | verschuift de fold (asymmetrie); bij FEEDBACK FOLD: de terugkoppeling |
| KNOB 4 MIX | droog → gefold |

CROSS FOLD is het experiment uit de architectuur: de som van de stemmen (het vorige blok) verandert de foldstructuur
van elke stem. De tekening is een rank: de foldcurve van in naar uit, onderin de golf die erin gaat, bovenin wat eruit
komt. EDIT brandt als de pagina open is of als er een fold aan staat.

## FILTER (SCL) en ORGANISM (SCL 2×)

**SCL** opent de FILTER-pagina, nog eens SCL de ORGANISM-pagina, nog eens: terug naar de folio. Op de FILTER-pagina
kies je met **ALGORITHM** de wereld (de naam staat even onderin). Het filter zit per stem na de oscillator en de FOLD,
voor de VCA; COLLECTIVE werkt op de som van alle stemmen.

| Wereld | Folio | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- | --- |
| LIVING FILTER: state-variable filter (low-, band-, high-pass) | f75r | CUTOFF (de stroming) | RESONANCE (de waterdruk; bovenaan gaat het bassin zingen) | MODE (LP → BP → HP) | ENV (de ADSR opent hem, tot 4 octaven) |
| PIPE RESONATOR: twee buizen (combfilters), een kwint uit elkaar, volgen de noot | f79r | TUNE (−2 .. +2 octaven) | FEEDBACK (64: geen; lager: hol, negatief; hoger: ringend) | COUPLING (buis in buis) | DAMP (hoe donker de reflecties) |
| CASCADING FILTER: vier reservoirs in serie | f76v | CUTOFF | SPREAD (de trappen uit elkaar, tot een octaaf per trap) | ENV | ORDER (1 .. 4 trappen, glijdend) |
| ORGANIC FORMANT: drie band-passes op de formanten van een klinker | f75v | VOWEL (A E I O U) | SIZE (de formanten verschoven, 0,6 .. 1,6×) | MOTION (de klinker dwaalt, per stem anders) | Q |
| COLLECTIVE RESONANCE: één gedeeld veld; elke stem een resonator op een harmonische van zijn noot, in een ring gekoppeld | f84r | HARMONIC (1 2 3 4 5 6 8) | RESONANCE | COUPLING | MIX |

**ORGANISM** maakt oscillator en filter één lichaam. Naast het filter van de wereld (filter A) is er per stem een
filter B, een band-pass op een harmonische van de noot. Het werkt in elke wereld, ook bij FILTER OFF.

| Knop | Wat |
| --- | --- |
| KNOB 1 FEEDBACK | een deel van het gefilterde geluid gaat terug naar de bron: in de frequentie van de oscillator (FM) en in de ingang van de filters. Bij HERBARIUM en ASTRA alleen in de filters (hun fasen zijn van henzelf) |
| KNOB 2 VCM | de oscillator stuurt de frequentie van B op audiosnelheid en vermenigvuldigt de ingang van B |
| KNOB 3 CROSS | A ⇄ B: B gaat in de ingang van A, A beweegt de frequentie van B |
| KNOB 4 HARMONIC | B op harmonische 1 .. 8 van de noot |

Staan FEEDBACK, VCM en CROSS op 0, dan is ORGANISM uit. Elke lus is begrensd. SCL brandt als een van beide pagina's
open is, of als er een filter of ORGANISM aan staat.

## PRESETS: 128 samengestelde klanken (v0.1.8)

**PRESETS** bladert door 128 klanken; de naam staat even onderin. Een klank zet het model en zijn vier knoppen,
de ADSR, de VCA, de LFO, de FOLD, de filterwereld en zijn knoppen, ORGANISM en de FX-hybride met zijn knoppen. Het
octaaf, het tempo, ARP en SEQ blijven zoals ze zijn. Daarna kun je alles verder draaien; SAVE bewaart het.
**MIDI program change** 0–127 kiest dezelfde klanken. De klanken zijn op elkaar afgesteld in volume (gemeten met een
akkoord). De RADIX-bassen klinken het best een of twee octaven lager (OCT-).

**HORTUS** (de planten): 1 ROOTED LIGHT, 2 GREEN SPIRAL, 3 SEED VAULT, 4 PALE BLOSSOM, 5 MANDRAKE, 6 FERN CHORUS, 7 THORN GARDEN, 8 LEAF ORACLE, 9 BULB MEMORY, 10 SAP RISING, 11 NIGHTSHADE, 12 VINE SCRIPT, 13 MOSS BELL, 14 HERB ALCHEMY, 15 WILD SORREL, 16 ROOT CANON.

**ASTRA** (de sterren): 17 POLAR DUST, 18 STAR LADDER, 19 ORBIT HYMN, 20 ZODIAC WHEEL, 21 COMET TAIL, 22 DARK MERIDIAN, 23 SATURN RING, 24 NEBULA, 25 PLEIADES, 26 LUNAR TIDE, 27 CELESTIAL ROSE, 28 SIRIUS, 29 EQUINOX, 30 STAR NURSERY, 31 GRAVITY WELL, 32 ASTROLABE.

**ROSA** (de rozetten): 33 NINE ROSETTES, 34 GOLDEN RATIO, 35 MEDALLION, 36 CAUSEWAY, 37 TOWER BELLS, 38 HARMONIC SUN, 39 MIRROR STRING, 40 FRACTAL ROSE, 41 CIRCLE SCRIPT, 42 GEOMETER, 43 SACRED GRID, 44 TWIN CASTLES, 45 ROSE WINDOW, 46 CANON OF 24, 47 SPIRAL DIAL, 48 LATTICE.

**BALNEUM** (de baden): 49 WARM BATHS, 50 GREEN WATERS, 51 PULSE OF LIFE, 52 BLOOD RIVER, 53 NYMPH POOL, 54 TUBE CHOIR, 55 BREATH VESSEL, 56 HEARTSTREAM, 57 SPRING SOURCE, 58 DEEP CISTERN, 59 FLOWING VEINS, 60 SALT BATH, 61 THE MERIDIAN, 62 AQUEDUCT, 63 WOMB OF WATER, 64 SILVER SPRING.

**NEBULA** (vlakken): 65 VELLUM HAZE, 66 INK CLOUD, 67 SLOW CODEX, 68 CIPHER DREAM, 69 QUIET FOLIO, 70 WINTER HERBAL, 71 GOLD LEAF, 72 AMBER MIST, 73 SHADOW TEXT, 74 LOST ALPHABET, 75 MONK HALO, 76 CANDLE SPACE, 77 FOG GARDEN, 78 CRYPT CHOIR, 79 PALIMPSEST, 80 EVENSONG.

**RADIX** (bassen): 81 IRON GALL, 82 ROOT BASS, 83 EARTH TONGUE, 84 BASALT, 85 TAR PIT, 86 DEEP ROOT, 87 STONE HEART, 88 MUD SPRING, 89 CELLAR, 90 OAK GALL, 91 LEAD SEAL, 92 BOG BODY, 93 UNDERTOW, 94 GRAVE MOSS, 95 KILN, 96 OBSIDIAN.

**PLECTRUM** (getokkeld en toetsen): 97 QUILL, 98 SCRIBE, 99 GLASS SEEDS, 100 DEW DROPS, 101 BONE HARP, 102 RAIN ON SLATE, 103 LUTE OF ROOTS, 104 STAR CHIMES, 105 TIN WHISTLE, 106 HAMMERED GOLD, 107 CLOCKWORK, 108 PEBBLE GAME, 109 MUSIC BOX, 110 SILVER NEEDLE, 111 HARPSICHORD, 112 WATER KEYS.

**ALCHEMIA** (ORGANISM, folds, mutaties): 113 THE CIPHER, 114 UNREAD, 115 EVA SCRIPT, 116 CHIMERA, 117 HOMUNCULUS, 118 ALEMBIC, 119 PHILOSOPHER, 120 ELIXIR, 121 SPIRITUS, 122 OUROBOROS, 123 GOLEM, 124 SIGIL, 125 GRIMOIRE, 126 RED LION, 127 QUINTESSENCE, 128 VOYNICH.

## Bediening

| Knop | Wat |
| --- | --- |
| Toetsen | spelen: een gewoon klavier (27 toetsen) |
| OCT- / OCT+ | octaaf (-3 .. +3) |
| PRESETS | een van de 128 samengestelde klanken (de naam staat even onderin); ook via MIDI program change 0–127 |
| SELECT | bladert door de pagina's: FOLIO, ADSR, VCA, SEQ, ARP, LFO, FX, FOLD, FILTER, ORGANISM |
| ENV / SEQ / ARP / LFO / FX / EDIT | opent die pagina direct (EDIT: FOLD); nog eens drukken: terug naar de folio |
| SCL | FILTER, nog eens ORGANISM, nog eens terug naar de folio |
| KNOB 1 .. 4 | de vier knoppen van de pagina die openstaat (je ziet ze alleen in de tekening) |
| ALGORITHM | het model (21); op de FX-pagina de FX-hybride, op de FILTER-pagina de filterwereld |
| HOME + ALGORITHM | tempo, 40 .. 240 BPM (de stappen van HERBARIUM, het hart van BALNEA, PLUCK van ROSETTA, ARP, SEQ, FX) |
| SAVE | bewaart octaaf, model, alle knoppen (ook van de modules, de FX, de FOLD, het filter en ORGANISM), de FX-hybride, de filterwereld en het tempo |
| GLO | 1× BLE MIDI (NETWORK), 2× terug |
| MASTER | volume |

Klinkende noten volgen de knoppen: draai je, dan glijden ze in een paar milliseconden naar de nieuwe stand.

## De modules: ADSR, VCA, SEQ, ARP, LFO

Naast de folio (de klankbron) zijn er vijf modules die op elke folio werken. Elke module heeft een eigen pagina: een
levende tekening naar de bladen die bij die functie passen. De folionummers verwijzen naar het manuscript; dat ze
hier synthesizerbediening voorstellen is een ontwerpkeuze, niet de betekenis van de tekeningen.

### ADSR: groei, bloei, verval, rust (de badfiguren, f75r–f84v)

| Knop | Wat |
| --- | --- |
| KNOB 1 A | aanzet: ~2 ms .. ~1,8 s (een folio zet zijn eigen A en R als je hem kiest) |
| KNOB 2 D | verval naar het sustainniveau: ~3 ms .. ~1,5 s |
| KNOB 3 S | het niveau zolang je vasthoudt (0 .. vol; draaien werkt ook terwijl je vasthoudt) |
| KNOB 4 R | uitklinken na loslaten: ~12 ms .. ~3 s |

De tekening is de envelope zelf, als poelen en buizen. Water stroomt in (A: hoe korter, hoe steiler en breder de
straal), loopt door een buis omlaag (D: de lengte), staat in een poel (S: de waterhoogte) en loopt weg (R: de lengte
van de afvoer). De stemmen zijn figuren die staan waar hun envelope nu is.

### VCA: openen, sluiten, doorstroming, intensiteit (de apothekerspotten, f88r–f102v)

| Knop | Wat |
| --- | --- |
| KNOB 1 LEVEL | het volume (de opening van de pot); 100 is normaal, daarboven tot 4× (sinds v0.1.8) |
| KNOB 2 CURVE | hoe de envelope het volume opent: 0 log (vol vanaf het begin), 64 lineair, 127 exp (traag, dan snel); de vorm van de pot |
| KNOB 3 VELO | hoeveel de aanslag uitmaakt (0: elke noot even hard) |
| KNOB 4 DRIVE | verzadiging: de klank loopt over, warm en vol in plaats van hard te clippen |

De pot vult zich met wat er klinkt. De kleine potjes onderaan zijn de stemmen, en bij DRIVE loopt de pot over.

### SEQ: cycli, herhaling, patronen (de receptenbladen met sterren, f103r–f116r)

| Knop | Wat |
| --- | --- |
| KNOB 1 STEPS | 0: uit; daarna 1 tot 16 stappen (sterren) |
| KNOB 2 RATE | 1/4 tot 1/32 op het tempo |
| KNOB 3 ACCENT | hoeveel sterren een rood teken krijgen: luid; een deel daarvan dubbel (ratchet) |
| KNOB 4 VARIATION | per ronde verandert er af en toe een stap: de tekens worden herschreven |

Houd een toets vast: het patroon speelt vanaf die noot (elke ster is een interval erboven of een rust). Laat je los,
dan wacht de sequencer. De tekening: regels schrift met een ster in de kantlijn per stap. De klinkende ster licht op,
de rode tekens zijn accenten, en de lengte van het schrift is het interval.

### ARP: vertakkingen, spiralen, opeenvolging (de zodiac-bladen, f70v–f73v)

| Knop | Wat |
| --- | --- |
| KNOB 1 MODE | UIT, OP, NEER, AFWISSELEND (op en neer), SPIRAAL (elke ronde één verder), WILLEKEURIG |
| KNOB 2 RATE | 1/4 tot 1/32 op het tempo |
| KNOB 3 RANGE | 1 tot 4 octaven |
| KNOB 4 GATE | hoe lang elke noot klinkt (kort .. bijna gebonden) |

Houd noten vast: de ARP speelt ze, rond de cirkel geordend op toonhoogte. De tekening is een zodiac-cirkel met
twaalf segmenten (de toonklassen) en ringen voor de octaven. De vastgehouden noten staan erop, een wijzer wijst de
klinkende aan, en het verlichte boogje is de GATE.

**SEQ en ARP samen**: als STEPS aanstaat, gaat de SEQ voor. Zolang een van beide aanstaat, klinken je toetsen (en
MIDI-noten) niet zelf. De noten die jij speelt voeden wel de sequence van HERBARIUM; die van de ARP of SEQ niet.

### LFO: golven, periodiciteit, natuurlijke ritmes (het rozettenblad, f85v–f86r)

Vier gekoppelde LFO's, één op elke knop van de folio (TIMBRE, MOTION, RHYTHM, SPACE, of wat de folio ervan maakt).

| Knop | Wat |
| --- | --- |
| KNOB 1 RATE | ~0,03 .. ~7 Hz |
| KNOB 2 DEPTH | 0: uit; 127: tot ±64 op de knop |
| KNOB 3 SPREAD | zet de vier uit elkaar: hun fasen tot een kwart slag elk, hun snelheden 1 : 1,25 : 1,5 : 1,75 |
| KNOB 4 SHAPE | morpht van sinus naar driehoek, blok en sample & hold (willekeurig) |

De tekening: negen verbonden rozetten. Vier ervan zijn de LFO's (hun vorm rond de rand, een punt waar ze nu zijn),
de middelste hun klok. De verbindingen lichten op met de LFO's.

## FX: de atlas (FX-knop)

Eén FX-hybride tegelijk, zoals een algoritme op de Ensoniq DP/4: elk combineert een paar DSP-blokken die allemaal één
gedeelde delay-buffer gebruiken (0,9 s stereo). Met ALGORITHM kies je op de FX-pagina de hybride, met KNOB 1–3 stel je
hem in en KNOB 4 is steeds MIX (droog → nat). Elke knop glijdt mee zonder sprongen. Wissel je van hybride, dan dooft
het effect even uit, wordt het geheugen schoongemaakt en komt het nieuwe effect op (samen zo'n 60 ms). Elke hybride
is ongeveer even luid als het droge signaal.

| Wereld | Hybride | DSP | KNOB 1 | KNOB 2 | KNOB 3 |
| --- | --- | --- | --- | --- | --- |
| TIME (f71r–73v) | MOVING CONSTELLATION | multi-tap + stereomodulatie | TIME (1/32 .. 1/4 op het tempo) | FEEDBACK | MOTION (hoe snel de taps door het stereobeeld draaien) |
| PITCH (f67r–69v) | CELESTIAL VOICE | harmonizer + orbit + delay | INTERVAL (8 paren: -12/+7, +3/+7, +4/+7, +5/+12, +7/+12, -5/+7, +12/+19, +7/+24) | ORBIT (de stemmen draaien om je heen) | DELAY (tijd en terugkoppeling) |
| SPACE (f85v–86r) | FRACTAL CHOIR | pitch shifting in een FDN | SIZE | PITCH (-12 .. +12 in de terugkoppeling) | DECAY |
| SPACE | INFINITE GARDEN | freeze + feedback + shimmer | SIZE | SHIMMER (het octaaf erboven in de staart) | FREEZE (boven ~110: alles blijft hangen, er komt niets nieuws bij) |
| MATTER (f75r–84v) | LIQUID METAL | resonatoren + filter + FDN | TUNE (de resonatoren op de gespeelde noot, -12 .. +12) | DECAY | TONE |
| MUTATION (f86v3; secundair f57v) | BOTANICAL ECHO | granular + multi-tap | DENSITY | GRAIN (grootte) | ECHO |
| MUTATION | TIME ALCHEMIST | reverse + granular + pitch | REVERSE (hoeveel grains achterstevoren) | PITCH (-12 .. +12) | FREEZE (boven ~110) |
| TEXTURE (f84v) | ORGANIC SPACE | FDN + formantfilters + drive | VOWEL (U O A E I) | SIZE | DRIVE |
| RHYTHM (f103r–116v) | FRACTAL ECHO | taps op een sterrenpartituur, elk met zijn eigen halve echo | TIME | FEEDBACK | STARS (hoeveel sterren meedoen) |

**De tekeningen.** Elke wereld heeft zijn eigen beeld en beweging:
- **TIME**: een draaiende klok met een leeskop per tap; sterren lichten op met de echo's en sporen tonen de feedback.
- **PITCH**: banen met planeten. De afstand tot het midden is het interval, de plek rond de baan de stereoplek.
- **SPACE**: rozetten met doorgangen die pulseren. Bij FREEZE staat alles stil en gloeit het; de shimmer zijn opstijgende vonkjes.
- **MATTER**: bassins met golven (de resonantie). Stroming is de decay, kleur is de toon.
- **MUTATION**: een plant waarvan de bladeren de grains zijn. Omgekeerde grains hangen naar beneden als wortels, en FREEZE zet de plant stil.
- **TEXTURE**: vaten, elk een filter. De vulling is de band, de hals de klinker, en DRIVE geeft barsten.
- **RHYTHM**: een receptenpartituur waarin de sterren de taps zijn en de tekens meelopen.
- **FX OFF**: de atlas zelf, met de zeven werelden rond de rozetten.

**Modulatie via MIDI**: CC 16–19 zijn de vier knoppen van de folio, CC 20–23 de vier FX-knoppen, CC 24 kiest de
hybride. Modulatie vanuit de ADSR, LFO en SEQ naar de FX zit er nog niet in (zie hieronder).

## REVERB: de tweede FX-laag (FX-knop, tweede druk)

De FX-atlas blijft de eerste laag. Daar direct achter staat nu een zelfstandige reverb:
**oscillators → filter → FX-atlas → REVERB → VCA/output**. Beide lagen kunnen tegelijk werken en hebben hun eigen
keuze en vier knoppen. De reverb heeft geen OFF-algoritme: KNOB 1 op 0% is volledig dry en klinkt exact alsof de reverb uitstaat. De gekozen ruimte blijft geselecteerd, zodat je de reverb met één draai kunt openen. De bestaande FX-presets en hun instellingen blijven behouden.

Druk op **FX** om de bestaande FX-pagina te openen. Druk nogmaals op **FX** om naar de reverbpagina te gaan; een
derde druk keert terug naar de folio. SELECT kan ook door de volledige modulelijst bladeren. Op de reverbpagina
kiest **ALGORITHM** de ruimte. KNOB 1 is **DRY/WET** (0% = volledig dry, 100% = volledig wet); KNOB 2 **SIZE**, KNOB 3 **DECAY** (of **SHIMMER** bij ASCENSION) en KNOB 4 **DAMPING**.

| Wereld | Karakter | Beeld |
| --- | --- | --- |
| VESSEL | korte, warme, organische ruimte | drie apothekersvaten met bewegende vloeistof |
| CATHEDRAL | lange, brede, diffuse staart | opeenvolgende gewelven en uitdijende reflecties |
| SILVER PLATE | heldere, dichte resonantie | een aangeslagen plaat met concentrische modi |
| ASCENSION | pitch-shiftende shimmer in de feedback | een spiraal van opstijgende harmonischen |

De reverb gebruikt dezelfde Ensoniq DP/4-geïnspireerde bouwstenen als de FX-atlas: vier delaylijnen, Hadamard/FDN-diffusie,
gedempte en gemoduleerde feedback en de bestaande pitch-shifter voor ASCENSION. Het is een eigen tweede signaaltrap
met eigen geheugen; de eerste FX blijft dus actief en wordt niet vervangen. Dit is een eigen implementatie met
Ensoniq-achtige architectuur, geen exacte DP/4-emulatie.

## Het scherm: de folio als levende tekening

Sinds v0.1.7 is het scherm getekend zoals het manuscript: **perkament** als achtergrond (met vlekjes en een
versleten rand), **bruine inkt** voor de lijnen (lange lijnen buigen een beetje en hebben het gewicht van een pen),
**groene was** in de bladeren en bloemen en **blauwe was** in het water van de baden, de poelen en de filters.

Het hele scherm is een tekening naar de bladen van het manuscript, en die leeft mee met wat je speelt. Er staan geen
getallen of balken op: elke knop heeft een plek in de tekening. Alleen bij een wissel van folio staat even de naam
onderin, en na SAVE even SAVED. De getallen (noot, octaaf, stemmen, tempo, de tweede core, CPU, versie) staan op de
GLO-pagina, onder de BLE-instellingen.

| Folio | Naar | Wat je ziet |
| --- | --- | --- |
| HERBARIUM | de plantenbladen (vanaf f1v) | Een plant die **groeit** terwijl je speelt. De wortels zijn de vier gespeelde noten (de wortel van de klinkende stap licht op), de zes bladeren de zes stralen: hun afstand op de stengel is de spacing, hun grootte TIMBRE. MOTION laat hem wiegen, de bloemen (één per stem) gaan open en dicht op RHYTHM, SPACE laat hem leunen. Zonder noten: een zaadje |
| ASTRA | de sterrenbladen (f68r) | Een zon in een **ruimte** vol sterren. Hoge ENTROPY: de sterren liggen verstrooid en flikkeren; naar harmonie schuiven ze in ringen en verbinden ze zich tot figuren. DRIFT laat de orde dwalen, de stemmen zijn planeten (hun baan de toonhoogte), SPACE draait de hemel |
| ROSETTA | de negen rozetten (f85v-86r) | Een **wiskundig** medaillon met 24 streepjes, de snaar als middellijn die echt in zijn harmonischen trilt, het aanslagpunt en het spiegelpunt. De rozet eromheen is de som van de harmonischen. De acht medaillons rondom zijn de acht stemmen; PLUCK flitst over de verbindingen |
| BALNEA | de badbladen (vanaf f75r) | Poelen met buizen die **kloppen** op het hart (lub-dub op het tempo); druppels stromen op de slag. SIZE maakt figuren en poelen groter, THICK de buizen dikker, TENSION knijpt de buizen en heft de armen van de figuren, MERIDIAN is een lichtje dat in een liggende acht door alles reist |

## BLE MIDI (voynich-codex-ble.fwsc, GLO 1×)

| Knop | Wat |
| --- | --- |
| KNOB 1 BLE MODE | OFF, DEVICE (de FM-1 adverteert als "Optimist XXXX"), HOST (de FM-1 zoekt) |
| KNOB 2 SCAN | zoeken starten (HOST) |
| KNOB 3 DEVICE | een gevonden apparaat kiezen |
| KNOB 4 LINK | verbinden of verbreken |

Het rode PLAY-lampje brandt als er een BLE-peer verbonden is. Noten via BLE spelen gewoon mee en voeden ook de
sequence van HERBARIUM.

## Getest en niet getest

- **Op de computer getest**: alle folio's klinken zonder te clippen, de sequence van HERBARIUM pakt de vier gespeelde
  noten en stapt per 1/8 op het tempo. ASTRA gaat geleidelijk van ruis naar een zuivere
  toon op de noot. ROSETTA laat de juiste harmonischen zwijgen bij 12/24, 8/24 en de spiegeling, en PLUCK slaat
  opnieuw aan op het tempo. Het hart van BALNEA klopt lub-dub op de tel, de morph is aan de uiteinden een
  echte sinus en driehoek, MERIDIAN beweegt de klank door het stereobeeld en de filters blijven begrensd. Twee cores
  geven bit voor bit hetzelfde als één.
- **Nog niet op de FM-1 getest**: deze hele beta. Let op de CPU-belasting (GLO-pagina, onderin). ROSETTA is de zwaarste
  folio (24 harmonischen per stem), daarna HERBARIUM (zes stralen). Bij overbelasting laat de CPU-bewaking
  minder stemmen toe (minimaal 4).
- **Ongewijzigd ten opzichte van beta 0.2**: het platform (opstarten, USB, flash, BLE).
- **v0.5.3**: de knoppen zoals in 2.0, de DSP in de goede volgorde, geen dubbele modellen, FX of folds meer.
  - **Eén knop per stap van de keten**. Nog eens drukken geeft de volgende pagina van die stap. SELECT bladert niet
    meer door de pagina's.
    - **HOME**: de folio (het model).
    - **SCL**: FILTER → ORGANISM → FOLD.
    - **ENV**: ADSR → VCA.
    - **EDIT**: BINAURAL.
    - **FX**: FX → REVERB.
    - **LFO**: LFO → SLOPE → MATRIX. In de MATRIX wisselt EDIT naar LOGIC, zoals vroeger.
    - **ARP**, **SEQ**: hun pagina's.
    - **PLAY**: LOOP. **GLO**: het systeem.
  - **De volgorde van het geluid**:
    1. BRON: model → FOLD → FILTER (+ORGANISM) → VCA.
    2. MATERIE: COLLECTIVE → DRIVE. De drive zit nu vóór de ruimte, zodat de galmstaart schoon blijft.
    3. RUIMTE: FX → REVERB.
    4. OOR: BINAURAL. Elk oor krijgt een eigen toonhoogte; BEAT staat op de tel (EDIT, standaard uit).
    5. UIT.
  - **Modellen**: 20 in plaats van 32, in groepen. ALGORITHM loopt ze per groep door en noemt de groep:
    - SPECTRA: HERBARIUM, ASTRA, FRACTAL PHASE, ROOT CHAOS.
    - BODIES: ROSETTA, MODAL, TUBE, HYDROPHONE, MERIDIAN PULSE.
    - WAVES: BALNEA, ORBITAL FM, ZODIAC, VECTOR, VOYNICH COMPLEX, TRIPTYCH, RELIGION.
    - FOLDS: PHYLLOTAXIS, CHEBYSHEV, BLOOM, SERGE TRIPLE.
    - Weg, omdat ze op een ander model of op de FOLD-module lijken: ROOT DISTORTION, HARMONIC FOLD, FOLD CASCADE,
      SERGE TRIPLEX, MIRROR, RUNG, SLOPE en WAVE MULT, DUAL PHASE, ANIMISTIC, MEDICINE en CROSS-MOD.
  - **FX**: 12 in plaats van 26, per wereld:
    - TIJD: MOVING CONSTELLATION, FRACTAL ECHO, SERGE FOLD ECHO, REVERSE BLOOM.
    - TOONHOOGTE: CELESTIAL VOICE, INFINITE GARDEN.
    - ENSEMBLE: SIX VOICE ENSEMBLE.
    - MATERIE: LIQUID METAL, SERGE RESONANT CLOUD, ORGANIC SPACE.
    - MUTATIE: GRAVITY WELL, VOYNICH ORGANISM.
    - VELLUM PLATE en GATED CATHEDRAL zijn weg: de REVERB-laag heeft de ruimtes al.
  - **FOLD-typen**: 8 in plaats van 12: SINE, LOCKHART, SERGE MULTIPLY, WAVE WRAP, SPECTRAL, CROSS, FEEDBACK en FULL
    RECTIFY.
  - **Presets**: de 128 opnieuw gemaakt met alleen wat overblijft, en opnieuw gelijkgezet.
  - Oude opslagen met een verdwenen model of FX klinken nog zoals ze waren. ALGORITHM gaat daarna verder vanaf het
    begin van de lijst.
  - Niet op een FM-1 getest.
- **v0.5.2**: alles wat langzaam beweegt loopt nu mee met de BPM en met je eerste noot.
  - **LFO**: RATE in zestien stappen van de tel: 64, 48, 32, 24, 16, 12, 8, 6, 4, 3, 2 of 1 tel per golf, of 2, 3,
    4 of 6 golven per tel. SPREAD zet de andere drie op 2, 3 en 4 keer de eerste (hele veelvouden), dus ze blijven
    samen op de maat.
  - **SLOPE CYCLE**: begint elke keer opnieuw op een tel-raster (1/4 tel tot 16 tellen; het kortste raster waarin de
    hele RISE + FALL past).
  - **FX**: de langzame beweging binnenin (chorus, rotatie, het wiegen van de galm) loopt in 1/4 tel tot 64 tellen per
    rondje, het dichtst bij wat de knop eerst gaf.
  - **Note gate**: de eerste noot uit stilte start de tel opnieuw (geen externe MIDI-klok, geen SEQ/ARP aan). LFO,
    FX-beweging, HERBARIUM en de SLOPE beginnen dan met je noot. Een knop draaien of de tel herstarten glijdt (~50 ms),
    het springt niet.
  - Al gesynct: de ADSR en SLOPE GATE/TRIGGER (gate), HERBARIUM, BALNEA, MERIDIAN PULSE, ZODIAC, de delays van
    CONSTELLATION, FRACTAL en GATE (BPM). Nog vrij: de echotijden van TAPE, HARMONIC en MIRROR (in ms).
  - Niet op een FM-1 getest.
- **v0.5.1**: de donkere vlek in de achtergrond verspringt per preset, en speelt mee.
  - Het perkament (de vlekken, de randen, de waterlijnen) is voor elk van de 128 presets anders: kies je een preset,
    dan krijgt de pagina een eigen huid.
  - De donkerste vlek (niet aan de rand) zegt iets over de klank: hoe verder naar rechts, hoe hoger de noten
    (-5 .. +5 cent, voor de noten die je daarna speelt), hoe lager op de pagina, hoe meer TIMBRE (-3 .. +3). Kleine
    afwijkingen, zoals twee exemplaren van hetzelfde instrument verschillen.
  - Niet op een FM-1 getest.
- **v0.5.0**: LOOP: de sequencer en de arp starten met PLAY, op de volgende tel van het tempo.
  - Staat SEQ of ARP aan, dan zet **PLAY** (op elke pagina behalve NETWORK) de LOOP aan: hij begint op de volgende
    tel van de BPM, de frase vanaf stap 1, en speelt door zonder dat je een toets vasthoudt. Het laatst gespeelde
    akkoord blijft staan; speel je een nieuw akkoord (nadat alle toetsen los waren), dan neemt dat het over. Nog niets
    gespeeld: de C van het octaaf van het toetsenbord.
  - Het lampje van **PLAY** (rood) laat het zien: snel flikkeren = hij wacht op de eerste tel; een flits op elke tel
    boven een zachte gloed = de LOOP loopt. (Groen, de tweede core, is zolang uit, zodat het rood leesbaar blijft.)
  - **PLAY** nog een keer: de LOOP stopt meteen. Staan SEQ en ARP uit: "LOOP: TURN SEQ OR ARP ON".
  - Een externe MIDI START laat een lopende LOOP met de maat mee beginnen.
  - Niet op een FM-1 getest.
- **v0.4.9**: de presets tijdloos, met een akoestische inslag (binnen de bestaande klankbouwers).
  - Per boek de modellen die als hout, snaar, riet, pijp, klok en water kunnen klinken: ROSETTA (snaar), MODAL (staaf,
    klok), TUBE (pijp), HYDROPHONE, BALNEA, HERBARIUM, CHEBYSHEV, ZODIAC (klokken), ASTRA dicht bij de grondtoon.
  - De omhullende zoals je een instrument bespeelt: tokkelen, aanslaan, strijken, blazen, en zachte pads en bassen.
  - Geen fold of vervorming meer (alleen SERGE CODEX nog een beetje), de modelknoppen in hun middengebied, geen extremen.
  - Kamers die echt kunnen bestaan (VESSEL, CATHEDRAL, SILVER), gedempt en niet te nat; FX bescheiden (ENSEMBLE, de
    plaat, koor) of uit. Een harde aanslag opent het filter (aanslaggevoeligheid via de MATRIX), en het filter is aan
    het begin van de toon het helderst (de SLOPE), zoals bij een echt instrument. Langzame, ondiepe vibrato op
    gestreken en geblazen klanken.
  - Minder klanken spelen vanzelf (33 van de 128, rustiger tempo). De namen en de acht boeken blijven.
  - Allemaal opnieuw op gelijk volume gezet. Niet op een FM-1 getest.
- **v0.4.8**: harmonische modulatoren, een grotere sequencer, alle modellen nagelopen op klikken en kraak.
  - **Harmonisch:** elke tweede oscillator / modulator staat nu op een harmonische verhouding tot de noot: hele getallen
    en eenvoudige breuken (1/4 1/3 1/2 2/3 3/4 1 5/4 4/3 3/2 5/3 2 5/2 3 4 5 6 7 8). De knop stapt van verhouding naar
    verhouding. Zo bij VOYNICH COMPLEX, ROOT CHAOS, ASTRA DUAL PHASE, ORBITAL FM (altijd hele verhoudingen; DRIFT laat nu
    de index wiegen in plaats van de toonhoogte), ZODIAC (SCALE kiest 1/2, 1, 2 of 3 x de reeks, geen onharmonische meer),
    VECTOR, BLOOM, ANIMISTIC, TRIPTYCH, MEDICINE, RELIGION en de SERGE-modellen; SERGE TRIPLE's derde pad 5/3 (was de
    gulden snede), FRACTAL's tweede schaal 3/2 (was de gulden snede).
  - **De sequencer** vult nu de hele pagina: de zestien stappen op volle grootte, leesbaar.
  - **Klikken:** alle 32 modellen nagemeten met elke knop in stapjes (zoals de HAND draait). Verholpen: ROSETTA's
    POSITION (sprong van knoop naar knoop; nu glijdt het aanslagpunt en de sterktes van de modes per sample),
    PHYLLOTAXIS (het aantal bladen), BLOOM (het aantal lagen), FOLD CASCADE en SERGE WAVE MULT (het aantal trappen):
    een nieuwe trap fade nu in; TUBE NETWORK's buislengtes glijden; TRIPTYCH en de SERGE-modellen glijden hun waarden.
    Gemeten bijvoorbeeld ROSETTA 291 -> 59, PHYLLOTAXIS 1734 -> 222, TUBE 2843 -> 55, BLOOM 444 -> 104.
  - **Kraak:** de modellen met harde hoeken in hun golfvorm (folds, sync, wave multipliers op volle drive: ASTRA, BALNEA,
    COMPLEX, ROOT CHAOS, DUAL, ORBITAL FM, VECTOR, HARMONIC FOLD, FRACTAL, ANIMISTIC, CASCADE, MEDICINE, RELIGION en de
    SERGE-modellen) gaan per stem door een zacht laagdoorlaatfilter rond 11 kHz: de scherpste sprongen ~30 % kleiner,
    de klankkleur blijft. De presets zijn opnieuw op gelijk volume gezet.
  - Nog niet glad: ROSETTA CROSS-MOD's SPREAD en TONE springen (ze kiezen een andere stem / een andere soort); ZODIAC's
    SCALE en de verhoudingsknoppen stappen nu hoorbaar van verhouding naar verhouding (zonder klik).
  - Niet op een FM-1 getest.
- **v0.4.7**: geen klikjes meer bij BLOOM MULTIPLIER en CHEBYSHEV BLOOM; MODAL ARCHITECTURE blijft niet meer hangen.
  - BLOOM's SPREAD verschuift de fase van elke laag: elk stapje van de knop (of de HAND) was een sprong, een klik. Nu
    glijdt het per sample, net als bij PHYLLOTAXIS FOLD in v0.4.2. Gemeten: de grootste sprong van 461 naar 280, wat
    die klank ook stilstaand al heeft.
  - CHEBYSHEV BLOOM: al zijn tien waarden (de acht gewichten, de drive, de menging) glijden nu ook.
  - FRACTAL PHASE: de diepte glijdt; de klank zelf blijft grillig, dat is het model.
  - MODAL ARCHITECTURE bleef "hangen als een vastgelopen computer": de resonatoren stierven nooit uit maar bleven op
    een vaste zoem staan (een bekende val van rekenen in hele getallen: de afronding hield ze aan de gang). Nu rondt
    hij af naar nul toe, en elke mode sterft uit tot stilte. Gemeten met de toets vastgehouden: na een seconde nog een
    constante 160, nu 0 tot 2.
  - Niet op een FM-1 getest.
- **v0.4.6**: het oog van de Bluetooth is weg.
  - Het "oog" dat bleef staan was het teken dat de HAND zelf op elke pagina tekende (een ovaal met een stip). Dat is weg:
    de HAND verzet de knoppen van de pagina, en de tekening volgt ze zoals bij een gedraaide knop.
  - De vier knoptekens op de modelpagina's zijn nu alleen een stip, zonder kring eromheen.
  - Alleen het scherm. Niet op een FM-1 getest.
- **v0.4.5**: bij het opstarten HOST en de HAND, mét beide cores; het "oog" is weg.
  - Jouw foto: de radiostart lukte alleen als de tweede core nog niet liep ("CORE 2 WAIT"). Nu wordt core 2 vlak voor
    de radiostart echt stilgezet en 4 seconden later opnieuw gestart, op dezelfde manier als bij het opstarten. Lukt
    dat niet, dan zegt hij "CORE 2 STAYS OFF" en speelt hij verder op één core (zoals nu na de herstarts).
  - In die 4 seconden speelt alles op één core: met veel noten kan het daar kort haperen.
  - Kijk na het opstarten onderaan de NETWORK-pagina: "CORE 2 ON" is wat we willen.
  - Het zegel rechtsboven op elke pagina (bij de sterren- en badbladen leek het een oog) is weg, op alle pagina's.
  - Het nieuwe startscherm (van GitHub, PR #8): het boek opent op de Yale-pagina f82v, met een verlucht beginletter en
    kantlijntekens; VOYNICH CODEX op één regel boven de pagina, "plieuwski" eronder met de rank. (De titel stond eerst
    over zichzelf heen en de naam viel onder het boek; de scan is iets kleiner gemaakt zodat alles op het blad past.)
  - Niet op een FM-1 getest: core 2 opnieuw starten terwijl alles al loopt is nog nooit op een FM-1 gedaan.
- **v0.4.4**: de HAND start de radio later en niet meer in een kringetje.
  - Jouw melding: v0.4.3 liep binnen 4 seconden vast en herstartte een paar keer tot het lukte. Dat is de radio die bij
    het starten soms blijft hangen; de waakhond herstartte de FM-1 en de HAND probeerde het meteen weer.
  - Nu: de HAND start de radio 6 seconden na het openingsbeeld (was 1,5), als USB, de instellingen en het geluid al
    lopen. En bleef de vorige start hangen, dan probeert hij het niet vanzelf opnieuw: "BLUETOOTH HUNG LAST TIME:
    PLAY" verschijnt, en PLAY op de NETWORK-pagina probeert het nog eens. Uit- en aanzetten (stroom) start weer
    vanzelf.
  - Als het gebeurt: maak een foto van de NETWORK-pagina ("LAST RUN STOPPED IN THE BLUETOOTH ..."): die regel zegt in
    welke stap van de radiostart hij bleef hangen.
  - Niet op een FM-1 getest; of de radiostart hiermee betrouwbaar is, weet ik pas met jouw test.
- **v0.4.3**: de nieuwe folio-tekeningen (PR #8, "Living folio input ink").
  - Elke pagina volgt nu de opbouw van een bladzijde uit het manuscript waar hij bij hoort: kruidenbladen (plant aan
    één kant, tekstkolom ernaast), badbladen (tekst boven, baden eronder), sterren- en dierenriembladen (een ring met
    stations), de rozetten, de apothekersvaten en de dichte receptbladen (SEQ).
  - Eigen bladen voor ADSR (vier fasen in de kantlijn), LFO (een sterrenplaat), SEQ (receptblad), ARP (dierenriem),
    de FX-atlas (negen verbonden rozetten) en elke REVERB-wereld (kathedraal, vaten, plaat, opstijging).
  - Wat je met de knoppen en met de HAND doet, verschijnt als inkt op de pagina.
  - Niet overgenomen: de nieuwe NETWORK-, MIDI- en CHIP-pagina's (tekst liep door lijnen en sierstukken; de oude,
    leesbare blijven) en de ingescande f82v-pagina bij TUBE NETWORK en SERGE TRIPLE (op 96 x 96 punten werd dat vlekken;
    die houden hun tekening).
  - Alleen het scherm; geen klank, MIDI of Bluetooth veranderd. Niet op een FM-1 getest.
- **v0.4.2**: geen klikjes meer bij PHYLLOTAXIS FOLD (en negen andere modellen) als de HAND of een knop beweegt.
  - De HAND staat nu altijd aan en de lucht trilt een beetje, dus hij verzet steeds twee knoppen van het model met een
    stapje. Bij PHYLLOTAXIS FOLD is SYMMETRY een verschuiving binnen de fold: elk stapje was een sprong in het geluid,
    een klik. Nu glijden zulke waarden per sample naar hun nieuwe stand in plaats van per blok te springen.
  - Gemeten (SYMMETRY in stapjes zoals de HAND): de grootste sprong in het signaal van 422 naar 21 (stilstaand: 16).
  - Ook bij ROOT DISTORTION, ROOT CHAOS, ASTRA DUAL PHASE, ORBITAL FM, ZODIAC RINGMOD, VECTOR PHASE TERRAIN, ROSETTA
    HARMONIC FOLD, VOYNICH COMPLEX en ROSETTA CROSS-MOD.
  - **De HAND rustiger** (jouw vraag): het onderste 3/8 van het geleerde bereik is nu een dode zone, dus zonder hand
    staat hij op 0 in plaats van halverwege; het bereik is minstens 10 stappen breed, zodat ruis niet de hele weg
    beslaat. Het signaal is sterker afgevlakt en schuift (slew) hooguit ~90 posities per seconde. En de hand beweegt de
    knoppen nog maar over 3/4 van hun bereik.
  - Niet op een FM-1 getest.
- **v0.4.1**: twee cores terug; alleen terwijl de radio start, wacht de tweede core even.
  - Jouw foto's: de crash kwam toen de radio vlak na het opstarten startte terwijl de tweede core werkte. Na die
    herstart (één core) liep alles, maar op één core: AUDIO 45 % met één stem en een piek van 4,9 ms, terwijl een
    audioblok 2,9 ms duurt. Dat waren de haperingen. De stacks waren in orde (23 %).
  - Nu: twee cores. Vlak voor de radio start (vanzelf, met PLAY of met knop 1) rekent core 1 even niet mee; 4 seconden
    later weer wel. In die seconden kan het even haperen.
  - Na een crash staan de cijfers nu ook op de CHIP-pagina (bovenste helft), ook als HOST draait.
  - Niet op een FM-1 getest. Of de crash hiermee weg is, weet ik pas als jij het probeert.
- **v0.4.0**: de HAND staat vanzelf aan, en een crash laat zijn cijfers achter.
  - **Vanzelf aan:** bij elke start gaat de HAND 1,5 s na het openingsbeeld aan en luistert de radio (HOST), zonder
    menu. PLAY op de NETWORK-pagina zet hem uit (tot de volgende start). Na een crash, een herstart door de waakhond
    of een mislukte start gebeurt dat niet: dan wacht hij op PLAY, zodat een fout in de Bluetooth de FM-1 niet steeds
    opnieuw laat herstarten. Uit- en weer aanzetten (stroom) start hem weer vanzelf.
  - **Het rode scherm zonder tekst** was het CRASH-scherm dat zijn cijfers niet meer kon schrijven: waarschijnlijk is
    een stack overgelopen, en dan faalt ook het schrijven. De cijfers van de eerste fout blijven bewaard: na de
    herstart staan ze op de NETWORK-pagina ("LAST RUN CRASHED": PC, RETS, SP met IRQ of MAIN, V, seconden, en de
    Bluetooth-stap). Maak daar een foto van.
  - **CHIP-pagina:** rechtsonder "U... S... %": hoe diep de twee stacks sinds het aanzetten gebruikt zijn, in bytes
    (U de hoofdlus, S de interrupts: Bluetooth, audio, toetsen). Boven 87 % kleurt het op. Kijk hier tijdens het spelen
    met de HAND aan.
  - Niet op een FM-1 getest. De oorzaak van de crash zelf is nog niet gevonden; dit is om hem te vinden.
- **v0.3.9**: alle modellen even luid, en geen klikjes meer in de FX.
  - **Volume:** elk model heeft een eigen niveau gekregen (gemeten bij zijn eigen knopstanden en vijf andere, op vier
    tonen). Eerst lag het verschil tot 7 x (ROSETTA en BALNEA heel zacht, TUBE NETWORK en HYDROPHONE heel hard); nu
    liggen ze binnen ongeveer 25 % van elkaar. De presets zijn opnieuw op niveau gebracht.
  - **Klikjes in de FX:** de vertragingstijden werden één keer per blok (0,7 ms) uitgerekend uit de knoppen; draaide
    een knop, of bewoog de SLOPE, de MATRIX, de HAND of het tempo hem, dan sprong de leeskop elk blok een stukje:
    een klikje. Nu glijdt elke leeskop per sample naar zijn plek (zoals een bandkop, nooit een sprong), en ook de
    grootte van de galmnetwerken glijdt. Gemeten met een knop die heen en weer draait: de grootste sprongen in het
    signaal 10 tot 60 x kleiner (bv. SERGE FOLD ECHO, GRAVITY WELL, FRACTAL ECHO, MOVING CONSTELLATION).
  - Het FX-signaal werd hard afgekapt als het te groot werd (korrels die opstapelen, een lange staart): nu zacht
    afgerond. De uitgang zelf heeft een zachte knie boven 3/4 van het bereik in plaats van een harde rand.
  - VELLUM PLATE DECAY en GRAVITY WELL MASS gaan iets minder ver (ze bleven doorklinken), BOTANICAL ECHO en TIME
    ALCHEMIST iets zachter (ze liepen tegen de rand).
  - Ook een paar trage delingen per sample weg (in MOVING CONSTELLATION, FRACTAL ECHO, CELESTIAL, GRAVITY).
  - Niet op een FM-1 getest.
- **v0.3.8**: de HAND zonder ander apparaat, op de pagina die je ziet.
  - **De lucht:** je hoeft geen apparaat te kiezen. De FM-1 luistert (HOST) naar alles wat er in de buurt via
    Bluetooth uitzendt (telefoons, koptelefoons, tv's ...), elk tegen zijn eigen, langzaam geleerde niveau. Een hand
    op of boven de FM-1 dempt ze allemaal tegelijk: dat wordt de HAND. Kies je toch een apparaat (knop 3), dan telt
    alleen dat. Zonder iets in de buurt dat uitzendt, is er niets om te dempen.
  - **De pagina op het scherm:** de hand speelt twee knoppen van de pagina die je het laatst zag: het folio (de twee
    van het model), ADSR (ATTACK, RELEASE), VCA (DRIVE, CURVE), SEQ (ACCENT, RATE), ARP (RANGE, GATE), LFO (RATE,
    DEPTH), FX (zijn eerste twee), FOLD (DRIVE, BIAS), FILTER (de eerste twee), ORGANISM (FEEDBACK, CROSS), REVERB
    (de tweede en derde), SLOPE (RISE, FALL). Wissel je van pagina, dan volgt de hand meteen.
  - **Zo:** GLO -> NETWORK, PLAY: HAND ON (de FM-1 gaat zelf naar HOST en verbindt met niets). Dan terug naar de
    pagina die je wilt bespelen. Op NETWORK zie je "THE AIR", hoeveel apparaten hij hoort, en een balk voor je hand.
  - **Vastlopen:** HOST (luisteren) heeft nog nooit op een FM-1 gedraaid; dat deel van de Bluetooth loopt bij jou vast.
    Nieuw: de FM-1 onthoudt in welke stap de Bluetooth was. Loopt hij vast, laat hem dan aan staan: de watchdog
    herstart hem na hooguit ~30 s. Op de NETWORK-pagina staat daarna "LAST RUN STOPPED IN THE BLUETOOTH" met de stap
    (bv. RADIO STARTING, CHANGING ROLE, SCAN STARTING, READING THE SCAN) en een code. Geef me die door; dan weet ik
    waar het misgaat. (Na uit- en aanzetten is het weg.)
- **v0.3.7**: tegen haperingen bij zware combinaties van oscillator en FX.
  - De synth meet zichzelf elk blok (ca. 0,7 ms): hoe lang één stem duurt en hoe lang FX, galm en master erna
    duren. Daarmee verdeelt hij de stemmen over de twee kernen zo dat ze tegelijk klaar zijn (de FX draaien op kern
    0, dus kern 1 neemt nu meer stemmen), en rekent hij uit hoeveel stemmen binnen 70 % van een blok passen.
  - Past het niet, dan krijgt een nieuwe noot de oudste stem, en stemmen boven de grens sterven snel uit (ca. 10 ms)
    in plaats van te kraken. Minimaal drie stemmen. Komt er weer ruimte, dan komt er na ca. 0,5 s één stem bij.
  - Op de CHIP-pagina staat bij V nu die grens (klinkend / toegestaan).
  - Iets minder rekenwerk in elke fold en Serge-vermenigvuldiging en in MODAL ARCHITECTURE; het geluid blijft bit
    voor bit gelijk.
  - Zwaarste oscillatoren (8 stemmen, gemeten op de host): FRACTAL PHASE, PHYLLOTAXIS FOLD, ROSETTA HARMONIC FOLD,
    ROSETTA, MODAL ARCHITECTURE; zwaarste FX: SERGE RESONANT CLOUD, VOYNICH ORGANISM, LIQUID METAL. Daarmee gaan
    eerst stemmen af. Niet op een FM-1 getest.
  - De **HAND-controller** (Bluetooth): stap 2 van de HAND METER. Je hand bij de FM-1 stuurt nu twee MIDI CC's.
    - Zo werkt het: GLO → NETWORK, BLE MODE op HOST, SCAN, kies met knop 3 een apparaat in de buurt (een telefoon of
      een BLE-MIDI-apparaat dat adverteert). Druk op PLAY: HAND ON.
    - Standaard (MODEL) speelt de hand per oscillator de twee knoppen die zijn klank het meest openen, elk over het
      bereik waar dat werkt; bv. HERBARIUM REACH en WIND, ASTRA ENTROPY en SUB, BALNEA THICK en TENSION, MODAL
      STRUCTURE en EXCITATION, de Serge-modellen hun koppeling/vorm en FOLD. Toonhoogte-verhoudingen, aantallen
      trappen en modusschakelaars doen niet mee (die springen). Kies je een ander model, dan volgt de hand meteen.
      Ze gaan uit als CC 16-19 (de knoppen van het folio), dus ook naar buiten.
    - SELECT (CC A) en PRESETS (CC B) kunnen ook een vaste CC kiezen (0-119, bv. 74 FILTER A, 71 FILTER B); helemaal
      rond staat weer MODEL. REC draait er één (of beide) om: hand dichtbij = A omhoog, B omlaag.
    - Het bereik leert zichzelf (hoogste en laagste signaal, langzaam bijgesteld), het signaal wordt afgevlakt, aan de
      uiteinden zit een dode zone, en er gaat pas een nieuwe waarde uit als die minstens 2 verandert (hooguit elke
      15 ms). Hoort hij een seconde niets, dan blijft de laatste waarde staan.
    - De CC's werken binnen in de FM-1 zoals een binnenkomende CC (de XG-indeling), en gaan ook naar buiten over USB- en
      BLE-MIDI als MIDI OUT aanstaat, op het TX-kanaal. Zo stuur je er ook iets anders mee.
    - Instellingen worden bewaard met SAVE. Niet op een FM-1 getest; hoe goed het werkt hangt af van het apparaat en
      de ruimte (de HAND METER laat het zien).
  - Nieuwe presets (128). Het achtste boek heet nu SERGE CODEX: de zes Serge-modellen, HALF/FULL RECTIFY, de vijf
    nieuwe FX (elk één eigen klank), de VOYNICH MATRIX op elke klank, SEQ + ARP als één frase met LOGIC, de nieuwe
    ARP-modes en SEQ FORM / EVOLVE. Ook in de andere boeken zitten nu de nieuwe modellen, FX, rectifiers en soms een
    matrixbaan. Alles wat een preset zet, kun je op het instrument zelf terugvinden en zo weer maken: FOLD en FX staan
    opgeslagen zoals hun pagina ze toont, de matrix en LOGIC zoals HOME ze toont. Een preset zet nu ook de matrix (en
    zet hem op nul als hij hem niet gebruikt). Tempo en octaaf blijven zoals ze zijn.
  - Nog sneller: in de stem-instellingen gaan de delingen door 127 niet meer via de trage hardwaredeler (bit voor
    bit gelijk), TUBE NETWORK deelt niet meer elke sample, en de LOGIC van SEQ + ARP rekent zijn scan niet meer elke
    maat opnieuw uit (alleen als er iets verandert).
  - De achtergrond als schapenhuid (perkament): warmer van kleur, met zachte gele vlekken van ouderdom, een donkerder
    rand waar handen het vasthielden en twee vage waterranden. Eén keer uitgerekend en daarna steeds hergebruikt,
    zodat het scherm er niet trager van wordt.
- **v0.3.6**: de branch *experiment/serge-cross-multiply* zit erin, plus minder aliasing.
  - Zes nieuwe Serge-oscillatoren (na RELIGION): SERGE TRIPLEX, MIRROR, RUNG, TRIPLE, SLOPE, WAVE MULT.
  - Vijf nieuwe FX (na VOYNICH ORGANISM): SERGE RESONANT CLOUD, SERGE FOLD ECHO, VELLUM PLATE, GATED CATHEDRAL,
    SIX VOICE ENSEMBLE. Knop 1 is ook hier MIX.
  - FOLD: twee typen erbij, HALF RECTIFY en FULL RECTIFY (TYPE heeft er nu twaalf). SELECT op de FOLD-pagina
    bladert door vier tekeningen: het atlasblad, PHASE ORBIT, RECTIFIER PAIR, PATCH BAY.
  - De VOYNICH MATRIX: HOME kort indrukken en loslaten op het folio opent hem (nog eens: terug). Vier banen,
    bron -> bestemming x diepte (SELECT de baan, K1 bron, K2 bestemming, K3 diepte, K4 de LFO-diepte). Bronnen:
    LFO A-D, velocity, toonhoogte, beat, S&H, SEQ, ARP, LOGIC; bestemmingen o.a. de knoppen, FOLD, X-MOD, filter
    A/B, FX A/B/MIX en het uitgangsniveau. EDIT in de matrix: de LOGIC-pagina (46 logische profielen voor SEQ+ARP
    samen). Standaard staan alle dieptes op nul, zodat de presets klinken zoals ze waren. HOME ingedrukt houden
    voor het tempo (HOME + ALGORITHM) opent de matrix niet.
  - SEQ + ARP samen: één frase (de SEQ geeft intervallen en accenten, de ARP de toonbaan, LOGIC beslist welke
    stappen klinken). SEQ-knop 4 heet nu FORM / EVOLVE (vorm: recht, gespiegeld, euclidisch, roterend; en hoe
    vaak een stap verandert). De ARP heeft vier modes erbij onder in het bereik van MODE (IN/OUT, OCTAVE FAN,
    DRIFT, CIRCULUS QUINTARUM); MODE 0 is uit. CUBE DANCE, TONNETZ en DUAL werken als voorheen.
  - MIDI CC 11 (expressie) regelt het uitgangsniveau. CC 74 blijft XG: filter A (de branch zette hem op de
    eerste knop; de XG-indeling die je vroeg gaat voor).
  - BLEP: ASTRA's trapsprongen en BALNEA's harde sync worden over twee samples afgerond, op de juiste fractie van
    een sample (de branch had een eenvoudiger versie zonder die fractie: op een blokgolf -19 dB tegen -31 dB voor
    deze). Gemeten op ASTRA ca. 3 dB minder aliasing op elke toon, BALNEA ca. 0,5 dB (zijn ruwheid zit vooral in
    de fasevervorming). Het geluid komt één sample (23 µs) later.
  - Niet overgenomen: de "interlinear language"-laag over elk folio (die tekende een kluwen over alle tekeningen;
    aan te zetten met FU_INTERLINEAR=1). AHAE (adaptieve anti-aliasing) staat als code klaar maar is niet
    aangesloten, zoals in de branch.
  - Niets hiervan is op een FM-1 getest.
- **v0.3.5**: tabellen in plaats van rekenwerk.
  - De sinustabel, die elk model elke sample leest, en de nootfrequenties staan nu in het interne geheugen (SRAM) in
    plaats van in de flash.
  - De filtercoëfficiënten komen uit een tabel in plaats van uit een deling. Het verschil met de formule is kleiner
    dan 0,5 %, dus niet te horen.
  - De stappen van de SLOPE komen ook uit een tabel.
  - Apart (geen release): een **testbestand waarin de DSP van de stemmen vanuit SRAM draait** in plaats van uit de
    flash, zoals M-VAVE's eigen firmware doet. Zie de toelichting bij de release. Alleen proberen op één FM-1 met een
    Transporter bij de hand.
  - Niet op de FM-1 getest.
- **v0.3.4**: verder met de chip.
  - Ook de delingen door een getal van 1 tot 9 die per sample lopen (in de modellen met trappen en modi, CASCADE,
    MODAL) gaan nu zonder de deler. Bit voor bit dezelfde klank.
  - **CHIP-pagina** uitgebreid: onderaan staan de audiolast nu (%), de piek van een audioblok in microseconden en
    het aantal stemmen (gespeeld/toegestaan). Met PRESETS wissel je daar het model, en de piek begint dan opnieuw.
    Zo meet je op de FM-1 zelf welk model hoeveel kost: speel een akkoord, lees, draai verder.
  - Niet op de FM-1 getest.
- **v0.3.3**: de chip beter benut (zie `docs/CHIPSET_DSP.md`).
  - De AC791N heeft twee DSP-kernen (tot 320 MHz), een hardwaredeler en een vermenigvuldiger die 32 x 32 -> 64 bit
    in één instructie doet. Hij heeft ook een FPU en een hardware-FFT; die worden nog niet gebruikt.
  - **Delingen zonder de deler**: de compiler gebruikte voor elke deling de hardwaredeler, ook voor x / 2 of x / 27,
    tientallen keren per sample. Die delingen gaan nu via de snelle vermenigvuldiger. De uitkomst is bit voor bit
    gelijk, dus de klank verandert niet.
  - **Rekenfout in HERBARIUM** opgelost: met TIMBRE open sloeg het geluid af en toe tegen de rail (een deling
    rekende met een negatief getal alsof het positief was). HERBARIUM klinkt nu schoner. De vijf presets die erop
    gebouwd zijn hebben een nieuw volume.
  - **CHIP-pagina**: druk drie keer op GLO. De FM-1 meet hoe snel hij zelf optelt, vermenigvuldigt, deelt (met en
    zonder de deler) en uit een tabel in flash of SRAM leest. Draai aan SELECT om opnieuw te meten. Met die cijfers
    kiezen we de volgende DSP-stappen.
  - Niet op de FM-1 getest.
- **v0.3.2**: de **HAND METER**, stap 1 van besturing met je hand via Bluetooth. Dit is nog alleen meten.
  - Waar: de NETWORK-pagina (GLO), onder de BLE-vakken, in HOST-mode.
  - Gebruik: zet KNOB 1 op HOST, scan met KNOB 2 en kies met KNOB 3 een BLE MIDI-apparaat. Dat kan bijvoorbeeld een
    telefoon met een BLE MIDI-app zijn, een WIDI of een tweede FM-1 in DEVICE-mode. Verbind **niet**: alleen tijdens
    het scannen komen er metingen binnen.
  - Wat je ziet:
    - de lijn: de signaalsterkte van de laatste 96 berichten van dat apparaat;
    - S: de sterkte;
    - G en F: de twee delen van het ruwe RSSI-woord;
    - HAND: wat een besturing ervan zou krijgen (0–100 %, afgevlakt over het gemeten bereik).
  - Beweeg je hand bij de FM-1 en bij het apparaat. Kijk hoeveel S verandert en hoe rustig de lijn blijft. Kijk ook
    waar de antenne zit (waar je hand het meeste doet).
  - Niet op de FM-1 getest. Of S echt groter wordt bij een sterker signaal, moet de meting uitwijzen.
- **v0.3.1**: MIDI-pagina, externe klok en XG-controllers.
  - **MIDI-pagina**: druk GLO twee keer. GLO opent eerst NETWORK (BLE), dan MIDI, dan terug naar de folio.
    - KNOB 1: TRS IN aan of uit.
    - KNOB 2: USB MIDI uit, IN, OUT of IN + OUT.
    - KNOB 3: RX-kanaal (ALL of 1–16).
    - KNOB 4: TX-kanaal.
    - ALGORITHM zet het interne tempo.
    - SAVE bewaart deze instellingen.
  - **Externe klok**: een MIDI-klok die binnenkomt (USB, TRS of BLE, als die ingang aan staat) bepaalt altijd het
    tempo, boven het interne.
    - Hij volgt elke tel, zodat de spelers en de tempo-FX in de maat blijven. START begint de maat opnieuw.
    - Stopt de klok een seconde, dan speelt het interne tempo weer.
    - Op de pagina staat waar de klok vandaan komt ("TRS CLOCK (INT 120)").
  - **MIDI CC volgens Yamaha XG**, voor zover de FM-1 het heeft:

    | CC | Bestemming |
    | --- | --- |
    | 1 (modulatie) | LFO DEPTH |
    | 7 (volume) | VCA LEVEL |
    | 64 | SUSTAIN |
    | 71 | FILTER B (resonantie) |
    | 72 | RELEASE |
    | 73 | ATTACK |
    | 74 | FILTER A (cutoff) |
    | 75 | DECAY |
    | 76 | LFO RATE |
    | 77 | LFO DEPTH |
    | 91 | REVERB DRY/WET |
    | 93 | FX MIX |
    | 94 | FOLD DRY |
    | 120, 123 | alles uit |
    | 121 | pedaal los |
    | 16–19 (XG general purpose 1–4) | de vier folio-knoppen |
    | 80–83 (XG general purpose 5–8) | de SLOPE |
    | 20–24 | FX, zoals voorheen |

    Niet aanwezig: bank select, pan, expression, portamento, pitch bend, NRPN.
  - Niet op de FM-1 getest.
- **v0.3.0** (bevat ook v0.2.9, die niet apart is uitgekomen):
  - **SLOPE**: een tweede envelope, naar de slope-generatoren van Serge. Druk ENV twee keer (ADSR, dan SLOPE,
    dan terug naar de folio).
    - Knoppen: RISE, FALL, DEPTH, DEST.
    - RISE en FALL lopen van ~1 ms tot ~7 s.
    - DEPTH: 64 doet niets, lager duwt omlaag, hoger omhoog.
    - DEST kiest waar de SLOPE heen gaat, één van acht: FILTER A, FILTER B, FX A, FX B, FX C, FX MIX, FOLD DRIVE
      of ORGANISM. Bij het draaien verschijnt de naam.
    - ALGORITHM kiest hoe de SLOPE beweegt:
      - GATE: omhoog zolang je een toets houdt.
      - TRIGGER: één keer op en neer per noot.
      - CYCLE: gaat vanzelf op en neer.
      - FOLLOW: glijdt naar de toonhoogte van de laatste noot.
    - Scherm: een heuvel met een figuurtje op de plek waar de SLOPE nu is. Een pijp loopt naar het vat van DEST.
  - **PRESETS opnieuw ontworpen**: 128 klanken die alle 26 modellen, 21 FX, 9 filterwerelden en 4 reverbs gebruiken.
    - Een klank zet nu ook de reverb, de SLOPE en de spelers (SEQ en ARP, met hun engine).
    - 49 klanken spelen zelf zodra je een toets houdt, met CUBE DANCE, TONNETZ, DUAL ARP, CIRCLE ARP of de CODEX SEQ.
      Een klank zonder speler zet de speler uit.
  - Niet op de FM-1 getest.
- **v0.2.9**: twee nieuwe sequencers en een nieuwe arp. Je kiest ze met ALGORITHM, op de SEQ- of de ARP-pagina.
  - **CUBE DANCE** (Douthett & Steinbach). Knoppen: STEPS, RATE, VOICE, WANDER.
    - Drie stemmen dansen door de 24 majeur- en mineurdrieklanken en de 4 overmatige. Elke stap gaat één stem een
      halve toon.
    - De toets die je speelt trekt de dans naar akkoorden met die noot, zoals de Serge-toetssequencer.
    - WANDER 0 geeft een vaste loop. Hoe hoger WANDER, hoe vaker een stap opnieuw gelopen wordt.
    - Scherm: een rozet met 4 zonnen (de overmatige drieklanken) en 4 sterrenkringen.
  - **TONNETZ**. Knoppen: STEPS, RATE, VOICE, WORD.
    - Speelt neo-Riemann-transformaties als woord, één letter per stap.
    - WORD kiest het woord: PL, PR, LR, PLR, P L R, S, N of H.
    - Na STEPS stappen komt de loop terug bij het begin.
    - Een toets buiten het akkoord legt het begin op de drieklank van die toets.
    - Scherm: het rooster, het akkoord als driehoek, het pad erdoorheen.
  - **VOICE** (bij CUBE DANCE en TONNETZ): akkoord, akkoord met bas, alleen de stem die beweegt, of gebroken.
  - **DUAL ARP** (harmonisch dualisme, negatieve harmonie). Knoppen: MODE, RATE, AXIS, GATE.
    - Elke noot krijgt zijn spiegel rond de as tussen grondtoon en kwint: C E G wordt C Eb G.
    - MODE:
      - MIRROR: elke noot met zijn spiegel.
      - DUALISM: het akkoord omhoog, de spiegel omlaag.
      - SHADOW: alleen de spiegel.
      - TURN: de as schuift elke twee rondes een kwint op.
    - AXIS: tot 10 is de laagste gehouden noot de grondtoon; daarboven kies je een vaste toon.
  - Niet op de FM-1 getest.
- **v0.2.8**: alle 21 FX-hybrides nagelopen op bruikbare knopbereiken. TIME op de tempo-hybrides (CONSTELLATION,
  FRACTAL ECHO, MIRROR GATE) kiest nu uit zes muzikale stappen: 1/16, 1/8-triool, 1/8, 1/4-triool, gepunte 1/8, 1/4.
  Terugkoppeling begrensd zodat elke staart uitsterft (FRACTAL CHOIR, SHIMMER WELL, ROOT MEMORY en MERCURY ENGINE
  liepen boven halverwege vanzelf door). SHIMMER INTERVAL kiest kwart, kwint, octaaf, octaaf+kwint, twee octaven.
  GLASS CHORUS en RESONANT ENSEMBLE: de knoppen doen nu wat hun naam zegt (RATE/DEPTH/WIDTH). Alle bewegingen
  onder ~7 Hz (TAPE, HARMONIC, GLASS en GRAVITY haalden 17..25 Hz, een gejank). FRACTAL ECHO: STARS en FEEDBACK
  zijn over hun hele slag hoorbaar. TIME ALCHEMIST FREEZE maakt de korrels dichter en bevriest pas helemaal bovenin.
  Nieuwe test: elke knop van elke hybride, op 0 en 127, laat een staart achter die uitsterft en niets op de rail.
  Niet op de FM-1 getest.
- **v0.2.7**: minder CPU, zonder dat de klank van de modellen verandert (behalve de FOLD-noot hieronder): de FOLD
  rekent niet als DRY op 0 staat, en de sine fold gebruikt zijn dure deling (ADAA) alleen bij veel drive; de stemmen
  bewaren hun klank alleen voor ROSETTA CROSS-MOD als dat model speelt; de reverb rekent niet als hij helemaal droog
  staat; ROSETTA rekent uitgestorven modi niet meer; ROSETTA en HARMONIC FOLD zonder begrenzing per partiaal. Op de
  computer gemiddeld zo'n 2× minder per stem; de zwaarste blijven ROSETTA HARMONIC FOLD, MODAL ARCHITECTURE en
  ROSETTA. BLOOM MULTIPLIER is weer een echte plant naar de herbariumbladen: een knol, een krans bladeren, een stengel
  met knoppen en een waaier blauwe bloembladen in een kelk, die opengaat bij elke noot. Niet op de FM-1 gemeten.
- **v0.2.6**: een nieuw openingsscherm van ~8,5 s: een leren band met een goudlijn die zichzelf tekent, het boek
  dat opengaat, grote Voynich-letters die één voor één uit een vonkje verschijnen, VOYNICH CODEX dat zichzelf schrijft
  en een rank die langs de voet groeit. Na 6,8 s kun je het met een toets of knop overslaan. Tekeningen rustiger en
  beter geplaatst: geen tekening volgt nog de audiofase van de oscillator (die sprong elk beeld en maakte het
  glitchy), niets loopt meer over de tekst heen, FRACTAL PHASE (ringen netjes in ringen), BLOOM MULTIPLIER (een hele
  plant met een bloem die opengaat), CHEBYSHEV BLOOM, ROOT CHAOS en FOLD CASCADE opnieuw getekend; meer tekst op de
  pagina. Alleen op de computer bekeken.
- **v0.2.5**: het scherm als een bladzijde: niet alles in het midden. Planten (en ADSR, VCA, FOLD, ORGANISM) staan
  links of rechts naast een kolom tekst, de baden en filters onder een alinea, sterren, rozetten en FX in het midden
  met aantekeningen in de hoeken. In vier tekstregels staan de levende ligaturen van KNOB 1–4 (goud na het draaien).
  Rustiger: alles beweegt half zo snel, geen flikkerende sterren of stippen meer, de FX-energie wordt afgevlakt, de
  FX-atlas zonder overlappende namen. Lijnen sluiten aan bij modulatie: de buizen van BALNEA blijven op de rand van
  de poelen als die groeien en kloppen; de groene was van de bladeren loopt door. Alleen op de computer bekeken.
- **v0.2.4** voegt de branches samen: beta/0.1.9, experiment/serge-cross-multiply, beta/0.2.3 en
  experiment/voynich-reverb-layer (de tweede FX-laag REVERB, de de-click bij noot- en modelwissels, de FREEZE van
  INFINITE GARDEN die vasthoudt, het opstartboek). Waar beide hetzelfde deden is de nieuwste keuze genomen: de
  knoppen MIX-eerst (FX) en DRY-eerst / TYPE-laatst (FOLD) van beta/0.2.3, en zijn volume-afstemming van de modellen
  (niet die van de reverb-branch erbovenop, anders klinken ze dubbel zo luid). Op de computer getest; niet op de FM-1.
- **Nieuw in v0.1.8**: PRESETS met 128 samengestelde klanken (ook via MIDI program change), ALGORITHM kiest het model
  (op de FX-pagina de hybride, op de FILTER-pagina de wereld), het tempo op HOME + ALGORITHM, VCA LEVEL tot 4×. Op de
  computer getest: elke klank klinkt met een akkoord, geen klank zit aan de grens, twee cores gelijk. Alleen gemeten,
  niet beluisterd: of de klanken mooi zijn moet je horen.
- **Nieuw in v0.1.7**: het scherm als het manuscript (perkament, inkt, groene en blauwe was). Alleen op de computer
  bekeken. Het tekenen kost op de FM-1 meer tijd (elke lijn twee keer, de was rij voor rij): let in DIAG op UI MAX.
  Het geluid loopt apart en merkt daar niets van.
- **Nieuw in v0.1.6**: elk model heeft vier eigen knoppen (HERBARIUM: REACH WIND SEQ DEPTH STEP RATE; ASTRA: SERIES
  en SUB erbij; ROSETTA: DECAY erbij), geen koppelingen meer, en de naam van een knop staat even onderin als je
  draait. Op de computer getest: elke knop van alle 21 modellen en van alle negen FX-hybrides verandert de klank. Op de
  FM-1 nog niet.
- **Nieuw in v0.1.5**: het filter (vijf werelden) en ORGANISM, met hun tekeningen. Op de computer getest: elke wereld
  klinkt over zijn knoppen en blijft binnen bereik, LIVING wordt donkerder bij een lage cutoff en HP is helderder dan LP,
  FORMANT maakt andere klinkers, elke ORGANISM-knop verandert de klank, alles tegelijk op vol blijft begrensd in elke
  wereld, en twee cores blijven gelijk. **Niet op de FM-1 getest**, en alleen gemeten, niet beluisterd. Let op de CPU
  bij FORMANT (drie filters per stem) en met ORGANISM aan.
- **v0.1.4 draait op een FM-1** (8 december, bevestigd door de gebruiker), de eerste die op het apparaat bevestigd is.
- **Nieuw in v0.1.4**: de oscillator-architectuur: 17 nieuwe modellen, de FOLD-module (tien folds) en hun
  tekeningen. Op de computer getest: elk model klinkt bij alle knopstanden en bij lage en hoge noten, blijft binnen
  bereik, zit in de buurt van de andere qua volume, elke knop verandert de klank, elke fold klinkt anders, ADAA is
  gladder dan de gewone fold, en twee cores blijven bit voor bit gelijk (ook met een fold en FX aan). **Niet getest**:
  alles op de FM-1, en hoe ze klinken (alleen gemeten, niet beluisterd). Let op de CPU bij ROSETTA HARMONIC FOLD,
  MODAL ARCHITECTURE en TUBE NETWORK. Een oud bewaard folionummer kan na deze update op een ander model uitkomen.
- **Nieuw in v0.1.3**: de FX-atlas (negen hybrides in zeven werelden, één gedeelde delay-buffer) en MIDI CC. Op de
  computer getest: elke hybride blijft binnen bereik en is even luid als droog, FREEZE houdt vast, de harmonizer
  transponeert echt, wisselen gebeurt zonder klik, en twee cores blijven gelijk met FX aan. Op de FM-1 nog niet: let
  op de CPU (GLO-pagina), vooral bij FRACTAL CHOIR, INFINITE GARDEN en LIQUID METAL.
- **Nog niet gebouwd**: ADSR/LFO/SEQ als modulatiebron voor de FX-knoppen (een routeringspagina), en presets die
  meerdere FX-toestanden bewaren om tussen te morphen.
- **Nieuw in v0.1.2**: de modules ADSR, VCA, SEQ, ARP en LFO met hun pagina's. Op de computer getest (de envelope,
  de VCA, de LFO's, de ARP- en SEQ-volgorde op het tempo, twee cores gelijk met alles aan); op de FM-1 nog niet.
- **Nieuw in v0.1.1**: de folio's als tekeningen over het hele scherm. Ook dit is alleen op de computer bekeken;
  op de FM-1 kost het tekenen meer tijd dan het oude scherm (alleen het scherm, niet het geluid: dat loopt apart).
- **Eruit sinds v0.1.0**: de zeven klanken van LIMINAL en zijn FM-stem, de speelmodellen (ORBIT, MYCELIUM, FLUX,
  TOTEM), de modi (MATRIX, ECOSYSTEM; het gedrag is nu altijd: noten volgen de knoppen), de beeldwerelden en SYNAPTIC.
