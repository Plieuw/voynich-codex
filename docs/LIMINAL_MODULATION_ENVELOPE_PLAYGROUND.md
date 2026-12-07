# LIMINAL — MODULATION & ENVELOPE PLAYGROUND
## Expressie als speelgebaar, niet als modulatiematrix

**Ontwerpuitgangspunt:** gebruiksgemak en inspiratie zijn leidend. Modulatie en envelopes moeten net zo vanzelfsprekend aanvoelen als een toets aanslaan of een klank vervormen. De speler hoeft niet eerst een modulatierouter, ADSR-menu of lijst met bestemmingen te begrijpen.

De gebruikelijke synthbouwstenen blijven beschikbaar onder de motorkap. De gebruikerservaring wordt echter opgebouwd rond muzikale gebaren, gedrag en relaties.

## 1. De fundamentele verschuiving

Een traditionele synthesizer vraagt vaak:
- Welke bron kies ik?
- Welke bestemming kies ik?
- Hoeveel modulatie-depth?
- Welke polariteit, curve, rate en retrigger?
- Hoe routeer ik dit naar nog meer parameters?

LIMINAL vraagt liever:
- Wat moet de klank doen?
- Wanneer moet hij bewegen?
- Hoe reageert hij op mijn aanslag en speelgebaar?
- Moet hij ademen, groeien, stromen, pulseren, breken of blijven hangen?

Het systeem vertaalt die intentie naar envelope-, LFO-, transient-, follower-, sequencer- en cross-modulation-processen.

**Belangrijk:** verberg complexiteit niet door mogelijkheden weg te halen. Maak de eerste laag eenvoudig en inspirerend, en laat de onderliggende diepte op verzoek bereikbaar blijven.

## 2. Eén Movement Engine voor ENV en modulatie

Ontwerp ENV en modulatie als één samenhangende **Movement Engine**. Een beweging heeft:
- Een bron of trigger: toets, aanslag, release, nootduur, handeling, ritme, peer-event of interne cyclus.
- Een vorm: contour, curve, puls, golf, stap, drift, random walk of respons.
- Een tijdgedrag: direct, vertraagd, cyclisch, eenmalig, sustain, release of evoluerend.
- Een doel of invloed: klankmateriaal, pitch, filter/resonantie, amplitude, FX, ruimte, ritme of andere stemmen.
- Een karakter: zacht, strak, organisch, traag, nerveus, elastisch, onvoorspelbaar of mechanisch.

De speler kiest bij voorkeur eerst een muzikaal gedrag. De engine kiest passende technische modulatiebronnen en routes. Gevorderde gebruikers kunnen die keuzes openklappen en aanpassen.

## 3. Envelopes als levende articulatie

Behoud de klassieke ADSR als betrouwbare basis, maar maak die niet de enige manier waarop een klank zich door de tijd gedraagt.

Voeg expressieve envelope-karakters toe:
- **PLUCK:** snelle excitatie en natuurlijke uitklank.
- **BOW:** geleidelijke energieopbouw en aanhoudende druk.
- **BREATH:** zachte aanzet, dynamische sustain en organische release.
- **STRIKE:** sterke transient met een instelbare materiaalstaart.
- **SWELL:** langzame, vloeiende opbouw.
- **GATE:** strak en ritmisch aan/uit.
- **DRONE:** stabiele sustain met subtiele levende beweging.
- **ELASTIC:** respons met veerachtige aanzet en terugkeer.
- **FOLLOW:** contour volgt een inkomend audiosignaal of een interne stem-envelope waar technisch beschikbaar.

Een envelope mag uit meerdere gekoppelde fasen bestaan. Bijvoorbeeld: een korte transientlaag kan de aanslag bepalen, terwijl een langzamere body-envelope de resonantie en timbre laat openbloeien.

### 3.1 ADSR blijft beschikbaar

ADSR moet altijd als begrijpelijke kern beschikbaar blijven, maar de speler hoeft niet elk stadium afzonderlijk te programmeren. Toon eerst een visuele contour en een paar muzikale keuzes zoals kort/lang, scherp/zacht, stabiel/ademend. De ADSR-parameters verschijnen als detailniveau.

### 3.2 Expressieve aanslag en release

Gebruik velocity, nootduur, aftertouch of andere werkelijk beschikbare inputbronnen om expressie te sturen. Veronderstel geen hardware-input die niet aanwezig is; inventariseer de FM1-bediening en MIDI-inputs eerst.

De release is muzikaal belangrijk: loslaten kan een klank laten uitdoven, terugveren, uiteenvallen in grains, een delay-spoor vrijgeven of een resonantie laten nagloeien. Maak dit per karakter instelbaar.

## 4. Modulatie als gedrag in plaats van losse LFO's

De klassieke LFO-vormen blijven als bouwstenen bestaan: sine, triangle, saw, ramp, square, sample & hold en noise/random. Maar presenteer ze niet als de primaire creatieve taal.

Ontwikkel speelbare bewegingstypes:
- **BREATHE:** langzame, organische cyclische beweging.
- **WAVE:** vloeiende periodieke beweging.
- **PULSE:** ritmische modulatie, gesynchroniseerd of vrijlopend.
- **WANDER:** begrensde random walk of drift.
- **ORBIT:** herhalende beweging langs meerdere bestemmingen.
- **JITTER:** kleine onregelmatige variaties.
- **TIDE:** zeer langzame opbouw en terugtrekking.
- **FOLLOW:** beweging reageert op aanslag, envelope of externe input.
- **CASCADE:** een beweging activeert of beïnvloedt een volgende.
- **GESTURE:** modulatie volgt de snelheid, richting of duur van een speelhandeling.

Een beweging kan meerdere doelen tegelijk beïnvloeden met verschillende intensiteiten en polariteiten. Bijvoorbeeld: BREATHE opent de filterresonantie, verbreedt subtiel de ruimte en verandert de timbre-mix.

## 5. Geen modulatiematrix als hoofdinterface: de Modulation Garden

Maak de grafische bediening een **Modulation Garden**: een levend veld waarin bewegingen en klankonderdelen zichtbaar met elkaar verbonden zijn.

Visuele metaforen:
- Bewegingsbronnen zijn levende vormen of pulserende organismen.
- Bestemmingen zijn klankonderdelen, stemmen of FX-gebieden.
- Verbindingen tonen welke beweging invloed uitoefent.
- De sterkte van een verbinding wordt zichtbaar door dikte, helderheid of beweging.
- Een langzame envelope groeit als een vorm; een snelle transient verschijnt als een korte lichtpuls.
- Een cyclische modulatie tekent een baan; random drift laat een organisch spoor achter.

De speler kan een verbinding intuïtief selecteren of een bewegingsvorm naar een doel slepen indien de UI-interactie dit ondersteunt. Dezelfde verbindingen kunnen ook via de fysieke knoppen en eenvoudige focus/navigatie worden bediend. De grafiek mag nooit de enige manier zijn om de functie te bereiken.

## 6. Eén gebaar, meerdere muzikale gevolgen

De onderscheidende LIMINAL-functie is **Morphic Modulation**: één expressieve beweging kan meerdere dimensies tegelijk beïnvloeden.

Voorbeelden:
- Een sterke aanslag maakt TIMBRE helderder, verhoogt de transient en stuurt een korte ruimtelijke impuls.
- Een lange noot laat MOTION langzaam groeien en opent een harmonische delay-send.
- Loslaten laat een resonantie achter die in SPACE uitwaaiert en in TEMPORAL een spoor achterlaat.
- Een ritmische cel triggert een puls die de filterbeweging en delay-taps samen laat ademen.
- Een peer-event kan een bestaande beweging tijdelijk versterken of van karakter veranderen.

Gebruik per bestemming een instelbare invloed en begrenzing. Zo blijft het systeem expressief zonder onbedoelde volumepieken of oncontroleerbare modulatie.

## 7. Modulation Characters — direct speelbare persoonlijkheden

Voorinstellingen zijn complete gedragingen, geen losse LFO-presets:
- **ORGANIC:** kleine variaties, zachte curves, subtiele drift.
- **MECHANICAL:** precieze timing, herhaalbare curves, strakke pulsen.
- **ELASTIC:** veerachtige respons, overshoot en terugkeer.
- **FLUID:** vloeiende, continue overgangen.
- **VOLCANIC:** trage opbouw met plotselinge maar begrensde uitbarstingen.
- **FRACTAL:** bewegingen die op verschillende tijdschalen verwant zijn.
- **BREATHING:** ademende amplitude, timbre en ruimte.
- **CHAOTIC:** gecontroleerde instabiliteit met duidelijke grenzen.

Elke character moet muzikaal bruikbaar zijn zonder dat de gebruiker een matrix hoeft te configureren. Daarna kan de gebruiker de onderliggende beweging verfijnen.

## 8. Envelope en modulatie moeten FX en Morphic mee vormgeven

De Movement Engine is niet beperkt tot oscillator- of filterparameters. Hij kan invloed uitoefenen op:
- De vijf Morphic-dimensies.
- FX-sends en effectparameters.
- Harmonische schaduwen en pitch trails.
- Granular density en grain position.
- Reverb diffusion en feedback.
- Ruimtelijke trajecten.
- TOTEM-objecten en MYCELIUM-vertakkingen.
- De intensiteit van SYNAPTIC-invloed.

Voorbeeld: een STRIKE-envelope kan de klank aanvankelijk helder en direct maken, een korte resonantie-explosie sturen en vervolgens de ruimte laten nagloeien. Dezelfde contour wordt zichtbaar in het AUDIOVISUAL CANVAS als een heldere inslag die uitwaaiert in een langzaam vervagend spoor.

## 9. Modulation Memory — beweging die leert van de frase

Onderzoek een beperkte vorm van geheugen:
- De engine kan de vorige beweging onthouden.
- Een herhaalde frase kan subtiel variëren.
- De tweede aanslag kan anders reageren dan de eerste.
- Een beweging kan opbouwen over meerdere noten en daarna ontspannen.
- Een patroon kan op verschillende tijdschalen tegelijk bewegen.

Dit moet reproduceerbaar en instelbaar blijven. Bied een duidelijke reset/neutraliseerfunctie en voorkom dat verborgen geheugen de speler het gevoel geeft de controle kwijt te zijn.

## 10. Usability: progressive disclosure

De interface heeft drie niveaus:

### Niveau 1 — SPEEL
Een klein aantal direct begrijpelijke keuzes: gedrag, intensiteit, snelheid en expressiviteit. De speler kan meteen muziek maken.

### Niveau 2 — VORM
De speler ziet de envelope-contour, beweging, bestemmingen en onderlinge invloed. Parameters kunnen intuïtief worden aangepast.

### Niveau 3 — DIEPTE
Alle technische details zijn beschikbaar: ADSR-tijden, curves, LFO-rate, phase, sync, depth, polarity, smoothing, retrigger, source selection, routing en modulatiebegrenzing.

De niveaus zijn verschillende dieptes van dezelfde functie, geen aparte systemen. Een wijziging op één niveau moet overal coherent zichtbaar zijn.

## 11. Fysieke bediening en scherm

De fysieke FM1-bediening blijft leidend. Geen virtuele knoppen als vervanging voor de hardwareknoppen. Gebruik contextgevoelige bediening met duidelijke feedback en behoud de bestaande workflow waar mogelijk.

Het scherm toont:
- De actuele envelope als bewegende contour.
- De beweging als baan, puls of organische vorm.
- De bestemmingen die worden beïnvloed.
- De relatie tussen modulatie en de vijf Morphic-dimensies.
- De bijdrage van FX en SYNAPTIC waar actief.

Een gebruiker moet kunnen spelen zonder naar het scherm te kijken. Het scherm verdiept begrip en inspiratie, maar is geen vereiste voor iedere handeling.

## 12. Technische architectuur

Voorgestelde modulaire bouwstenen:
- **Gesture/Input Capture:** key events, velocity, note duration, beschikbare expressie-inputs en peer events.
- **Envelope Engine:** ADSR, multi-stage contours, transient/body/release gedrag.
- **Motion Generator:** cyclische, random, sequenced, gesture-following en evolving bewegingen.
- **Modulation Router:** bounded routes naar voice, Morphic, FX en spatial parameters.
- **Morphic Coupling:** relaties tussen PITCH, TIMBRE, MOTION, RHYTHM en SPACE.
- **Visual State Export:** compacte state/events voor de UI; audio blijft leidend.

Realtime-eisen:
- Geen dynamische allocatie of blocking in de audiothread.
- Gebruik vaste buffers en begrensde eventqueues.
- Smooth parameterwijzigingen om clicks en zipper noise te voorkomen.
- Beperk modulatiepieken en voorkom onbedoelde DC-offset of feedbackgroei.
- Geef note-off en voice-release prioriteit.
- Laat graphics en netwerkverkeer nooit audio blokkeren.
- Meet CPU- en geheugenimpact per stem en per modulatiebron.
- Schaal dure modulatiebronnen waar nodig via gedeelde processen.

## 13. Ontwikkelvolgorde

1. Breng alle beschikbare fysieke en MIDI-expressiebronnen in kaart.
2. Maak een betrouwbare ADSR- en envelope-basis met visuele contour.
3. Voeg PLUCK, BOW, BREATH, STRIKE, SWELL, GATE en DRONE toe.
4. Bouw de Motion Generator met BREATHE, WAVE, PULSE, WANDER en FOLLOW.
5. Implementeer Morphic Modulation met veilige multi-destination routes.
6. Koppel Movement Engine aan FX-scenes en AUDIOVISUAL CANVAS.
7. Ontwikkel Modulation Garden en de drie usability-niveaus.
8. Voeg modulation memory en SYNAPTIC-beïnvloeding toe.
9. Profileer en valideer op fysieke FM1-hardware.

## 14. Acceptatiecriteria

- Een beginnende speler kan binnen enkele seconden een expressieve beweging kiezen en horen.
- De basisbediening vereist geen kennis van LFO's, ADSR of modulatierouting.
- ADSR en klassieke LFO's blijven beschikbaar voor gevorderde gebruikers.
- Eén beweging kan meerdere bestemmingen muzikaal samenhangend beïnvloeden.
- Envelope en modulatie zijn zichtbaar als dezelfde beweging die de audio-engine uitvoert.
- Bewegingen zijn begrensd, voorspelbaar genoeg om te bespelen en eenvoudig te neutraliseren.
- De fysieke bediening blijft bruikbaar zonder grafische interface.
- De UI heeft SPEEL, VORM en DIEPTE als progressive disclosure, geen losse parallelle systemen.
- FX, Morphic en SYNAPTIC kunnen de Movement Engine gebruiken zonder de audiothread te blokkeren.
- CPU, geheugen en latency zijn op echte FM1-hardware gemeten.

## 15. Ontwerpbeslissing

**LIMINAL moet modulatie niet laten voelen als programmeren, maar als het vormgeven van gedrag. Envelopes zijn geen instellingen voor een noot; ze zijn de manier waarop een klank leeft, reageert, ademt en verdwijnt.**

Dit ontwerp is bedoeld als gedeelde richting voor DSP-, synth-, UI-, FX- en firmwareagents.