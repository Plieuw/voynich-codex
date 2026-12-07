# LIMINAL — THE PHYSICAL INSTRUMENT
## Een creatieve rol voor iedere knop, encoder en toets

**Doel:** de volledige M-VAVE FM-1-bediening moet aanvoelen als één inspirerend instrument. Niet als een conventionele synthesizer met een schermmenu, maar als een speelbaar instrumentarium waarin iedere fysieke handeling een begrijpelijke muzikale betekenis heeft.

**Harde ontwerpregel:** behoud de bestaande FM1-knoppen, encoders, combinaties en vertrouwde HAWK CHUA/LIMINAL-workflow. Geen virtuele knoppen als vervanging, geen extra hardware en geen nieuwe menu-doolhoven. Creativiteit ontstaat door de betekenis van de bestaande bediening slim te verbinden.

Dit document beschrijft de beoogde gebruikerservaring. Waar een functie al in de huidige firmware bestaat, staat dat erbij. Nieuwe combinaties of gedragingen zijn voorstellen en moeten eerst op de echte hardware worden gevalideerd.

## 1. De FM1 als instrument, niet als bedieningspaneel

De speler heeft drie directe manieren om LIMINAL te vormen:
- **Spelen:** de toetsen en octaafknoppen bepalen waar en hoe muziek ontstaat.
- **Vormen:** de vier encoders en ALGORITHM geven de muzikale dimensies en hun onderlinge relaties vorm.
- **Oriënteren:** PRESETS, SELECT, HOME, GLO en SAVE helpen de speler een karakter, gedrag, perspectief of herinnering te kiezen.

De scherminterface verdiept de ervaring, maar de speler moet de belangrijkste handelingen blind kunnen uitvoeren. Elke knop heeft één primaire betekenis en hoogstens een contextuele tweede laag. Context moet zichtbaar zijn en mag nooit stilzwijgend de betekenis veranderen.

## 2. De vier hoofdencoders — vier tastbare muzikale krachten

De vier encoders zijn geen gewone parameterknoppen. Ze zijn de vier direct bespeelbare krachten rond de Morphic Keyboard-toetsen.

| Encoder | Primaire rol | Creatieve interpretatie |
|---|---|---|
| KNOB 1 | TIMBRE | MATERIE — waaruit bestaat de klank? |
| KNOB 2 | MOTION | LEVEN — hoe beweegt en reageert de klank? |
| KNOB 3 | RHYTHM | PULSE — hoe organiseert de klank tijd? |
| KNOB 4 | SPACE | WERELD — waar en hoe bestaat de klank? |

De huidige firmware gebruikt deze vier encoders al voor TIMBRE, MOTION, RHYTHM en SPACE. Behoud die vaste mapping in de performance-view. PITCH blijft primair speelbaar via het klavier en de octaafbediening; zo blijft de vijfde Morphic-dimensie direct toegankelijk zonder een vijfde encoder te verzinnen.

### KNOB 1 — MATERIE / TIMBRE

Van zuiver en transparant naar rijk, ruw, resonant en complex. De beweging moet niet alleen een oscillatorparameter veranderen: ze mag ook de materiaalrespons van de stem, resonantie en gekoppelde FX-kleur beïnvloeden.

Creatieve feedback: het beeld verandert van gladde vorm naar korrel, vezel, kristal, metaalachtige lijnen of diffuse textuur. Dit is een abstracte visuele vertaling, geen letterlijk materiaalmodel.

### KNOB 2 — LEVEN / MOTION

Van stilstand naar subtiele ademhaling, vibratie, drift, elasticiteit en gecontroleerde instabiliteit. Deze encoder wordt de directe ingang naar de Movement Engine: envelopes, modulatie, gesture-following en cross-voice beweging.

Creatieve feedback: stilstaande vormen krijgen een puls, baan, stroming of organische vervorming.

### KNOB 3 — PULSE / RHYTHM

Van open en ongebonden naar pulserend, verdeeld, gelaagd en polymetrisch. De encoder beïnvloedt ritmische articulatie, gating en de dichtheid van ritmische gebeurtenissen. ALGORITHM blijft de globale tempo-instelling.

Creatieve feedback: pulsen, ringen, herhalingen, fracties en ritmische patronen worden zichtbaar.

### KNOB 4 — WERELD / SPACE

Van dichtbij en centraal naar breed, diep, verspreid en bewegend. De encoder beïnvloedt stempositionering en ruimtelijke relaties, plus de ruimtelijke FX-sends waar de scene dat ondersteunt.

Creatieve feedback: schaal, diepte, afstand, parallax en ruimtelijke lagen.

## 3. Iedere fysieke knop krijgt een eigen karakter

### PRESETS — CHARACTER PALETTE

**Bestaande rol:** direct door de beschikbare characters bladeren/laden met de PRESETS-encoder; geen aparte presetpagina of extra load-knop.

**Creatieve rol:** PRESETS kiest niet zomaar een klankpreset, maar een compleet speelkarakter of schilderpalet. BASIS, MATRIX, ORGANISM, PULSE, DREAM, CHAOS en RESONANCE bepalen de uitgangshouding van het instrument: hoe toetsen reageren, hoe de vijf dimensies gekoppeld zijn, hoe envelopes zich gedragen en welke visuele grammatica actief is.

Een character moet een muzikaal startpunt zijn, geen gevangenis. Alle vier hoofdencoders blijven direct actief. FX-scenes kunnen onderdeel zijn van een character, maar het wisselen van character mag niet onbedoeld alle individuele FX-instellingen overschrijven zonder duidelijke feedback.

**Workflow behouden:** draaien = direct selecteren/laden. Geen extra pagina en geen bevestigingsstap.

### SELECT — BEHAVIOUR LENS

**Bestaande rol:** kiezen tussen MATRIX, MORPH en ECOSYSTEM.

**Creatieve rol:** SELECT kiest de natuurkundige/artistieke regel van de wereld:
- MATRIX — elke nieuwe noot krijgt zijn eigen toestand; wat je aanslaat wordt vastgelegd.
- MORPH — de wereld blijft vloeibaar; spelende noten veranderen mee met de bediening.
- ECOSYSTEM — stemmen beïnvloeden elkaar en de wereld ontwikkelt zich organisch.

SELECT verandert dus het gedrag van het hele instrument, niet alleen een synthparameter. De drie modi moeten visueel herkenbaar zijn en mogen geen verborgen verschillen hebben in basisbediening.

### HOME — CONTEXT KEY / MODIFIER

HOME is de contextuele sleutel die de bestaande combinaties ontsluit. Het is geen reden om een extra hoofdmenu te bouwen. De betekenis van HOME + een andere bediening moet direct op het scherm zichtbaar zijn.

De huidige combinaties blijven:
- HOME + PRESETS: speelmodel KEYS, ORBIT, MYCELIUM, FLUX of TOTEM.
- HOME + SELECT: visuele wereld CONSTELLATION, ORGANISM of TERRAIN.
- HOME + ALGORITHM: sterkte van Morphic Coupling.

Creatieve interpretatie: HOME laat de speler tijdelijk van 'wat klinkt?' naar 'hoe gedraagt de wereld zich?' schakelen. De knop is een lens/modifier, geen afzonderlijke menupagina.

### ALGORITHM — PULSE / TIME

**Bestaande rol:** globale tempo-instelling, 40–240 BPM. Met HOME ingedrukt: sterkte van Morphic Coupling.

**Creatieve rol:** ALGORITHM is de tijd-as van LIMINAL. Niet alleen BPM, maar het gedeelde temporele referentiepunt voor RHYTHM, arpeggio/sequencer-gedrag, tempo-delay, multi-tap en gesynchroniseerde modulatie.

De huidige hoofdrol blijft tempo. Laat effecten en modulatie zich aan dit tempo relateren zonder dat de gebruiker telkens afzonderlijke sync-instellingen hoeft te zoeken. Vrijlopende beweging blijft mogelijk.

### OCT− en OCT+ — REGISTER / HORIZON

**Bestaande rol:** het speelregister verschuiven over het bereik −3 tot +3 octaven. Samen vijf seconden vasthouden opent de update-modus; dit gedrag moet exact behouden blijven.

**Creatieve rol:** de toetsen vormen een landschap en OCT−/OCT+ verplaatsen het speelvenster door dat landschap. De visuele wereld mag laten zien welk register actief is en welke speelzones nu onder de vingers liggen.

Geen extra functie toevoegen aan de vijf-secondencombinatie. Geen onbedoelde octave-sprongen tijdens update-modus. Eventuele nieuwe korte combinaties zijn pas toegestaan na hardwarevalidatie en mogen de update-combinatie niet verstoren.

### SAVE — MEMORY SEED

**Bestaande rol:** bewaart de instrumenttoestand, waaronder octaaf, character, mode, niveaus, tempo, coupling, speelmodel, visuele wereld en node-ID volgens de huidige handleiding.

**Creatieve rol:** SAVE bewaart een 'zaadje' van de huidige muzikale wereld. Niet alleen een klank, maar de samenhang van character, speelgedrag, Morphic-instellingen en netwerkidentiteit. In de toekomst kan dit uitbreiden naar een bewaarbare Canvas/FX-scene, maar alleen als opslagruimte, compatibiliteit en herstelgedrag zijn uitgewerkt.

De SAVE-knop moet voorspelbaar blijven: geen verborgen dubbele functies, geen onverwachte overschrijving en duidelijke visuele bevestiging van wat wel/niet is opgeslagen.

### GLO — PORTAL / RELATIONSHIPS

**Bestaande rol:** één druk opent NETWORK (BLE MIDI), twee drukken SYNAPTIC, drie drukken keert terug naar de performance-view. In netwerk- en SYNAPTIC-views krijgen KNOB 1–4 hun eigen contextuele functies.

**Creatieve rol:** GLO is de poort van het individuele instrument naar de grotere wereld. In plaats van een technisch instellingenmenu opent het een relationele ruimte: wie is verbonden, welke peers bestaan, welke muzikale invloed wordt gedeeld en hoe loopt de route?

De bestaande GLO-cyclus blijft behouden. De SYNAPTIC-weergave kan de visuele TOPOLOGY-lens dragen: directe verbindingen, gerouteerde relaties en invloed tussen nodes. CANVAS en TRACE horen bij de performance-ervaring; NETWORK en TOPOLOGY bij de relationele ervaring.

### MASTER — PRESENCE / OUTPUT

**Bestaande rol:** mastervolume.

**Creatieve rol:** MASTER is de fysieke grens tussen de interne wereld en de buitenwereld: hoeveel aanwezigheid komt er naar buiten? Het blijft een zuivere, betrouwbare outputregeling. Koppel hier geen ingewikkelde modulatie of verborgen macro aan.

De interne FX-feedback en reverb-staarten mogen niet ongecontroleerd toenemen wanneer MASTER wordt aangepast. Houd interne headroom en output gain staging gescheiden.

### PLAY — STATUS LIGHT, GEEN VERBORGEN BEDIENING

De huidige documentatie gebruikt PLAY-LED-status voor de tweede core en BLE-peerstatus. Behoud de statusfunctie en zorg dat combinaties van statussen ondubbelzinnig worden weergegeven. Als één LED meerdere statussen moet tonen, gebruik een duidelijk, niet-storend patroon en documenteer dit.

Verzin geen nieuwe PLAY-knopfunctie voordat de fysieke bediening en firmware-events op de hardware zijn bevestigd. Een statuslamp is in de eerste plaats feedback, geen ongedocumenteerde modifier.

## 4. Het klavier — Morphic Surface

De toetsen zijn het primaire creatieve oppervlak. Ze zijn geen gewone nootknoppen die alleen een pitch uitsturen.

- KEYS: vertrouwde chromatische speelervaring.
- ORBIT: het klavier wordt een harmonische geometrie.
- MYCELIUM: aanslagen laten muzikale vertakkingen groeien.
- FLUX: de ruimte tussen noten wordt speelbaar; stemmen glijden.
- TOTEM: toetsen plaatsen blijvende muzikale objecten.

De toetsen kunnen ook de FX- en Movement Engine beïnvloeden, maar alleen als dat bij het gekozen speelmodel past. Bijvoorbeeld: in TOTEM plaatst een toets een object dat later resonantie, ritme of ruimte blijft beïnvloeden. In MYCELIUM kunnen vertakkingen harmonische echo's of modulatiebewegingen voeden.

De toetszones en hun betekenis moeten visueel worden getoond. De speler moet kunnen zien welke rol een toets heeft voordat hij/zij die aanslaat, zonder een handleiding te hoeven lezen.

## 5. Contextuele bediening zonder verwarring

Contextgevoelige functies zijn alleen toegestaan in duidelijk afgebakende views:

| Context | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| Performance | TIMBRE / MATERIE | MOTION / LEVEN | RHYTHM / PULSE | SPACE / WERELD |
| NETWORK | BLE MODE | SCAN | DEVICE | LINK |
| SYNAPTIC | MODE | SEND | RECEIVE | INFLUENCE |

Bij het openen van een context-view moet het scherm de vier rollen direct tonen. Bij terugkeer naar performance moeten de vier hoofdrollen direct hersteld zijn. Geen context-view mag de opgeslagen performance-instellingen overschrijven.

PRESETS blijft de peerkeuze in SYNAPTIC als de huidige firmware dit zo implementeert; maak dit duidelijk zichtbaar. Verander de PRESETS-encoder niet stilzwijgend in een andere functie buiten de SYNAPTIC-context.

## 6. Het scherm als instrumentkaart

De grafische interface is geen kleine imitatie van een desktop-synthesizer. Geen virtuele knoppenrij, geen miniatuurmodulatiematrix als verplichte bediening.

Het scherm vertaalt de fysieke bediening naar een levende kaart:
- Bij KNOB 1 zie je materiaal/timbre veranderen.
- Bij KNOB 2 zie je de beweging groeien of verstillen.
- Bij KNOB 3 zie je de ritmische structuur ontstaan.
- Bij KNOB 4 zie je de ruimtelijke wereld openen of sluiten.
- Bij ALGORITHM zie je het temporele raster en de puls.
- Bij PRESETS verandert het karakter/palet.
- Bij SELECT verandert de gedragsregel.
- Bij HOME-combinaties verandert het speelmodel, de visuele lens of de coupling.
- Bij GLO zie je relaties en netwerkstructuur.
- Bij SAVE wordt de toestand als geheugen/zaadje bevestigd.

De schermfeedback moet onmiddellijk zijn, maar de speler hoeft niet naar het scherm te kijken om de bediening te begrijpen.

## 7. Voorstel voor een nieuwe, samenhangende performance-ervaring

Een gebruiker start met een character via PRESETS, kiest een gedragsregel via SELECT en speelt direct op de toetsen. De vier encoders vormen materie, leven, puls en wereld. ALGORITHM bepaalt het gedeelde tijdsgevoel. HOME geeft toegang tot de speelmodellen, visuele werelden en Morphic Coupling. GLO opent de collectieve/netwerkruimte. SAVE bewaart de wereld. MASTER bepaalt de output. OCT−/OCT+ verplaatsen het register.

De speler hoeft niet eerst een syntharchitectuur te leren. De fysieke bediening vertelt een verhaal dat intuïtief te onthouden is:

**KIES EEN KARAKTER → KIES HOE HET LEEFT → SPEEL → VORM MATERIE, LEVEN, PULSE EN WERELD → VERBIND → BEWAAR.**

## 8. Wat niet mag gebeuren

- Geen nieuwe hardwareknoppen, virtuele knoppen of touch-controls als vereiste.
- Geen extra presetpagina of load-bevestiging; PRESETS blijft direct bladeren/laden.
- Geen verlies van de bestaande HOME-combinaties.
- Geen wijziging van OCT− + OCT+ vijf seconden voor update-modus.
- Geen verborgen herbestemming van KNOB 1–4 in de performance-view.
- Geen onduidelijke contextwissel tussen performance, NETWORK en SYNAPTIC.
- Geen MASTER-macro die de volumecontrole onvoorspelbaar maakt.
- Geen niet-geverifieerde PLAY-knopfunctie.
- Geen complexe technische termen als verplichte ingang tot een functie.

## 9. Hardwarevalidatie en acceptatie

Voor implementatie moet op een echte FM1 worden geverifieerd:
- Alle fysieke knoppen, encoders, drukfuncties en toets-leds die firmware-events opleveren.
- Of PRESETS, SELECT, ALGORITHM en GLO click/long-press events hebben en welke daarvan al gebruikt worden.
- De exacte timing en prioriteit van HOME-combinaties.
- Dat OCT− + OCT+ vijf seconden betrouwbaar update-modus blijft activeren.
- Dat MASTER onafhankelijk van interne FX-feedback werkt.
- Dat GLO-viewwissels de performance-knobwaarden niet veranderen.
- Dat iedere contextwissel zichtbaar en direct omkeerbaar is.

Acceptatiecriteria:
- Een nieuwe speler kan de hoofdworkflow begrijpen zonder eerst een parameterhandleiding te lezen.
- De vaste performance-mapping van KNOB 1–4 blijft behouden.
- PRESETS laadt direct een compleet character zonder extra pagina.
- SELECT en HOME-combinaties behouden hun huidige betekenis.
- NETWORK- en SYNAPTIC-contexten tonen expliciet de contextuele knoprollen.
- SAVE bewaart voorspelbaar de volledige toestand.
- Octaaf- en update-bediening blijven betrouwbaar.
- De volledige bediening werkt zonder grafische interface als primaire vereiste.

## 10. Ontwerpbeslissing

**Elke knop moet voelen als een uitnodiging tot muziek maken, niet als een opdracht om een menu te bedienen.** De FM1 is het tastbare instrument; het scherm is de verbeelding ervan. De firmware moet de technische complexiteit vertalen naar een kleine, consistente verzameling fysieke gebaren met een grote creatieve reikwijdte.

Dit document is een ontwerpvoorstel voor DSP-, UI-, firmware- en sound-designagents. Behoud bestaande functies totdat de voorgestelde interacties op fysieke hardware zijn geverifieerd.