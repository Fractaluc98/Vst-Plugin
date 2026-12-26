#pragma once
// Phase 8 (Teil 2): Tooltip-Texte. Eine zentrale Liste, getrennt von describe() (Hinweiszeile).
// Regeln: selbsterklärende Regler bekommen keinen Eintrag (kein Tooltip);
// einfache Regler einen Satz, komplexe musikalische Regler höchstens zwei Sätze.
// Regler, die es mehrfach gibt (LFO 1–4, Akkord-Ebene), stehen einmal mit „*“ als Platzhalter.
#include <map>
#include <string>

namespace fk
{
inline const std::map<std::string, const char*>& tooltipTexts()
{
    static const std::map<std::string, const char*> t = {
        // ---- Kopfzeile ----
        { "keymap",       "Einrasten korrigiert Töne außerhalb der Skala. „Nur weiße Tasten“ legt die Skala auf die weißen Tasten, C ist der Grundton." },
        { "inRoot",       "Woher der Grundton beim Spielen kommt: erste, tiefste oder letzte Taste oder der erkannte Akkord." },
        { "noteLen",      "Macht alle Noten kürzer (knackig) oder länger (gebunden). Glide-Noten werden nicht gekürzt." },
        { "octShift",     "Verschiebt die MIDI-Ausgabe aller Module um ganze Oktaven, auch im Export. Töne außerhalb des MIDI-Bereichs werden nicht gesendet." },
        { "masterVol",    "Sendet CC7 (MIDI-Lautstärke) auf allen benutzten Kanälen; Aus sendet nichts. Reagiert der Synth (z. B. Serum) nicht, einmal per MIDI-Learn zuweisen." },
        { "meIntel",      "Intelligente Melodie-Engine: ändert eine Note nur, wenn es musikalisch besser passt. Aus = bisheriges Verhalten." },
        { "meProfile",    "Bewahren ändert fast nichts, Interpretieren korrigiert und glättet, Verwandeln formt die Melodie freier um." },
        { "meStrength",   "Wie stark die Engine innerhalb des Modus eingreift." },
        { "meCourage",    "Mut: wählt öfter auch die zweitbeste gute Note. Mit gleichem Seed immer gleich." },
        { "masterVel",    "Skaliert die Anschlagstärke aller neuen Noten, live und im Export. Wirkt nur, wenn der Synth Velocity auf die Lautstärke legt." },
        { "preview",      "Spielt die Ausgabe mit dem eingebauten Vorhör-Klang, ohne externen Synth." },
        { "hostSync",     "An: Tempo kommt von Cubase/Ableton. Aus: eigenes Tempo." },
        { "freeBpm",      "Tempo, wenn „Tempo vom Host“ aus ist." },
        { "swing",        "Verschiebt jeden zweiten Step nach hinten." },
        { "arpStable",    "An: Zufall-Aktion und Chance des ARP hängen nur von der Song-Position ab, jeder Bounce und Loop klingt gleich. Aus: wie bisher." },
        { "densAll",      "Dünnt alle gespielten Noten gleichmäßig aus; 100 % spielt alles wie bisher. An derselben Song-Position fällt immer dieselbe Note weg, auch im Export." },

        // ---- GENERATOR ----
        { "genLevel",     "Wie fein der Rhythmus aufgeteilt wird: von einer Note pro Kick bis zu Sechzehnteln und Figuren neben dem Beat. Ganz oben (7): durchgehend Sechzehntel." },
        { "genComplex",   "Wie fein der Rhythmus aufgeteilt wird: von einer Note pro Kick bis zu Sechzehnteln und Figuren neben dem Beat." },
        { "genPhrase",    "Länge des rhythmischen Satzes, der sich wiederholt." },
        { "genLength",    "Gesamtlänge des Patterns; 16 Steps sind bei 1/16 ein Takt." },
        { "genTone",      "Welche Töne der Rhythmus bekommt: Grundton, Oktaven, Grundton + Quinte oder Skala. Der Rhythmus bleibt dabei gleich." },
        { "genBassTone",  "Welche Töne die Bassline nutzt: nur Grundton, Oktave in der Mitte, Grundton-Quinte-Oktave, melodisch oder Beat-Wechsel. Würfeln bleibt in der gewählten Stufe." },
        { "genRhythm",    "Rhythmus aus Zellen (erst Rhythmus, dann Töne) oder Zufall pro Step." },
        { "genStructure", "Wie Phrasen sich wiederholen: gleich, als Frage und Antwort oder leicht verändert." },
        { "genAnswer",    "Gleich: jede Phrase identisch. Antwort: jede zweite Phrase beginnt gleich und endet anders." },
        { "genRoll",      "Grundmuster der Bassline: Rolling, Offbeat, Broken oder Triolen." },
        { "genFill",      "Charakter des Fills am Ende: Melodisch, Rhythmisch, Steigend, Fallend, Oktavsprünge, Rolls oder Stop-and-Go. Zufall nur, wenn du ihn wählst." },
        { "genFillLen",   "Wie viele Beats (1–4) der Fill am Ende einnimmt. Nur dieser Bereich ändert sich, die Bassline davor bleibt unangetastet." },
        { "genFillWhere", "Ob der Fill nur am Ende, alle 2 Takte oder in jedem Takt kommt." },
        { "genContour",   "Richtung, in die das Motiv durch die Skala wandert." },
        { "genNoteAmt",   "Wie viele Sechzehntel belegt sind: 100 % = jeder Sechzehntel, weniger = gezielt ausgedünnt. Auto = so wie gewürfelt." },
        { "genMotif",     "Wie viele Töne das wandernde Motiv hat." },
        { "genAccent",    "Wie stark die Noten auf den Beats betont werden." },
        { "genRange", "Wie weit die Melodie nach oben springen darf. 1 = wie bisher; höhere Werte geben gelegentliche Spitzen, die Melodie bleibt meist unten." },
        { "genVelRand", "Wie unterschiedlich die Velocity der Noten ausfällt. 0 = alle gleich laut, höhere Werte klingen lebendiger." },
        { "velMin", "Leiseste Velocity, die erzeugt wird. Zusammen mit Max bestimmt sie, wie dynamisch das Pattern klingt." },
        { "velMax", "Lauteste Velocity, auf der die Betonungen liegen. Der Abstand zu Min entscheidet über die Dynamik." },
        { "genJump",      "Wie oft die Melodie in höhere Lagen springt (bis zu Umfang Okt.). Bei der Bassline: wie oft sie nach oben in die Melodie springt." },
        { "genAnchor",    "Wie oft die Note auf der Kick auf dem Grundton bleibt; hoch hält den Bass stabil." },
        { "genGlide",     "Lässt Töne ineinander gleiten: Die Stärke bestimmt, wie weit sich die Noten überlappen, und sendet MIDI-CC 5. Für Slides bei Mono-Synths." },
        { "genLegato",    "Bei wie vielen Noten mit Tonwechsel der Glide angewendet wird. Wenig = einzelne Slides, viel = durchgehend gebunden." },
        { "genGateRand",  "Wie unterschiedlich lang die Noten sind." },
        { "genEnding",    "Die Phrase endet mit einer längeren Note und kommt so zur Ruhe." },
        { "genEvolve",    "Am Anfang statisch, gegen Ende mehr Bewegung." },
        { "genTension",   "Spannungstöne vor der Rückkehr zum Grundton." },
        { "genRatchet",   "Zerhackt Noten in schnelle 32stel/64stel, vor allem am Phrasenende." },
        { "genShift",     "Wie oft ganze Beats auf einen benachbarten Grundton rücken (nur bei Töne = Beat-Wechsel)." },
        { "genBar2",      "Takt 2 wie Takt 1 mit anderem Ende oder mit mehr Variation." },
        { "bassDiceFree", "Würfeln kombiniert Bass-Bausteine frei statt nach den gelernten Mustern. Klingt ungewöhnlicher, aber weniger vertraut." },
        { "genStaccato",  "Links lange, rechts kurze, knackige Noten." },
        { "genDensity",   "Links mehr Pausen, rechts mehr Noten." },
        { "patRate",      "Notenwert pro Step; T = Triole." },
        { "expEvolve",    "VARIATIONEN an: Spätere Wiederholungen bekommen andere Töne – live genauso wie im MIDI-Clip, in der Pianoroll bernsteinfarben umrandet. Aus: live und Clip spielen genau die Pianoroll." },
        { "liveEvolve",   "Beim Spielen laufen 8 Varianten nacheinander." },
        { "bassHome",     "An: Die Bassline spielt immer genau die Pianoroll, die Taste startet und stoppt nur. Aus: Die Taste bestimmt den Grundton." },
        { "patAuto",      "Spielt das Pattern mit dem Song, ohne dass eine Taste gehalten wird." },
        { "rootFollow",   "An: Die Note im Cubase-Clip wird zum Grundton (G1 im Clip = Pattern in G ab G1). Nur bei laufender DAW." },
        { "lvStrength",   "Wie stark die Variation von deiner Melodie abweicht." },
        { "lvWhat",       "Was sich ändern darf: Töne, Rhythmus oder beides." },
        { "lvShape",      "Wie sich die Variation über die Länge verteilt." },
        { "lvCplx",       "Wie viele kleine Änderungen gleichzeitig passieren." },
        { "lvRange",      "Wie weit sich Töne von der Vorlage entfernen dürfen." },

        // ---- KOSMOS ----
        { "musterMode",   "Strict: die Mutter-Skala pur. Constrain: nur Töne aus deiner Skala; Hybrid: fremde Töne als Akzent auf leichten Zählzeiten." },
        { "musterPole",   "Plus läuft der Stern aufwärts, Minus gespiegelt abwärts." },
        { "mzFig",        "Wie die Töne des Musters gespielt werden: linear, in Terzsprüngen, in Gruppen, fraktal, gespiegelt oder als Echo." },
        { "mzDir",        "Laufrichtung durch die Töne, z. B. hoch, runter, Spirale aus der Mitte oder Zufallsweg." },
        { "mzRhy",        "Rhythmus, auf dem die Figur liegt." },
        { "mzChaos",      "Wie stark die Figur bei jedem Durchlauf abweicht." },
        { "mzEvo",        "Wie stark sich das Muster über die Zeit entwickelt." },
        { "mzVary",       "Wechselt mit der Zeit zwischen Varianten desselben Musters." },
        { "mzDens",       "Anteil der Steps mit Note." },
        { "mrBars",       "Wie viele Takte jedes Kapitel der Kosmos-Reise dauert." },
        { "mrArc",        "Spannungsverlauf über die Kapitel der Kosmos-Reise." },
        { "geoForm",      "Geometrische Form, deren Punkte zu Tönen und Rhythmus werden." },
        { "geoSym",       "Wie viele Symmetrie-Achsen die Form hat; mehr Achsen ergeben mehr Wiederholung." },
        { "geoRot",       "Dreht die Form; dadurch beginnt die Tonfolge an einer anderen Stelle." },
        { "geoExp",       "Zieht die Form auseinander oder zusammen: größere oder kleinere Tonsprünge." },
        { "geoDist",      "Verzerrt die Form und bricht die Regelmäßigkeit auf." },
        { "geoCplx",      "Wie verschlungen die Form ist; höher ergibt eine bewegtere Tonfolge." },
        { "geoEvo",       "Wie stark sich die Form mit der Zeit verändert." },
        { "cl*On",        "Fügt jeder Einzelnote Akkordtöne aus deiner Skala hinzu. Melodie, Rhythmus und Längen bleiben, aus = wie bisher." },
        { "cl*Type",      "Welcher Akkord zu jeder Note dazukommt: Dreiklang, Quinte, Sus4, Sus2 oder Septakkord aus deiner Skala." },
        { "cl*Dens",      "Bei welchen Noten ein Akkord dazukommt: jede Note, nur betonte Viertel oder nur am Taktanfang." },
        { "cl*Pos",       "Ob die Akkordtöne über oder unter der gespielten Note liegen." },
        { "chordLead",    "Jeder neue Akkord nimmt die Lage mit der kleinsten Bewegung zum vorigen – klingt wie ein Pianist, bleibt im Tonraum." },
        { "journeyBars",  "Kapitel-Raster der Stern-Reise. Das Reise-Tempo bleibt immer gleich: kurze Kapitel werden aufgefüllt, dichte auf ein Vielfaches verlängert." },
        { "journeyChaos", "0 spielt die Reise wie gebaut, die Mitte erfindet neue Melodien aus den Sternentönen. 100 % ist ganz neu mit Ratchets, immer in deiner Skala." },
        { "journeyEvolve","Mit Chaos über 0 klingt jeder Durchlauf ein Stück anders." },
        { "journeySoft",  "Begrenzt Zusammenklänge auf höchstens 4 Töne, damit es weniger schräg klingt." },
        { "journeyArc",   "Spannungsverlauf über alle Kapitel der Reise." },
        { "journeyVar",   "Wie unterschiedlich die Kapitel untereinander sind." },
        { "journeyMotif", "Ein wiederkehrendes Motiv verbindet die Kapitel." },
        { "journeyEndless", "Jede Runde entwickelt sich weiter: Reihenfolge und Material ändern sich, die Reise wiederholt sich nie." },
        { "helixMode",    "Spirale: Tonleiter für den ARP. Pitch: neuer Ton pro Schritt; Rhythmic: Ton bleibt, Rhythmus wandert; Dual: zwei gespiegelte Stimmen." },
        { "helixDir",     "Ob die Helix aufwärts, abwärts, pendelnd oder zufällig läuft." },
        { "helixInt",     "Größter Schritt in Skalenstufen: 1 nur Nachbartöne, 7 bis zur Oktave." },
        { "helixIntB",    "Größter Schritt von Stimme B in Skalenstufen." },
        { "helixProb",    "Wie wahrscheinlich eine Note wirklich klingt." },
        { "helixRep",     "Pitch/Dual: Ton bleibt gleich. Rhythmic: schnelle Rolls." },
        { "helixDens",    "Anteil der Schritte mit Note; Zählzeiten bleiben fast immer." },
        { "helixVel",     "Die Lautstärke folgt der Drehung der Helix, eine Umdrehung pro Takt." },
        { "helixRProb",   "Wie viele Schritte im Rhythmus angeschlagen werden." },

        // ---- DIALOG ----
        { "dlgMode",      "Antwort auf deine Phrase, Wege aus einer gehaltenen Note oder Gegenstimme live zu deinem Spiel." },
        { "dlgType",      "Art der Antwort, z. B. Variation, Umkehrung, Spiegel oder Oktav-Antwort." },
        { "dlgClean",     "Rückt deine Phrase aufs Raster, fasst Akkord-Getippe zu einer Note zusammen und glättet große Sprünge." },
        { "dlgChaos",     "Links bleibt die Antwort nah an deiner Phrase, rechts wird sie frei und überraschend." },
        { "dlgEvolve",    "Jede Antwort entwickelt sich ein Stück weiter, statt gleich zu bleiben." },
        { "dlgFreeze",    "Hält die letzte Antwort fest, statt bei jeder Phrase eine neue zu erzeugen." },
        { "dlgPath",      "Welcher der vier Wege aus der gespielten Note erklingt." },
        { "dlgPathLen",   "Wie lang der Weg ist." },
        { "dlgDist",      "Wie weit sich der Weg in Halbtönen von deiner Phrase entfernt." },
        { "dlgExport",    "Original: deine Noten. Response: die Antwort; Complete: beides mit den echten Abständen." },
        { "dlgTwoTracks", "Complete wird als zwei Spuren exportiert: deine Noten und die Antwort." },
        { "dlgThru",      "Deine eigenen Noten sind mit zu hören." },
        // ---- MELODIE ----
        { "meInMode",     "Original: deine Noten unverändert. Interpretation: nur die neue Melodie; Kombination: beides, die Melodie als zweite Stimme." },
        { "meOrigVel",    "Kombination: Lautstärke deiner Originalnoten. Auf 0 werden sie gar nicht gesendet." },
        { "meGenVel",     "Kombination: Lautstärke der erzeugten Melodie. Auf 0 wird sie gar nicht gesendet." },
        { "meGenOct",     "Oktave der erzeugten Melodie gegenüber deiner Taste." },
        { "meSeed",       "Gleicher Seed, gleiches Spiel, gleiche Einstellungen ergeben dieselbe Melodie." },

        // ---- STIMMEN ----
        { "vgMode",       "Wie die Stimmen zusammenspielen: alle zusammen, abwechselnd, nacheinander, als Ruf und Antwort oder schichtweise aufbauend." },
        { "vgSeg",        "Nach wie vielen Takten die aktiven Stimmen wechseln." },
        { "vgRotate",     "Verschiebt, welche Stimmen gerade spielen." },
        { "vgHarm",       "Wie stark die Stimmen auf Akkordtöne und Zusammenklang achten." },
        { "vgTension",    "Wie viele reibende Intervalle zwischen den Stimmen erlaubt sind." },
        { "vgEvoSpeed",   "Wie schnell sich die Motive über die Zeit verändern." },
        { "vgMutProb",    "Wahrscheinlichkeit, dass ein Motiv bei einer Wiederholung mutiert." },
        { "vgComplex",    "Wie verschachtelt Rhythmus und Tonfolge der Motive sind." },
        { "vgRepeat",     "Wie oft ein Motiv unverändert wiederkommt, bevor es sich ändert." },
        { "vgVariation",  "Wie stark sich Wiederholungen voneinander unterscheiden." },
        { "vgMemory",     "Wie viele frühere Motive gemerkt werden und zurückkehren können." },
        { "vgRecursion",  "Wie oft ein Motiv in sich selbst verschachtelt wird; höher klingt fraktaler." },
        { "vgMethod",     "Mathematisches Verfahren, nach dem neue Motive entstehen." },
        { "vgDensEvo",    "Die Dichte steigt und fällt langsam wie eine Welle." },
        { "vgOverlap",    "Wie stark sich Noten verschiedener Stimmen überlappen dürfen." },
        { "vgSilence",    "Wie oft ganze Abschnitte bewusst still bleiben." },
        { "vgRest",       "Anteil der Pausen innerhalb der Motive." },
        { "vgNoteProb",   "Wie wahrscheinlich jede einzelne Note wirklich klingt." },
        { "vgChaos",      "Wie stark die Stimmen bei jeder Wiederholung abweichen." },
        { "vgDens",       "Links mehr Pausen, rechts mehr Noten in allen Stimmen." },
        { "vgRateMul",    "Ändert das Tempo aller Stimmen gemeinsam." },
        { "voicesThru",   "Deine eigenen Noten sind mit zu hören." },
        { "vTracks",      "Beim Export bekommt jede Stimme eine eigene Spur." },

        // ---- AKKORDE ----
        { "progSurprise", "Wie weit neue Akkordfolgen vom Erwarteten abweichen." },
        { "progColor",    "Mehr Akkorde mit sus, 7 und add9 statt reiner Dreiklänge." },
        { "progCourage",  "Erlaubt Ausflüge zu entfernteren Akkorden der Skala." },
        { "progTension",  "Wie viel Spannung die Folge aufbaut, bevor sie sich auflöst." },
        { "progEvolve",   "Die Folge verändert sich mit jeder Runde ein wenig." },
        { "progChaos",    "Wie zufällig Akkorde und Längen gewählt werden." },
        { "progVoicing",  "Anordnung der Akkordtöne; gleiche Töne klingen je nach Voicing heller, dunkler oder breiter." },
        { "chordSpread",  "Offene Lage: die Akkordtöne liegen weiter auseinander." },
        { "progJourney",  "Führt die Folge über 4, 8 oder 16 Runden durch Anfang, Entwicklung, Höhepunkt und Auflösung." },
        { "progTrans",    "Übergang zwischen zwei Akkorden, z. B. Durchgangston, chromatische Annäherung oder vorbereitender Ton." },
        { "progTransAmt", "Wie stark die Übergänge zu hören sind." },
        { "chordLen",     "Grundlänge jedes Akkords." },
        { "progLenMode",  "Wie die Akkordlängen entstehen: wie eingestellt, alle gleich, Zufall, Muster oder progressiv." },
        { "progLenRand",  "Wie stark die Längen vom Grundwert abweichen." },
        { "progLenQ",     "Raster, auf dem Akkordwechsel landen." },
        { "progLenVary",  "Die Längen werden in jeder Runde neu ausgewürfelt." },
        { "progMelMode",  "Ob die Melodie über den Akkorden oder statt der Akkorde gespielt wird." },
        { "progMelTones", "Aus welchen Akkordtönen die Melodie gebaut wird, z. B. alle, nur Grundton oder Grundton und Quinte." },
        { "progMelDir",   "Richtung der Melodie über einem Akkord." },
        { "progMelJump",  "Wie oft die Melodie springt statt in Schritten zu gehen." },
        { "progMelRhy",   "Wie stark der Rhythmus der Melodie variiert." },
        { "progStyle",    "Setzt passende Startwerte für einen Stil, z. B. Dark Psy oder Hitech. Die Skala bleibt unverändert." },
        { "progPedal",    "Ein gleichbleibender Basston liegt unter wechselnden Akkorden und erzeugt Spannung." },
        { "progComplex",  "Links einfachere, rechts reichere Akkorde; in der Mitte wie bisher." },
        { "progArc",      "Spannungsverlauf über die Folge, z. B. Aufbau zum Ende hin." },
        { "progRhyVar",   "Wie stark der Anschlag-Rhythmus der Akkorde variiert." },
        { "progVColor",   "Voicing Intelligent: dunkel (tief, warm) bis hell (hoch, offen)." },
        { "progVWidth",   "Voicing Intelligent: eng beieinander bis weit gefächert." },
        { "progVSmooth",  "Voicing Intelligent: wie stark die Akkorde mit kleinster Bewegung ineinander übergehen." },
        { "progStrum",    "Schlägt die Akkordtöne nacheinander an wie auf der Gitarre. 0 = alle gleichzeitig." },
        { "progStrumDir", "Strum von unten nach oben, von oben nach unten oder abwechselnd." },
        { "progMutStr",   "Wie viel Smart Mutation verändert; der Charakter der Folge bleibt erhalten." },
        { "progAuto",     "Wechselt die Akkordfolge automatisch nach einer festen Zahl von Takten." },
        { "progFollow",   "Melodien anderer Seiten folgen den gerade gespielten Akkorden." },

        // ---- ARP ----
        { "arpTrans",     "Richtung, in die der ARP nach jedem Durchlauf transponiert." },
        { "arpLaunchQ",   "Auf welchem Raster der ARP nach einem Tastendruck startet, damit er im Takt bleibt." },
        { "arpRetrig",    "Startet die Step-Folge bei jeder neuen Taste von vorn." },
        { "arpShift",     "Nach jedem Durchlauf um so viele Skalenstufen höher oder tiefer." },
        { "arpRange",     "Nach wie vielen Durchläufen das Transponieren wieder bei 0 beginnt; 0 = immer weiter." },
        { "arpRepeats",   "Wie oft die Steps durchlaufen, danach ist Stille; ∞ = endlos." },
        { "arpOffset",    "Bei welchem Step der ARP beginnt." },
        { "arpChance",    "Wahrscheinlichkeit für jede ARP-Note." },
        { "arpRate",      "Notenwert pro ARP-Ton." },
        { "arpGate",      "Wie lang jede ARP-Note klingt." },
        { "arpTrip",      "Triolen statt gerader Notenwerte." },
        { "arpDot",       "Punktierte Notenwerte." },
        { "arpHzMode",    "Tempo in Hz statt im Songtempo." },
        { "arpThru",      "Die gehaltenen Originalnoten klingen mit." },
        { "arpEvoAmt",    "Wie stark EVOLVE die Steps bei jedem Durchlauf verändert." },

        // ---- LFO (für alle vier) ----
        { "lfo*Retrig",   "Frei: läuft mit dem Song. Pro Taste: startet bei jeder Note neu; One Shot läuft einmal durch und bleibt stehen." },
        { "lfo*Width",    "Verschiebt die Mitte der Welle bzw. die Pulsbreite." },
        { "lfo*Smooth",   "Rundet harte Sprünge der Welle ab." },
        { "lfo*Delay",    "Wartezeit in Beats, bevor der LFO nach dem Start loslegt." },
        { "lfo*Rise",     "Blendet den LFO über diese Zeit in Beats langsam ein." },
        { "lfo*Fall",     "Blendet den LFO über diese Zeit in Beats wieder aus." },
        { "lfo*Rand",     "Mischt Zufall in die Welle." },
        { "lfo*Quant",    "Teilt die Welle in Stufen; 0 = stufenlos." },
        { "lfo*Phase",    "Startpunkt innerhalb der Welle." },
        { "lfo*Offset",   "Verschiebt die ganze Welle nach oben oder unten." },
        { "lfo*Uni",      "Unipolar: Welle nur positiv statt um die Mitte." },
        { "lfo*HzMode",   "Tempo in Hz statt im Songtempo." },
        { "lfoRateAll",   "Ändert das Tempo aller LFOs gemeinsam." },
        { "lfoSpread",    "Versetzt die Phasen der vier LFOs gegeneinander." },

        // ---- GEOMETRIE (17.12.) ----
        { "orbCorners",   "Form auf dem Kreis: jede Ecke ist eine Note, gleichmäßig über den Takt verteilt." },
        { "orbRot",       "Dreht die Form um Sechzehntel – der Rhythmus verschiebt sich." },
        { "orbCorners2",  "Zweite Form: ihre Ecken antworten eine Oktave höher. Wo sich beide Formen treffen, kommt der Grundton." },
        { "orbRot2",      "Dreht die zweite Form." },
        { "orbPrec",      "Dreht die Formen jeden Takt um so viele Sechzehntel weiter. 0 = jeder Takt gleich." },
        { "orbGravity",   "Wie stark der Grundton die Töne anzieht. Viel = flach am Grundton, wenig = weite Melodie." },
        { "orbEnergy",    "Wie weit jeder Ton springen will. 0 = alle Töne auf dem Grundton." },
        { "orbLen",       "Wie lang jede Note bis zur nächsten Ecke klingt. Keine Note läuft über die nächste Kick." },
        { "orbTones",     "Tonvorrat: nur Grundton und Oktaven, Grundton mit Quinte oder die ganze Skala." },
        { "orbBall",      "Fill am Ende wie ein fallender Ball: die Schläge kommen immer schneller, der Ton fällt auf den Grundton." },
        { "orbBars",      "Länge des Patterns. Bei mehreren Takten wirken „Drehung/Takt“ und der Ball im letzten Takt." },
        { "orbBallUp",    "Der Ball steigt vom Grundton nach oben statt zu fallen." },
        { "orbKickFree",  "Setzt Ecken, die auf der Kick liegen, eine Sechzehntel dahinter." },

        // ---- XYZ-PAD (24.12.) ----
        { "xyzOn",        "Schaltet das XYZ-Pad ein: es sendet drei MIDI-CCs an deinen Synth. Aus = es wird nichts gesendet." },
        { "xyzMode",      "Wie sich der Punkt bewegt: von Hand, im Kreis, in Schleifen, als Planet mit Mond oder durch deine Sterne." },
        { "xyzRate",      "Wie lange eine Runde dauert, immer im Songtempo." },
        { "xyzX",         "Mittelpunkt links/rechts. Zusammen mit „Größe“ bestimmt er, in welchem Bereich X sich bewegt." },
        { "xyzY",         "Mittelpunkt unten/oben. Zusammen mit „Größe“ bestimmt er, in welchem Bereich Y sich bewegt." },
        { "xyzZ",         "Mittelpunkt der dritten Achse. Im Pad: Mausrad." },
        { "xyzSize",      "Wie groß die Bewegung ist. Klein = der Sound ändert sich nur leicht, groß = über den ganzen Bereich." },
        { "xyzShape",     "Ändert die Form der Bahn: Ellipse, Schleifen-Verhältnis oder Zahl der Blütenblätter." },
        { "xyzZMove",     "Wie stark die dritte Achse mit der Bewegung mitläuft. 0 = Z bleibt stehen." },
        { "xyzGlide",     "Glättet die Bewegung, damit die Werte weich laufen und nicht springen." },
        { "xyzCcX",       "CC-Nummer für X – im Synth per MIDI-Learn auf einen Regler legen. 0 = aus." },
        { "xyzCcY",       "CC-Nummer für Y – im Synth per MIDI-Learn auf einen Regler legen. 0 = aus." },
        { "xyzCcZ",       "CC-Nummer für Z – im Synth per MIDI-Learn auf einen Regler legen. 0 = aus." },
        { "xyzTilt",      "Kippt die Form im Raum nach vorn oder hinten. Bei 90° tauschen Y und Z die Rollen – derselbe Sound klingt ganz anders." },
        { "xyzTurn",      "Dreht die Form im Raum zur Seite. Bei 90° tauschen X und Z die Rollen." },
        { "xyzMode2",     "Die zweite Form, zu der „Überblenden“ hinführt." },
        { "xyzMorph",     "Blendet von der Form oben zur zweiten Form über. 0 = nur die erste, 100 % = nur die zweite." },
        { "xyzMorphRate", "Fest = der Regler „Überblenden“ gilt. Sonst pendelt die Form im Takt zur zweiten Form und zurück – gut für lange Aufbauten." },
        { "progKeys",     "Was eine Taste auf der Akkordseite macht: die ganze Folge spielen oder ein Akkord pro Taste. „Wie bisher“ = die Taste verschiebt die Lage der Akkorde." },

        // ---- MATRIX ----
        { "modDepthAll", "Skaliert die Stärke aller Modulationen gemeinsam." },
        { "modSlew",      "Glättet alle Modulationen, damit Werte weich statt sprunghaft wechseln." },
    };
    return t;
}

// Platzhalter auflösen: lfo3Smooth → lfo*Smooth, clStType → cl*Type. Ohne Eintrag: nullptr (= kein Tooltip).
inline const char* tooltipFor (const std::string& id)
{
    const auto& t = tooltipTexts();
    if (auto it = t.find (id); it != t.end()) return it->second;
    if (id.size() > 4 && id.compare (0, 3, "lfo") == 0 && id[3] >= '1' && id[3] <= '9')
        if (auto it = t.find ("lfo*" + id.substr (4)); it != t.end()) return it->second;
    if (id.size() > 4 && id.compare (0, 2, "cl") == 0)
        if (auto it = t.find ("cl*" + id.substr (4)); it != t.end()) return it->second;
    return nullptr;
}

// Regler, die bewusst keinen Tooltip zeigen (selbsterklärend), auch wenn im Code früher einer gesetzt war
inline bool tooltipSuppressed (const std::string& id)
{
    static const char* c[] = { "root", "scale", "channel", "previewVol", "progOn" };
    for (auto* s : c) if (id == s) return true;
    return false;
}
} // namespace fk
