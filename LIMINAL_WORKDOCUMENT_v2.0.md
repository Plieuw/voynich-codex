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
