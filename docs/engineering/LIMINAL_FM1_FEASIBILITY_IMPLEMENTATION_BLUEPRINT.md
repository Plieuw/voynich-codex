# LIMINAL — FM1 Feasibility & Implementation Blueprint
## Van multidimensionaal concept naar een werkelijk bespeelbaar instrument

**Status:** implementatieblauwdruk en gedeelde opdracht voor alle agents  
**Doelplatform:** M-VAVE Chocolate Plus FM-1, Felucca/AC79-platform  
**Primaire eis:** direct bespeelbaar, stabiel en muzikaal bruikbaar op de echte FM1-hardware  
**Relatie:** concretiseert het LIMINAL-werkdocument, de Reciprocal Instrument Philosophy, het World × Synthesis Universe, de Voynich World Family, de Physical Interface en het Playable Canvas.

> **Sophisticated in appearance. Effortless in play. Limitless in discovery.**

Dit document maakt onderscheid tussen (A) functies die de repository momenteel beschrijft als aanwezig, (B) ontwerpdoelen en (C) zaken die nog op echte hardware moeten worden gemeten. Een ontwerpvoorstel is nooit bewijs van implementatie of hardwarevalidatie.

---

## 1. Productbesluit

LIMINAL wordt gebouwd als één compacte, gedeelde instrumentengine met een rijke muzikale en visuele expressielaag. Het wordt nadrukkelijk geen verzameling afzonderlijke zware synthesizers en geen miniatuur-desktopcomputer.

De FM1 moet:
1. onmiddellijk muziek kunnen maken na het opstarten;
2. met de fysieke bediening intuïtief bespeelbaar blijven;
3. muzikale ontwikkeling en verrassingen bieden zonder de speler de controle te ontnemen;
4. lokaal blijven functioneren wanneer BLE of een peer wegvalt;
5. bij hoge belasting gecontroleerd vereenvoudigen in plaats van audio of bediening te laten vastlopen.

**Kernzin:** LIMINAL heeft een muzikale stem, geen agenda.

## 2. Geverifieerde repository-baseline versus open hardwarevragen

De README beschrijft momenteel onder meer:
- Felucca/AC79 als platformbasis.
- Een gedeelde eventlaag voor keyboard, USB MIDI en TRS MIDI.
- Een Morphic-engine met vijf dimensies: PITCH, TIMBRE, MOTION, RHYTHM en SPACE.
- Een twee-operator phase-modulation voice, Morphic Coupling en drie speelmodi.
- Twee-core voice rendering, met een CPU-guard die het aantal stemmen kan terugbrengen (tot vier) en later herstellen.
- Een visuele interface met CONSTELLATION, ORGANISM en TERRAIN.
- Een afzonderlijke BLE-build en een SYNAPTIC-ontwerprichting.

Dit zijn repository-beschreven eigenschappen. Ze zijn niet automatisch bewijs dat iedere build, alle BLE-routes of alle functies op iedere FM1-revisie zijn getest.

### Verplichte hardware-audit vóór uitbreiding

Meet en documenteer op minimaal één echte FM1, en waar mogelijk op beide bekende flashvarianten:

| Onderwerp | Te meten / vast te leggen |
|---|---|
| Chip/platform | Exacte SoC-revisie, klokconfiguratie en relevante board-identificatie |
| Audio | Sample rate, block size, callbackduur, worst-case deadline en underruns |
| CPU | Core-belasting per core, pieken en marge bij maximale huidige polyfonie |
| Polyfonie | Stemlimiet per character/mode en gedrag bij voice stealing |
| RAM | Vrije RAM, stackgebruik, buffers en piekgebruik |
| Flash | Beschikbare ruimte, settingsruimte, schrijfgrootte en herstelgedrag |
| Display | Resolutie, framebuffer-/tekenpad, verversingssnelheid en kosten van redraw |
| LEDs | Welke LEDs bestaan, welke individueel aanstuurbaar zijn en welke bestaande statusfuncties ze hebben |
| BLE | Central/Peripheral-rollen, gelijktijdigheid, verbindingen, latency, jitter en reconnect |
| MIDI | USB, TRS en BLE eventvolgorde, note-off betrouwbaarheid en kanaalgedrag |

Geen vaste nieuwe stemlimiet, animatiesnelheid, BLE-peerlimiet of geheugenbudget vastleggen voordat deze metingen bestaan.

**Auditoutput:** `docs/engineering/FM1_HARDWARE_PROFILE.md` met meetmethode, firmwarecommit, hardwarevariant, testcondities, ruwe waarden en conclusies.

## 3. Architectuur: één motor, gedeelde bouwstenen

Gebruik een gelaagde architectuur:

```
PHYSICAL INPUT / USB MIDI / TRS MIDI / BLE MIDI
                     |
              SHARED EVENT LAYER
                     |
       MORPHIC + WORLD INTERPRETATION
                     |
          MUSICAL BEHAVIOUR ENGINE
                     |
          BOUNDED PARAMETER / EVENT QUEUES
                     |
              SHARED DSP ENGINE
                     |
                AUDIO OUTPUT

Musical events / state snapshots
          |             |
     PLAYABLE CANVAS   LED / STATUS
          |
   MUSICAL MEMORY (save/load, buiten audio thread)

BLE / SYNAPTIC TRANSPORT blijft een afzonderlijke,
optionele laag en is nooit vereist voor lokaal spelen.
```

### 3.1 WORLD is geen aparte synthesizer

Een WORLD beschrijft een generatieve grammatica: hoe noten, timbre, beweging, ritme, resonantie en relaties zich gedragen. De wereld kiest en configureert gedeelde DSP-primitives; hij dupliceert niet de volledige audio-engine.

### 3.2 DSP-primitives: gefaseerd toevoegen

**Bestaande basis:** twee-operator phase modulation zoals door de huidige README beschreven.

**Eerste uitbreidingen, alleen na profiling:**
- eenvoudige waveshaping / saturatie;
- beperkte additive partials of een kleine vaste partial-bank;
- één of enkele goedkope resonatorstructuren;
- extra envelope/LFO-gedragingen die bestaande code kunnen hergebruiken;
- begrensde noise/transient excitation.

**Onderzoek / optioneel later:**
- waveguide- en delay-line-modellen;
- grotere modal banks;
- gekoppelde resonatornetwerken;
- complexere feedbackstructuren;
- uitgebreide physical modelling.

Elke primitive moet een duidelijke muzikale functie, vaste maximale toestand, cost estimate, aliasing-/stabiliteitsanalyse en fallback hebben. Geen primitive wordt toegevoegd alleen omdat een wereldnaam erom vraagt.

### 3.3 Acoustic Species

Een Acoustic Species is een compacte, reproduceerbare configuratie:
- wereld-ID en versie;
- character-/Morphic-configuratie;
- geselecteerde DSP-primitives;
- vaste parameterwaarden en begrensde koppelingen;
- seed en eventuele motiefdata;
- complexiteitsniveau.

Een Species moet binnen de bestaande instrumentbediening bespeelbaar blijven.

## 4. Acht dimensies zonder acht extra bedieningselementen

De acht conceptuele dimensies zijn interne beschrijvingen, geen acht nieuwe knoppen of acht gelijktijdige zware DSP-processen:

| Conceptuele dimensie | Vertaling op FM1 |
|---|---|
| WORLD | Generatieve grammatica / Acoustic Species |
| MATTER | Primair via TIMBRE; spectrum en resonantie |
| LIFE | Primair via MOTION; envelope- en modulatiegedrag |
| PHYSICS | Morphic Coupling en gekozen DSP-primitives |
| TIME | RHYTHM, ALGORITHM-tempo en bestaande tijdsstructuren |
| TOPOLOGY | Stemrelaties, speelmodel en begrensde eventstructuren |
| GESTURE | Toetsaanslag, velocity indien beschikbaar, envelope en articulatie |
| SPACE | SPACE-dimensie en stereoplaatsing |

De vijf Morphic-dimensies blijven de concrete muzikale interface. De vier encoders behouden hun vaste performance-mapping:

- KNOB 1 — TIMBRE / MATERIE
- KNOB 2 — MOTION / LEVEN
- KNOB 3 — RHYTHM / PULSE
- KNOB 4 — SPACE / WERELD

PITCH blijft primair via toetsen en octaafbediening bespeelbaar. MASTER blijft mastervolume. De bestaande ALGORITHM-, HOME-, SELECT-, PRESETS-, GLO- en SAVE-workflows blijven behouden zoals beschreven in de Physical Interface-specificatie. Verander geen fysieke combinaties zonder expliciete ontwerpbeslissing en hardwarevalidatie.

## 5. Musical Behaviour Engine: kleine, begrensde autonomie

De Behaviour Engine maakt geen audio en draait niet in de audiocallback. Hij stelt muzikale events of parameterdoelen voor via begrensde queues.

### Inputs
- recente lokale muzikale events;
- actuele Morphic-toestand;
- actieve wereld / Acoustic Species;
- compacte motiefcontext;
- expliciete spelerhandelingen;
- optionele, gevalideerde peer-events.

### Eerste gedragingen
1. REPEAT — herkenbaar motief hernemen.
2. ANSWER — eenvoudig antwoord binnen actuele muzikale context.
3. VARIATE — kleine ritmische of articulatorische variant.
4. DRIFT — langzame, begrensde parameterbeweging.
5. BRANCH — een motief in één beperkte richting ontwikkelen.
6. REST — ruimte laten en activiteit terugnemen.

Autonomie is uitnodigend, nooit dwingend. Geen ongevraagde grote sprongen in volume, register of klank. De speler kan altijd direct verder spelen en de ontwikkeling negeren of terugsturen.

### Determinisme
Gebruik reproduceerbare seeds voor gegenereerde structuren. Beperk event-rate, motieflengte, branch depth en actieve voorstellen. Voorkom zelf-opwekkende eventloops met source-ID, event-ID, origin/transform metadata en expiry/TTL waar nodig.

## 6. Musical Memory Garden: metadata, geen sampler

Begin met compacte gegevens, niet met audio-opnames:
- Species/world-ID en versie;
- seed;
- character, mode en Morphic-levels;
- tempo en coupling;
- geselecteerde motief-/ritmische cellen;
- lineage / herkomst van crossbreeding;
- optionele korte metadata over speelgebaar.

Sla geen volledige MIDI-eventgeschiedenis standaard permanent op. Bewaren is selectief en door de speler geïnitieerd via SAVE. Gebruik versieerbare records, valideer bij laden en behoud compatibiliteit met bestaande opgeslagen instellingen. Schrijf flash buiten audio- en realtimepaden; onderzoek schrijffrequentie en slijtage.

**MVP:** eerst één betrouwbare save/load van een Species-state met seed. Motiefgeheugen en lineage volgen pas daarna.

## 7. Playable Canvas en lichttaal

Behoud de drie bestaande visuele perspectieven:
- CONSTELLATION — relaties, banen en knooppunten.
- ORGANISM — membranen, groei en ademende contouren.
- TERRAIN — diepte, contouren en stroming.

De stijl blijft organisch, mysterieus, excentriek, botanisch, geometrisch en verfijnd. Geen cartoonwezens, candy-kleuren, confetti of letterlijk nautisch thema. De ontdekkingsmetafoor gaat over nieuwsgierigheid en keuzevrijheid, niet over een letterlijke zeevaartwereld.

### Renderingstrategie
- Hergebruik het bestaande display- en gfx-pad.
- Teken eenvoudige lijnen, bogen, punten, contouren en kleine vormen.
- Gebruik vaste maxima voor objecten, segmenten, vertakkingsdiepte en redraw-werk.
- Werk met state snapshots of begrensde eventqueues; de UI leest geen gedeelde audio-state zonder veilige overdracht.
- Geen dynamische allocatie per frame.
- Geen onbegrensde fractal-/L-system-recursie.
- Redraw alleen bij relevante veranderingen of op een gemeten, begrensde frequentie.
- Verminder eerst decoratieve details en bewegingsfrequentie bij belasting.

### LEDs
De exacte LED-mogelijkheden moeten eerst in de hardware-audit worden vastgesteld. Behoud alle bestaande statusbetekenissen (waaronder core- en BLE-status). Voeg alleen causale, subtiele feedback toe als een LED aantoonbaar onafhankelijk aanstuurbaar is. Anders gebruikt LIMINAL de bestaande status-LEDs en display. Geen willekeurige showverlichting.

## 8. SYNAPTIC: realistische transportstappen

BLE MIDI en logisch meshgedrag zijn verschillende zaken. BLE MIDI biedt op zichzelf geen algemeen relay-mesh.

Volgorde:
1. lokale input/output en note-off betrouwbaarheid;
2. één BLE MIDI-link, DEVICE ↔ HOST;
3. disconnect/reconnect en peer-note cleanup;
4. twee-FM1 DUET met eenvoudige PLAY en CALL/RESPONSE;
5. uitwisseling van begrensde muzikale metadata;
6. pas daarna onderzoek naar meerdere gelijktijdige links, GATT control-plane en relay.

De huidige README noemt de BLE-build afzonderlijk en vermeldt dat LIMINAL zelf nog op hardware getest moet worden. Behandel BLE/SYNAPTIC daarom als experimenteel totdat de tests per stap zijn afgetekend. Een telefoon/computer-bridge mag een optionele uitbreiding zijn, geen stilzwijgende vereiste voor lokale speelbaarheid.

## 9. Resource policy en degradatie

Gebruik drie interne niveaus:

| Niveau | Inhoud |
|---|---|
| SEED | Eén wereld, bestaande DSP-basis, directe bediening, eenvoudige UI |
| GROWTH | Enkele extra primitives, beperkte Behaviour Engine, motiefgeheugen |
| ECOSYSTEM | Meer gekoppelde werelden, crossbreeding, peer-interactie en rijkere Canvas |

Dit zijn runtime-/buildprofielen, geen extra gebruikersmenu's.

De CPU-guard mag niet worden omzeild. Integreer nieuwe DSP-kosten in bestaande voice-budgettering. De exacte degradatievolgorde moet worden getest, maar de prioriteit is:

1. correcte audio, timing en note-off;
2. directe fysieke bediening en lokale MIDI;
3. kernsynthese en actieve stemmen;
4. eenvoudige muzikale gedragingen;
5. BLE/SYNAPTIC extra's;
6. visuele details en decoratieve animatie.

Als het systeem onder druk komt, worden eerst visuele details, autonome activiteit en optionele DSP-lagen verminderd. Geen enkele fallback mag vastzittende noten veroorzaken.

## 10. Realtime- en betrouwbaarheidseisen

Voor alle agents gelden deze harde regels:
- Geen malloc/free, file I/O, logging met blocking gedrag, BLE, displaywerk of locks met onbegrensde wachttijd in de audio callback.
- Geen netwerkcallback die rechtstreeks audio-state muteert.
- Gebruik vaste buffers, bounded queues en atomische/veilige snapshots waar passend.
- Note-off, all-notes-off, voice reclamation en panic/recovery blijven expliciet getest.
- Alle eventstromen hebben begrensde capaciteit en een gedocumenteerde overflowstrategie.
- Voorkom feedbackloops en dubbele eventverwerking.
- De lokale performance mag niet afhangen van BLE, UI-refresh of memory writes.
- Houd de bestaande single-/dual-core fallback en CPU guard intact.

## 11. Agent work packages

Iedere agent werkt op een afgebakend onderdeel en rapporteert code, tests, resourcekosten en open risico's. Geen agent mag de fysieke bediening of gedeelde eventstructuur stilzwijgend wijzigen.

### A. Firmware / Platform agent
- Leg exacte FM1 hardwarevarianten en platformconfiguratie vast.
- Meet RAM, flash, corebelasting en audio timing.
- Controleer dual-core fallback en CPU guard.
- Lever `FM1_HARDWARE_PROFILE.md` en reproduceerbare meetinstructies.

### B. DSP agent
- Profile de bestaande voice als baseline.
- Maak een primitive interface met vaste state en expliciete cost.
- Implementeer maximaal één goedkope uitbreiding tegelijk.
- Vergelijk output, aliasing, CPU en polyfonie met baseline.
- Geen grote engine rewrite zonder benchmark en luistertest.

### C. Musical Behaviour / World agent
- Definieer compacte World grammars en Acoustic Species schema.
- Begin met HERBARIUM, TESLA en MYCELIUM als duidelijk verschillende prototypes.
- Implementeer eerst REPEAT, ANSWER en VARIATE als begrensde eventvoorstellen.
- Lever deterministische host-tests voor seeds, event-rate, TTL en feedbackpreventie.

### D. UI / Canvas agent
- Hergebruik bestaande gfx- en displayfuncties.
- Maak één statische en één event-reactieve proef per visuele wereld.
- Meet redrawkosten en RAM.
- Houd de visuele stijl conform Visual Language Archive en moodboard.
- UI mag audio-thread niet blokkeren.

### E. Memory / Storage agent
- Inventariseer bestaand SAVE-formaat en vrije opslag.
- Specificeer versieerbaar Species-record.
- Test corrupte, oude en gedeeltelijke records.
- Schrijven uitsluitend buiten realtimepaden.

### F. BLE / SYNAPTIC agent
- Valideer eerst de afzonderlijke BLE-build op echte hardware.
- Test één link, note-on/off, reconnect en peer cleanup.
- Scheid MIDI-transport van SYNAPTIC control metadata.
- Rapporteer aantoonbare linklimieten; claim geen mesh zonder werkende relaytests.

### G. Integration / QA agent
- Houd een feature matrix bij: proposed / implemented / host-tested / hardware-tested.
- Test regressies op elke integratiestap.
- Bewaak fysieke mappings, note-off en CPU guard.
- Lever één reproduceerbaar release- en recoverypad.

## 12. Acceptatiecriteria per release

Een release mag pas als speelbaar worden aangemerkt wanneer:
- firmware start betrouwbaar op de beoogde FM1-variant;
- toetsen, encoders, bestaande combinaties en SAVE zich correct gedragen;
- note-on/off, all-notes-off en voice stealing host- en hardwaretests doorstaan;
- geen audio-underruns optreden in de vastgelegde testmatrix;
- CPU/RAM binnen de gemeten budgetten blijven;
- BLE-falen geen lokale performance schaadt;
- UI-belasting geen audiofouten veroorzaakt;
- bestaande settings veilig worden geladen of gemigreerd.

Gebruik expliciete labels:
- **PROPOSED** — ontwerpidee, nog niet gebouwd.
- **IMPLEMENTED** — code aanwezig.
- **HOST-TESTED** — geautomatiseerde tests geslaagd.
- **HARDWARE-TESTED** — getest op genoemde FM1-revisie met commit en testcondities.
- **RELEASE-READY** — alle relevante criteria afgetekend.

## 13. Gefaseerde roadmap

| Fase | Resultaat | Exit-gate |
|---|---|---|
| 0. Baseline | Hardwareprofiel en regressietests | Metingen reproduceerbaar |
| 1. Species MVP | Wereldconfiguratie stuurt bestaande synth | Direct bespeelbaar, geen regressie |
| 2. Primitive MVP | Eén extra goedkope DSP-primitive | CPU/polyfonie en audio getest |
| 3. Behaviour MVP | Repeat, Answer, Variate | Begrensd, deterministisch, speler houdt controle |
| 4. Canvas MVP | Event-reactieve visuele feedback | Redrawkosten gemeten, audio geïsoleerd |
| 5. Memory MVP | Species seed save/load | Opslag veilig en versieerbaar |
| 6. BLE DUET | Eén peer, betrouwbare note lifecycle | Hardwaretest op twee apparaten |
| 7. Ecosystem | Crossbreeding en uitgebreidere interactie | Alleen binnen bewezen resourcebudget |

Elke fase levert een zelfstandig bruikbare firmware op. Geen fase vereist dat de volledige eindvisie al bestaat.

## 14. Besluiten die agents niet zelfstandig mogen veranderen

1. De FM1 blijft een direct bespeelbaar instrument; geen desktopachtige workflow.
2. De bestaande fysieke controls en hun primaire mappings blijven behouden.
3. De vijf Morphic-dimensies blijven de directe muzikale basis.
4. De acht conceptuele dimensies zijn geen acht extra gebruikersknoppen.
5. Wereldgrammatica's configureren gedeelde primitives; geen duplicatie van volledige engines per wereld.
6. Audio en note-off hebben prioriteit boven UI, BLE, geheugen en autonomie.
7. Geen ongevalideerde claims over polyfonie, LEDs, BLE-mesh, CPU-ruimte of hardwarecompatibiliteit.
8. De visuele art direction blijft verfijnd, organisch, mysterieus en speels — niet kinderlijk of gimmicky.
9. De speler behoudt altijd de creatieve autoriteit.
10. Iedere belangrijke uitbreiding moet meetbaar, terugschakelbaar en afzonderlijk testbaar zijn.

---

## 15. Eerste concrete taken

**Eerstvolgende sprint:**
1. Maak de hardware-audit en leg de baseline vast.
2. Voeg een regressietest toe voor de huidige audio-/eventlaag en note-off lifecycle.
3. Definieer het compacte World/Species-configuratieschema zonder DSP-uitbreiding.
4. Maak HERBARIUM, TESLA en MYCELIUM als drie parameterconfiguraties op de bestaande synth.
5. Meet het verschil; voeg pas daarna één DSP-primitive toe.

**Niet doen in deze sprint:** volledige mesh-routing, zware physical modelling, uitgebreide autonome sequencing, complexe 3D-graphics of nieuwe fysieke knopcombinaties.

**Definition of done:** de FM1 voelt direct als LIMINAL, blijft betrouwbaar bespeelbaar en laat zien dat een grotere muzikale wereld kan ontstaan uit kleine, goed gekozen regels.
