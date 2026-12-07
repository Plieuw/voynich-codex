# LIMINAL FX — HARMONIC CANVAS
## Geïntegreerde effectarchitectuur en audiovisuele schilderervaring

**Visie:** FX is geen extra pagina of effectsectie. Het is de transformatielaag die klank, harmonie, tijd, beweging en ruimte tot één bespeelbare wereld verbindt.

## 1. Ontwerpprincipe

LIMINAL moet de vertrouwde effectfamilies aanbieden, maar ze niet presenteren als een rij losse stompboxes. De speler vormt één samenhangende toestand. Een gespeelde noot kan een harmonische schaduw achterlaten; een gebaar kan een spoor door de tijd trekken; een akkoord kan een resonantieveld activeren; een ritmische cel kan uitgroeien tot een zelfstandige echo-stem.

De bekende effecten blijven herkenbaar: reverb, delay, chorus, flanger, phaser, tremolo, filtering, saturation, dynamics, pitch shifting, granular en spatial processing. De LIMINAL-identiteit ontstaat doordat deze processen elkaar muzikaal beïnvloeden.

## 2. Eventide als inspiratie, niet als kopie

Gebruik de creatieve breedte van Eventide als referentie: MicroPitch-achtige micro-intervalverdubbeling, Crystals-achtige gepitchte en reverse delays, Blackhole-achtige onwerkelijke ruimtes, UltraTap-achtige multi-tapstructuren en de nieuwere granular benaderingen. De H90 laat zien hoe twee algoritmen, serie/parallel-routing en effectfamilies in één instrument kunnen samenwerken. Granular processing laat audio uiteenvallen in fragmenten die opnieuw gerangschikt, gepitcht, omgekeerd en verspreid kunnen worden.

Dit zijn inspiratiebronnen en geen implementatie-eisen. Ontwikkel eigen algoritmen en een eigen bediening; kopieer geen Eventide-code of beschermde implementaties.

## 3. FX is de Morphic-transformatielaag

Maak FX niet tot een geïsoleerde zesde dimensie. FX verbindt de vijf bestaande dimensies:

| Dimensie | FX-relatie |
|---|---|
| PITCH | Harmonische echo's, intervalschaduwen, microtonale trails |
| TIMBRE | Resonantie, filtering, saturatie, granular en spectrale kleur |
| MOTION | Modulatie, feedbackbeweging, reverse, glide en trajecten |
| RHYTHM | Tempo-taps, gates, stutters, repeats en probabilistische echo's |
| SPACE | Reverb, diffusie, diepte, breedte en bewegende stemposities |

Een effect mag meerdere dimensies tegelijk transformeren. Een pitch-delay kan bijvoorbeeld de actuele harmonie volgen, ritmisch bewegen en elke repeat op een andere ruimtelijke positie plaatsen.

## 4. Vijf FX-families

### HARMONIC — toonhoogte als materiaal
- Diatonische harmonizer en intelligente intervalstemmen.
- Micro-pitch, detuning, chorusverdubbeling en octaver.
- Harmonische delay, reverse pitch trails en interval-feedback.
- Optionele context uit toonladder, modus, akkoord, ORBIT-geometrie en actieve stemmen.

### TEMPORAL — tijd als materiaal
- Mono/stereo/multi-tap, ping-pong en polyrhythmische delay.
- Reverse delay, tape-achtige instabiliteit, swell en freeze.
- Stutter, glitch en granular delay.
- Echo's kunnen uitgroeien tot zelfstandige ritmische stemmen.

### SPATIAL — ruimte als materiaal
- Room, plate, hall, cloud, shimmer en reverse reverb.
- Diffusion, early-reflection-achtige structuren, stereo decorrelation.
- Bewegende ruimte, orbitale beweging en relationele plaatsing.
- SPACE betekent niet alleen pan: ook nabijheid, diepte en relaties tussen stemmen.

### MOTION — beweging als materiaal
- Chorus, ensemble, flanger, phaser, vibrato, tremolo en autopan.
- Ringmodulation en frequency-shift-achtige kleur.
- Envelope-, transient-, gesture- en cross-voice-gestuurde modulatie.
- Modulatie hoeft niet altijd uit een standaard-LFO te komen.

### MATTER — klank als materiaal
- Multimode filters, resonatoren, saturation en waveshaping.
- Formantachtige resonanties, noise/excitation en transient shaping.
- Lo-fi degradatie als optionele textuur.
- Klankkarakters kunnen aanvoelen als glas, metaal, hout, lucht, vloeistof of stof; dit zijn abstracte speelkwaliteiten, geen realistische materiaalmodellen.

## 5. Speelbaar geheel: MORPH en FX-scenes

De speler moet niet voortdurend parameters programmeren. Eén centrale MORPH-beweging verandert meerdere gekoppelde eigenschappen tegelijk: pitch-shadow, delay-tijd, feedback, ruimtelijke omvang, modulatiesnelheid en textuurdichtheid. De beweging moet muzikaal begrensd zijn en onverwachte volumepieken of onbedoelde feedback voorkomen.

Gebruik vier betekenisvolle fysieke macro's als uitgangspunt, passend binnen de bestaande FM1-bediening:
- DENSITY: hoeveelheid taps, grains, stemmen of resonanties.
- MOTION: snelheid en karakter van verandering.
- SPACE: omvang, diepte en spreiding.
- FEEDBACK: hoeveelheid terugkerend en evoluerend materiaal.

De precieze mapping moet worden afgestemd op de bestaande knob-workflow. Verwijder geen bestaande Morphic-functies zonder expliciete ontwerpbeslissing.

FX-scenes zijn muzikale gedragingen, geen parameterlijsten. Startvoorbeelden:
- HALO: micro-pitch, zachte ensemblebeweging en brede beheerste ruimte.
- AFTERIMAGE: harmonische delay die noten als schaduwen achterlaat.
- INFINITE GARDEN: lange evoluerende reverb met subtiele feedbackbeweging.
- CRYSTAL BLOOM: gepitchte reverse-fragmenten die uit noten groeien.
- PULSE ARCHITECT: ritmische taps, gates en stutter die de groove aanvullen.
- MIRROR LAKE: spiegelende, vertraagde en ruimtelijk bewegende stemmen.
- DUST MEMORY: granular/lo-fi fragmenten die langzaam vervagen.
- METAL ORGANISM: resonatoren, modulatie en gecontroleerde feedback.
- VOID: minimale bron met een enorme ruimtelijke staart.
- LIVING ROOM: kleine warme ruimte en subtiele ensemblebeweging.

Elke scene moet meteen muzikaal bruikbaar zijn. MORPH laat de speler binnen die scene bewegen zonder eerst een effectketen te hoeven bouwen.

## 6. Eén geïntegreerde FX-architectuur

Gebruik geen onbeperkte plugin-keten. Bouw een kleine, begrensde FX-graph met herbruikbare DSP-blokken. Conceptuele route:

VOICE / INSTRUMENT PARTS → PRE-FX → HARMONIC & TEMPORAL SENDS → SPATIAL FIELD → OUTPUT

Ondersteun waar haalbaar serie- en parallelroutes. Gebruik per-voice verwerking alleen waar dit muzikaal noodzakelijk en betaalbaar is. Dure reverb-, delay- en granularblokken moeten bij voorkeur via gedeelde sends/bussen werken. Houd de droge stemmen helder.

Bij scene-wissels moeten effectstaarten waar mogelijk blijven uitklinken. Als twee volledige engines te duur zijn, gebruik dan gedeelde tail-buffers, een lichte crossfade of een gecontroleerde overgang. Claim geen volledige dual-engine spillover voordat dit op de FM1 gemeten is.

## 7. Harmonic Intelligence: samenhang zonder muzikale censuur

Bied twee globale gedragingen:
- HARMONIC: contextbewust; gebruikt optioneel toonladder, modus, akkoord, actieve noten, sequencer/arp en keyboardgeometrie.
- FREE: vrij, dissonant, microtonaal en experimenteel.

Voorbeelden: een harmonizer kan intervallen kiezen die passen bij de modus; een delay kan afwisselend grondtoon, terts, kwint of bewust gekozen spanning toevoegen; granular grains kunnen rond harmonische ankerpunten ontstaan; feedback kan langzaam naar een geselecteerde resonantie bewegen.

Het systeem mag dissonantie nooit automatisch wegpoetsen. De speler houdt de artistieke controle.

## 8. AUDIOVISUAL CANVAS — geluid en beeld als één gebeurtenis

Het scherm wordt geen spectrum-meter of parameterpaneel. Het wordt een levende schildering die dezelfde interne toestand gebruikt als de audio-engine.

| Muzikale eigenschap | Visuele taal |
|---|---|
| PITCH | Verticale positie, harmonische afstand, kleurtemperatuur |
| TIMBRE | Textuur, korrel, scherpte, transparantie en materiaal |
| MOTION | Stroming, richting, snelheid en vervorming |
| RHYTHM | Pulsen, ringen, herhalingen en patronen |
| SPACE | Diepte, schaal, spreiding, lagen en parallax |
| FEEDBACK | Sporen, echo's, nabeelden en recursieve patronen |
| GRANULAR | Deeltjes, fragmenten, nevels en samenvloeiende wolken |
| RESONANCE | Lijnen, knopen, staande golven en gloeiende velden |

Drie visuele lenzen tonen hetzelfde levende systeem:
- CANVAS: het totale muzikale schilderij; stemmen en effecten vormen één beeld.
- TRACE: de tijdgeschiedenis; noten en gebaren laten sporen achter die vervagen of transformeren.
- TOPOLOGY: relaties, feedbackpaden, harmonische verbindingen, ruimtelijke velden en SYNAPTIC-peers.

Een verandering moet hoorbaar én zichtbaar zijn. Meer feedback geeft langere/complexere sporen; meer diffusion maakt vormen zachter; pitch shift vertakt sporen; stutter fragmenteert het beeld; granular maakt een klank tot een deeltjesveld; freeze bewaart tijdelijk de huidige visuele toestand.

Audio en graphics gebruiken dezelfde control-state en event-data. De audio-engine is leidend. Rendering mag nooit de audiothread blokkeren.

## 9. Buiten de gebruikelijke effectcategorieën

### Resonance Cartography
Elke gespeelde noot laat een resonantiepunt achter. Punten trekken elkaar aan of stoten elkaar af op basis van interval, ritme en timbre. Het effectveld wordt een kaart van de gespeelde muziek.

### Harmonic Weather
Een langzaam veranderend harmonisch klimaat beïnvloedt echo's, resonanties en pitch trails. Spelers kunnen het klimaat met hun gebaren veranderen.

### Time Sculpture
Een frase kan worden uitgerekt, bevroren, achteruit doorlopen, in korrels uiteenvallen of in verschillende snelheden tegelijk verder leven.

### Memory Reverb
Een ruimtelijke staart bewaart een beperkte muzikale afdruk van eerdere gebeurtenissen. Nieuwe noten kunnen die afdruk opnieuw activeren of transformeren. Begin met een lichte, begrensde implementatie; volledige audiorecording is niet nodig.

### Cross-Voice Alchemy
Een stem kan een andere stem beïnvloeden: een lage drone opent bijvoorbeeld de resonantie van een hoge stem, of een hoge stem moduleert de delay van het middenregister. Dit gedrag moet instelbaar en muzikaal begrensd zijn.

### Synaptic FX Ecology
Peers kunnen verschillende effectbijdragen leveren: harmonische schaduwen, ritmische fragmenten, ruimtelijk veld of timbrale resonantie. Iedere node behoudt lokale controle. Deel waar mogelijk control-events en muzikale metadata; BLE MIDI is geen garantie voor betrouwbare multichannel-audio-overdracht.

### The Effect Becomes the Instrument
In een speciale speelmodus kan het keyboard resonantiepunten plaatsen, echo's oproepen, grains vangen of een ruimtelijk veld vervormen. FX wordt dan zelf een speeloppervlak.

## 10. De usual suspects, opnieuw gedacht

| Familie | Vertrouwde ingang | LIMINAL-uitbreiding |
|---|---|---|
| Reverb | Room, Plate, Hall | Living spaces, harmonic memory, freeze worlds |
| Delay | Mono, Stereo, Ping-pong | Harmonic, reverse, evolving, polyrhythmic |
| Pitch | Octave, Harmonizer, MicroPitch | Contextuele stemmen, pitch ecology, interval trails |
| Modulation | Chorus, Flanger, Phaser, Tremolo | Gesture-driven, cross-voice, morphing modulation |
| Filter | LP/HP/BP, resonant filter | Material morphing, resonance cartography |
| Dynamics | Compressor, gate, transient | Expressive envelope, rhythmic breathing, adaptive articulation |
| Drive | Saturation, waveshaping | Material transformation, controlled spectral growth |
| Granular | Grain delay, stutter, freeze | Time sculpture, memory fragments, evolving clouds |
| Spatial | Pan, width, autopan | Relational space, orbit, depth and moving fields |

De klassieke categorieën zijn de toegankelijke ingang. De LIMINAL-interacties zijn de reden om het instrument verder te ontdekken.

## 11. DSP- en hardwarestrategie

De FM1-capaciteit is beperkt; ontwerp daarom gelaagd en meet alles op echte hardware.

- BASIS: lichte modulatie, eenvoudige stereo-delay, eenvoudige gedeelde ruimte, filtering en zachte saturatie.
- GEDEELDE DSP: multi-tap/reverse delay, grotere reverbstructuren, resonatorbanken, pitch-processing en complexere modulatie.
- EXPERIMENTEEL: granular clouds, meerdere feedbacknetwerken en cross-voice-interacties; automatisch vereenvoudigen als de CPU-belasting te hoog wordt.

Meet cycles, RAM, latency en audiodeadline per algoritme. Gebruik vaste buffers en begrensde feedback. Bescherm tegen DC-offset, clipping en gain-opbouw. Behoud output headroom en droge stemcontinuïteit. Geef note-off prioriteit. Laat visuele rendering nooit audio blokkeren. Bij overbelasting moet de klank gecontroleerd eenvoudiger worden, niet wegvallen.

## 12. Ontwikkelfasen

1. FX-basisbus: wet/dry, send/return, gain staging, bypass en scene-selectie.
2. Usual suspects: lichte delay, reverb, chorus/modulation, filter en saturation.
3. Harmonic layer: contextuele pitch- en intervaltransformaties.
4. Temporal layer: multi-tap, reverse, rhythmic delay, freeze en stutter.
5. Spatial field: gedeelde ruimtelijke bus, breedte en bewegende ruimte.
6. MORPH-scenes: één speelbare macro die meerdere parameters muzikaal laat evolueren.
7. Audiovisual Canvas: audio-state gekoppeld aan CANVAS, TRACE en TOPOLOGY.
8. Experimental ecology: granular, Resonance Cartography, Memory Reverb en Cross-Voice Alchemy.
9. SYNAPTIC FX: gedeelde muzikale control-events en collectieve effectrelaties.
10. Hardwareprofiling en optimalisatie op fysieke FM1-hardware.

## 13. Acceptatiecriteria

- De klassieke FX-categorieën zijn herkenbaar en direct bruikbaar.
- FX voelt als onderdeel van het instrument, niet als los effectmenu.
- Een FX-scene is zonder uitgebreide programmering muzikaal bruikbaar.
- MORPH verandert meerdere parameters als één samenhangend gebaar.
- HARMONIC en FREE bieden zowel contextuele samenhang als experimentele vrijheid.
- Effecten kunnen de vijf Morphic-dimensies beïnvloeden.
- De droge stem blijft helder en bestuurbaar.
- Scene-overgangen veroorzaken geen onnodige harde onderbrekingen.
- Feedback en gain blijven begrensd.
- De visuele schildering reageert op dezelfde toestand als de audio.
- Graphics blokkeren de audiothread niet.
- DSP-belasting en geheugen zijn op fysieke FM1-hardware gemeten.
- SYNAPTIC deelt effectrelaties zonder afhankelijk te worden van ruwe audiostreams.

## 14. Richtinggevende ontwerpbeslissing

**FX wordt niet iets naast LIMINAL. FX wordt de manier waarop LIMINAL zijn muzikale wereld laat ontstaan.** De speler bouwt geen effectketen; de speler vormt een levend veld van harmonieën, herinneringen, resonanties, beweging en ruimte. Audio en beeld zijn twee verschijningsvormen van dezelfde muzikale gebeurtenis.

## Referenties

- Eventide H90 — effectfamilies, dual-algorithm-benadering en flexibele routing: https://www.eventideaudio.com/pedals/h90/
- Eventide — granular processing en ideeën achter Cosmic Web, Glitch, GrainMod en Stutter: https://www.eventideaudio.com/blog/exploring-granular-effects-in-the-h90-and-h9000/
- Eventide H90 — MicroPitch als referentie voor micro-intervalverdubbeling en pitch/delay-relaties: https://cdn.eventideaudio.com/manuals/h90/1.12.5/content/algorithms/pitch.html

Deze referenties zijn inspiratie en technische leesstof; LIMINAL implementeert een eigen ontwerp.

## Samenhang met modulatie en envelopes

FX-scenes en de AUDIOVISUAL CANVAS gebruiken dezelfde expressieve Movement Engine als de synthstemmen. Zie **[LIMINAL — MODULATION & ENVELOPE PLAYGROUND](LIMINAL_MODULATION_ENVELOPE_PLAYGROUND.md)**. Envelopes, gebaren en modulatie kunnen FX-parameters, sends, feedback, grain density en ruimtelijke beweging aansturen. Houd de relatie muzikaal en begrensd; de speler hoeft geen technische modulatiematrix te programmeren.
