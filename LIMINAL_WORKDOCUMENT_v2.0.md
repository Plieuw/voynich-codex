# FM1 — LIMINAL
## Werkdocument v2.0
### Morphic Keyboard + SYNAPTIC Full Mesh Musical Playground

**Doelgroep:** firmware-, DSP-, BLE-, UI- en architectuuragents  
**Status:** conceptuele productspecificatie  
**Versie:** 2.0

---

## 1. Visie

LIMINAL is geen traditionele synthesizer met een scherm vol virtuele knoppen. Het is een experimenteel, expressief en veranderlijk muzikaal instrument.

Het volledige display wordt gebruikt als een visuele ruimte waarin muzikale toestanden, relaties, bewegingen en interacties zichtbaar worden. De fysieke bediening van de FM1 blijft de directe interface.

Het keyboard wordt een multidimensionaal speeloppervlak. Meerdere FM1-apparaten kunnen vervolgens samen één groter muzikaal ecosysteem vormen.

**Kernprincipes:**
- Speelbaarheid en ontdekking boven traditionele synthlogica.
- Geen virtuele knoppen op het display.
- Het keyboard kan meerdere muzikale dimensies tegelijk beïnvloeden.
- Eén FM1 moet zelfstandig volledig bruikbaar blijven.
- Twee FM1's moeten al een betekenisvolle samenwerking mogelijk maken.
- Iedere deelnemer kan initiëren, reageren en transformeren.
- Netwerk- en grafische processen mogen de audiothread nooit blokkeren.

## 2. Morphic Keyboard

Het keyboard wordt niet uitsluitend als een rij toonhoogtes behandeld. Het is een speeloppervlak met vijf muzikale dimensies.

### 2.1 De vijf dimensies

| Dimensie | Betekenis | Mogelijke functies |
|---|---|---|
| PITCH | Harmonische identiteit | Toonhoogte, toonladder, intervallen, microtonaliteit, akkoorden |
| TIMBRE | Klankidentiteit | Klankkleur, resonantie, physical modeling, spectrale eigenschappen |
| MOTION | Verandering door de tijd | Vibrato, glissando, modulatie, chaotische beweging |
| RHYTHM | Tijdstructuur | Patronen, gates, sequencerbeweging, polymetriek, accenten |
| SPACE | Ruimtelijke identiteit | Stereo, ruimtelijke beweging, stemrelaties en effectinteractie |

### 2.2 Zones en combinaties

De dimensies hoeven niet permanent aan vaste fysieke toetsgebieden vast te zitten.

- Toetsgroepen kunnen dynamisch worden toegewezen.
- Zones mogen overlappen.
- Eén toets kan meerdere dimensies tegelijk beïnvloeden.
- De betekenis kan veranderen afhankelijk van speelmodus en muzikale context.
- Toetscombinaties kunnen complexe muzikale relaties activeren.

### 2.3 Morphic Coupling

Morphic Coupling verbindt meerdere dimensies:

- **Pitch + Timbre:** toonhoogte beïnvloedt klankidentiteit.
- **Pitch + Motion:** melodische beweging stuurt expressieve modulatie.
- **Pitch + Rhythm:** toonkeuze en timing vormen samen een frase.
- **Timbre + Space:** klankkleur beïnvloedt ruimtelijke positie.
- **Motion + Rhythm:** modulatie en ritmische puls worden één gebaar.
- **All Dimensions:** één handeling kan een complete muzikale toestand laten evolueren.

### 2.4 Speelmodi

- **MATRIX:** directe toegang tot meerdere dimensies.
- **MORPH:** vloeiende overgangen tussen muzikale toestanden.
- **ECOSYSTEM:** het keyboard beïnvloedt en wordt beïnvloed door andere stemmen of apparaten.

### 2.5 Speelkarakters

- **Organism:** organische evolutie.
- **Pulse:** ritmische beweging.
- **Dream:** zwevende, diffuse relaties.
- **Chaos:** gecontroleerde instabiliteit.
- **Resonance:** onderlinge afstemming en versterking.

---

## 3. SYNAPTIC PLAYGROUND

SYNAPTIC maakt van meerdere FM1's een collectief instrument.

Het uitgangspunt is één FM1 per deelnemer.

### 3.1 Schaalbaarheid

| Configuratie | Concept |
|---|---|
| DUET — 2 nodes | Volledige wederzijdse interactie |
| TRIALOGUE — 3 nodes | Extra relationele dimensie |
| ECOSYSTEM — 4+ nodes | Parallelle interacties en gedeelde structuren |

Iedere FM1 blijft autonoom bespeelbaar.

Iedere node kan:
- Eigen muzikale events genereren.
- Naar andere nodes luisteren.
- Muzikale informatie ontvangen.
- Ontvangen materiaal transformeren.
- Events terugsturen.
- Met meerdere peers tegelijk interageren, voor zover de hardware dit ondersteunt.

Er zijn geen permanente muzikale master- of slave-rollen.

### 3.2 Per-peer instellingen

Iedere deelnemer kan per andere node instellen:

- **SEND:** welke informatie wordt verstuurd.
- **RECEIVE:** welke informatie wordt ontvangen.
- **INFLUENCE:** hoeveel invloed de andere node op het lokale instrument heeft.

### 3.3 Interactievormen

- **ECHO:** spiegelen, herhalen, transponeren of harmoniseren.
- **MUTATION:** wederzijdse klank- en modulatiebeïnvloeding.
- **GRAFT:** tijdelijk eigenschappen van een andere node overnemen.
- **CALL & RESPONSE:** muzikale vraag-en-antwoordinteractie.
- **FUSION:** bijdragen vormen een gedeelde muzikale structuur.
- **COLLECTIVE:** meerdere nodes beïnvloeden één gemeenschappelijk proces.
- **CASCADE:** events worden doorgegeven en eventueel getransformeerd.

---

## 4. Harde netwerkeis: Logical Full Mesh

**Iedere node moet iedere andere node logisch kunnen bereiken, ongeacht zijn positie in de fysieke verbindingsketen.**

Dit is een harde architectuureis.

Voorbeeld:

`A — B — C — D`

A moet D kunnen bereiken, ook als er geen directe radioverbinding tussen A en D bestaat.

Dit kan via routing of relay. Een tussenliggende node hoeft het event niet muzikaal te transformeren.

### 4.1 Architectuurregels

1. Iedere node heeft een unieke identiteit.
2. Iedere node kan als bron, bestemming of relay functioneren.
3. Communicatie is wederkerig.
4. Geen permanente master/slave-structuur.
5. Een eventuele technische synchronisatiecoördinator heeft geen creatieve autoriteit.
6. Meerdere gesprekken kunnen parallel plaatsvinden.
7. Het wegvallen van één node mag de overige sessie niet blokkeren.
8. Relay mag plaatsvinden zonder muzikale transformatie.
9. Logische bereikbaarheid wordt gescheiden van fysieke transportverbindingen.

Een logisch full mesh betekent dus niet automatisch dat elk apparaat rechtstreeks via BLE met elk ander apparaat verbonden moet zijn.

### 4.2 Synaptic Router

De Synaptic Router beheert:

- Discovery.
- Unieke node-ID's.
- Peer-adressering.
- Routing en relay.
- Routeverversing.
- Reconnect.
- Failover.
- Duplicaatdetectie.
- Event-expiratie.
- Sessiestatus.

### 4.3 Synaptic Awareness

Het volledige display kan de netwerkrelaties als een levende netwerkkaart weergeven.

De gebruiker ziet:
- Welke nodes actief zijn.
- Welke nodes bereikbaar zijn.
- Welke verbindingen direct of gerouteerd zijn.
- Welke muzikale functies een peer aanbiedt.
- Welke interacties actief zijn.
- Welke events door het netwerk bewegen.
- Wanneer een node wegvalt of terugkeert.

---

## 5. BLE MIDI en transportarchitectuur

BLE MIDI is geschikt voor standaard MIDI-informatie, maar biedt op zichzelf geen onbeperkt mesh-netwerk.

Daarom wordt de logische netwerkarchitectuur gescheiden van het fysieke transport.

### 5.1 Voorgestelde taakverdeling

**BLE MIDI**
- MIDI-noten.
- Note-off.
- CC.
- Eventueel clock- en performance-informatie.

**BLE GATT control-plane**
- Discovery.
- Node-identiteit.
- Sessies.
- Capabilities.
- Routingmetadata.
- SYNAPTIC-specifieke events.

**Synaptic Router**
- Logische bestemming.
- Relay.
- Routebeheer.
- Failover.

**Transport Adapter**
- Abstractielaag tussen de hogere softwarelagen en BLE.

### 5.2 Verplichte hardware-audit

De volgende punten moeten op de daadwerkelijke FM1-hardware worden onderzocht:

- Welke BLE-chipset en stack worden gebruikt?
- Welke Central- en Peripheral-rollen zijn beschikbaar?
- Kunnen Central en Peripheral tegelijkertijd actief zijn?
- Hoeveel gelijktijdige verbindingen zijn stabiel haalbaar?
- Wat zijn de praktische latency, jitter en throughput?
- Is relay-routing op de FM1 haalbaar?
- Hoe gedraagt het systeem zich bij reconnect?
- Kunnen BLE MIDI en GATT gelijktijdig betrouwbaar functioneren?

Een telefoon of computer als optionele bridge mag later worden onderzocht, maar mag geen vereiste zijn voor een DUET met twee FM1's.

---

## 6. Eventmodel en betrouwbaarheid

Gebruik een expliciet eventmodel voor communicatie tussen nodes.

Een event bevat minimaal:

| Veld | Functie |
|---|---|
| Event-ID | Unieke identificatie |
| Source-ID | Oorspronkelijke node |
| Destination | Node, groep of broadcast |
| Eventtype | Bijvoorbeeld note, phrase, morph of rhythm |
| Payload | Muzikale inhoud |
| Timing | Tijdreferentie indien nodig |
| Hop/transform-info | Relay- en transformatiegegevens |
| TTL/expiry | Maximale levensduur |

### 6.1 Feedbackpreventie

- Verwerk hetzelfde event niet meerdere keren.
- Gebruik unieke event-ID's.
- Beperk relay-hops.
- Gebruik een vervaltijd.
- Maak onderscheid tussen doorsturen en opnieuw genereren.
- Voorkom oneindige echo- en feedbackloops.

### 6.2 Note-off en stembeheer

Betrouwbare MIDI-verwerking is essentieel.

Ontwerp expliciet voor:
- Note-off.
- Voice allocation.
- Voice stealing.
- Packet loss.
- Timeouts.
- Reconnect.
- Herstel van vastgelopen stemmen.

Een weggevallen peer mag geen blijvende noten of vastgelopen stemmen veroorzaken.

---

## 7. Collectieve muzikale functies

**Shared Morphic Keyboard**

Een speler kan een muzikale dimensie beïnvloeden die door andere nodes wordt gebruikt.

**Collective Memory**

Het netwerk bewaart geselecteerde motieven, patronen, gebaren en morph-toestanden.

**Collective Evolution**

Muzikale structuren evolueren door bijdragen van meerdere deelnemers.

**Peer-specific Influence**

De gebruiker bepaalt per peer welke dimensies mogen worden beïnvloed.

**Local Autonomy**

De lokale bespeelbaarheid blijft altijd behouden, ook wanneer het netwerk uitvalt.

---

## 8. Softwarearchitectuur

Voorgestelde softwarelagen:

| Laag | Verantwoordelijkheid |
|---|---|
| Input Layer | Fysieke bediening en speelgebaren |
| Morphic Engine | Vijf dimensies, zones en coupling |
| Musical Event Bus | Interne muzikale eventstroom |
| Synaptic Router | Identiteit, routing, relay en failover |
| Transport Adapter | BLE MIDI en GATT |
| Musical Interaction Engine | ECHO, MUTATION, GRAFT en collectieve logica |
| Visual Engine | Full-screen UI en netwerkvisualisatie |

### Realtime-regel

Netwerk, discovery, routing en rendering mogen de audiothread nooit blokkeren.

Gebruik begrensde queues, veilige eventoverdracht en prioriteit voor kritieke MIDI-events zoals note-off.

---

## 9. Ontwikkelfasen

### Fase 0 — Hardware-audit
BLE-chipset, stack, rollen, connecties, latency en throughput vaststellen.

### Fase 1 — DUET-transport
Twee FM1's ontdekken elkaar en wisselen bidirectioneel MIDI uit.

### Fase 2 — SYNAPTIC-protocol
Node-ID, event-ID, GATT control-plane, capabilities, deduplicatie en expiry.

### Fase 3 — DUET-interactie
ECHO, CALL & RESPONSE en per-peer SEND/RECEIVE/INFLUENCE.

### Fase 4 — Full Mesh-logica
Drie of meer nodes, routing, relay, parallelle gesprekken en failover.

### Fase 5 — Morphic-integratie
Keyboarddimensies, coupling en collectieve expressieve interacties.

### Fase 6 — Ecosystem en stresstests
Grotere groepen, reconnect, packet loss, eventbelasting, latency en audiostabiliteit.

---

## 10. Acceptatiecriteria

De implementatie is pas geslaagd wanneer:

- Twee FM1's zonder extra apparatuur een bruikbare DUET kunnen vormen.
- Beide apparaten zelfstandig events kunnen initiëren.
- Beide apparaten op elkaar kunnen reageren.
- Iedere node iedere andere node logisch kan adresseren.
- Bereikbaarheid niet beperkt is tot aangrenzende apparaten in een keten.
- Relay mogelijk is waar directe verbinding ontbreekt, indien de hardwarearchitectuur dit ondersteunt.
- Meerdere interacties parallel kunnen plaatsvinden.
- Het wegvallen van een node de overige sessie niet onnodig blokkeert.
- Duplicaten en feedbackloops worden beheerst.
- Note-off en voice-herstel betrouwbaar blijven.
- Iedere node lokaal bespeelbaar blijft.
- Per-peer SEND, RECEIVE en INFLUENCE beschikbaar zijn.
- Netwerk- en grafische taken geen audio-dropouts veroorzaken.

---

## 11. Open vragen voor de agents

1. Welke BLE-chipset en stack worden gebruikt in de relevante FM1-varianten?
2. Welke Central/Peripheral-rollen zijn mogelijk?
3. Kunnen beide rollen gelijktijdig actief zijn?
4. Hoeveel gelijktijdige peers zijn realistisch?
5. Is een directe full mesh technisch haalbaar of is relay nodig?
6. Welke informatie hoort bij BLE MIDI en welke bij GATT?
7. Welke synchronisatiestrategie is nodig?
8. Hoe wordt een technische coördinator vervangen?
9. Hoe worden note-off, voice stealing en packet loss afgehandeld?
10. Welke maximale groepsgrootte en hoplimiet zijn haalbaar?
11. Hoe wordt logische full-mesh-bereikbaarheid gegarandeerd zonder directe verbinding tussen ieder paar nodes?

---

## 12. Samenvatting van de harde producteisen

LIMINAL moet aanvoelen als een levend, expressief instrument.

Het Morphic Keyboard maakt van het klavier een multidimensionale speelruimte. SYNAPTIC maakt van meerdere FM1's een collectief instrument waarin iedere deelnemer gelijkwaardig kan initiëren, luisteren en reageren.

De belangrijkste netwerkregel:

**Iedere node moet iedere andere node logisch kunnen bereiken.**

De implementatie mag directe verbindingen, routing of relay gebruiken, maar mag niet vastzitten aan een lineaire keten.

Twee apparaten moeten al een betekenisvolle eerste ervaring bieden. Verdere opschaling wordt gebouwd op basis van gemeten hardwaremogelijkheden.

**Dit document is de gedeelde conceptuele basis voor alle firmware-, DSP-, BLE-, UI- en architectuuragents.**

Technische aannames moeten expliciet worden gemarkeerd en op de hardware worden geverifieerd.


---

# 13. Creatieve review van de huidige implementatie

**Doel van deze sectie:** de huidige repository beoordelen vanuit de oorspronkelijke artistieke visie. Deze review is bedoeld als gedeelde richting voor alle agents. Het is geen vervanging van de technische specificaties hierboven.

## 13.1 Huidige stand — wat er al vorm krijgt

De repository heeft inmiddels een herkenbare eigen identiteit en is verder dan alleen een concept. De eerste Morphic-architectuur, speelmodellen, visuele werelden en SYNAPTIC-netwerklogica vormen een bruikbare basis.

De huidige implementatie/documentatie bevat onder meer:

- Vijf muzikale dimensies: PITCH, TIMBRE, MOTION, RHYTHM en SPACE.
- De modi MATRIX, MORPH en ECOSYSTEM.
- Vijf speelmodellen: KEYS, ORBIT, MYCELIUM, FLUX en TOTEM.
- Drie visuele werelden: CONSTELLATION, ORGANISM en TERRAIN.
- SYNAPTIC-routering, node-identiteiten, events, deduplicatie, TTL en peer-instellingen.
- Acht beschreven interactievormen.

Dit is een sterke stap: het concept begint zich te vertalen naar concrete muzikale en softwarematige structuren.

## 13.2 Creatieve beoordeling van de speelmodellen

### TOTEM — hoogste creatieve potentie

TOTEM verdient bijzondere aandacht. Een toetsdruk die een blijvend muzikaal object creëert, maakt van het keyboard geen gewone noot-invoer maar een omgeving die de speler opbouwt en bewoont.

Ontwikkel dit verder als een levend patchsysteem:
- Een lage toets kan een drone of harmonische grondtoon achterlaten.
- Een middentoets kan een ritmische cel of bewegend patroon worden.
- Een hoge toets kan een melodische of harmonische structuur toevoegen.
- Objecten kunnen elkaar beïnvloeden zonder dat de speler iedere relatie expliciet programmeert.
- Objecten kunnen langzaam veranderen, uitdoven, muteren of tijdelijk eigenschappen van elkaar overnemen.

Belangrijk: maak de relaties muzikaal betekenisvol en hoorbaar. Een drone die alleen blijft klinken is minder interessant dan een drone die de ritmische cel beïnvloedt, waarna die cel de harmonische of timbrale toestand van een andere stem verandert.

### MYCELIUM — vertakkende muzikale intelligentie

Laat vertakkingen niet beperkt blijven tot vaste intervallen zoals tertsen of kwinten. Een vertakking kan ook een ritmische, timbrale, ruimtelijke of dynamische transformatie zijn.

Onderzoek:
- Vertakkingen die op basis van de actuele harmonie ontstaan.
- Ritmische vertakkingen die een patroon aanvullen of tegenspreken.
- Tijdelijke uitwisseling van eigenschappen tussen takken.
- Vertakkingen met een eigen levensduur, geheugen en mate van zelfstandigheid.
- Terugkoppeling waarbij een vertakking de bron subtiel verandert.

Het doel is geen willekeurige notengenerator, maar een systeem dat muzikale relaties ontwikkelt.

### ORBIT — alternatieve muzikale geometrieën

De cirkel van kwinten is een sterke eerste geometrie omdat hij harmonische nabijheid zichtbaar en bespeelbaar maakt.

Maak de onderliggende geometrie later verwisselbaar:
- Pentatonische structuren.
- Modale netwerken.
- Alternatieve intervalstructuren.
- Microtonale indelingen.
- Door de gebruiker of door het muzikale ecosysteem gevormde geometrieën.

De geometrie moet niet alleen tonen waar noten liggen, maar ook welke muzikale relaties dichtbij, ver weg of verwant zijn.

### FLUX — gebaren met geheugen

FLUX kan meer worden dan een glide tussen toetsen. Behandel de beweging van de hand als een muzikaal gebaar met eigenschappen:
- Richting.
- Snelheid.
- Versnelling en vertraging.
- Afstand.
- Herhaling of aarzeling.

Gebruik deze eigenschappen om TIMBRE en MOTION mee te sturen. Dezelfde twee noten kunnen daardoor anders klinken afhankelijk van de manier waarop de speler ertussen beweegt.

### KEYS — betrouwbare basis, niet het eindpunt

Behoud een directe en begrijpelijke speelwijze. KEYS is belangrijk als vertrouwde toegang tot het instrument, ook wanneer de andere modellen veel abstracter worden.

## 13.3 De vijf dimensies moeten elkaar beïnvloeden

Een belangrijk creatief risico is dat PITCH, TIMBRE, MOTION, RHYTHM en SPACE uiteindelijk vijf gewone modulatiebronnen worden. Dat zou de oorspronkelijke visie verkleinen.

Behandel ze liever als vijf onderling afhankelijke eigenschappen van één muzikale toestand:

- **PITCH — harmonische zwaartekracht:** bepaalt niet alleen de noot, maar ook de aantrekkingskracht tussen tonen en stemmen.
- **TIMBRE — materiaal en resonantie:** bepaalt hoe een klank zich gedraagt, reageert en door de tijd verandert.
- **MOTION — gebaar en inertie:** bepaalt hoe beweging begint, doorloopt, versnelt en tot rust komt.
- **RHYTHM — puls en ademhaling:** omvat timing, frasering, probabiliteit, polymetriek en ritmische spanning.
- **SPACE — ruimtelijke relaties:** beschrijft niet alleen pan, maar ook nabijheid, afstand en de onderlinge positie van stemmen.

Onderzoek vooral emergente koppelingen. Een verandering in PITCH kan bijvoorbeeld het TIMBRE van een andere stem beïnvloeden, terwijl MOTION de timing van die verandering bepaalt en SPACE de relatie hoorbaar maakt.

## 13.4 Klankmotor: van eerste stem naar muzikaal organisme

De huidige twee-operator phase-modulation-stem is een bruikbare eerste klankkern. De creatieve ambitie vraagt uiteindelijk om meer variatie en een sterkere relatie tussen klankgedrag en de Morphic-dimensies.

Richting voor de verdere ontwikkeling:
- Maak klankmateriaal en resonantiegedrag betekenisvol bestuurbaar via TIMBRE.
- Laat MOTION echte veranderingen in klankgedrag veroorzaken, niet alleen een standaard-LFO-effect.
- Laat RHYTHM ook excitatie, articulatie en frasering beïnvloeden.
- Laat SPACE relaties tussen stemmen en resonanties vormgeven.
- Onderzoek fysieke en organische klankmodellen waar de hardwarecapaciteit dit toelaat.

Bewaar daarbij een eenvoudige, direct bespeelbare basisstem. Experimentele complexiteit moet muzikaal toegankelijk blijven.

## 13.5 SYNAPTIC: van MIDI-uitwisseling naar collectief instrument

De router- en eventlogica zijn een belangrijke basis. De volgende creatieve stap is dat apparaten niet alleen noten uitwisselen, maar elkaars muzikale processen kunnen beïnvloeden.

Voorbeelden:
- Een TOTEM-object op apparaat A kan een ritmische cel op apparaat B beïnvloeden.
- Een MYCELIUM-vertakking op B kan een harmonische eigenschap terugsturen naar A.
- Een FLUX-gebaar op C kan de ruimtelijke beweging van meerdere stemmen veranderen.
- Een groep kan samen een evoluerende structuur vormen, terwijl iedere speler lokaal de controle behoudt.

De oorspronkelijke eis van logische Full Mesh blijft gelden. Maak echter expliciet onderscheid tussen **softwarematige routertests** en **fysiek bewezen BLE-relay**. Host-side tests van ketens, ringen of grotere aantallen nodes bewijzen op zichzelf niet dat de FM1 BLE-stack gelijktijdige verbindingen en fysieke relay aankan.

De huidige beschreven BLE-beperking — één verbinding tegelijk en Central/Peripheral niet gelijktijdig — moet op de daadwerkelijke hardware en firmwareversie opnieuw worden geverifieerd. Als dit klopt, is fysieke multi-hop-relay op één FM1 niet zomaar beschikbaar. Behandel dit als een open hardware-architectuurvraag, niet als een opgelost onderdeel.

Ook het gebruik van SysEx binnen BLE MIDI is niet hetzelfde als een afzonderlijke GATT control-plane. Houd die twee ontwerpen duidelijk uit elkaar in documentatie en code.

## 13.6 Collectieve Memory ontbreekt nog als creatieve laag

Collective Memory is een belangrijk onderdeel van de oorspronkelijke visie en moet niet verdwijnen achter de routerimplementatie.

Ontwerp een geheugenlaag waarin nodes geselecteerde muzikale gebeurtenissen en structuren kunnen bewaren:
- Motieven en frases.
- Morph-toestanden.
- Ritmische cellen.
- Relaties tussen muzikale objecten.
- Herkomst: welke node of combinatie heeft iets bijgedragen?
- Evolutie: hoe is een patroon door interactie veranderd?

Geheugen moet selectief zijn. Niet elk MIDI-event hoeft permanent te worden opgeslagen. Maak onderscheid tussen vluchtige events, tijdelijke patronen en bewust bewaarde muzikale structuren.

## 13.7 Visuele feedback: laat relaties zien

De visuele werelden CONSTELLATION, ORGANISM en TERRAIN bieden een goede basis. Gebruik het scherm niet als een conventioneel parameterpaneel, maar om de muzikale toestand en de relaties zichtbaar te maken.

Toon bijvoorbeeld:
- Welke muzikale objecten actief zijn.
- Welke dimensies elkaar beïnvloeden.
- Waar een patroon vandaan komt.
- Hoe een object vertakt of muteert.
- Welke peers invloed uitoefenen.
- Welke relaties lokaal zijn en welke via SYNAPTIC lopen.

De visualisatie moet de speler helpen begrijpen wat er muzikaal gebeurt, zonder de spontane ontdekking weg te verklaren.

## 13.8 Prioriteiten voor de volgende ontwikkelronde

1. **Maak de klankmotor expressiever.** Zorg dat de vijf dimensies hoorbaar en onderling betekenisvol werken.
2. **Maak de speelmodellen onderscheidend.** Vooral TOTEM en MYCELIUM moeten eigen muzikaal gedrag ontwikkelen.
3. **Laat speelmodellen met elkaar samenwerken.** Een object, vertakking of gebaar moet gevolgen kunnen hebben buiten zijn eigen model.
4. **Bewijs DUET op echte FM1-hardware.** Twee apparaten moeten zonder extra apparatuur een overtuigende muzikale interactie kunnen uitvoeren.
5. **Verifieer de fysieke BLE-beperkingen.** Leg vast wat de chipset en stack werkelijk ondersteunen voordat fysieke Full Mesh-relay als gerealiseerd wordt beschouwd.
6. **Ontwikkel Collective Memory.** Geef het collectief een muzikaal geheugen.
7. **Laat de UI relaties visualiseren.** Het scherm toont een levend muzikaal systeem, geen verzameling instellingen.

## 13.9 Teststatus en bewijsniveau

Houd in alle documentatie drie niveaus strikt gescheiden:

- **Code aanwezig:** de functionaliteit bestaat in de repository.
- **Host-tested / build-tested:** softwaretests of builds zijn op een ontwikkelomgeving geslaagd.
- **FM1 hardware-verified:** de functionaliteit is daadwerkelijk op fysieke FM1-hardware getest.

Een geslaagde host-side routertest bewijst geen fysieke BLE-mesh. Een geslaagde host-build bewijst niet automatisch dat een flashbare firmware op beide FM1-chipsetvarianten werkt.

Voor beta 0.2.0 is op basis van de bekeken documentatie/code geen volledige fysieke FM1-validatie vastgesteld. Markeer hardwarestatus daarom als **nog te verifiëren** totdat er expliciete testresultaten zijn.

## 13.10 Creatieve kernzin

**LIMINAL moet niet aanvoelen als een synthesizer met vijf modulatiebronnen, maar als een muzikaal organisme met vijf zintuigen.**

Elke toets, beweging, stem en peer kan een relatie veranderen. Het instrument wordt interessant wanneer die relaties samen gedrag opleveren dat de speler kan sturen, maar niet volledig hoeft te voorspellen.


---

# 15. Uitbreiding: geïntegreerde FX en audiovisuele schilderervaring

De creatieve FX-richting is uitgewerkt in een afzonderlijk implementatie- en ontwerpdocument:

**[LIMINAL FX — HARMONIC CANVAS](docs/LIMINAL_FX_HARMONIC_CANVAS.md)**

Dit document is onderdeel van de gedeelde werkmap en beschrijft FX als de transformatielaag die PITCH, TIMBRE, MOTION, RHYTHM en SPACE verbindt. Het bevat de Eventide-geïnspireerde maar originele FX-families, Harmonic Intelligence, FX-scenes en MORPH-bediening, de geïntegreerde FX-architectuur, AUDIOVISUAL CANVAS, experimentele ideeën zoals Resonance Cartography en Memory Reverb, DSP-prioriteiten en ontwikkelfasen.

**Richtinggevende eis:** FX is geen los effectmenu naast LIMINAL. Het is een essentieel onderdeel van de muzikale én grafische ervaring. De audio en de visualisatie moeten dezelfde muzikale toestand uitdrukken.


---

# 16. Uitbreiding: expressieve modulatie en envelopes

De gedeelde ontwerpvisie voor modulatie en envelopes staat in **[LIMINAL — MODULATION & ENVELOPE PLAYGROUND](docs/LIMINAL_MODULATION_ENVELOPE_PLAYGROUND.md)**.

De Movement Engine behandelt envelopes en modulatie als één expressief systeem. De speler kiest gedrag en intentie — bijvoorbeeld PLUCK, BREATH, BREATHE, WANDER of ELASTIC — waarna de engine de onderliggende envelope-, LFO-, transient-, follower- en modulatieprocessen samenstelt. De klassieke ADSR, LFO's en volledige routing blijven beschikbaar op een verdiept niveau.

**Hoofdeis:** gebruiksgemak en inspiratie staan voorop. De basis moet speelbaar zijn zonder kennis van modulatietermen; de technische diepte blijft volledig bereikbaar voor gevorderde gebruikers. Dit principe geldt voor synth, FX, graphics en SYNAPTIC.


---

# 17. Uitbreiding: creatieve invulling van alle fysieke FM1-bediening

De volledige ontwerpvisie voor de fysieke bediening staat in **[LIMINAL — THE PHYSICAL INSTRUMENT](docs/LIMINAL_PHYSICAL_INTERFACE_CRAYON.md)**. Dit document werkt alle encoders, knoppen, toetsfuncties, contextwissels en visuele feedback uit. Het bewaakt expliciet de bestaande FM1/HAWK CHUA-workflow: PRESETS blijft direct characters laden, SELECT blijft de Morphic-modus kiezen, KNOB 1–4 behouden hun vaste performance-rollen, HOME-combinaties blijven bestaan, GLO blijft de netwerk-/SYNAPTIC-poort en OCT− + OCT+ blijft de updatecombinatie.

**Ontwerpregel:** de fysieke FM1 is het instrument; het scherm is de verbeelding ervan. Iedere knop moet een intuïtieve muzikale uitnodiging zijn, geen menu-opdracht. Nieuwe gedragingen blijven voorstellen totdat ze op echte FM1-hardware zijn gevalideerd.


---

# 18. Uitbreiding: wederkerig instrument, muzikaal geheugen en gelijkwaardig initiatief

De gedeelde ontwerpfilosofie staat in **[LIMINAL — THE INSTRUMENT THAT PLAYS BACK](docs/LIMINAL_RECIPROCAL_INSTRUMENT_PHILOSOPHY.md)**.

De gekozen uitgangspunten zijn:
- **Initiatief: gelijkwaardig.** Muzikant en LIMINAL kunnen allebei muzikale ontwikkelingen starten; de muzikant kan altijd ingrijpen.
- **Geheugen: muzikaal.** LIMINAL bewaart geselecteerde motieven, ritmische cellen, harmonische relaties, gebaren en transformaties — geen persoonlijk profiel.
- **Identiteit: instrument.** De fysieke FM1 blijft het primaire, direct bespeelbare instrument.

Het document specificeert Musical Conversation, Creative Tension, de gedragskarakters INITIATIVE / DIALOGUE / RECEPTIVE, Musical Memory Garden, Memory Recombination en Collective Play. Het bevat ook realtime-guardrails, acceptatiecriteria en een gefaseerde implementatieroute voor alle agents.

**Ontwerpregel:** LIMINAL heeft een muzikale stem, geen agenda. Het mag luisteren, antwoorden, initiatief nemen en onthouden, maar nooit de muzikant vervangen of de controle ontnemen.

---

# 19. Uitbreiding: WORLD × SYNTHESIS — The Evolving Synthesis Universe

De gedeelde architectuurrichting staat in **[LIMINAL — THE EVOLVING SYNTHESIS UNIVERSE](docs/LIMINAL_WORLD_SYNTHESIS_UNIVERSE.md)**.

De gekozen uitgangspunten:
- **Werelden:** gelijkwaardige creatieve ingangen; geen permanente hoofdwereld.
- **Synthesis:** hybride; verschillende synthesis-principes mogen samenwerken.
- **Complexiteit:** adaptief; de diepte schaalt met muzikale behoefte en aantoonbaar beschikbare FM1-resources.

De eerste twaalf werelden zijn FRACTAL, TESLA, MYCELIUM, PHYLLOTAXIS, CYMATICS, FLUID, LISSAJOUS, CRYSTAL, ARBOR, GERMINATION, FIELD en AEON. Ze zijn gebaseerd op wiskundige, elektrische, biologische, fysieke en ruimtelijke principes. De werelden zijn geen verzameling afgesloten engines: ze gebruiken gedeelde DSP-primitives en kunnen via begrensde koppelingen nieuwe hybride structuren vormen.

Het document specificeert WORLD × SYNTHESIS-architectuur, synthesis-primitives, crossbreeding, gedragsinterpretaties voor sequencing en adaptive playing, resource management, Synthesis Seeds, de organische/adaptieve UI-richting, ontwikkelfasen en verplichte agent-richtlijnen.

**Ontwerpregel:** werelden beschrijven generatieve principes; primitives maken de klank; koppelingen laten principes samenwerken. De muzikant blijft de creatieve autoriteit. Alle voorstellen blijven conceptueel totdat implementatie, host-tests en FM1-hardwarevalidatie afzonderlijk zijn aangetoond.

---

# 20. Voynich World Family — The Unreadable Garden

Een aanvullende synthesis-familie is vastgelegd in **[LIMINAL — VOYNICH: THE UNREADABLE GARDEN](docs/LIMINAL_VOYNICH_WORLD_FAMILY.md)**.

De zes werelden:
- **HERBARIUM:** botanische morphogenese en begrensde vertakking.
- **ASTROLABE:** cycli, banen en faseverhoudingen.
- **BALNEA:** circulatie door gekoppelde resonantie-reservoirs.
- **COSMOGRAPH:** geneste muzikale tijdschalen en hiërarchische structuren.
- **APOTHECA:** spectrale ingrediënten en timbrale recepten.
- **GLYPH:** begrensde symbolische grammatica's en reproduceerbare muzikale sequenties.

Dit is een artistieke en structurele interpretatie van de conventionele beeldcategorieën van het Voynich-manuscript. Het schrift is niet ontcijferd; we doen geen claim over de betekenis ervan of over verborgen historische synthesetechnologie. De zes werelden zijn aanvullend op de bestaande twaalf en gebruiken waar mogelijk dezelfde DSP-primitives en crossbreeding-architectuur.

Het aparte document bevat de synthesis-structuren, combinaties, UI-identiteit, resource-guardrails, bronnen en implementatiefasen voor alle agents.


---

# 21. Visuele identiteit: THE PLAYABLE CANVAS

De gedeelde grafische ontwerpbron staat in **[LIMINAL — VISUAL LANGUAGE ARCHIVE](docs/LIMINAL_VISUAL_LANGUAGE_ARCHIVE.md)**.

De gekozen richting is **kunstzinnig, excentriek en speels**. LIMINAL is geen conventioneel synthesizerdashboard met decoratie, maar een bespeelbaar digitaal kunstwerk. Het scherm is een canvas waarop muzikale gebeurtenissen vormen, sporen, organismen, diagrammen, landschappen en tijdelijke composities kunnen laten ontstaan.

De bestaande visuele werelden CONSTELLATION, ORGANISM en TERRAIN blijven bruikbare startpunten; MANUSCRIPT voegt een vrije, symbolische en illustratieve beeldtaal toe. Geen van deze werelden vormt een gesloten stijl. Agents mogen nieuwe visuele ideeën interpreteren, combineren en toevoegen wanneer bestaande inspiratie ontbreekt.

Het archief beschrijft de visuele grammatica, materiaal- en kleurvrijheid, muzikale event-mappings, speelse ontdekking, UI-leesbaarheid, technische realtime-guardrails en een gedeelde werkwijze voor alle agents.

**Ontwerpregel:** het canvas is geen achtergrond. Het is een tweede visuele expressielaag van hetzelfde instrument. Het mag verrassen, maar de fysieke bediening, essentiële feedback en audiostabiliteit blijven leidend. Visuele ideeën zijn voorstellen totdat implementatie en tests zijn aangetoond.


---

# 22. Bounded Generative Artistry — wereldgebonden generatieve UI

De visuele generator werkt volgens **maximale verbeelding binnen kleine, herkenbare kaders van de actieve wereld of het actieve model**. Zie [LIMINAL — VISUAL LANGUAGE ARCHIVE](docs/LIMINAL_VISUAL_LANGUAGE_ARCHIVE.md), sectie 12.

Elke wereld krijgt een compacte visuele grammatica met eigen vormvocabulaire, materiaalpalet, ruimtelijke en bewegingsregels, muzikale koppelingen en harde resourcegrenzen. De generator maakt steeds nieuwe composities uit deze bouwstenen; het resultaat is dus geen vaste skin en geen onbegrensde willekeur.

Voorbeelden:
- HERBARIUM genereert botanische groei en vertakking.
- ASTROLABE genereert banen, fasebogen en orbitale geometrie.
- BALNEA genereert stroming, rimpels en vloeistofvelden.
- GLYPH genereert originele muzikale tekens en grammaticale patronen.
- CRYSTAL genereert facetten, roosters en gecontroleerde defecten.
- MYCELIUM genereert netwerken, knopen en vertakkingen.

Crossbreeding wordt expliciet begrensd: één primaire grammatica, een beperkte secundaire invloed en herkenbare afkomst. Variatie komt uit muzikale events, parameters en reproduceerbare seeds. Harde limieten gelden voor objecten, vertakkingsdiepte, levensduur, animaties en updatekosten.

Gebruik de resource-niveaus SEED / GROWTH / ECOSYSTEM om visuele rijkdom aan de beschikbare capaciteit aan te passen. Bij belasting worden eerst details en animatiecomplexiteit teruggeschakeld; audio-stabiliteit, note-off en directe bediening blijven onaantastbaar.

**Ontwerpregel:** maximale verbeelding, minimale grammatica, harde grenzen. Elke wereld heeft weinig regels, maar veel manieren om die regels muzikaal tot leven te brengen.


---

# 23. Visueel moodboard — gedeelde art direction

Het gedeelde visuele moodboard staat in **[LIMINAL — THE PLAYABLE CANVAS MOODBOARD](docs/assets/LIMINAL_PLAYABLE_CANVAS_MOODBOARD.svg)** en hoort samen met het [Visual Language Archive](docs/LIMINAL_VISUAL_LANGUAGE_ARCHIVE.md) gelezen te worden.

Het moodboard verankert de gekozen art direction: kunstzinnig, excentriek, organisch, geometrisch, tactiel en generatief. Het is geen vaste skin of pixel-specificatie. Iedere wereld heeft een kleine herkenbare grammatica; de generator maakt daaruit nieuwe composities op basis van echte muzikale toestand. Nieuwe beeldwerelden mogen worden uitgevonden wanneer ze betekenisvol en technisch haalbaar zijn.

**Voor alle agents:** gebruik moodboard + archief als gedeelde basis, behoud de identiteit van de actieve wereld, laat gecontroleerde crossbreeding toe en respecteer leesbaarheid, FM1-resourcegrenzen en audio-prioriteit.


---

# 24. FM1 Feasibility & Implementation Blueprint

De multidimensionale LIMINAL-visie wordt concreet gemaakt in **[LIMINAL — FM1 Feasibility & Implementation Blueprint](docs/engineering/LIMINAL_FM1_FEASIBILITY_IMPLEMENTATION_BLUEPRINT.md)**.

Dit document is de gedeelde technische opdracht voor firmware-, DSP-, World/Behaviour-, UI-, Memory-, BLE/SYNAPTIC- en QA-agents. Het vertaalt het concept naar een gefaseerde implementatie op de echte FM1-hardware en maakt expliciet onderscheid tussen repository-beschreven functionaliteit, voorstellen, host-tests en hardwarevalidatie.

Belangrijke besluiten:
- Eén gedeelde DSP-engine met herbruikbare primitives; werelden zijn generatieve grammatica's, geen afzonderlijke zware synthesizers.
- De acht conceptuele dimensies worden intern vertaald naar de bestaande vijf Morphic-dimensies en de vaste fysieke bediening. Er komen geen acht extra knoppen.
- De huidige vier encoder-mappings en de bestaande fysieke workflow blijven behouden.
- De Musical Behaviour Engine stelt begrensde muzikale events voor en draait buiten de audiocallback.
- Musical Memory bewaart compacte, versieerbare Species- en motiefgegevens; geen standaard audio-opnames.
- Playable Canvas en LED-feedback zijn ondergeschikt aan audio, bediening en meetbare hardwarecapaciteit.
- SYNAPTIC wordt stapsgewijs gevalideerd: eerst één BLE-link en een betrouwbare DUET; logisch mesh/relay volgt alleen na bewijs op hardware.
- SEED / GROWTH / ECOSYSTEM zijn interne complexiteitsniveaus met gecontroleerde degradatie.

**Eerste sprint:** hardwareprofiel meten, regressie- en note-off-tests vastleggen, het World/Species-schema definiëren en HERBARIUM, TESLA en MYCELIUM eerst als lichte configuraties op de bestaande synth uitproberen. Geen zware DSP-, mesh- of grafische uitbreiding voordat de baseline bekend is.

De blueprint is leidend voor implementatieplanning, resourcebudgetten, agentverdeling en acceptatiecriteria. Een functie geldt pas als HARDWARE-TESTED wanneer de FM1-variant, firmwarecommit en testcondities zijn vastgelegd.
