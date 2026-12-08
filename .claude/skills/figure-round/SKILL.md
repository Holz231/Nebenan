---
name: figure-round
description: How a round of work on the steered figure of Nebenan is done (active ragdoll - standing, walking, running, turning, jumps of feet, shins, pelvis and hands). Use it whenever a round active-ragdoll-N starts or continues, whenever the gait, the feet, the legs or the root of a figure are changed in src/figure.c, whenever something is measured with tools/measure, when a rule in docs/Regeln is written or checked, and right after a context reset in the middle of a round. It holds the order of the steps, the pattern of the pre-registered rule, the map of the figure's code and the mistakes already made once.
---

# Eine Runde an der Figur

Eine Runde macht die gesteuerte Figur an einer Stelle ruhiger oder richtiger und weist nach, dass nichts anderes
schlechter wird. Sie endet mit einer eigenen Branch `active-ragdoll-N`, grüner CI, einem Windows-Zip und einem Bericht.
Die nächste Runde beginnt erst, wenn der Nutzer sie freigibt.

Die Reihenfolge der Themen hat der Nutzer festgelegt, zuletzt in Runde 202: erst das Gehen ganz abschließen, dann die
Balance, dann das Rennen, erst danach Kante, Schutt und Treppe. Ein Vorschlag empfiehlt kein späteres Thema, solange im
früheren Punkte offen sind.

Der Stand steht in `docs/Roadmap.md` (letzter Abschnitt, F84 mit dem 🔜-Rest) und in `docs/Optimierungen.md` (offene
🔜-Zeilen, verworfene ⛔-Zeilen). Dieser Skill hält die Methode fest, nicht die Zahlen. Die Werkzeuge beschreibt
`tools/measure/README.md`, die Karte des Codes steht in [references/figur.md](references/figur.md).

## Vier Fragen, an denen keine Runde vorbeikommt

Die Runden 148 bis 150 galten der kleinsten Klasse von Sprüngen, und der Hebel, der ihr Ziel nahm, war in Runde 149
schon gemessen und an der falschen Zahl verworfen. Jede Lehre dazu stand unten schon. Eine Liste von Lehren wird
überlesen: Darum stehen die vier als Fragen an den Stellen des Ablaufs, an denen entschieden wird. Jede braucht eine
Antwort mit Zahl, im Bericht an den Nutzer, bevor es weitergeht.

1. **Vor jedem Vorschlag und jeder Wahl: Wie groß ist das Thema neben den anderen?** `classes150.py` zählt über die acht
   Wechsel im Rennen, was das Bein tut, wo sein Schienbein am härtesten springt, die größte Klasse zuerst. Die Zahl des
   vorgeschlagenen Themas steht im Vorschlag neben denen der anderen. Wer das kleinste vorschlägt, sagt es.
2. **Vor dem Verwerfen einer Variante: Nimmt sie das Ziel der Runde, und greift sie überhaupt?** Jede Variante bekommt
   zwei Zahlen, die an den Stellen der Ursache und die der Tabelle ohne die Starts (`table150.py`). Was das Ziel nimmt
   und woanders kostet, wird einmal zusammen mit dem Hebel gebaut, der dort hilft. Was nichts ändert, greift vielleicht
   nicht: das Gewicht oder die Bedingung an der Stelle ausgeben.
3. **Vor dem Festschreiben der Regel: Nimmt der Prototyp das Ziel der Runde?** Nimmt er es nur halb oder gar nicht,
   steht das mit Zahl beim Nutzer, bevor die Regel geschrieben wird, und die Runde heißt nach dem, was er wirklich
   nimmt.
4. **Nach der Prüfung: Ist die Szene der Runde besser geworden?** Die frischen Sätze je Szene ansehen (`table150.py` mit
   `SETS` und `FACING`) und im Bericht sagen, was mit dem Ziel der Runde geschah, auch wenn alle Bedingungen erfüllt
   sind.

Zu allen vier gehört: Starts aus dem Stand zählen einmal je Satz. Ihre 24 Stellen sind gleich, und in Runde 149 waren
die Hälfte des gemeldeten Gewinns und alles, was „kippte“, dieser Block.

## Ablauf

1. **Lesen.** Roadmap und Optimierungen. Was dort mit ⛔ steht, ist schon versucht: nicht noch einmal, außer der Grund
   ist weggefallen. Dann die Rangliste, Frage 1.
2. **Arbeitsplatz.** Ein Arbeitsbaum auf der neuen Branch vom letzten Stand, ein zweiter als Versuchsbaum (detached,
   bekommt die Schalter), ein dritter als sauberer alter Stand für Kosten und Benchmark. Die cmake-Bauten des alten
   Stands behalten, sie sind der Vergleich. Der Hauptcheckout bleibt unberührt.
3. **Ursache verfolgen, bevor etwas gebaut wird.** Die härtesten Stellen aus den Ergebnissen der letzten Prüfung holen,
   eine davon mit `lab101` nachfahren und Update für Update ansehen (`jumps119.py`, `lift121.py`, eine kleine Tabelle in
   Python). Erst wenn im Lauf zu sehen ist, welche Größe springt und welche Zeile sie setzt, steht die Ursache. Eine
   Vermutung ist keine: In Runde 121 und 122 waren je zwei naheliegende Vermutungen falsch. `leg150.py` zeigt ein Bein
   Update für Update mit der Länge von Hüfte zu Knöchel.
   Zur Ursache gehört die Frage, ob die Haltung an der Stelle menschenmöglich ist (feste Regel in `CLAUDE.md`, seit
   Runde 233): Verlässt dort ein Gelenk den Bereich, den ein Mensch erreicht, ist das die Ursache. Der Hebel lässt den
   Gang dann eine mögliche Haltung wählen; er lässt keine Grenze des Körpers nachgeben und glättet nicht die Folge.
4. **Varianten mit Schaltern.** Im Versuchsbaum hinter `#ifdef NB_X_…`, eingebaut von einem kleinen Python-Skript im
   Scratchpad, gebaut mit `build.sh name "-DNB_X_…"`. Zuerst an der verfolgten Stelle, dann auf den Sätzen der
   Entwicklung (`sweeps.sh`, `facing119.py`, `fixed121.py`). Jede verworfene Variante mit ihrer Zahl notieren, sie kommt
   in die Optimierungen. Die ganze Tabelle fährt `devtable.sh`, `table150.py` vergleicht darauf zwei Stände je Szene und
   ohne die Starts. Vor dem Verwerfen Frage 2.
5. **Stetigen Gang prüfen.** Läufe stetig gehend, rennend (3,0, 4,5, 4,8 m/s), seitwärts und rückwärts mit `cmp` gegen
   den alten Stand. Ein Eingriff für Wechsel soll den stetigen Gang bitgleich lassen, sonst ist er größer als gedacht.
6. **Toleranzen und Zielgröße.** `tolerance<N>.py` auf dem alten Stand. Die Zielgröße so wählen, dass der Gewinn auf den
   Entwicklungssätzen deutlich über der Streuung zwischen ähnlichen Sätzen liegt, siehe Lehren. Jede Toleranz bekommt
   eine Untergrenze, Zählungen 2 Stellen, härteste Sprünge und Summen 2 mm: Eine Toleranz von null macht aus der letzten
   Stelle eine verfehlte Bedingung, siehe Runde 152.
7. **Frische Geschwindigkeiten.** `tools/measure/speeds.py v …` sagt, ob ein Wert je gelaufen ist, und rechnet die
   Spreizung über einen Zyklus aus der Kadenzformel, ohne einen Lauf. Neue Sätze in `common.sh`.
8. **Regel festschreiben.** `docs/Regeln/RULE<N>.txt`, `tol<N>.json`, `check<N>.sh`, `eval<N>.py`, als eigener Commit
   ohne die Bibliothek, und pushen, bevor irgendein Lauf mit den frischen Geschwindigkeiten existiert. Der Push gibt der
   Regel einen Zeitstempel außerhalb der Maschine. Davor Frage 3. Und davor die Befehle zählen: `cost_count.sh` mit dem
   Prototyp als neuem Stand, damit ein Preis an den Kosten vor dem Festschreiben auf dem Tisch liegt und nicht nach der
   Prüfung, siehe Runde 151.
9. **Sauberer Bau** in `src/`, mit Kommentar, bitgleich zum Prototyp: dieselben JSONs auf mindestens zwei Sätzen.
10. **Unabhängige Prüfung.** `check<N>.sh alt neu`, dann `eval<N>.py alt neu`. Das Ergebnis gilt, wie es kommt. Danach
    Frage 4, mit Antwort im Bericht.
11. **Tests.** `tests.sh` zeigt geänderte Hashes. Ein neuer Test bewacht die Ursache: Seine Zahl auf dem neuen und auf
    dem alten Stand messen und beide in den Kommentar schreiben. Zeigt er kaum einen Unterschied, kommt das Ereignis
    in seinen Momenten nicht vor: mit `lab101` die Momente absuchen. Dann cmake mit gcc und clang, alle Tests, und der
    Benchmark der Figuren mit 1, 2 und 4 Threads.
12. **Kosten, Benchmark, Sanitizer.** `cost_pairs.sh`, gleich danach `cost_count.sh`, dann die Paare mit clang,
    `bench_pairs.sh` zweimal (r und s), `sanitize.sh`. Dabei läuft nichts anderes auf der Maschine.
13. **Doku.** Abschnitt in der Roadmap (Ursache, was gebaut ist, Versuchsbaum, Entwicklung, Regel, Tabelle der
    Bedingungen, nach Szenen, Tests, Kosten, Benchmark, zur Regel, verworfen, offen), Eintrag in F84 und neuer 🔜-Text,
    Zeilen in den Optimierungen (✅, je verworfener Variante ⛔, der Rest als 🔜, die alte offene Zeile abschließen),
    ein Satz im README mit der neuen Zahl der Tests, die Zeile in `tools/measure/README.md`. Nichts löschen.
14. **Abschluss.** Skill `library-first`, `git diff --stat`, Commit, Push, CI abwarten, Zip der Windows-Demo laden und
    seine Prüfsumme mit der von GitHub vergleichen, Bericht mit „Kurz:“ und einem Vorschlag für die nächste Runde. Der
    Vorschlag nennt die Rangliste, Frage 1.

## Die Regel

- **A Gewinn:** Die Zielgröße ist auf den frischen Geschwindigkeiten um mehr als ihre Toleranz besser.
- **B und C Schutz**, mit festem Blick und mit Blick in Laufrichtung: Jede Größe höchstens alt plus Toleranz. Stellen
  über den Grenzen, Größe der Sprünge (Mittel und oberes Zehntel), härtester Sprung, Becken tief, gekreuzte Füße,
  Antwort der Kapsel, Zehen und Fersen, Flüge.
- **D Sonst:** Treffertabelle Byte für Byte gleich, stetige Läufe, Tests und Sanitizer, Kosten, Benchmark, vorwärts
  rennend.
- **Toleranz** ist die größte Streuung zwischen Sätzen, deren Geschwindigkeiten höchstens 5 % auseinanderliegen, auf
  dem alten Stand gemessen. Zählungen und Summen über zwei Sätze bekommen das Doppelte.
- **Kosten** sind die Befehle, die `nbUpdateFigures` ausführt, höchstens 0,5 % mehr. Zeiten stehen daneben. Der Nutzer
  erlaubt seit dem 8. Dezember 2026, die 0,5 % begründet zu überschreiten, wo es wichtig ist; die Grenze steht dann
  vorher in der Regel (Runde 252: 2,0 % ohne Clips, weil jede gehende Figur ihren Rumpf in den Grenzen hält). Neuer Code
  in `figure.c` kann ändern, was der Compiler anderswo einbettet: mit `callgrind_annotate` die Funktionen vergleichen,
  bevor man Kosten dem neuen Code zuschreibt.
- **Benchmark** ab Runde 125: Endzustände gleich und nicht mehr Befehle in Szenen, die der Eingriff nicht berührt.
  Zeiten stehen daneben.
- Was wiederholt werden darf, steht vorher in der Regel. Eine Messung, die nicht passt, wird nie wiederholt, bis sie
  passt. Verfehlt der saubere Bau eine Bedingung, wird nicht gebaut, oder es steht offen in der Roadmap, warum doch,
  und der Nutzer entscheidet.

Grenzen der Messgrößen: Sprung ist die zweite Differenz des Ursprungs eines Knochens je Update. Füße, Schienbeine,
Zehen und Fersen 37 mm, Hände 15 mm, Becken 10 mm, Becken tief ab 15 cm unter dem Stand, Flug ab 0,2 s.

## Lehren

- **Zeit messen streut mehr als kleine Grenzen.** Zwei Binaries desselben Quelltexts liegen je nach Compiler und Modus
  bis 0,5 µs auseinander. Kosten deshalb an Befehlen messen (Runde 120).
- **Auch der Benchmark streut mehr als seine Grenze.** Zwei Binaries liegen in den Bildzeiten im Median 6 bis 9 %
  auseinander, auch in Szenen, an deren Code sich nichts ändert (Runde 124). Den Benchmark deshalb an Endzuständen und
  Befehlen prüfen, die Zeiten daneben festhalten. Kosten, die daher kommen, dass die Figur anderes tut, nach Funktionen
  aufteilen (`callgrind_annotate` auf `out/cost/cg`): Sie sind der Eingriff selbst, nicht sein Preis.
- **Seltene harte Sprünge zeigen sich nicht in Zählungen.** Die Summe dessen, was über die Grenze hinaus springt,
  wiegt Größe mit und streut wenig (Runde 122).
- **Blöcke von 24 gleichen Stellen.** In den Szenen aus dem Stand sind alle 24 Stellen gleich und kippen gemeinsam
  über eine Grenze. Eine Zählung, die um 24 springt, ist ein Wert knapp neben der Grenze, kein breiter Schaden.
- **Rückwärts ist anders.** Rückwärts gehende Beine landen auf den Zehen und rollen sofort. Was für vorwärts gehende
  Beine gilt, erst getrennt prüfen (`side`, `stepBack`).
- **Felder, die zwischen den Updates jemand anders setzt.** `footRoll` setzt auch der Gang, das zuletzt gegebene
  Rollen ist `footRolled`. `swingAlong` ist in `nbSteerFeet` schon weitergezählt, wenn der Schwung gerechnet wird. Vor
  einem „Wert des letzten Updates“ alle Zuweisungen des Felds suchen.
- **Nicht aufhören lassen, sondern weiterlaufen lassen.** Wer eine Größe auf einmal begrenzt, erzeugt den Sprung an
  anderer Stelle: der Fuß, der auf einmal nicht mehr steigt (Runde 121). Die Änderung des letzten Updates fortsetzen.
- **Eine Konstante ohne Ordnung ist keine.** Ändert ein Wert das Ergebnis mal so, mal so, kommt er nicht hinein.
- **Was die Wurzel hergibt, muss das Bein holen und umgekehrt.** Rollen, Senken der Wurzel und Strecken des Beins
  decken dieselbe Not. Wer eines bremst, sieht nach, was die anderen dafür tun (Becken tief, Becken über 10 mm).
- **Macht eine Korrektur etwas anderes häufiger, ist oft das andere der Fehler.** Die Fassungen für das Becken in
  Runde 123 ließen den Lauf dreimal so oft in einen Galopp fallen. Der Galopp war ein eigener, alter Fehler im Takt.
  Erst ihn verfolgen, dann die Runde neu schneiden: den kleinen sicheren Teil bauen, den Rest als Ursache festhalten.
- **Ein Ziel kann eine Eigenschaft sein.** Tritt ein Fehler selten, aber in jedem Satz auf, heißt die Bedingung „keine
  Stelle, und vorher mindestens eine“ statt „um mehr als die Toleranz besser“ (Runde 123). Vorher zählen, ob der alte
  Stand ihn wirklich in jedem Satz hat.
- **Den Ort suchen, an dem die Entscheidung fällt.** Ein Fuß, der falsch landet, wird nicht am Boden repariert,
  sondern im Schwung, der die Landung vorbereitet (Runde 124 nach vier verworfenen Fassungen in Runde 123). An jeder
  Landung messen, was den guten vom schlechten Fall trennt (`land124.py`), bevor eine Schwelle gewählt wird.
- **Vorwärts heißt zweierlei.** `stepBack` sagt, wohin ein Schwung ging, `legBack`, wohin die Beine jetzt gehen.
  Wechselt die Figur dazwischen die Richtung, gilt für denselben Fuß das Gegenteil: Ein Eingriff für vorwärts prüft
  beide.
- **Eine Lage in ihre Richtungen zerlegen, bevor gewählt wird.** Die Schultern des Modells lagen innen, höher und
  hinten: Nur hinten kostete Stürze, innen sparte welche (Runde 126). Jede Richtung einzeln auf der Tabelle der
  Entwicklung messen, bevor Lagen zur Wahl stehen, nicht erst nach der verfehlten Prüfung.
- **Am Körper zuerst die Treffertabelle, nach Richtungen.** Eine gesteuerte Figur ist kinematisch: Was an Armen und
  Rumpf hängt, ändert ihren Gang nicht, wohl aber jede Figur, die sich fängt. `falls126.py` teilt die Stürze danach,
  wohin der Treffer schiebt. Mehr Stürze in einer Richtung und weniger in der anderen: Der Schwerpunkt ist gewandert.
- **Die Entwicklung unterschätzt die Prüfung.** 1,2 % mehr Stürze auf der Tabelle der Entwicklung wurden 2,13 % in der
  Prüfung, am meisten bei 30 Hz (Runde 126). Liegt die Entwicklung über der halben Grenze, ist die Grenze nicht sicher,
  und das steht vor der Wahl beim Nutzer.
- **Die Körper folgen der Pose des Updates davor.** Eine Zeile von `lab101` hält die Körper nach dem Schritt und die
  Felder der Figur nach dem Update: Ein Sprung im Update des Abhebens gehört zur letzten Pose am Boden (Runde 128). An
  zwei Größen prüfen, die zusammengehören, etwa Rollen und Höhe der Ferse, welche Zeile zu welcher Pose gehört.
- **Erst zählen, welcher Moment das härteste macht.** In den Kehrtwenden steckten vier Ursachen in einer Zahl.
  `turn128.py` teilt jede Stelle danach, was das Bein tut, wo sein Schienbein springt. Die Zielgröße einer Runde sind
  die Stellen ihrer Ursache: Die Summe aller streute so viel, wie der Eingriff nahm (Runde 128).
- **Eine Vermutung, die zum Lauf passt, ist noch nicht die Zeile.** Dass der Schwung aus dem Stand anläuft, passte zur
  Spur und war falsch. Ein Ausdruck hinter einem Schalter im Versuchsbaum, der je Update zeigt, was eine Größe will und
  bekommt, entscheidet es in einem Lauf (Runde 128).
- **Die Tests des Repositorys laufen mit dem Prototyp, bevor die Regel festgeschrieben wird.** In Runde 129 fielen drei
  Treppen-Tests erst nach der unabhängigen Prüfung auf: Die Messszenen sind eben, die Bremse hielt auf der Treppe den
  Fuß zurück. `tests.sh` mit dem Versuchsbaum als `NB_SRC` gehört vor Schritt 8, und was ein Eingriff auf Treppen, am
  Hang und unter Clips tut, steht dann in der Regel statt in einem Nachtrag.
- **Der Gewinn der Entwicklung hängt an ihren Geschwindigkeiten.** Auf dem schnellen Satz der Entwicklung lagen 24
  Stellen der Zielgröße von Runde 129 nur 0,6 mm über der Grenze, und die härtesten Landungen waren dort härter als auf
  den frischen Sätzen: 376 mm Gewinn dort, 135 mm in der Prüfung, bei 133 mm Toleranz. Vor dem Festschreiben nachsehen,
  wie viel der Zielgröße knapp über der Grenze liegt, und die Entwicklung auf mehr als zwei Sätzen messen.
- **Stetig gleich heißt ab der fünften Sekunde gleich.** Ein stetiger Lauf beginnt mit Losgehen oder Losrennen, und das
  ist ein Wechsel. Wo ein Eingriff für Wechsel den stetigen Gang nicht ändern soll, die Zeilen ab 5 s vergleichen, und
  die Stärke des Eingriffs so wählen, dass er im stetigen Gang nie greift: Der stetige Gang gibt die Grenze vor (Runde
  129).
- **Die Grenze zum stetigen Gang wird gesucht, nicht geschätzt.** Soll ein Eingriff den stetigen Gang nicht anfassen,
  seine Stärke mit `steady130.py` über das ganze Tempo suchen, 231 Läufe und mit `FINE=1` das schnelle Rennen in
  Schritten von 0,01 m/s, und erst dann einen Schritt über die Grenze gehen. In Runde 130 stand die Stärke auf 17
  Läufen, die unabhängige Prüfung fand einen stetigen Lauf, der sich änderte, und die Runde brauchte eine zweite Regel.
  Die Geschwindigkeiten der Prüfung vorher festlegen und aus der Suche heraushalten.
- **Eine alte Stärke nicht nebenbei nachziehen.** Die Suche von Runde 130 fand auch an der Bremse aus Runde 129 zwei
  stetige Läufe, die sich ändern. Sie schwächer zu stellen hätte einen guten Teil ihres Gewinns gekostet: erst den Preis
  messen, dann den Befund mit dem Preis dem Nutzer vorlegen, nicht in die laufende Runde mischen.
- **Ein neues Skript einmal trocken laufen lassen.** `check130b.sh` war nicht ausführbar, die Prüfung startete nicht,
  und der Abschlusslauf lief ohne sie los. Neue Skripte mit `chmod +x` anlegen und den Rückgabewert der Prüfung
  abwarten, bevor Kosten und Benchmark starten.
- **Die Zielgröße muss den Eingriff zeigen können.** Ändert ein Eingriff nur wenige Stellen, erst messen, wie stark die
  geplante Zielgröße zwischen ähnlichen Sätzen streut, und das mit dem Gewinn der Entwicklung vergleichen, bevor die
  Regel steht. In Runde 131 streute die Summe der Schienbeine um 51 mm bei 14 bis 34 mm Gewinn an 1 bis 2 von 24
  Stellen. Gezählt wurde stattdessen das Ereignis selbst, `hops131.py`: Es streut um 3 und fiel von 23 auf 0.
- **Dreht ein Eingriff eine Entscheidung um, früh die ganze Tabelle fahren.** Den eben gelandeten Fuß stehen zu lassen
  nahm den Schienbeinen Sprünge und gab sie dem Becken, in Szenen, die nicht die der Runde waren. Die Tabelle mit Blick
  in Laufrichtung zeigte es, eine verfolgte Stelle daraus gab die Schwelle. Greift ein Schalter gar nicht, die
  Entscheidung an der Stelle mit allen ihren Größen ausgeben lassen, statt zu raten.
- **Den Probelauf der Prüfung auf alten Sätzen fahren.** Eine Kopie von `check` und `eval` auf Sätze der Entwicklung
  umgeschrieben und einmal ganz durchlaufen lassen, bevor die Regel festgeschrieben wird: In Runde 131 hatte die
  Auswertung beim Umschreiben alle Schutzbedingungen verloren, und der Probelauf fand es. Frische Geschwindigkeiten des
  Gehens gibt es zwischen 1,05 und 1,68 m/s auf den Zentimeter nicht mehr, halbe Zentimeter nehmen.
- **Eine alte Schutzregel erst mit einem Schalter auf der ganzen Tabelle lockern.** Vor Regel, Toleranzen und frischen
  Geschwindigkeiten: die Stelle ausgeben lassen, die Variante bauen, die Szene der Runde und alle Szenen mit festem
  Blick fahren, mit den gekreuzten Füßen. Runde 132 wollte die Lücke zwischen den Füßen lockern und war so in einer
  Stunde entschieden: schlechter auf jeder Größe, nichts gebaut, keine frische Geschwindigkeit verbraucht. Eine Runde
  darf mit „gemessen, nicht gebaut“ enden, die Zahlen kommen in die Liste.
- **Vor der Wahl einer Runde die Klassen über alle Sätze zählen.** `where129.py` sagt je Stelle, was das Bein tut, wo
  sein Schienbein am härtesten springt. Über 19 Sätze gezählt war ein abhebendes Bein an 418 von 1 209 Stellen das
  härteste, mehr als die Hälfte der Summe. Runde 129 hatte dasselbe an einer Stelle gesehen und „niedrig“ genannt: Eine
  verfolgte Stelle sagt, was geschieht, nicht, wie oft.
- **Schadet die ganze Stärke an anderer Stelle, erst die Stärke abtasten.** Der sanfte Anlauf beim Bremsen nahm mit
  ganzer Stärke 174 von 732 mm und machte den Seitenwechsel schlechter, mit 0,25 bis 0,5 davon 220 mm und keine Szene
  schlechter. Das Plateau zeigt, wo die Zahl liegen darf; gewählt wird die Mitte zwischen den Werten, die nicht mehr
  halten.
- **Den guten Fall daneben messen.** Derselbe Fuß hebt im stetigen Rückwärtsrennen ohne Ruck ab. Eine Tabelle beider,
  wie weit das Bein beim Abheben gestreckt ist und wie schnell es davor und danach länger wird, zeigte den Unterschied
  in einem Lauf: 0,94 und weiter länger gegen 0,98 und kürzer (Runde 134). Wo ein Wechsel hart ist und der stetige Gang
  nicht, zuerst dieser Vergleich.
- **Alle Ereignisse vermessen, bevor eine Variante gebaut wird.** Ein Ausdruck im Versuchsbaum an der Stelle der
  Entscheidung, hier welche Bedingung den Fuß hebt, und ein Skript, das ihn mit den Zeilen von `lab101` zusammenführt,
  über alle Stellen von vier Szenen auf fünf Sätzen: 3 340 Abheber, zwei Klassen mit verschiedener Ursache. Eine
  verfolgte Stelle hätte nur eine gezeigt. Aus dem Skript wurde `lifts134.py`.
- **Varianten im Stapel.** Mehrere Schalter in einem Lauf bauen und vier Varianten zugleich messen: 23 Varianten in fünf
  Stapeln, eine Wartezeit je Stapel. Den Versuchsbaum erst wieder ändern, wenn die Bauten eines Stapels fertig sind.
- **Vor der Regel rechnen, wie oft sie den Gewinn zeigen würde.** Aus den Sätzen der Entwicklung alle Paare aus einem
  schnellen und einem langsamen Satz bilden und je Paar den Gewinn des Prototyps gegen die Toleranz halten: Die Summe
  über 37 mm hätten 72 von 90 Paaren gezeigt, die Zahl der Stellen 25. Was den Gewinn nicht in fast allen Paaren zeigt,
  wird Schutz, und die Zielgröße läuft auf mehr Paaren mit entsprechend größerer Toleranz, die frischen Sätze im Mittel
  so schnell wie die der Entwicklung.
- **Die Toleranz aus dem Probelauf lesen, nicht aus der Datei.** `tol<N>.json` hält für Zählungen mit Blick in
  Laufrichtung die Toleranz eines Satzes, `eval<N>.py` verdoppelt sie für zwei. In Runde 134 sah eine Bedingung des
  Gewinns mit 5 Stellen sicher aus und war mit 10 zu knapp.
- **Die Raster der Suche verbrauchen Geschwindigkeiten.** `steady130.py` läuft mit `FINE=1` jede Geschwindigkeit von
  4,30 bis 4,80 m/s in Schritten von 0,01 außer denen in `FRESH`. Werden danach weitere frische Sätze gebraucht, liegen
  sie auf halben Zentimetern oder unter 4,30 m/s.
- **Wo ein Merkmal umschlägt, beide Zweige für denselben Fuß vergleichen.** Der Sprung von Runde 135 kam in dem Update,
  in dem die Beine von vorwärts auf rückwärts wechselten (`legBack`): Derselbe Fuß fiel von dem Zweig mit dem Blick
  voraus in einen ohne, und sein Rollen ging zurück. Ein Ausdruck, der je Update zeigt, woraus das Rollen besteht, fand
  es in einem Lauf, und `flips135.py` zählt jeden Fuß an einem solchen Umschlag.
- **Den Test auf das Fenster der Ursache legen.** Die erste Fassung des Tests von Runde 135 nahm die erste halbe Sekunde
  nach dem Wechsel, und das Härteste war alt und neu fast gleich, 54,6 und 53,3 mm: Spätere Abheber, die der Eingriff
  nicht berührt, überdeckten es. Die Momente mit `lab101` abgesucht, lag das Ereignis bei 0,18 bis 0,2 s; mit der ersten
  Viertelsekunde trennt der Test 31,9 von 54,6 mm.
- **Vor einer Eigenschaft als Ziel alle Auswahlen zählen.** „Keiner neu, alt mindestens einer“ hält nur, wenn der alte
  Stand auf den frischen Sätzen sicher einen hat. In Runde 135 hatte er ihn in jeder der 10 080 Auswahlen von drei
  schnellen und drei langsamen Sätzen der Entwicklung, im Median 8, und der Prototyp auf keinem der 19 Sätze, das
  härteste 32 mm.
- **Die Toleranzen liegen vor dem Probelauf neben den Regeln.** `eval<N>.py` liest `docs/Regeln/tol<N>.json`, nicht
  `out/tol<N>.json`. Der Probelauf von Runde 135 fand das; die Datei wird kopiert, sobald `tolerance<N>.py` gelaufen
  ist.
- **Wo die Summe den Gewinn nicht zeigt, das Merkmal der Ursache suchen.** In Runde 136 nahm der Eingriff je Satzpaar im
  Median 13 mm bei 12,6 mm Streuung zwischen ähnlichen Sätzen. Die Drehung des schwingenden Fußes zur Ferse je Update
  trennte dagegen scharf: der Prototyp höchstens 0,157 rad, der alte Stand bis 0,215 rad. Sie wurde die Zielgröße, die
  Summe der Schienbeine nur ihre Richtung.
- **Das härteste Beispiel trägt das Merkmal nicht immer.** Der verfolgte Schwung von Runde 136 drehte seinen Fuß nur
  0,124 rad je Update, dafür drei Updates nacheinander, und über mehrere Updates drehen gewöhnliche Schwünge genauso
  weit. Darum steht neben einem Merkmal je Update eine Bedingung an den Schienbeinen derselben Schwünge.
- **Jede Zahl im Regeltext gegen das „allowed“ des Probelaufs halten.** In Runde 136 nannte der Regeltext für zwei Sätze
  mit Blick in Laufrichtung die Toleranz eines Satzes, 5 Stellen; `eval<N>.py` rechnet das Doppelte, 10, wie in Runde
  135. Die Prüfung erfüllte beide Lesarten, aber die Unstimmigkeit steht offen in der Roadmap. Vor dem Festschreiben
  jede Grenze des Texts mit der Ausgabe des Probelaufs vergleichen.
- **Zwei Größen eines Schwungs, die aus verschiedenen Quellen kommen, gegeneinander halten.** In Runde 137 kam die Höhe
  eines Schwungs von der Feder des Gangs, seine Form vom Rennanteil des Gangs beim Abheben. Solange beide gleich sind,
  im stetigen Gang, passt das; fällt der Gang beim Bremsen schneller als die Feder, bekam ein gehender Schwung die Höhe
  des Rennens. Wo eine Größe aus der Feder und eine andere aus dem Gang kommt, die Fälle suchen, in denen beide
  auseinanderlaufen.
- **Eine Korrektur für das Bremsen nur beim Bremsen.** Die Höhe immer nach dem kleineren Rennanteil nahm in Runde 137
  die Abheber, aber wer beim Wiederbeschleunigen abhob, hob zu niedrig für die Landung im Rennen: 647 statt 229 mm an
  diesen Landungen. Begrenzt auf den Rückstand der Figur hinter ihrem Gang (`slower`) blieb davon nichts. Das Maß
  `braking` von Runde 134 taugte dafür nicht, es ist mit dem Rennanteil multipliziert und dort schon null.
- **Neue Skripte sofort ausführbar machen.** `proto137.sh` entstand mit `sed` aus dem Skript der Runde davor und war
  nicht ausführbar; der Hintergrundlauf scheiterte still, und eine Viertelstunde war verloren. Nach jedem `sed > datei`
  folgt `chmod +x` und ein Blick auf `ls -l`.
- **Ein Eingriff kann den Ruck verlagern statt nehmen.** In Runde 138 nahm der ganze Zug den Sprung des Schienbeins fast
  ganz, aber der Fuß sprang dafür selbst, wenn er mit dieser Geschwindigkeit abhob: mit festem Blick Füße an 12 statt 6
  Stellen über 37 mm. Wer an den Schienbeinen misst, sieht dann nur den Gewinn. Bei jedem Eingriff, der eine
  Geschwindigkeit setzt, die Tabelle mit festem Blick samt Füßen ansehen, bevor die Stärke steht.
- **Jede Bedingung eines Eingriffs einzeln wegnehmen und messen.** Der Zug von Runde 138 hat vier: rückwärts gehende
  Beine, gegen die Richtung gesteuert, die Linie zur Hüfte und die Grenze der Bremse. Jede einzeln weggenommen ergab
  eine eigene Zahl (Seitenwechsel 1 201 statt 24 mm, Anhalten 90 statt 79 mm, 184 statt 128 mm), und eine fünfte, das
  Bremsen, fiel weg, weil es ohne sie besser wurde. So steht jede Bedingung mit ihrem Grund in der Regel.
- **Gleichnamige Größen im Versuchsbaum prüfen.** Eine Fassung von Runde 138 griff nie, weil sie `stretch` nahm, und das
  war an dieser Stelle eine andere Größe als die Streckung des Beins, die erst weiter unten berechnet wird. Ein
  Schalter, der Stelle für Stelle gleich misst wie alt, ist verdächtig: zuerst nachsehen, ob er überhaupt greift.
- **Einen verlagerten Ruck an der Stelle erkennen, nicht an der Klasse.** In Runde 139 wurden die späten Landungen mit
  einem längeren Schwung scheinbar ruhig, 29 statt 113 mm, aber derselbe Ruck kam ein Update früher, als der Fuß noch
  als schwingend galt, und `where129.py` zählte ihn als Schwung, 234 statt 2 mm. Wo eine Klasse fällt und eine
  benachbarte steigt, die Stelle selbst Update für Update ansehen.
- **Eine Grenze, die sich aus dem Update davor fortschreibt, braucht ein Ende.** `NB_X_LG` in Runde 139 nahm die Rate,
  mit der das Bein im Update davor kürzer wurde, und zog jedes Update mehr ab: Das Bein wurde immer schneller kürzer,
  bis der Fuß landete, und Schienbeine sprangen über 1 m. Vor dem Messen prüfen, wo eine solche Grenze aufhört.
- **Ein seltenes Ereignis braucht frische Sätze, auf denen es vorkommt.** Der Fuß, der in Runde 140 sofort wieder abhob,
  kam nur in einem Band von 4,365 bis 4,415 m/s und an einer Stelle des Zyklus vor; auf sechs gewöhnlichen frischen
  Sätzen hätte die alte Fassung ihn wahrscheinlich nicht gezeigt, und die Regel hätte keinen Gewinn sehen können. Vor
  dem Festschreiben nachsehen, wo das Ereignis vorkommt, die frischen Sätze dorthin legen und dichter messen,
  `hops140.py` mit 96 statt 24 Punkten, und in die Regel schreiben, dass alt mindestens ein Fall da sein muss.
- **Ein Test misst nur das Fenster seines Ereignisses.** Der erste `SteerWaitedFootTest` maß das härteste Schienbein
  über die ganzen 3 s nach dem Wechsel und fiel mit dem Prototyp an einer Landung aus Runde 139, 46,4 mm. Das Fenster
  von 0,3 bis 0,55 s trennt das Wiederabheben, 53,0 statt 39,0 mm, von dem, was der Eingriff nicht anfasst.
- **Lange Hintergrundläufe mit langem Zeitlimit starten.** Ein Hintergrundlauf ohne eigenes Zeitlimit endet nach 30
  Minuten; in Runde 140 brach er so mitten im Messen der Toleranzen ab. Läufe, die länger dauern können, mit dem größten
  Zeitlimit starten und ihr Ende prüfen, bevor ihre Ausgabe zählt.
- **Eine Bedingung am gewollten Ziel messen, nicht am schon begrenzten.** In Runde 141 sollten die Beine nur schneller
  drehen, wo sie weit drehen müssen. Am Ziel gemessen, das `nbHoldLegs` schon für die Füße begrenzt hatte, griff die
  Bedingung zu selten, 1,20 bis 1,25 statt 1,29 s; am gewollten Ziel, `legAim`, 1,17 s. Wer eine Schwelle an eine
  Größe hängt, prüft vorher, ob eine andere Stelle diese Größe schon gestutzt hat.
- **Bei schnellerem Drehen Rate und Beschleunigung getrennt messen.** Doppelte Drehrate und doppelte
  Winkelbeschleunigung der Beine kreuzten in Runde 141 die Füße um 2,5 cm; die doppelte Rate allein nicht, und kein Hash
  änderte sich. Bei 180° ist die Beschleunigung die eigentliche Grenze, die Rate fast nicht.
- **In einer kopierten Auswertung neue Größen eigen benennen.** `eval141.py` entstand aus `eval140.py`; die neue
  Bedingung A1 nannte ihre Werte `sa, sb`, und genau so hießen weiter unten die Werte der Schwünge für A9. Der Probelauf
  brach daran ab. Neue Größen bekommen Namen, die es in der Datei noch nicht gibt, und der Probelauf läuft immer ganz
  durch, bevor die Regel steht.
- **Zehen und Fersen schon beim Vergleich der Varianten mitmessen.** In Runde 142 sahen die Werkzeuge der acht Wechsel
  nur Schienbeine, und die Variante sah auf 19 Sätzen gut aus; erst der Probelauf mit allen Bedingungen zeigte Zehen und
  Fersen bis 91 mm. Varianten vergleicht `sweeps.sh` ohne `ONLY`, mit Zehen und Fersen, bevor eine Variante zum Prototyp
  wird.
- **Erst prüfen, ob ein Schalter greift.** In Runde 142 stand ein Faktor auf der falschen Seite der Ungleichung, und
  vier Varianten liefen Stelle für Stelle wie der alte Stand, bis ein Spurlauf zeigte, dass die Bedingung nie wahr
  wurde. Dieselben Ergebnisse an allen Stellen heißen zuerst: Der Eingriff greift nicht.
- **Ein Prototyp, der im Probelauf eine Bedingung verfehlt, wird nicht festgeschrieben.** Dann wird weiter verfolgt oder
  nicht gebaut, wie in Runde 142; die Regel wird nicht an den Prototyp angepasst.
- **Eine Drehung des Fußes Stufe für Stufe verfolgen.** In Runde 143 änderten sich weder das Rollen, das der Schwung dem
  Fuß gibt, noch die Neigung seines Ziels, noch die Drehung aus `nbPlaceFeet`; erst `nbLowerSteered` rollte den
  schwingenden Fuß. Wer eine Drehung sucht, gibt sie nach jeder Stufe aus, die sie ändern kann, bis zu `nbReachAnkle`,
  und rät nicht an der ersten.
- **Die gezielte Größe als Gewinn, die Szene als Schutz.** In Runde 143 nahm der Eingriff die Abheber von Runde 138 auf
  allen Sätzen, aber auf einzelnen langsamen Sätzen sprang später beim Abdruck ein stehendes Schienbein härter. Die
  Summe der Szene war deshalb auf den Sätzen des Probelaufs schlechter, auf den 19 Sätzen besser. Vor dem Festschreiben
  die 19 Sätze nach schnell und langsam getrennt ansehen; was ein anderer Mechanismus später tut, gehört in den Schutz,
  nicht in den Gewinn.
- **Wenn ein Eingriff einen anderen freilegt, zuerst nach dem Überdeckten suchen.** In Runde 144 kostete das Rollen in
  der Luft, das Runde 143 begrenzte, nicht selbst; es hatte nur überdeckt, dass ein Fuß mit dem falschen Rollen abhob.
  Die Ursache lag eine Stufe davor. Wer eine Nebenwirkung zurückholt, verfolgt zuerst, was die alte Stelle zufällig
  ausglich.
- **Wo der Gewinn je Satz streut, mehr frische Sätze prüfen.** In Runde 144 waren Zehen und Fersen auf 13 von 19 Sätzen
  besser, auf 6 schlechter. Statt einer Bedingung auf zwei Sätzen prüfte die Regel zwölf frische Sätze mit einem
  eigenen, schnellen Werkzeug (`walk144.py`); das kostet Minuten und macht die Prüfung belastbar.
- **Felder des Prototyps ohne Schalter in den Header.** In Runde 145 stand ein neues Feld nur unter dem Versuchsschalter
  in `figure.h`; die Tests lesen den Header ohne den Schalter, lasen die Figur mit verschobenen Feldern, und
  `SteerBackTest` zählte keine einzige Landung. Ein Test, der mit dem Prototyp scheitert, zuerst daraufhin prüfen, ob er
  dieselbe Struktur sieht wie die Bibliothek.
- **Ein Zustand, der eine Regel festhält, braucht einen Anfang, der nicht flackert.** In Runde 145 hielt die erste
  Fassung die doppelte Drehrate fest, sobald das Ziel einmal weit wegzeigte; zu Beginn eines Wechsels zeigt es das für
  ein oder zwei Updates, und eine ganze Vierteldrehung lief doppelt so schnell. Erst der Bezug auf den Anfang der
  Drehung (wohin die Beine zu Beginn zeigten) machte daraus eine Kehrtwende.
- **Im Probelauf keine frische Geschwindigkeit, auch nicht für die stetigen Läufe.** In Runde 145 hat die Kopie der
  Prüfung für den Probelauf die Sätze der Entwicklung bekommen, aber die stetigen Läufe von D2 liefen weiter mit den
  frischen Geschwindigkeiten der Regel. Beim Ableiten der Kopie jede Geschwindigkeit ersetzen und mit `speeds.py`
  prüfen, dass der Probelauf nur schon gelaufene nimmt.
- **Eine schnellere Variante zuerst gegen die Tests prüfen, die bewachen, was sie aufweicht.** In Runde 146 war die
  Variante, bei der die Beine mit dem Landeplatz des austretenden Fußes rechnen, die schnellste, und die Tabellen sahen
  gut aus; erst die Tests zeigten, dass die Füße quer zum Becken kreuzen. Lockert eine Variante eine Grenze wie
  `nbHoldLegs`, die Tests dieser Grenze vor der ganzen Tabelle laufen lassen.
- **Nach jedem neuen Feld im Versuchsbaum die Prototypen neu bauen, bevor die Tests laufen.** In Runde 147 kamen Felder
  für eine verworfene Variante in `figure.h` dazu, nachdem der Prototyp gebaut war; die Tests lasen ihn mit dem neuen
  Header, und zehn Tests scheiterten. Ein Test, der den Prototyp liest, braucht denselben Header, mit dem der Prototyp
  gebaut wurde.
- **Eine Größe, die sich gewollt ändert, braucht eine eigene Bedingung statt der Bitgleichheit.** In Runde 147 ändert
  die schmale Spur den stetigen Lauf vorwärts. Die Regel prüft ihn deshalb mit einem eigenen Werkzeug (`track147.py`):
  Spur im Bereich des Menschen, Füße nicht zu nah, keine härteren Sprünge; bitgleich bleiben nur die Läufe, die sich
  nicht ändern sollen.
- **Wenn eine Grenze in beide Richtungen schlechter wird, sitzt die Ursache woanders.** In Runde 148 machte
  `NB_FOOT_ROLL_GAIN` kleiner wie größer das stehende Schienbein härter, ebenso ein längerer Vorausblick. Der Sprung lag
  am fast gestreckten Knie, das jeden Ruck des Knöchels verstärkt; erst der Blick auf alle Körper des Beins
  (Oberschenkel, Schienbein, Fuß) zeigte das.
- **Eine Größe vor dem Bericht auf ihre Rechnung prüfen.** In Runde 148 sah es aus, als rutschte der hintere Fuß im
  stetigen Rennen bis 14 mm je Update; `gait100.py` misst aber die Mitte zwischen Ferse und Zehen, und die wandert, wenn
  der Fuß über die Zehen rollt. Kein Rutschen, nur Rollen.
- **Die verfolgte Stelle zeigt den Mechanismus, nicht, ob ein Hebel wirkt.** In Runde 149 war das Knie an der verfolgten
  Stelle mit einer kürzeren Reichweite im entscheidenden Update weiter fast gestreckt, und die Variante sah verloren
  aus; auf 25 Sätzen und der ganzen Tabelle nahm sie aber rund 500 mm. Eine Variante, die an der Stelle nicht hilft,
  trotzdem auf der Szene messen, bevor sie verworfen wird.
- **Starts aus dem Stand kippen als Block.** Verschiebt ein Eingriff die erste Landung aus dem Stand um ein Update,
  kippen alle 24 Stellen aller Sätze zugleich, in Runde 149 von 272 auf 2 665 mm. Springt eine Szene aus dem Stand
  zwischen benachbarten Stärken hin und her, trifft der Hebel den Start selbst: ihn dort herausnehmen, statt eine Stärke
  zu wählen, die zufällig passt.
- **Das Ziel der Runde bis zum Schluss mitmessen.** In Runde 149 nahm das Rollen, das beim Antritt auch gehend
  vorausschaut, das Ziel fast ganz, das stehende Schienbein 2 statt 31 mm, und wurde an der Summe der ganzen Tabelle
  verworfen; Runde 150 baute dann einen breiten Hebel, der das Ziel auf den frischen Sätzen gar nicht nahm. Jede
  Variante an den Stellen der Ursache und an der Tabelle getrennt bewerten, und nach der Prüfung nach Szenen nachsehen,
  ob die Szene der Runde besser wurde.
- **Zwei Hebel zusammen messen, wenn einer den Preis des anderen decken kann.** Der Vorausblick des Rollens kostete
  allein gehend ins Rennen 10 mm; zusammen mit der kürzeren Reichweite, die dort 47 mm nimmt, blieb davon nichts (Runde
  150). Was einzeln knapp verworfen ist, vor dem Festschreiben einmal zusammen mit dem Prototyp bauen.
- **Vor einer Variante an einem Vorausblick oder Gewicht nachsehen, ob es an der Stelle überhaupt wirkt.** Der längere
  Vorausblick des Rollens in Runde 148 konnte am verfolgten Sprung nichts ändern: Der Gang ging dort noch, und gehend
  ist das Gewicht des Vorausblicks null. Er änderte nur den stetigen Lauf, und die Runde schloss daraus, die Zahlen des
  Rollens seien schon die besten.
- **Bei einem Sprung am Schienbein die Länge des Beins je Update ausgeben.** Ein Bein, das je Update 18 bis 20 mm länger
  wird und in einem Update an seiner Reichweite anhält, ist der Sprung, 2-mal verstärkt am fast gestreckten Knie (Runde
  150). Winkel und Rollen allein zeigten in Runde 148 nur die Folge.
- **Starts aus dem Stand einmal zählen.** Alle 24 Stellen eines Starts sind gleich: Losrennend rückwärts mit 37,6 mm
  waren 456 der 910 Stellen der Tabelle über 37 mm und 272 der 1 532 mm. `starts150.py` fährt jeden Start je Satz
  einmal; in Summen über die Tabelle die Starts getrennt ausweisen. Nachgerechnet mit `table150.py`: In Runde 149 waren
  246 der gemeldeten 496 mm Gewinn dieser Block und alles, was mit Stärke und Form „kippte“, ebenfalls; ohne ihn nahm
  jede Stärke von 0,015 bis 0,03 dasselbe. In Runde 150 war der ganze gemeldete Gewinn am Becken der Block.
- **Ein neuer Zustand der Figur wird beim Losgehen zurückgesetzt.** `nbSteerFeet` kehrt früh zurück, solange der Gang
  aus ist: Was dort mit einer Zeitkonstante folgt, bleibt über den Stand oder einen Flug stehen. Kommt so eine Zeile
  nach der Prüfung dazu, die Ausgaben der Prüfung Byte für Byte mit dem geprüften Bau vergleichen und es in der Roadmap
  sagen.
- **Hashes vergleichen, nicht ganze Zeilen.** Die Zeilen des Benchmarks der Figuren tragen auch den Speicher, der mit
  der Zahl der Threads wächst: `grep -o "hash 0x[0-9a-f]*"`, sonst meldet der Vergleich einen Unterschied, der keiner
  ist.
- **Die Klassen vor jedem Vorschlag zählen, nicht nur vor der Wahl.** Die Lehre von Runde 132 gilt auch für den
  Vorschlag am Ende einer Runde: Über die acht Wechsel im Rennen auf zwölf Sätzen war das stehende Schienbein mit 14 von
  621 mm die kleinste Klasse, und die Runden 148 bis 150 galten ihr. Zum Vorschlag gehört die Zahl seiner Klasse neben
  denen der anderen.
- **Eine Stärke über ihre ganze Spanne fahren und neben dem Ziel die Szene zählen.** In Runde 151 nahm schon der Anteil
  selbst das Ziel fast, das stehende Schienbein 45 statt 253 mm, und die geglättete Variante aus der Durchsicht ganz, 30
  mm. Die 12 Abheber derselben Szene blieben bei beiden; erst ab dem 1,5-Fachen gehen sie auf 2, und bis zum 3-Fachen
  ändert sich nichts mehr. Gebaut ist die Mitte des Plateaus. Die erste Variante, die das Ziel nimmt, ist nicht die
  beste: `where129.py` nach dem, was das Bein tut, trennt sie.
- **Ein Nebengewinn der Entwicklung ist kein Ziel.** Die Abheber, auf den Sätzen der Entwicklung 2 statt 12 Stellen,
  zeigten sich auf den frischen Sätzen von Runde 151 nicht: Dort hob in der Szene vorher wie nachher ein Fuß hart ab.
  Das Ziel selbst hielt, 11 statt 134 mm, weil die Regel vorher ausgewürfelt hatte, wie oft es sich auf anderen Sätzen
  zeigt (in jeder von 200 000 Auswahlen). Bedingung wird nur, was so hält; der Rest steht daneben und wird im Bericht
  als nicht bestätigt genannt.
- **Alle Hashes des Testprotokolls vergleichen, bevor die Regel etwas über sie sagt.** Die Regel von Runde 151 schrieb,
  mit dem Prototyp ändere sich kein Hash; geprüft waren die drei festgeschriebenen. Der laufende Hash, den
  `SteerRubbleTest` nur ausgibt, änderte sich. `diff <(grep -o "hash 0x[0-9a-f]*" alt.log) <(grep -o "hash 0x[0-9a-f]*"
  neu.log)` zeigt beides.
- **Die Befehle des Prototyps zählen, bevor die Regel festgeschrieben wird.** In Runde 151 fiel erst nach der Prüfung
  auf, dass der Bau die Kostengrenze verfehlt, 0,51 %, 0,76 % und 0,79 % statt höchstens 0,5 %: Der Vorausblick des
  Rollens kostet, wo immer er läuft, bis zu 44 Lagen des Fußes je Fuß und Update, und die Runde hat ihn in mehr Updates
  eingeschaltet. `cost_count.sh` mit dem Prototyp als neuem Stand dauert Minuten und hätte den Preis vor dem
  Festschreiben gezeigt, wie die Preise von Runde 150 im Probelauf; so musste der Nutzer nach der Prüfung entscheiden.
  Ein Hebel, der eine vorhandene Rechnung öfter laufen lässt, kostet, auch wenn er nur eine Zeile ist.
- **Jede Toleranz einer Summe in Millimetern bekommt eine Untergrenze von 2 mm.** In Runde 152 war eine Schutzbedingung
  um 0,25 mm verfehlt: derselbe eine Fuß sprang 41,04 statt 40,79 mm, und die Toleranz seiner Summe über 37 mm war 0 mm,
  weil auf den Sätzen, an denen sie gemessen wird, kein solcher Fuß vorkam. Zählungen und härteste Sprünge hatten eine
  Untergrenze, Summen nicht. `tolerance<N>.py` setzt sie ab der nächsten Regel für jede Summe, vor dem Festschreiben;
  eine festgeschriebene Regel wird nicht nachgebessert, der Nutzer entscheidet.
- **Bei einem harten Aufsetzen die Höhe des Knöchels und die Rollung des Fußes je Update ausgeben.** Ein Fuß dreht um
  seine Zehen: Dreht er in der Luft flach, fällt sein Knöchel zusätzlich, auf H33 um 31,9 statt rund 20 mm in einem
  Update, und das Bein trifft den Boden noch länger werdend (Runde 152). Runde 139 hatte dieselben Landungen an der Zeit
  und an der Form des Schwungs gesucht und nichts gefunden, das Sinn macht; die Spalten `rollL`, `rollR` und die Höhe
  des Fußes standen im Protokoll. Der Vergleich mit einer Landung des stetigen Laufs zeigt, was anders ist.
- **Was ohne Verzögerung an `gaitRun` hängt, ist verdächtig.** Der Gang wechselt in vier Updates vom Gehen ins Rennen.
  Alles, was eine Größe direkt mit `1 - run` skaliert, springt dort mit: die Drehung der Zehen für die Landung (Runde
  152), vorher die Neigung des Schwungs (Runde 136) und die Höhe (Runde 137). Vor dem Verfolgen einer Stelle, an der
  `gaitRun` gerade wechselt, im Code nach solchen Größen suchen.
- **Die Zielgröße allein hätte die falsche Variante gewählt, zum zweiten Mal.** Die Drehung ab der Hälfte des Schwungs
  festzuhalten gab die wenigsten späten Landungen, 2 statt 119 mm, und die schlechteste Szene, 595 statt 295 mm (Runde
  152). Jede Variante bekommt die Zählung der Szene nach dem, was das Bein tut, bevor ihre Tabelle läuft: Das kostet
  zwei Minuten, die Tabelle eine halbe Stunde.
- **Vorwärts und rückwärts einzeln messen.** Derselbe Eingriff für alle Füße nahm mit festem Blick mehr, 763 statt 851
  mm, und kostete mit Blick in Laufrichtung 243 mm: Vorwärts landet der Fuß auf der Ferse, rückwärts auf den Zehen, und
  nur die Zehen verkürzen das Bein beim Aufsetzen (Runde 152). Was im Code für beide Richtungen mit einem Vorzeichen
  gerechnet wird, ist nicht dasselbe Verhalten.
- **Fällt ein Test der Vorrunde mit dem Prototyp, gehört das vor dem Festschreiben in die Regel.** In Runde 152 maß
  `SteerFasterRollTest` 27,2 statt 20,6 mm an einer Grenze von 26 mm. Die Regel nennt den Preis mit der neuen Grenze und
  schützt das Ziel der Vorrunde mit einer eigenen Bedingung an seiner eigenen Messgröße (A13, `stand151.py` auf den
  frischen Sätzen), statt nur am einen Test.
- **`speeds.py` muss alles lesen, was je gelaufen ist.** Es kannte die stetigen Läufe der Regeln nicht und hätte die von
  Runde 151 als frisch gemeldet. Seit Runde 152 liest es auch `docs/Regeln` und die `TRACK`-Zeilen der Prüfskripte. Wer
  eine neue Art von Lauf in eine Prüfung nimmt, trägt sie dort nach.
- **Vor einer neuen Architektur messen, was die Bibliothek heute tut.** Der Nutzer fragte nach einem Gang aus Muskeln
  und Physik. Runde 153 hat zuerst gemessen, was bei Treffern und Berührungen im Gang passiert, und fand das Folgen mit
  dynamischen Knochen schon gebaut (`engageRadius`) und zwei Fehler, die niemand gesucht hatte: Arme, die beim Zucken 18
  bis 53 cm springen, und zwei Figuren, die bei der Berührung beide umfallen. Beides liegt vor jeder Entscheidung über
  die Architektur.
- **Ein Messwert, der unglaublich aussieht, wird Update für Update verfolgt, bevor er berichtet oder verworfen wird.**
  Ein Sprung von 533 mm in einem Update sah nach einem Fehler im Werkzeug aus; eine Spur von Rahmen, Becken, Kopf und
  Hand zeigte, dass die Hand wirklich springt (Runde 153). Und ein Sturz ohne Treffer und ohne Stoß hat einen Auslöser
  im Code: Die Aufrufer von `nbFall` durchgehen und den Verdacht mit einem Schalter im Versuchsbaum beweisen.
- **Regeln für die Welt gelten auch für andere Figuren, ob gewollt oder nicht.** „Boden, der sich schnell bewegt, trägt
  nicht“ ist für wegrutschende Platten gebaut und traf den schwingenden Fuß der anderen Figur. Wo eine Abfrage Körper
  der Welt trifft, prüfen, was sie mit den Knochen einer anderen Figur tut: `nbFigureOfBody`.
- **Eine Schwelle im Messprogramm hängt an der Größe, um die es geht.** Runde 154 zählte als fast still, was unter einem
  Zehntel des eigenen Tempos liegt. Hinter einer Figur mit 0,47 m/s ging die mit 5,05 m/s gesteuerte genau mit 0,47 m/s
  mit, und das zählte als Stehen: eine Bedingung dem Buchstaben nach verfehlt, bei richtigem Verhalten. Der Probelauf
  lief nur auf Sätzen, deren Tempi nah beieinanderlagen. Vor dem Festschreiben jede Schwelle an den Rändern des frischen
  Satzes durchrechnen, hier schnellste erste gegen langsamste zweite Figur; das geht ohne einen Lauf.
- **Die Kosten zählen, sobald der Prototyp eine Schleife über alle Figuren hat.** Die erste Form kostete 4,0 % bei 20
  Figuren, die vierte 0,4 %. Gezählt vor dem Festschreiben, wie seit Runde 151 verlangt, hat das eine Runde gespart.
  `callgrind_annotate` auf `out/cost/cg/new3.out` zeigt, welche Funktion die Befehle trägt.
- **`tests.sh` gegen einen alten Stand braucht dessen Header.** Mit der Bibliothek des alten Stands und den Headern des
  neuen liest der Test Felder an falscher Stelle und meldet Fehler, die es nicht gibt. Den neuen Test in einen Baum des
  alten Stands kopieren und mit `NB_SRC` dort bauen.
- **Antwortet der Nutzer auf eine Entscheidungsfrage mit einer anderen Richtung, wird nicht gebaut.** Der geprüfte Bau
  wird als Patch neben der Regel abgelegt, die Runde als geprüft und nicht gebaut geschlossen, und die Frage nicht
  wiederholt.
- **Die Tabelle misst, was der Nutzer sieht.** Die Runden 128 bis 152 feilten an Wechseln im Rennen mit festem Blick.
  Der Nutzer verlangte den Gang, wie ein Spieler ihn führt: losgehen, gehen, rennen, drehen. Runde 155 hat das zum
  ersten Mal mit Blick in Laufrichtung gemessen und einen Fehler in Grad gefunden, den Standfuß, der sich bis 140 Grad
  mitdreht, den die Sprünge in Millimetern nie gezeigt hätten. Vor einer Reihe von Runden am selben Maß fragen, ob das
  Maß die Szenen des Nutzers abdeckt, und nicht nur Sprünge messen, sondern auch Drehen am Boden, Rutschen, Beckenhöhe
  und Schrittdauer.
- **Rutschen nur zählen, solange der Fuß flach steht.** Der Weg des Punkts zwischen Ferse und Zehen zeigte im stetigen
  Gehen 40 mm, weil der Fuß abrollt. Gezählt, solange Ferse und Zehen auf gleicher Höhe sind, sind es 0,1 mm.
- **Erst prüfen, ob der Fuß überhaupt abheben kann.** Runde 156 ließ zuerst den verdrehten Standfuß abheben und gewann
  fast nichts: In der Wende schwingt der andere Fuß fast durchgehend. Die Spur Update für Update, wer wann steht und
  schwingt, zeigte das in einer Minute. Vor einem Eingriff am Abheben die Stützphasen der Szene ausdrucken.
- **Einen Eingriff aus mehreren Teilen teilweise bauen und einzeln messen.** Der Becken-Ruck in der Kehrtwende im Rennen
  kam allein vom vorgedrehten Landeplatz; die Variante mit nur diesem Teil zeigte es sofort, und nur der Fuß selbst wird
  nun vorgedreht. Jeden Teil hinter einen eigenen Schalter legen.
- **Der ganze Testlauf früh, schon mit dem Prototyp.** Zwei Tests früherer Runden schlugen an und zeigten Kosten, die
  die neue Tabelle im Mittel nicht zeigte. `tests.sh` mit `NB_SRC` auf den Versuchsbaum kostet zwei Minuten.
- **Die Toleranz einer Summe ist mindestens so groß wie der Ausschlag einer Stelle.** Runde 157 erlaubte der Summe der
  Schienbeine über 37 mm 2 mm mehr. Auf der Entwicklung sank sie um 20 und 9 mm, auf den frischen Sätzen stieg sie um 10
  mm, 9 davon an einer einzigen von 688 Stellen. Eine Summe über wenige harte Stellen schwankt um den Wert einer Stelle;
  die Toleranz dafür aus dem größten einzelnen Überschuss der Entwicklung nehmen, nicht aus dem Boden von 2 mm.
- **Abschlussläufe in Schritten mit eigenem Protokoll.** Beim Neustart des Arbeitsprozesses brachen die Läufe nach
  Builds und Tests ab. Weil jeder Schritt sein Ende ins Protokoll schreibt, war klar, was fertig war; der Rest lief ganz
  neu, wie es die Regel für abgebrochene Läufe verlangt.
- **Ein Hebel an der Kapsel wird in jeder Szene geprüft, in der die Kapsel fährt.** Runde 158 hielt die Kapsel im Gehen
  zurück, solange ein Bein seinen Fuß verliert. Auf der Tabelle half es; der Testlauf zeigte drei Stellen, an denen es
  schadete: Trümmer, festen Blick, die Kehrtwende. Erst die Beschränkung auf das, was gemeint war (Drehen der
  Blickrichtung, ebener Boden, Gehtempo), ließ alles andere bytegleich. Vor dem Festschreiben den Probelauf mit den
  Schutzbedingungen fahren: Er zeigte hier noch, dass auch das Anhalten aus dem Rennen berührt war.
- **Sagen, was eine Runde nicht gelöst hat.** Die Trippelschritte blieben, und das Becken sackt in Wenden weiter, halb
  so viel. Die Wurzel, eine Kapsel, die nicht auf die Füße wartet, steht als großer offener Punkt in der Tabelle, statt
  mit weiteren Sonderfällen zugedeckt zu werden.
- **Eine Höhe wird mit dem Gang verglichen, zu dem sie gehört.** Runde 155 maß das Becken nach jedem Wechsel gegen seine
  Höhe davor und meldete beim Wechsel ins Rennen 78 mm Sacken; das Becken liegt im Rennen aber 7 cm tiefer als im Gehen.
  Runde 159 wurde dafür vorgeschlagen und gewählt und fand in der ersten Stunde, dass es nichts zu beheben gibt. Wo eine
  Szene Tempo oder Gangart ändert, ist der Bezug der stetige Gang beim neuen Tempo (`under` in `gait155.py`), nicht der
  Zustand davor.
- **Vor einem Vorschlag prüfen, ob der Befund ein Fehler ist.** Ein Lauf des stetigen Gangs beim Zieltempo neben dem
  auffälligen Lauf hätte genügt. Das gehört zu Frage 1 des Skills: Wie groß ist das Thema, gemessen an dem, was richtig
  wäre, nicht an dem, was vorher war.
- **Erst fragen, warum die Figur langsam wird.** Die Runden 158 und 160 suchten die Ursache des Sackens in Wenden bei
  Beschleunigung und Bremsen der Kapsel. Der Grund lag eine Zeile davor: Mit Blick in Laufrichtung begrenzt
  `nbMoveSteered` die Bewegung quer zur Blickrichtung auf 0,3 m/s, die Figur bleibt in der Wende fast stehen. Den Weg
  des Tempos durch die Funktion von oben lesen (gewünscht, begrenzt, beschleunigt, geklippt), bevor an einer Stelle
  gedreht wird.
- **Wo Blickrichtung und Bewegung einander folgen, dreht sich nichts.** Der erste Bogen-Versuch ließ die Figur in
  Blickrichtung gehen, und die Blickrichtung folgte der Bewegung: Sie drehte nie. Ein Maß, das „nie“ meldet (`again` und
  `faced` gleich -1), ist ein Fehler im Versuch, kein Ergebnis.
- **Eine Entwurfsrunde misst den Preis in der Größe, die das Spiel spürt.** Für den Bogen sind das nicht Millimeter am
  Becken, sondern Meter am Weg: wie weit die Figur noch in die alte Richtung geht und wie weit sie zur Seite ausweicht.
- **Zwei Fälle, die Verschiedenes brauchen, trennt ein Zeitpunkt, kein Einblenden.** Runde 161: Der Bogen half in Wenden
  aus dem Gehen und schadete beim Losgehen aus dem Stand. Ihn mit dem Tempo einzublenden, das die Figur schon hat,
  kostete den halben Gewinn, weil der Bogen sich das Tempo selbst nimmt. Einmal am Beginn der Wende zu entscheiden,
  hielt beides.
- **Ein Schalter auf null ist eine Schutzbedingung.** Bekommt ein Verhalten einen Schalter, verlangt die Regel, dass der
  Bau mit abgestelltem Schalter die Tabelle des Stands davor bytegleich schreibt (Runde 161, D3). Das Messprogramm setzt
  das Feld dafür aus der Umgebung, hinter einem Makro, damit es auch gegen ältere Stände baut.
- **Ein Test, der die alte Mechanik prüft, bekommt den Schalter, keine weichere Schwelle.** `SteerKneeTest` verlangte
  die Beugung der Knie beim harten Bremsen in der Kehrtwende. Mit dem Bogen bremst die Kapsel dort nicht mehr; der Test
  läuft mit `walkBend` 0 mit unveränderten Schwellen weiter, und die Roadmap sagt es.
- **Ein Test für ein neues Feld läuft auf dem alten Stand ohne die eine Zeile.** Der Helfer, der das Feld setzt, ist die
  einzige Stelle; im Baum des alten Stands wird sie durch `(void)` ersetzt, dann zeigt der Test auf der alten
  Bibliothek, dass er fehlschlägt.
- **Eine Regel für das Steuern misst auch, was ein Spieler tut, nicht nur einzelne Wechsel.** Runde 161 prüfte den Bogen
  an einzelnen Wenden aus dem stetigen Gang, alles erfüllt. Runde 162 steuerte fortlaufend, Kreis, Zickzack, Hin und
  Her, und fand, dass die Figur mit dem Bogen schnellem Hin und Her nicht mehr folgt. Seitdem gehört `steer162.py` als
  Schutz in jede Regel, die an Kapsel oder Blickrichtung dreht, mit der Größe „folgt“.
- **Ruhe des Körpers und Folgen des Sticks sind zwei Größen, und beide stehen in der Regel.** Eine Änderung, die nur an
  der einen gemessen wird, kann die andere unbemerkt kosten.
- **Eine verfolgte Ursache schlägt drei Varianten.** Runde 163: Sanft bremsen allein half kaum. Erst die Spur Update für
  Update zeigte, dass die Kapsel rückwärts von dem Fuß wegging, der eine Schrittlänge voraus gelandet war; darauf zu
  warten, halbierte das Sacken.
- **Alte Ausgaben einer Variante gleichen Namens sind eine falsche Abweichung.** Der Probelauf meldete die Tabelle mit
  festem Blick als verschieden, weil im Ordner der Variante Dateien einer früheren Variante desselben Namens lagen.
  Prüfskripte räumen ihre Ausgaben vor dem Lauf, und eine verfehlte Schutzbedingung wird erst auf ihre Ursache geprüft,
  bevor sie als Fehler des Baus gilt.
- **Eine Zählung über gemischte Tempi hängt am Mix.** A2 der Runde 163 zählte Läufe mit gesacktem Becken über alle
  Gehtempi. Auf der Entwicklung 11 und 9 %, auf den frischen Sätzen 23 %, 22 von 29 Läufen bei den zwei langsamsten
  Tempi. Eine solche Bedingung wird je Tempo angesehen, bevor ihre Grenze festgeschrieben wird, und das langsamste
  frische Tempo liegt nicht unter dem langsamsten der Entwicklung, wenn langsam die ungünstige Seite ist.
- **Die Grenze eines älteren Tests lockert nur der Nutzer.** `SteerTurnStepTest` hielt das Ziel aus Runde 157 fest. Dass
  die ruhige Umkehr es verfehlt, stand vor dem Bau als Frage an den Nutzer, mit der schnelleren Variante als
  Alternative.
- **Erst sehen, welche Größe springt.** Runde 164: Das Becken sprang, aber die Spur zeigte, dass schon die Wurzel
  sprang, über ihr die Tiefe vor der Landung und über der das Landeziel des Fußes, 0,71 m in einem Update. Drei Spalten
  mehr in der Spur fanden die Ursache in zwei Läufen.
- **Ist die Ursache nicht zu nehmen, wird das Symptom so eng begrenzt wie sein Auslöser.** Das Landeziel langsamer
  wandern zu lassen, machte alles schlimmer. Die Wurzel immer nur begrenzt schnell tiefer gehen zu lassen, half, brach
  aber Trümmer und den Abstieg im Rennen. Erst die Grenze nur in der Zehntelsekunde nach einem Sprung des Sticks ließ
  alles andere unberührt: 6 statt 51 geänderte Stellen, alle Tests bestehen. Was bleibt, hier der Fuß, der in der Luft
  umkehrt, steht als offene Zeile in der Tabelle.
- **Alle gesackten Läufe ansehen, nicht nur den schlimmsten.** Runde 165: Die Spur eines Laufs zeigte eine Umkehr mitten
  in der Umkehr. Erst `sink165.py`, das jeden der 67 Läufe im tiefsten Update ansieht, zeigte die Klasse dahinter: 38
  drehen gerade auf der Stelle. Eine Abhilfe für den einen Lauf hätte die Klasse verfehlt.
- **Eine verworfene Abhilfe sagt etwas über die Ursache.** Die Blickrichtung warten zu lassen, solange das Standbein
  seinen Fuß verliert, half nicht: Dieses Maß trifft das Sacken beim Drehen auf der Stelle also nicht, und die Ursache
  liegt im Ort des Fußes, nicht im Tempo der Drehung.
- **Eine Variante bekommt einen Namen, den es noch nicht gab, und ihr Bau wird geprüft.** Ein Versuch dieser Runde baute
  nicht, und das Messskript lief auf einem alten Programm gleichen Namens weiter und lieferte Zahlen, die nichts
  bedeuteten.
- **Ein Prüfskript, das einen Fehler verschluckt, erfindet Befunde.** Runde 166: `tests.sh` meldete 19 Fehlschläge
  einzelner Figuren, während die Messwerkzeuge dieselbe Bibliothek bytegleich fanden. Die Testdatei übersetzte nicht,
  und das Skript linkte die Objektdatei eines früheren Laufs mit dem alten Aufbau der Figur. Widersprechen sich zwei
  Prüfungen, wird erst das Prüfwerkzeug angesehen; die Zahl der Tests in der letzten Zeile hätte es sofort gezeigt, 201
  statt 202.
- **Ein abgelegter Bau wird neu geprüft, nicht nachgeholt.** Der Patch aus Runde 154 passte nach zehn Runden nicht mehr.
  Er bekam eine eigene Regel, die den Fehler der alten berichtigt, und neue frische Begegnungen; die frischen von damals
  zählen nur noch als Entwicklung.
- **Beim Zusammenführen von Hand wird jede Datei übersetzt, bevor gemessen wird.** „Beide Seiten behalten“ setzte einen
  Test mitten in eine andere Funktion.
- **Kreuzen ist nicht Durchdringen.** Bis Runde 167 prüften die Regeln, ob Füße und Knie quer zum Becken kreuzen, und
  der Gang galt als ruhig. Der Nutzer sah die Beine durcheinander gehen. `legs167.py` misst die Formen; was der Nutzer
  sieht, wird an den Formen gemessen, nicht an Mittelpunkten.
- **Ein Versatz, der vom Zustand abhängt, wird einmal festgelegt.** Das Ausweichen des schwingenden Fußes in jedem
  Update neu zu rechnen hat viermal so viele Fuß-Sprünge gemacht. Beim Abheben festgelegt und weich ein- und
  ausgeblendet macht es fast keine.
- **Ein Test, der an der ersten Grenze abbricht, versteckt die zweite.** `SteerWalkBendTest` riss an der Zeit; dass die
  Figur auch 0,3 m weiter geradeaus geht, stand in derselben Ausgabe und wurde erst nach dem Lockern geprüft. Schlägt
  ein Test auf dem Prototyp an, alle seine gedruckten Werte gegen alle seine Grenzen halten, bevor die Regel den Preis
  nennt.
- **Eine Bedingung über das Tiefste hängt an einem Lauf.** Ziele über Formen als Zahl der Läufe über einer Schwelle
  schreiben und das Tiefste daneben berichten.
- **Ein Preis, der ein Schritt ist, lässt sich nicht wegregeln.** Runde 168 hat vier Wege gemessen, die wartende Drehung
  aus Runde 167 schneller zu machen. Jeder tauschte die Zeit gegen Rucke oder gekreuzte Beine. Vor einer Runde, die
  einen Preis zurückholen soll, fragen, ob er aus einer Schwelle kommt oder aus der Zeit, die ein Fuß für seinen Weg
  braucht.
- **Die Summen über die Wenden hängen an der Schrittphase.** Runde 169: Ein Anfahren von 9,5 statt 10 m/s² aus dem Stand
  macht aus 93 mm Schienbein-Summe 134, ohne dass am Gang etwas anders wäre. Wer den Start verändert, vergleicht die
  Wenden nicht mehr über diese Summen, sondern misst am Start selbst und nennt das Rauschen mit einer Fassung, die fast
  nichts ändert.
- **Was der Nutzer sehen muss, wird ein Schalter.** Ob das Losgleiten das war, was ihn störte, ließ sich nicht messen.
  Die Runde baute es als Parameter mit Standard aus, bytegleich, und als Regler in der Demo; den Standard entscheidet er
  danach.
- **Ein neuer Standard ist ein Umbau.** Den Standard von `acceleration` zu senken ließ 14 Tests anschlagen. Ein
  Parameter, den ein Spiel setzt, ändert die Bibliothek für niemanden, der ihn nicht setzt.
- **Ein einzelner Lauf ist eine Probe, kein Wert.** Runde 170: Ein Laufschritt dauert fast genau 44 Updates, und wo er
  zwischen zwei Updates fällt, hängt am Anlauf. Derselbe Stand gab in vier leicht verschobenen Proben 147 bis 167
  Schienbein-Sprünge, ein anderer Start in einem Lauf 316. Zwei Stände werden mit `check170.sh` und `compare170.py`
  verglichen, und ein Unterschied zählt nur außerhalb der Spannen.
- **Rauschen nicht mit einer Störung messen, die das System vergisst.** Länger stehen vor dem Start änderte nichts; erst
  ein Prozent mehr Tempo vor der Änderung verschob den Schritt gegen die Updates.
- **Eine Grenze mitten im stetigen Band zählt Zufall.** 37 mm liegt dort, wo ein Schienbein im stetigen Lauf je nach
  Lage des Schritts 30 bis 38 mm springt. Grenzen über dem stetigen Gang (Extra in `where129.py`) oder Spannen über
  Proben nehmen.
- **Jede Regel prüft die Kurse mit.** Runde 171 hat die Runden 155 bis 167 nachgemessen. Die verdeckten Preise der
  Runden 156, 157 und 161 lagen alle dort, wo ihre Regeln nicht hinsahen: auf den Kursen aus `steer162.py` oder im Hin
  und Her. Eine Regel nimmt die Kurse und `legs167.py` als Schutz, auch wenn die Runde nur einzelne Wenden ändert.
- **Ein Fehlschlag der Regel wird mit Proben geprüft, bevor er erklärt wird.** A2 von Runde 163 war echt, S2 und S5 von
  Runde 167 waren Rauschen. Beides hätte sich mit vier Proben vor der Entscheidung gezeigt.
- **Eine seltene Stelle wird am verfolgten Lauf behoben und über Proben bewiesen.** Runde 172: ein Lauf von 408, Update
  für Update verfolgt, eine Zeile in der Entscheidung, welcher Fuß abhebt. Der Beweis war die Zahl der Läufe über 20 mm
  über vier Proben auf drei bekannten und vier frischen Sätzen, nicht ein Maximum. Der Test fährt genau den verfolgten
  Kurs; ein ähnlicher Kurs traf die Stelle nicht.
- **Erst fragen, ob es eine Stelle ist oder ein Rand.** Runde 172: ein Lauf, in jeder Probe, 24 mm gegen sonst 11, eine
  Ursache, eine Zeile. Runde 173: zwölf Läufe knapp über der Grenze, in zehn Kursen, keiner in jeder Probe, mehrere
  Ursachen; eine Abhilfe für eine davon lag im Rauschen. Vor dem Verfolgen die Verteilung ansehen: Wie weit liegt die
  Stelle über den 95 % der Läufe, und kommt sie in jeder Probe?
- **Ein Preis, der knapp verfehlt ist, hat eine Ursache.** Runde 174 verfehlte den erlaubten Preis um einen halben Kurs,
  der Nutzer ließ nicht bauen. Runde 175 fand die Ursache in einem verfolgten Lauf, die Kapsel kroch rückwärts gegen die
  Beine, und einen Regler, der Sacken gegen enge Beine tauscht; ein Wert dazwischen hielt beides im Rauschen. Vor
  „trotzdem bauen“ einen Lauf verfolgen, in dem der Preis neu auftritt.
- **Ein Regler mit zwei Seiten wird über mehrere Werte gemessen.** Fünf Werte zeigten den stetigen Tausch und wo beide
  Seiten im Rauschen liegen. Die Sätze, auf denen der Wert gewählt ist, zählen danach als Entwicklung, und die Prüfung
  braucht neue frische Sätze.
- **Beide Programme eines Benchmark-Paars werden am selben Rechner gebaut.** Runde 175: Gegen das Programm der Runde
  davor, das vor einem Neustart der Umgebung gebaut war, erschienen alle fünf Szenen 8 bis 15 % langsamer, auch die ohne
  Figuren, bei unveränderter Befehlszahl. Gegen den neu gebauten alten Stand: 0,99 bis 1,04. Nach jedem Neustart den
  alten Stand neu bauen, bevor gepaart wird.
- **Ansehen, nicht nur zählen.** Runde 176: `strip176.py` zeichnet die Figur als Strichbilder. Zwanzig Runden Zahlen
  über Sprünge von Knochen hatten nicht gezeigt, was im ersten Bild auffiel: Die Kapsel ändert ihr Tempo in 0,1 s, die
  Beine brauchen 0,3 bis 1,9 s. Vor jeder Runde am Gang die Szene zeichnen und ansehen, vorher und mit dem Prototyp.
- **Körper gegen Beine messen.** `walk176.py` misst, wann die Kapsel ihr neues Tempo hat, wann der erste Fuß landet,
  wann die Füße stehen und wie viele noch landen, nachdem der Körper steht. Für das Gehen ist das die erste Größe einer
  Regel zu Losgehen, Anhalten und Wenden.
- **Ein Regler der Steuerung ist eine Aussage an das Spiel.** Runde 177: `braking` hieß „so schnell steht sie“, und ein
  Test prüfte genau das. Wer das Verhalten ändert, baut es als eigene Option mit Standard (`stopBraking`), lässt den
  alten Weg mit null offen und prüft beide im Test.
- **Was die Füße tun, hängt am Ort, an dem der Körper stehen wird.** Ein Fuß, der zielen kann, bekommt diesen Ort; für
  einen, der es nicht mehr kann, richtet sich der Körper nach ihm. Beides zusammen nahm dem Anhalten das Zurücksetzen.
  Ein Ziel, das springt, wird mit begrenztem Tempo nachgeführt, nicht sofort.
- **Eine Bedingung gilt in dem Moment, in dem die Eingabe sich ändert.** „Ist eine Sekunde gegangen“ traf auch das Ende
  eines Halts aus dem Rennen, weil der Gang dort ausläuft; gemerkt beim Loslassen des Sticks (`walkedTo`), trifft sie
  nur das Gehen.
- **Die Demo wird vor dem Push gebaut, wenn sie sich ändert.** Runde 177: Ein Zeilenumbruch in einem Hinweistext der
  Demo brach den Bau auf allen drei Plattformen, und die Abschlussläufe bauen die Demo nicht mit. Mit `apt-get update`
  und `apt-get install -y libgl-dev libx11-dev libxi-dev libxcursor-dev` baut sie auch in der Umgebung: `cmake -S . -B
  <dir> -DNEBENAN_DEMO=ON` und das Ziel `nebenan_demo`. Text für C-Quellen nie mit `\n` aus einem Python-Text ohne `r`
  schreiben.
- **Ein Start aus dem Stand hat kein Rauschband aus Proben.** Runde 178: `NUDGE` verschiebt den Moment des Schritts, an
  dem eine Änderung kommt; ein Start kommt an keinem. Seine Größen werden über die Sätze verglichen (Median und Spanne),
  und `compare170.py` nennt eine einzelne Startgröße schnell „schlechter“, die über die Sätze in beide Richtungen geht.
- **Tests, die Updates vom Start an zählen, sind Stichproben eines Schrittmoments.** Ein anderes Anfahren ließ 13 Tests
  anschlagen; mit drei Werten des Anfahrens schwankten sie in beide Richtungen. Solche Tests behalten das Anfahren, mit
  dem sie gesetzt sind (`AddSteeredFigure`), und was dabei an schlechten Momenten auffällt, kommt als offener Punkt in
  die Liste, nicht unter den Tisch.
- **Eine Option, die Standard wird, ist ein kleiner Bau mit großer Wirkung auf alles, was danach kommt.** Auch die
  Bibliothek selbst hängt an ihrem Standard: Die Aufnahme der Gang-Clips startete eine Figur mit `nbDefaultFigureDef`,
  und die Clips begannen an anderer Stelle des Zyklus.
- **Ein Prototyp wird Update für Update nachgesehen, bevor nach ihm entschieden wird.** Runde 179: Der Nutzer wählte
  zwischen Zahlen einer Fassung, die nur 0,2 s sanft bremste und den Rest wieder hart, weil die Bedingung „Kehrtwende“
  mit dem drehenden Blick endete. Erst die Zeile mit dem Tempo je Update zeigte den Knick. Die vollständige Fassung
  hatte andere Zahlen, und das gehört offen in den Bericht.
- **Hartes Bremsen der Kapsel war eine Ursache für sackendes Becken und Beine ineinander.** Anhalten (177) und
  Kehrtwende (179) rollen aus, und auf den Kursen im Gehen sackt das Becken auf 7 statt 12,5 Kursen. Wo ein Körper
  schneller die Richtung wechselt, als Beine es können, zahlen die Beine.
- **Nicht jede Auffälligkeit ist ein Fehler, und nicht jede lässt sich ohne Preis beheben.** Runde 180: Drei
  Auffälligkeiten des Drehens waren gemessen; die Bilder zeigten eine Wende, die stimmt, die Tempo-Stufe war keine
  Ursache, und das Drehen des Fußes ließ sich nur gegen Zeit und Sprünge tauschen. Dann wird nicht gebaut: Die Runde
  legt die Zahlen vor, und der Nutzer sagt, was stört.
- **Ein Schalter der Messprogramme reicht für die erste Frage.** `BRAKE` und `ACC` von `lab101.c` beantworteten in einer
  Viertelstunde, ob ein sanfter Übergang hilft, bevor eine Zeile Bibliothek geschrieben war.
- **Die einzelne Szene reicht nicht, die Kurse entscheiden.** Runde 181: In den einzelnen Wenden war der Zehen-Drehpunkt
  ohne jeden Preis, alle Bedingungen gehalten. Erst `compare170.py` mit den Kursen zeigte, dass er den Gewinn der Runde
  179 kostet. Vor dem Festschreiben einer Regel läuft der Prototyp immer durch `check170.sh` mit vier Proben.
- **Was ein Fuß am Boden tut, bewegt den Knöchel, und am Knöchel hängt das Bein.** Ein anderer Drehpunkt des Fußes ist
  kein Detail der Sohle: 13 cm Hebel mal 45 Grad sind 10 cm am Knöchel. Wer den Standfuß bewegt, muss dem schwingenden
  Fuß und der Wurzel sagen, wohin.
- **Eine Zahl hat oft zwei Ursachen, und die zweite zeigt sich erst, wenn die erste behoben ist.** Runde 182: Der dritte
  Fuß beim Anhalten galt als Nachrücken um 4 cm. Mit dem breit landenden Fuß blieb die Zahl gleich: Der Fuß hob trotzdem
  ab, 1 mm neben seinem Platz, weil der Gang noch lief. Nach jedem Teil wieder verfolgen, nicht nur zählen.
- **Ein Ziel, das ein Fuß behält, nicht aufheben, um etwas anderes daran zu ändern.** Das Breitwerden wurde am
  behaltenen Ziel nachgeführt (seitlich, um den Anteil, den das Behalten zurückhält), statt das Behalten abzuschalten;
  das hätte den Fuß zurückgerissen.
- **Bevor der Rest des Gangs etwas Neues lernen soll, die Stelle verfolgen, an der es kostet.** Runde 181 schloss, der
  schwingende Fuß und die Beckenhöhe müssten mit dem wandernden Knöchel rechnen, ein großer Bau. Die Spur einer einzigen
  sackenden Stelle in Runde 183 zeigte: Der Fuß drehte um den falschen Punkt, wenn er vor der Hüfte stand. Der Bau wurde
  klein.
- **Eine Größe, die der Eingriff per Bau bewegt, vor dem Festschreiben benennen und begrenzen.** `slide` misst die
  Sohlenmitte eines flachen Fußes; ein Fuß, der vor der Mitte dreht, bewegt sie. Die Regel 183 nennt das vorab und
  erlaubt 15 mm, statt es nachher zu erklären. Und das Ziel bekam ein Maß, das den Drehpunkt nicht bevorzugt
  (`soleSlide`: worauf der Fuß steht).
- **Einen Schalter für „nur im Gehen“ an dem prüfen, was beim Bremsen aus dem Rennen gilt.** Der Gang ist dort für
  Momente ein Gehen. Runde 177 und 183 nehmen beide „seit 1 s kein Anteil Rennen“; `compare170.py` auf der zweiten
  Gruppe hat es gefunden, nicht die erste.
- **Kein Messskript ändern, während eine Kette es ausführt.** bash liest ein Skript beim Laufen weiter; eine gekürzte
  Zeile in `check170.sh` brach die laufende Messung mit einem Syntaxfehler ab.
- **Eine neue Haltung des Fußes nicht in einen Zustand schreiben, der schon eine Regel hat.** Runde 183 und 184: Die
  gehobenen Zehen als `footRoll` unter null liefen in die Regel „erst flach, dann abrollen“ und hielten das Abrollen
  sieben Updates auf. Obenauf gelegt, ohne den Zustand zu berühren, sprang nichts mehr. Vor einem Eingriff in `footRoll`
  lesen, wer es liest (`edges`, `landed`, `behind`).
- **Ein Maximum über alle Läufe kann auf frischen Sätzen kippen, auch wenn es auf den Entwicklungssätzen im Rauschen
  lag.** Runde 184: „faced max“ lag auf dev1 und dev2 im Rauschen und war frisch 0,08 s schlechter. Wo der Prototyp im
  Mittel etwas kostet (hier 0,01 bis 0,03 s später schauen), vor dem Festschreiben auch das Maximum der Größe ansehen
  und die Stelle verfolgen.
- **Wird etwas an einer Stelle schlechter, die der Eingriff gar nicht berührt, die Regel suchen, die dort schaltet.**
  Runde 185: Das Fersen-Drehen verschob einen Fuß um 2 cm, und eine Uhr aus Runde 167 (`faceHeld`) sprang deshalb auf
  null. Behoben wurde die Uhr, nicht der Drehpunkt. Ein Schalter, der bei „für ein Update frei“ zurückspringt, macht aus
  2 cm 0,27 s.
- **Innere Größen je Update mitschreiben, wenn zwei Stände an einer Stelle auseinanderlaufen.** Ein `fprintf` hinter
  einem Schalter (`NB_X_DEBUG185`: Raum, Uhr, Abstand der Füße) auf beiden Ständen zeigte die Ursache in einem Lauf; aus
  den Posen allein war sie nicht zu lesen.
- **Nach einer verfehlten Bedingung mit neuen frischen Sätzen prüfen und die alten als benutzt führen.** Die Sätze der
  Runde 184 dienten in Runde 185 zum Verfolgen; die Regel 185 nennt sie nicht mehr frisch.
- **Einen Zustand, der „fast wie Stehen“ sein soll, an dem messen, was Stehen ausmacht.** Runde 186: Ein ruhender Gang
  ließ die Füße stehen und sah in den Halten gut aus, aber die Figur stand 1,8 cm tiefer (der Gang hat seine eigene
  Höhe), und die Steuerung hielt ihn für Gehen. Ein alter Test (`SteerUprightTest`) hat es gezeigt, als die Toleranz
  wuchs. Lieber den Gang enden lassen und nur das eine ändern, das stören würde (hier: der Clip übernimmt die Füße
  nicht).
- **Was der Gang beim Enden hinterlässt, ist der Anfang des nächsten Gangs.** Füße, die mit dem Abdruck vor dem Abheben
  stehen blieben, gaben beim Weitergehen 61 mm am Schienbein. Zu jeder Fassung, die das Ende eines Gangs ändert, auch
  das Weitergehen messen (`rest186.py`: anhalten, stehen, weitergehen, nach vorn und zurück).
- **Eine Toleranz an mehr Momenten prüfen, als die Messszenen haben.** Die sechs Momente je Satz in `walk176.py` zeigten
  Korrekturen bis 2,9 cm; ein Test mit zwanzig Momenten bei 1,7 m/s fand eine von 4 cm.
- **Die Reihenfolge der Themen legt der Nutzer fest, und sie gilt für jeden Vorschlag.** Seit Runde 187: erst das Gehen
  ganz abschließen (Starten, Gehen, Drehen, Kehrtwende, Anhalten, mit allem, was dort in `docs/Optimierungen.md` offen
  ist), dann das Rennen, erst danach Kante, Schutt und Treppe. Ein Vorschlag empfiehlt nie ein späteres Thema, solange
  im früheren Punkte offen sind, und nennt die offenen Punkte des laufenden Themas vollständig.
- **Eine Stelle verfolgt ist eine Stelle.** Runde 187: Die tiefste Stelle hatte eine Ursache (kein Fuß hebt nach der
  Wende ab), der Versuch dazu behob sie, und über alle Kurse änderte sich nichts: Die meisten Stellen hatten eine andere
  (der falsche Fuß hebt im Kriechen ab). Vor dem Bauen die Zählung über alle Kurse ansehen und zwei, drei Stellen aus
  verschiedenen Sätzen verfolgen, eine schnelle und eine langsame.
- **Ein Versuch, der die Zielgröße auf null bringt, beweist die Ursache, auch wenn er nicht baubar ist.** Die rückwärts
  gehenden Beine nahmen das Sacken ganz weg (1 statt 43) und kosteten Sprünge beim Umschalten. Das trennt „was“ von
  „wie“: Die nächste Runde hat nur noch den Übergang zu lösen.
- **Wer beim Umschalten zuerst geht, hat zwei Maßstäbe, und sie können sich widersprechen.** Runde 188: Der Fuß, von dem
  die Hüfte weggeht, muss bald abheben; der innere Fuß der Drehung öffnet den Stand. Mit dem ersten Maßstab allein
  standen die Füße ineinander (1,96 statt 1,35 %), mit dem zweiten nicht (1,23 %), und das Becken blieb trotzdem oben.
  Wo eine Größe schlechter wird, die Stelle im alten und im neuen Stand nebeneinander verfolgen: Dort stand, dass alt
  zufällig den inneren Fuß zuerst nahm.
- **Erst trennen, was an derselben Uhr hängt, dann die Uhr stellen.** Die Phase des Gangs treibt die Füße, das Drehen
  des Beckens und die Arme. Um einen halben Takt gestellt sprang eine Hand 299 mm; mit eigener Phase für Rumpf und Arme,
  die die Uhr wieder einholt, 23 mm.
- **Ein Preis aus den Entwicklungssätzen ist auf frischen Sätzen größer.** Runde 188: Das Gleiten in der Kehrtwende lag
  auf dev 5,1 und 6,1 mm über alt, die Grenze stand bei 8, frisch waren es 10,8. Ein Preis, dessen Ursache nicht
  verfolgt ist, gehört nicht mit knappem Abstand in die Regel: erst verfolgen und beheben, oder die Grenze aus der
  Streuung der Gruppen setzen und das sagen.
- **Ein Maximum über alle Läufe hängt an einem Lauf.** Der härteste Sprung der Hand war alt wie neu ein einzelner
  seltener Lauf (das Becken sackt nach der Wende 11 und 17 cm). Vor dem Festschreiben auch im alten Stand nach seltenen
  tiefen Läufen sehen (mehr als 60 mm) und solche Größen als Anzahl oder Median fassen.
- **Einen Moment aus einem Test in `lab101` nachstellen:** Die Tests steuern ohne Warten auf den linken Fuß und mit
  `startAcceleration` null: `START=0 NB_SYNC=0`, Wechsel bei 4 s plus fünf Updates je Moment. Ohne das trifft man einen
  anderen Moment und sucht an der falschen Stelle.
- **Suchen mit einem Werkzeug ohne Anstoß, festschreiben mit allen und vier Proben.** In Runde 188 liefen rund zwanzig
  Fassungen je vier Minuten durch `steer162.py` auf dev1; erst der Stand, der dort und in den Tests passte, lief breit.
  Die breite Messung fand dann noch die Füße ineinander, die `steer162.py` nicht misst: Was die Suche nicht misst, kann
  sie nicht sehen.
- **Eine Regel, die einen Fuß früher abheben lässt, braucht zwei Grenzen.** Runde 189: „Der Fuß, der darf, hebt ab, wenn
  der andere bald verloren ist“ half nach der Wende und schadete, wo der andere schon fast verloren war: Dann steht
  dieser nicht rechtzeitig wieder. Die obere Grenze sagt, ab wann es nötig ist, die untere, bis wann es noch geht (die
  Zeit eines Schwungs).
- **Was den Knöchel hebt, braucht einen weichen Anfang und ein weiches Ende; was ihn nicht hebt, nicht.** Die Ferse
  unter einem gestreckten Bein mit fester Rate zu heben ließ das Schienbein 38 mm springen (das Knie eines fast
  gestreckten Beins bewegt sich doppelt so weit, wie das Bein kürzer wird). Mit begrenzter Beschleunigung und Bremsen
  vor dem Ziel 22 statt 70 Läufe. Dieselbe Bremse an den Zehen kostete nur Gleiten.
- **Die schnelle Suche fährt nur, was man ihr gibt.** Runde 189 suchte auf den Kursen im Gehen; die breite Messung fand
  den Schaden auf den Kursen mit Renn-Tempo am Stick, die im Hin und Her auch gehen. Vor dem Festschreiben immer alle
  Werkzeuge mit vier Proben, und was sie schlechter nennen, erst verfolgen.
- **Verbrauchte frische Sätze werden zur dritten Entwicklungsgruppe.** Die Sätze, an denen Runde 188 scheiterte, trugen
  in Runde 189 die Stellen zum Verfolgen und eine dritte Gruppe für Frage 3. Die neue Regel bekam neue frische Sätze.
- **Bedingungen zählen Läufe über einer Schwelle, sie nehmen kein Maximum.** Der Median der härtesten Sprünge je Probe
  schwankte in Runde 189 auf einer Gruppe um 3,4 mm, ohne dass ein Lauf über 37 mm lag. Die Regel zählt seither Läufe
  über 37 mm (Fuß, Schienbein) und 20 mm (Becken).
- **Den Versuchsbaum nicht ändern, während eine Kette daraus baut.** `build.sh` übersetzt die Dateien nacheinander; ein
  geänderter Kopf mitten im Bau gäbe zwei Fassungen einer Struktur in einem Programm. Erst sehen, ob der letzte Bau der
  Kette durch ist (Zeit der Bibliothek gegen die Zeit der Datei).
- **Wo eine Richtung frei ist, wählt sie die Figur nach den Füßen.** Runde 190: Die späte Kehrtwende war keine Frage des
  Wartens, sondern der Drehrichtung; bei genau entgegengesetztem Stick drehte die Figur immer linksherum, auch wenn
  dabei die Beine kreuzen würden. Vor dem Feilen an Wartezeiten fragen, ob die Figur überhaupt den günstigen Weg nimmt.
- **Welcher Fuß vorn stehen wird, sagt nicht die Lage, sondern der Schritt.** Der schwingende Fuß landet vorn; stehen
  beide, hebt der hintere als nächster ab. Nach der Lage allein blieben genau die Wenden spät, bei denen beim Umsteuern
  beide Füße standen.
- **Ein Zustand, den der Versuch sich merkt, muss die Größe merken, die ihn später prüft.** Der erste Versuch merkte
  sich die Richtung, in die die Figur sich bewegte, und verglich sie später mit der gesteuerten: Er wählte mitten in der
  Wende neu. Solche Fehler zeigen sich daran, dass eine Zahl schlechter wird, die der Zusatz gar nicht berühren sollte.
- **Ein Gewinn, der die Abläufe ändert, bringt die seltenen Sprünge anderer Regeln ans Licht.** Mit der neuen
  Drehrichtung liefen die Kurse anders, und ein Abheber aus Runde 156 kam doppelt so oft vor. Das ist kein Grund gegen
  die Änderung, aber einer, erst diese Sprünge zu beheben.
- **Eine Zählung mit „einem Lauf mehr“ braucht daneben eine hohe Schwelle ohne Raum.** Runde 191: Die Regel erlaubte dem
  Becken einen Lauf mehr über 35 mm und ließ die Bedingung „kein Lauf mehr über 60 mm“ aus Runde 189 weg. Auf den
  frischen Sätzen sackte genau ein Lauf 97 mm, und die Regel hielt. Zählen statt Maximum ist richtig (Runde 188), aber
  ein Ausreißer von der Art, die eine frühere Runde behoben hat, bekommt seine eigene Bedingung.
- **Vor dem Festschreiben auch die Gruppen messen, die nicht mehr frisch sind.** Runde 191: dev1 und dev2 zeigten 3
  Läufe mit dem Becken knapp über 30 mm, h238 bis h241 allein 4 von 384: Die Schwelle schnitt mitten durch einen Haufen
  bei 30 bis 34 mm. Eine Bedingung, die so liegt, ist auf frischen Sätzen ein Münzwurf; die Schwelle gehört neben den
  Haufen, mit dem Grund in der Regel.
- **Wer die Kurse neu mischt, weckt alte Regeln an neuen Stellen.** Runde 191: Die Drehrichtung nach den Füßen hat
  keinen neuen Fehler gebaut, aber die Schrittregel aus Runde 189 in eine Lage gebracht, in der sie den falschen Fuß
  hebt. Nach einem Bau, der Abläufe umstellt, die tiefsten Läufe der frischen Sätze einzeln ansehen, auch wenn jede
  Bedingung hält.
- **Ein Zähler trennt zwei Ursachen, wenn er nach etwas Messbarem teilt.** Runde 192: „Ein Fuß hebt gleich wieder ab,
  während der andere zurückbleibt“ kam aus zwei Regeln. Die Schrittregel verlangt 0,1 s Stand, die Uhr des Gangs hebt
  nach 0 bis 4 Updates. `twice192.py` teilt bei 0,08 s Stand: `twice` ist das Ziel der Runde, `touch` bleibt als Schutz
  und als nächstes Thema. Ohne die Teilung hätte der Bau sein Ziel verfehlt, obwohl er seine Ursache ganz behebt.
- **Einen seltenen Lauf nicht nachstellen, sondern sein Ereignis zählen, wo es häufig ist.** Runde 192: Der Lauf mit 97
  mm kam einmal auf 6 528 vor, und 1 980 Läufe im Hin und Her zeigten ihn nicht. Dasselbe Ereignis (der eben gelandete
  Fuß hebt wieder ab) kam im Kreis mit 360 Grad je Sekunde in 10 von 180 Läufen vor: Daraus ist der Test, der auf dem
  alten Stand fehlschlägt. Ein Test liest dafür `footSwings` über `GetSteered`.
- **Eine zweite Änderung in derselben Runde erst zählen, wie oft ihre Bedingung greift.** Runde 192: `NB_X_DUE` sollte
  vier Fälle auf dev1 beheben und griff 34-mal auf 408 Läufen, 16 neue Schienbein-Sprünge im Kreis. Eine Debug-Zeile am
  Eingriff, über alle Kurse gezählt, zeigt das in fünf Minuten, bevor die breite Messung läuft.
- **Ein Ziel, das der Prototyp nicht überall hält, wird vor dem Festschreiben ehrlich kleiner, mit Grund.** Runde 192:
  „ein Viertel“ hielt auf zwei von fünf Gruppen nicht (2 statt 7), weil die übrigen Fälle aus anderen Regeln kommen. Die
  Regel sagt „die Hälfte“ und nennt die übrigen Fälle; auf den frischen Sätzen war es dann 1 statt 7.
- **Eine Bedingung an dem Moment festmachen, an dem die Ursache entsteht.** Runde 193: Der Versuch aus Runde 192 fragte
  beim Abheben „ist dieser Fuß eben gelandet?“ und griff 34-mal auf 408 Läufen, auch wo nichts falsch war. Die Ursache
  entsteht beim Landen: Die Uhr hat vom Stand fast nichts übrig. Dort gemerkt (`landedLate`), greift die Regel nur in
  dem Fall und kostet keine Schienbein-Sprünge.
- **Wer einen Fuß am Abheben hindert, muss den anderen nicht heben.** Runde 193: In zwei Runden war „dann hebt der
  andere an seiner Stelle“ die schlechtere Variante (Schienbein 12 statt 6 von 408 Läufen). Die Regeln für verlorene und
  führende Füße heben ihn, sobald es nötig ist.
- **Ein Werkzeug darf eine Größe dazubekommen, wenn die alten Größen gleich bleiben.** Runde 193: `twice192.py` zählt
  neu `brief`; `twice`, `touch`, `far` und `under` sind unverändert, ein Lauf mit altem und neuem Werkzeug gab dieselben
  Zeilen. Der alte Stand läuft dann auf allen Gruppen neu, weil seine Dateien die Größe nicht haben.
- **Ein Symptom kann eine gewollte Eigenschaft sein, die zu lange hält.** Runde 194: „Das Becken sackt beim ersten
  eiligen Schritt 30 bis 34 mm“ war keine Schrittregel, sondern die Kniebeuge der Wende (bis 31 mm), die in 0,3 s
  zurückging. Erst die Bestandteile ausdrucken (Beinlänge, Wurzel, Senken vor dem Landen, je neben einem stetigen
  Schritt), dann entscheiden, was sich ändern soll: hier nur, wie schnell die Beugung beim Loslaufen geht.
- **Eine Zeitkonstante von der Seite her wählen, auf der der Preis liegt.** Runde 194: Schneller strecken hebt das
  Becken, kostet aber Schienbein-Sprünge. Vier Werte gemessen, gewählt der schnellste ohne Preis auf den Sätzen der
  Varianten (0,22 s); auf anderen Gruppen zeigte sich dann doch ein kleiner Preis (142 statt 128 von 8 704), und er
  steht in der Regel.
- **Eigene Umgebungsvariablen dürfen nicht heißen wie die des Labors.** Runde 194: `BEND=1` für eine Ausgabe des
  Spur-Skripts schaltete in `lab101` die Kurve statt der Kehrtwende ein, und derselbe Lauf sah völlig anders aus.
  `lab_env` reicht die Umgebung durch; Schalter der eigenen Skripte bekommen eigene Namen (`SHOWBEND`).
- **Uhr oder Zeit: jede Stelle prüfen, die „eben gelandet“ fragt.** Runden 193 und 194: Dreimal fragte eine Regel nur
  die Phase des Gangs, ob ein Fuß frisch ist. Ein Fuß, der spät abgehoben hat, landet spät in seiner Phase und ist nach
  der Uhr nicht frisch. `fresh[k]` kennt beides.
- **Ein Zuschlag, der von einem Winkel abhängt, braucht eine begrenzte Änderung.** Runde 195: Der zusätzliche Abstand
  folgte dem Sinus der Drehung zwischen den Füßen, und der änderte sich im Schwung mit jedem Update: Das Landeziel
  wanderte bis 26 mm je Update, ein Schienbein sprang. Der Wert beim Abheben, danach höchstens 0,3 m/s, nahm den Preis
  weg (24 statt 29 Läufe).
- **Wo eine Regel gilt, entscheidet die Messung je Art von Kurs.** Runde 195: Überall angewandt war der breitere Schritt
  am besten für die Füße und am schlechtesten für die Schienbeine, und der ganze Preis lag in den Kreisen. Ein Werkzeug,
  das die Kurse nach Art trennt (`feet195.py`: Kreise, Zickzack, Hin und Her, übrige), zeigt das in einer Zeile;
  `legs167.py` allein kennt keine Kreise.
- **Schwellen-Zählungen in kleinen Mengen bekommen denselben Raum wie in großen.** Runde 195: „Höchstens ein Lauf mehr
  über 37 mm“ in 480 einzelnen Drehungen verfehlte der Prototyp mit zwei Läufen bei 37,6 und 38,3 mm, während über 33 mm
  3 statt 9 lagen. Vor dem Festschreiben auf „einer von hundert Läufen“ gestellt, mit dem Grund in der Regel.
- **Nach einem Neustart der Umgebung: Dateien prüfen, Läufe ganz wiederholen.** Runde 195: Der Arbeitsordner blieb, die
  Hintergrundläufe nicht. Die Prüfskripte überspringen fertige Proben und rechnen angefangene neu; `pgrep` braucht das
  Muster so, wie der Lauf gestartet wurde (`chain.sh <Stand>`), sonst endet die Warteschleife sofort.
- **Die Tests des Prototyps vor der breiten Messung lesen, jede fehlgeschlagene Zeile.** Runde 196: Drei Varianten sahen
  in der Zählung gut aus und verletzten bestehende Tests (seitliches Losrennen mit festem Blick, mittleres Absacken,
  Landen auf den Zehen). Eine Regel für „Blick in Laufrichtung, im Gehen“ gehört von Anfang an hinter genau diese
  Bedingungen.
- **Eine Annahme über die Geometrie in der Spur prüfen, bevor eine Variante sie baut.** Runde 196: „Das Trittmuster ist
  im Kreis nach außen verschoben“ kostete eine Variante und war falsch; die Spalten quer zur Blickrichtung für Fuß und
  Ziel hätten es in einer Zeile gezeigt (der Blick eilt der Bewegung voraus, nicht umgekehrt).
- **Die Bedingung „kein Lauf mehr über 60 mm“ gehört in jede Auswertung der Kurse, auch vor dem Festschreiben.** Runde
  196: Sie hat den Prototyp auf der ersten Gruppe angehalten (2 von 1 632 Läufen, 60 und 61 mm), bevor frische Sätze
  verbraucht waren.
- **Mittelwerte neben den Zählungen ansehen.** Runde 196 fand nachträglich, dass Runde 195 das mittlere Absacken in
  einem Test von 11,6 auf 14,4 mm gehoben hatte; die Regel zählte nur Läufe über 20 mm. Ein Mittel je Kurs in der
  Auswertung zeigt eine breite kleine Verschiebung, die keine Schwelle reißt.
- **Nicht jede Runde baut.** Runde 196: zehn Varianten, jede mit einem Preis; die Ursache und der Weg, der nicht
  versucht ist, stehen in der Roadmap. Das ist das Ergebnis, kein Fehlschlag, und frische Sätze sind nicht verbraucht.
- **„Im Gehen“ heißt: soll gehen und ist seit einer Sekunde nicht gerannt.** Runde 197: Die Bedingung „rennt beim
  Abheben nicht“ reichte nicht. In der Wende um 135 Grad aus dem Rennen bremst die Figur auf Gehen, ein Fuß setzt um,
  und während er schwingt, rennt sie wieder: Ein Fuß sprang in 177 statt 120 Läufen über 37 mm. Die Bibliothek hat die
  Bedingung schon (`wantsRun == false`, `sinceRun >= NB_FOOT_BALL_WALKED`); der Beweis ist, dass alle Zeilen der Szenen
  im Rennen gleich bleiben.
- **Bei „im Rauschen“ auch die Spannen lesen.** Runde 197: `compare170.py` nannte die Füße auf dev1 „im Rauschen“ (40
  bis 47 gegen 33 bis 41) und erst auf dev2 schlechter. Verschieben sich beide Enden einer Spanne in dieselbe Richtung,
  ist das ein Befund, auch wenn die Spannen sich berühren; die zweite Gruppe misst der Prototyp, bevor die Regel steht.
- **Kleine offene Punkte zuerst neu messen.** Runde 197: Von vier Punkten trug einer. Die späten Kehrtwenden waren durch
  die Runden danach bis auf 2 von 11 264 Wechseln weg, die Warte-Uhr änderte 60 von 1 632 Läufen ohne Gewinn. Ein Lauf
  ohne Anstoß je Schalter zeigt das in zehn Minuten, bevor eine Regel entsteht.
- **Warum ein Fuß springt, zeigt die Zuordnung von Abhebern zu ihren Gründen.** Runde 197: Die Zeile der Bibliothek je
  Abheber (Grund, Standzeit des anderen, Rollen) lässt sich den steigenden Flanken der Schwung-Spalten der Reihe nach
  zuordnen. Über 113 Abheber war zu sehen: Über 30 mm springen die, die kaum gerollt abheben, nachdem der andere eben
  erst gelandet ist.
- **Ein Variantenname muss neu sein.** Runde 198: Vier Namen gab es schon aus einer früheren Runde, `check170.sh` behält
  vorhandene Tabellen, und die Varianten zeigten alte Zahlen. Aufgefallen ist es, weil zwei verschiedene Schalter
  dieselben Zeilen schrieben und derselbe Stand allein gemessen andere Zahlen gab. Das Skript der Runde verweigert
  seitdem Namen, zu denen es `out/res/<Name>` oder `out/res/<Name>_n0` schon gibt; ein Lauf ohne Schalter, der die alten
  Tabellen schreiben muss, prüft den Versuchsbaum.
- **Eine Grenze zu verschieben verschiebt auch, was an ihr hängt.** Runde 198: Dreht der Standfuß ab 10 statt 35 Grad
  mit und bleibt seine Drehung im Stand bei 45 Grad, darf die Blickrichtung je Stand nur 55 statt 80 Grad drehen; die
  Figur folgte dem engen Kreis kaum noch, und es sah wie ein Gewinn aus (weniger Füße ineinander). Erst mit gehaltener
  Summe war der Vergleich fair. Zu jeder Zahl, die besser wird, die Spalte ansehen, die zeigt, ob die Figur noch tut,
  was sie soll (Tempo in Kreisrichtung).
- **Ein Signal für „stetig“ kommt von der Eingabe, nicht vom Zustand.** Runde 198: Die Drehrate der Blickrichtung ist
  auch in der Kehrtwende hoch; die Drehrate der gesteuerten Richtung selbst, geglättet und ohne Sprünge über 20 Grad,
  ist nur im Kreis von null verschieden. Damit blieben Zickzack, Hin und Her und die einzelnen Drehungen Zahl für Zahl
  wie alt.
- **Zwei Wege zur selben Ursache zuerst einzeln messen.** Runde 198: Früher mitdrehen und vorgedreht landen heben sich
  zusammen auf, weil die enge Grenze den vorgedrehten Fuß zurückdreht. Je Weg der Preis in der Größe, die ihm eigen ist
  (Gleiten in den einzelnen Wenden, Schienbeine beim Vorbeischwingen), und die Tests früh: Sie nannten das Gleiten in
  Millimetern, bevor ein Werkzeug danach gefragt wurde.
- **Was eine Regel wegnimmt, hat vielleicht etwas anderes getragen.** Runde 199: Vorgedreht landen nahm das Drehen des
  Standfußes am Boden weg, und mit ihm wanderte der Knöchel nicht mehr nach außen; der Fuß schwang deshalb enger am
  anderen Bein vorbei, und die Schienbeine steckten bis 63 statt 37 mm ineinander. Den Abstand hatte bisher ein Zufall
  geliefert. Wo ein Bau etwas abschaltet, die Größen ansehen, die davon gelebt haben, und die Lücke mit einer eigenen
  Regel schließen.
- **Eine verfolgte Stelle ist keine Verteilung.** Runde 198 nannte die Schienbeine im mittleren Kreis nach einer Stelle
  „22 bis 25 statt 18 mm, die Schwelle schneidet dazwischen“; über 24 Läufe waren es im Mittel 36,5 statt 20,9 mm und
  bis 63 mm. Vor einer Aussage über die Größe eines Preises die Tiefe über alle Läufe zählen (Mittel, Maximum, Anteile
  über mehreren Schwellen), nicht nur den Anteil über einer.
- **Eine Regel, die beim Abheben misst, misst im drehenden Körper das Falsche.** Runde 199: Der Platz neben dem anderen
  Fuß gilt in der Richtung, in die die Beine schauen, wenn der Fuß vorbeikommt, einen halben Schwung später. Dieselbe
  Frage in der Richtung von jetzt und von dann zu stellen und das Kleinere zu nehmen, kostet nichts, wo nichts dreht.
- **Nahe der Streckung verstärkt das Knie jede Bewegung der Hüfte.** Runde 200: Die Länge des Beins geht mit dem Kosinus
  der halben Beugung, der Weg des Knies mit ihrem Sinus. Bei 5 statt 11,5 Grad wandert das Knie für denselben Weg der
  Hüfte mehr als doppelt so weit, und jeder Knick der Wurzel, den es heute schon gibt, wird zum Schienbein-Sprung.
  Gestrecktere Beine sind deshalb eine Frage der Hüfte: zuerst die Knicke finden (`rootY` und seine zweite Differenz in
  der Spur), dann strecken.
- **Stand- und Schwungbein getrennt ansehen.** Runde 200: „Gestreckte Beine springen“ galt seit Runde 112 für alle
  Beine. Die Spur zeigte, dass das Schwungbein vor dem Aufsetzen schnappt (36 mm) und das Standbein kaum (9 mm); nur das
  Standbein zu strecken halbierte den Preis.
- **Nach jeder Änderung an `nbFigure` im Versuchsbaum alle Varianten neu bauen, bevor Tests laufen.** Runde 200: Die
  Tests lesen Felder der Figur direkt; eine Bibliothek, die vor einem neuen Feld gebaut war, gab unmögliche Werte (kein
  Fuß landet), fünf Tests schlugen scheinbar an. Die Werkzeuge lesen nur die Ausgabe von `lab101` und merken es nicht.
- **Ist der saubere Schritt klein, entscheidet der Nutzer vor der Regel.** Runde 200: 2,6 von 6,5 Grad ohne Preis in
  einer Probe, mit lauter kleinen Preisen auf vier Gruppen. Die Frage mit beiden Zahlen gestellt, bevor Regel, frische
  Sätze und Abschlussläufe drei Stunden kosten.
- **Erst nachsehen, wann etwas geschieht, dann fragen, warum.** Runde 201: „Das Knie ist beim Aufsetzen 18 Grad gebeugt,
  das Becken geht zu tief“ stand seit Runde 112. Die Spur zeigte: Der Fuß berührt den Boden zwei Updates vor dem
  gezählten Aufsetzen mit dem Knie an der Streckgrenze, das Becken ist dort so tief, wie der Schritt es braucht, und das
  Einknicken kommt danach, weil die Wurzel träge steigt. Ein Werkzeug, das am gezählten Ereignis misst, misst am
  Ereignis des Gangs, nicht an dem, was man sieht.
- **Eine Konstante, an der viele Stellen hängen, ist kein kleiner Hebel.** Runde 201: Die Zeit, mit der die Wurzel nach
  einer Landung steigt, gilt auf Treppen, Trümmern, beim Losrennen und mit aufgezeichneten Gängen. Im stetigen Gehen war
  sie fast frei zu ändern, sieben Tests anderer Stellen schlugen an. Die Testreihe früh auf dem Kandidaten laufen zu
  lassen, zeigte das in zehn Minuten.
- **Was sich ohne Sprung umschalten lässt, darf an einer Bedingung hängen.** Runde 201: Die Zeit einer Feder kann von
  Update zu Update wechseln, der Zustand der Feder bleibt. Die Streckgrenze eines Beins (Runde 200) kann das nicht: Sie
  umzuschalten bewegt das Knie.
- **Ein Werkzeug, das auf dev nie gedreht hat, misst frisch vielleicht falsch.** Runde 202: `stance202.c` maß Fußplatz
  und Fußdrehung am Ende in den Achsen der Welt. Auf der Gruppe dev drehte keine Figur, auf der frischen fünf, und eine
  Bedingung fiel durch das Werkzeug. Die frische Gruppe soll nichts enthalten, was das Werkzeug auf dev nicht mindestens
  einmal gesehen hat: jede Art von Lauf einmal in dev.
- **Versuchsfelder gehören nicht hinter den Schalter.** Runde 202: Felder in `nbFigure` hinter `#ifdef NB_X_…`, und die
  Tests, ohne den Schalter gebaut, lasen falschen Speicher: drei falsche Fehlschläge. Felder im Versuchsbaum immer ohne
  Schalter anlegen, nur den Code dahinter.
- **Was die Pose umstellt, darf ein stehender Fuß nicht mitmachen.** Runde 202: Ort und Drehung eines stehenden Fußes
  hält `nbSteerFeet`, aber die Drehung des Fußes im Clip (`clips[k].rotation`) geht direkt durch; blendet die Pose,
  dreht der Fuß am Boden um den Knöchel. Drehungen eines Fußes nur im Schwung ändern.
- **Vor einem neuen Werkzeug nachsehen, was schon da ist.** Runde 202: Der Umrechner für Animationen entstand zuerst mit
  eigenem glTF-Leser und eigenem Knochen-Export, beides lag seit Runde 125 in `tools/mannequin`.
- **Eine Schwelle, die vom Mittel aus misst, verschiebt sich mit dem Mittel.** Runde 203: Der stetige Gang liegt rund 3
  mm höher, und „mehr als 20 mm unter dem stetigen Gang“ zählt damit, was vorher 17 mm war: im alten Stand 100 statt 28
  Läufe. Auf dev blieb das unter der Grenze der Regel, frisch nicht. Wo ein Eingriff den Bezug einer Messgröße
  verschiebt, die Grenze in der Regel vom alten Bezug aus rechnen oder die Verschiebung ausdrücklich einrechnen.
- **Die schnellste Variante, die alle Tests hält, zuerst suchen.** Runde 203: Drei Raten nebeneinander mit der ganzen
  Testreihe zeigten in einer Stunde, wo die Grenzen liegen (Schrittzahl bei 1,8 m/s, aufgezeichnete Gänge, Beckenhöhe,
  Hin und Her), und dass die Schrittzahl dazwischen springt statt zu wandern.
- **Ein neuer Zustand kann einen alten Fehler treffen: erst zählen, wie oft der alte Stand ihn hat.** Runde 205: Ein
  frischer Lauf hockte nach dem Anhalten ab, im alten Stand nicht. 90 Läufe rund um den Fall zeigten den Fehler im alten
  Stand in 4 und im neuen in 2 Läufen; er hing an der Phase des Schritts beim Anhalten, nicht am Bau.
- **Zwei Rahmen in einer Rückkopplung fallen erst mit großen Werten auf.** Runde 205: Das Ziel des Anhalteschritts steht
  in den gedrehten Beinen, sein Abstand wird im ungedrehten Rahmen gemessen; mit Fußplätzen 9 cm neben der Mitte waren
  das 5 cm, mit einem Stand 36 cm hinten 11 cm je Update, die Regel nimmt 6,7 cm zurück, und das Ziel lief davon. Wo ein
  Wert aus dem letzten Update zurückgemessen wird, muss er im selben Rahmen gemessen werden, in dem er aufgestellt
  wurde.
- **Vor der Frage an den Nutzer die verfehlten Bedingungen auch ohne den schlimmsten Lauf rechnen.** Runde 205: Die
  Frage nannte einen Lauf als Grund für S4 und S7; ohne ihn waren beide immer noch knapp verfehlt (65,0 statt 59,8 und
  21,7 statt 21,0 mm). Das stand erst im Bericht.
- **Was der Nutzer sehen soll, an der simulierten Figur und aus seiner Kamera messen, und prüfen, ob es bei ihm
  überhaupt eingeschaltet ist.** Runde 204 maß die Bewegung der Stand-Animation nur an der Tabelle; der Nutzer sah sie
  danach immer noch kaum. Aus der Kamera der Demo waren es 10 Bildpunkte, und der Haken dafür war von Anfang an aus.
- **Gegen eine Figur vergleichen, die im selben Takt geht.** Runde 206: Die Hände gegen die Figur mit dem Stand-Clip der
  Bibliothek zu messen, zeigte 49 cm Abstand, obwohl der Oberkörper schon gleich war: Aus dem versetzten Stand hebt die
  Figur den anderen Fuß zuerst, und ihre Arme schwingen im Gegentakt. Die Vergleichsfigur braucht denselben Stand der
  Beine und nur den Unterschied, der gemessen werden soll.
- **`cols.py` auch nach dem letzten Umbruch von Hand laufen lassen.** Runde 206: Ein Kommentar, nach der Prüfung von
  Hand neu umbrochen, ging mit 138 Spalten in den Commit der Regel und wurde im nächsten Commit behoben.
- **Was aus dem letzten Update zurückgemessen wird, lieber mitführen.** Runde 207: Der Rest des Wegs beim Anhalten wurde
  jedes Update aus dem Ziel zurückgemessen, und alles, was das Ziel danach noch verschob, kam wieder in die Messung. Den
  Wert selbst von Update zu Update zu führen, nahm die Rückkopplung ganz weg; nur den Rahmen der Messung zu berichtigen,
  ließ einen Teil stehen.
- **Die Messzeit vorher an einem Lauf ablesen.** Runde 207: Eine ganze Kette aus sechs Prüfungen an vier Proben dauerte
  hier zehn Minuten; die Kette für alt und neu passte damit in einen Hintergrundlauf.
- **Eine Korrektur nur dort wirken lassen, wo der Fehler entsteht.** Runde 208: Den Knöchel immer um das zu heben, was
  die Drehung die Zehen senkt, hielt die Sohlen über dem Boden, ließ aber ein Schienbein hoch in der Luft 108 statt 69
  mm rucken. Mit der Höhe des Bodens am Landeplatz als Grenze wirkt sie nur, wo die Zehen eintauchen würden, und alles
  andere blieb auf 0,1 mm gleich.
- **Einen neuen Punkt für einen abgestimmten Test gegen alle seine Grenzen prüfen, bevor er in der Regel steht.** Runde
  208: Der Schaltpunkt 130 für `GaitClipSwitchTest` hielt die Grenze, wegen der er verschoben wurde, aber nicht die
  zweite des Tests (2,00 statt unter 2 cm); gebaut ist 129, und die Regel nennt 130.
- **Einen Zielwert vom Menschen erst nehmen, wenn er zum Tempo passt.** Runde 209: Das Knie unter Last stand mit 21,7
  Grad gegen „15 bis 20 beim Menschen“ auf der offenen Liste, gemittelt über 1,09 bis 1,61 m/s. Der Bereich gilt für
  normales Tempo; beim Menschen wächst die Beugung von 0,75 auf 1,5 m/s um etwa 10 Grad, und bei gleichem Tempo liegt
  die Figur ein halbes bis 2 Grad darüber. Vor dem Bau die Figur bei den Geschwindigkeiten der Quelle messen.
- **Hängen zwei Runden an denselben Testgrenzen, ist der Hebel nicht der Engpass.** Runde 209: Ein neuer Hebel für die
  Wurzel riss dieselben vier Grenzen wie die schnellere Feder in Runde 203 (Schrittzahl bei 1,8 m/s, Hin und Her,
  aufgezeichnete Gänge). Wer dort weiter will, stellt zuerst diese Dinge neu ein.
- **Wer eine Wirkung auf andere baut, misst auch den, der sie auslöst.** Runde 210: Der Tritt ließ die Getroffene
  taumeln, und die Tretende fiel von ihrem eigenen Tritt, weil ihr Fuß bei ihr selbst als Treffer zählte. Beide Seiten
  zählen, über ein Raster von Plätzen.
- **Am Rand entscheidet ein Millimeter.** Runde 210: Ob ein Schlag am Rand seiner Reichweite landet und ob die
  Getroffene fällt, kippt mit 0,00000002 m. Solche Fragen über ein Raster zählen und nie mit einem Platz belegen.
- **Vor Zeitmessungen nachsehen, was noch läuft.** Runde 210: Ein `rev` auf einer Tabellenzeile von 4 000 Zeichen blieb
  hängen und lief 20 Minuten neben dem Benchmark mit. Lange Zeilen mit Python lesen, und vor `bench_pairs.sh` mit
  `pgrep` prüfen, dass nichts anderes rechnet.
- **Die Frage nach Veröffentlichung und Herkunft kommt, bevor etwas Hochgeladenes ins Repo geht.** Runde 210: Das Repo
  ist öffentlich; der Nutzer hat der Tabelle zugestimmt und wollte keine Quellenangabe.
- **Der Entwicklungssatz braucht jede Richtung, die der frische Satz hat.** Runde 210: Entwickelt nur mit Vorwärtsgehen,
  fand erst die frische Prüfung den Sprung beim Seitwärtsgehen (Drehung mit den Beinen), und der Nutzer musste
  entscheiden. Vor der Regel einmal vorwärts, seitwärts, schräg und rückwärts ansehen.
- **Ein hartes Ende lässt Zustand stehen.** Runde 210: Der Gang endete für einen Clip sofort, und `footSwings`,
  `legTurn`, `standsOff` und das Gewicht der Füße blieben, wie sie mitten im Schritt waren. Bei jedem neuen Weg, einen
  Zustand zu verlassen, die Liste in `nbResetSteering` durchgehen und für jedes Feld sagen, was daraus wird.
- **Was über die Pose gelegt wird, muss an einem Gewicht hängen, ganz.** Runde 210: Zwei Teile der Überlagerung des
  Gangs hingen nicht an `gaitBlend` und kamen bei jeder Einblendung aus einer Pose, die sie schon enthält, doppelt.
- **Eine knappe Verfehlung wird gefragt wie eine große.** Runde 210: 2,12 statt 2,0 und 4,59 statt 4,0 auf dem zweiten
  Satz; die Regel blieb, der Nutzer entschied, und beides steht offen.
- **Was eine Größe verschiebt, verschiebt alles, was sie liest.** Runde 211: Der schwingende Fuß wich weiter aus, und
  zwei Stellen, die die Drehung nach den Füßen halten, lasen denselben Ort und ließen den Körper früher drehen. Vor dem
  Bau mit grep suchen, wer `feet[k].plant` eines schwingenden Fußes noch liest.
- **Eine Änderung gilt dort, wo sie verfolgt und gemessen ist.** Runde 211: Das Streifen war im Gehen verfolgt; im
  Rennen wirkte die Änderung mit und verspätete Wendungen. Mit dem Anteil des Gehens gewichtet blieb das Rennen Bit für
  Bit, wie es war.
- **Ein Preis, den die Regel vorab nennt, kann sich als unnötig erweisen.** Runde 211: 3 mm mehr Rutschen beim Start mit
  Kehrtwende standen in der Regel, weil der Prototyp sie hatte. Die Ursache zu suchen kostete eine Stunde und nahm den
  Preis weg. Erst suchen, dann einen Preis nennen.
- **Ein Maß für eine Länge ist keins für den Winkel, der daraus folgt.** Runde 212: Loslassen und Bremsen eines Beins
  waren für seine Länge bemessen; fast gestreckt bewegt sich das Knie 2,5-mal so weit, und ein Schienbein ruckte bis 69
  mm. Wo eine Grenze auf eine Länge wirkt, nachsehen, was sie nahe der Streckung am Gelenk bedeutet.
- **Ein Ruck hat oft einen Zwilling.** Runde 212: Zum Loslassen gehörte das Ankommen auf der Länge; nur das eine zu
  beheben nahm 40 % der Rucke, beide 73 %.
- **Wo eine Toleranz die Messung begrenzt, steht die Verteilung an ihr an.** Runde 213: Die Füße standen am Ende
  entweder an ihrem Platz oder bis 45 mm daneben, weil 45 mm die Spanne war, ab der ein Fuß nachtritt. Acht Varianten,
  die das Landen genauer machen wollten, schoben Läufe nur über und unter diese Grenze. Vor dem Umbau nachsehen, ob eine
  Schwelle das Ergebnis formt.
- **Einen Preis, den eine frühere Runde nicht wollte, bewusst neu fragen.** Runde 213: Nachtippeln war seit Runde 186
  ausgeschlossen. Für den eigenen Stand hat der Nutzer es zugelassen; die Mechanik gab es schon, und die Figur der
  Bibliothek blieb Bit für Bit, wie sie war.
- **Eine Zeitkonstante für Ereignisse verschiedener Größe trifft oft keines richtig.** Runde 214: Die Knie beugten bei
  jedem Bremsen gleich schnell, abgestimmt auf die Kehrtwende. Kleine Wechsel bekamen dieselbe volle Beuge und kamen
  nicht mehr heraus. Jede einzelne Zeit brach einen Test; erst die Zeit nach der Größe des Wechsels hielt alle. Vor dem
  Verstellen einer Zahl fragen, ob sie für Fälle verschiedener Größe dieselbe sein muss.
- **Vor dem Umbau prüfen, ob die Daten stimmen.** Runde 216 und 217: Zweimal lag ein Fehler, den die Figur zeigte, in
  der Tabelle des Clips, nicht in der Bibliothek: ein Fuß, der 33,7 mm schwebte, und danach ein Bein, das das Werkzeug
  fast gestreckt hatte. Drei Varianten der Bibliothek suchten an der falschen Stelle. Vor Varianten Haltung und
  Bodenkontakt des Clips selbst messen.
- **Größe der Figur.** Winkelbeschleunigungen wachsen bei kleineren Figuren mit 1 durch `nbFigureScale`, Längen
  und Geschwindigkeiten mit ihr.
- **Ändert eine Runde eine Grenze, prüfen die alten Tests vielleicht etwas anderes.** Runde 229: Zwei Tests zum
  Losrennen aus verdrehten Ständen gingen mit 0,75 und 0,8 m/s, die die Bibliothek bis dahin bei 0,3 m/s quer im Stand
  hielt. Mit der neuen Grenze ging die Figur dort im Gang, und die Tests bestanden, ohne das Verlassen des Stands zu
  prüfen. Aufgefallen ist es nur am Vergleich der ausgegebenen Zahlen mit dem Stand davor. Nach jeder neuen Grenze die
  Ausgaben aller Tests alt gegen neu vergleichen und bei jeder geänderten Zahl nachsehen, ob der Test noch den Zustand
  trifft, für den er steht; die Tests dann so schnell gehen lassen, wie die Figur damals wirklich ging.
- **Ändert sich der Bereich, jeden Teil des Prototyps einzeln weglassen.** Runde 229: Der Seitschritt ging erst bis 1,1,
  dann bis 0,6 m/s. Von zehn Teilen, die bis 1,1 m/s je etwas brachten, brachte einer bei 0,6 m/s nichts mehr (die
  weiche Hocke beim Verlassen, 29,54 statt 29,53 mm) und kam nicht in die Bibliothek; ohne jeden anderen wurde es
  schlechter. Zehn Läufe kosteten eine Stunde.
- **Die Lehren zu Namen und Bau gelten weiter.** Runde 229: v1 bis v5 gab es schon, 18 Tabellen des Verlassens stammten
  zuerst aus einer früheren Runde. Und ein Versuch lief auf einem Bau ohne seinen Schalter: Der Patch des Versuchsbaums
  hing in einer Kette hinter einem `grep`, der nichts fand, und wurde nie angewandt; die Tabellen glichen Bit für Bit
  denen des Prototyps. Nach jedem Patch den Schalter im Versuchsbaum suchen, nach jedem Bau `out/vb/<Name>/build.log`
  ansehen.
- **Eine Bremse auf einem Weg, den alle nehmen, an ihren Fall binden.** Runde 230: Die Reichweite eines Beins langsamer
  wachsen zu lassen, nahm den Kniesprung zurück in den Stand. Für jedes gesteuerte Bein änderten sich aber alle
  Tabellen, und 7 Tests fielen. Gebunden an das Zurückkommen, im eigenen Stand, solange der Stand der Bibliothek noch
  Anteil an der Pose hat, blieben alle 1458 Wege ohne Wechsel Bit für Bit. Zuerst die Bedingung suchen, unter der der
  Fehler entsteht, dann nur dort eingreifen.
- **Ein seltener Fall kommt in den frischen Gruppen vielleicht nicht vor.** Runde 230: Der Kniesprung zurück in den
  Stand kam in einem der 400 bekannten Läufe zur Seite vor (61,8 mm), in den 896 frischen gar nicht: der härteste Lauf
  vorher und nachher 45,5 mm. Z1 hielt, weil es dort „nicht mehr“ verlangte, nicht „weniger“. Bedingungen für einen
  seltenen Fall so fassen, dass sie nur schützen, wo er fehlt, und den Fall selbst mit einem Test bewachen.
- **Felder des Versuchsbaums heißen in der Bibliothek manchmal anders.** Runde 230: `stanceLeaveTime` aus Versuch 224g
  heißt dort `stanceLeft`. Vor dem Übertragen jedes Feld, das ein Versuch liest, im sauberen Baum suchen; der saubere
  Bau glich dem Prototyp dann in allen 125 Tabellen.
- **Zuerst zählen, was das Bein im härtesten Moment tut.** Runde 231: Der Bericht von Runde 230 nannte „das Profil der
  Schwunghöhe“ als Ursache, aus zwei verfolgten Läufen. `PEAK=1` zeigte über 7552 Läufe vier ähnlich große Klassen (spät
  im Schwung 48, 0,1 bis 0,4 im Schwung 41, Abheben 36, Landen 28, stehend 25), und im Thema war es nicht die Höhe: Das
  losgelassene Bein kam ungebremst auf seinem Weg an. Vor der ersten Variante die Klassen zählen und im Bericht sagen,
  wie groß das gewählte Thema neben den anderen ist.
- **Was der Weg verlangt, neben das stellen, was das Bein tut.** Runde 231: Erst die Länge, die der Weg von der Hüfte
  zum Knöchel verlangt, neben der Länge des Beins zeigte beide Ursachen, das ungebremste Ankommen und den Weg, der in
  vier Updates kürzer und wieder länger wird. Eine Bremse nur für das Ankommen ließ 10 von 41 Läufen übrig; das Knie,
  das dem Weg mit begrenzter Beschleunigung folgt, keinen.
- **Eine neue Regelung dort enden lassen, wo ihr Fall endet.** Runde 231: Über den ganzen Schwung hinkte das Knie spät
  hinterher, wo der Weg es vor dem Landen schnell beugt, und das Bein sprang beim Aufsetzen, 38 Läufe härter. Bis zur
  Hälfte des Schwungs blieben 5. Die härter gewordenen Läufe nach dem Moment ordnen, in dem sie jetzt rucken.
- **Ersetzt eine Runde den Hebel der vorigen, den alten ohne den neuen Schalter prüfen.** Runde 231: Das sanfte Abheben
  von Runde 230 lief im Prototyp nie mehr; ohne seinen Schalter waren alle Tabellen Bit für Bit gleich, und es kam aus
  der Bibliothek heraus.
- **Ein Werkzeug, das die Figur selbst liest, braucht die Köpfe des Stands, den es misst.** Runde 231: `PEAK=1` liest
  `nbFigure`; nach dem sauberen Bau hat `figure.h` neue Felder, und für den alten Stand zeigt `NB_SRC` auf einen Baum
  der alten Branch. Im Versuchsbaum heißen Felder anders (`stanceLeaveTime`); was das Werkzeug liest, klein halten.
- **Ein Feld, das über Updates hinweg gilt, im selben Zug zurücksetzen.** Runde 232: `nbResetSteering` kannte nichts von
  dem, was die Runden 217 bis 231 der Figur mitgegeben hatten, rund 25 Felder; eine versetzte Figur ging von ihnen aus
  weiter. Wer `figure.h` ein Feld gibt, das ein Update überlebt, trägt es dort ein, und `SteerStanceMoveTest` bekommt es
  dazu.
- **Was an Schlüsselbildern rechnet, mit zwei und drei Schlüsselbildern prüfen.** Runde 232: Das Schließen der Schleife
  aus Runde 228 verschob nur Schlüsselbilder und war nur am Aggro-Stand mit 15 je Sekunde gemessen. Mit dreien gab der
  Clip seinen Versatz über die halbe Länge ab, mit zweien stand er still, und die Beschreibung der Schnittstelle sagte
  0,3 s. Die Stände der eigenen Tests haben zwei Schlüsselbilder.
- **Zeit, nach der die Demo entscheidet, kommt aus der Bibliothek.** Runde 232: Die Demo maß die Dauer des Tritts mit
  der Zeit der Bilder; in Zeitlupe endete er nach einem Viertel. Braucht die Demo eine Uhr für etwas, das die Bibliothek
  abspielt, fehlt der Bibliothek eine Abfrage (`nbFigure_GetClipLeft`).
- **Eine Durchsicht hat keine frischen Gruppen, aber eine Bedingung.** Runde 232: Soll kein gemessenes Verhalten besser
  werden, gilt, dass alle bekannten Tabellen und Prüfsummen Bit für Bit bleiben, und jeder Fund bekommt einen Test, der
  auf dem Stand davor scheitert. Was ein Fund im Verhalten ändert, trotzdem messen und sagen, auch wenn es kein Gewinn
  ist: Nach dem Zurücksetzen waren die Läufe im Mittel gleich hart.
- **Die Befehle nach Funktionen vergleichen, nicht nur ihre Summe.** Runde 232: Jede Runde meldete einen kleinen
  Anstieg, Runde 231 0,008 bis 0,013 %, und über 25 Runden wurden es 0,8 bis 1,3 %. `tools/measure/cost_functions.py`
  stellt die Zählungen von `cost_count.sh` nach Funktion nebeneinander und zeigte in Minuten, dass 43 % davon eine Rate
  war, die jede Figur ohne eigenen Stand zweimal je Update ausrechnete, um mit eins zu multiplizieren (`nbGaitCadence`).
  Was nur für den neuen Fall gilt, steht hinter seiner Bedingung, bevor es rechnet. Nach `cost_count.sh` immer auch
  `cost_functions.py` lesen.
- **Eine kleine Funktion verliert ihr Einbetten, wenn eine Stelle dazukommt.** Runde 232: `nbBlendRoots`, eine Zeile,
  von zwei Stellen mehr gerufen, und GCC rief es aus `nbSteerFeet` heraus: 0,18 bis 0,33 % mehr Befehle, ohne dass eine
  Zeile im Update anders war. Steigt die Zahl ohne Grund, zuerst nach Funktionen sehen, die neu in der Liste stehen; was
  oft gerufen wird und klein ist, bekommt `B3_FORCE_INLINE`.
- **Dieselbe Grenze am Boden und in der Luft, mit demselben Maß.** Runde 238: Runde 237 hielt die Hüfte nur im Schwung
  und verfehlte ihr Ziel. Mit derselben weichen Grenze am stehenden Fuß (Abrollen, das Knie beugt) geht das Bein beim
  Abheben ohne Sprung weiter, und was vorher beim Abheben übernommen werden musste, entfällt. Ein Eingriff, der nur in
  einer Phase des Schritts wirkt, schiebt die Verletzung in die andere.
- **Was beim Abheben übernommen wird, kommt aus dem letzten Update am Boden.** Runde 238: Über 5 m/s dreht ein
  Oberschenkel 5,5 Grad je Update; aus dem ersten Update des Schwungs genommen, waren schon 6 Grad über der Grenze
  „übernommen“. Bei schnellen Bewegungen ist ein Update später ein anderer Zustand.
- **Eine Suche durch die geschlossene Form ersetzen, wenn die Geometrie eine hat, und danach alle bekannten Läufe neu
  fahren.** Runde 238: Die Rolle in zehn Schritten kostete 0,98 %, als Kreis um die Kante der Zehen gerechnet 0,35 %.
  Die neue Fassung zeigte in sechs Läufen 2,8 Grad, wo die Suche 0 hatte: An der Obergrenze der Rolle entschied in der
  Suche eine Toleranz von 2 mm über einen Schalter. Ein Schalter, der an einer Toleranz hängt, ist ein Fehler, den erst
  die andere Rechnung zeigt.
- **Figuren, die nicht weiterverfolgt werden, ausdrücklich ausnehmen und das als Zeile der Regel prüfen.** Runde 238:
  Figuren im eigenen Stand ruckten mit dem neuen Abrollen mehr. Statt sie mitzuziehen, bleiben sie Bit für Bit, wie sie
  waren, und die Regel verlangt genau das (Z3: jede Zeile jeder Tabelle gleich).
- **Zwei Bedürfnisse an dieselbe Stellgröße nicht hart als das Größere nehmen, wenn sie in ihrer Beschleunigung begrenzt
  ist.** Runde 239: Die Rolle des Fußes als das Größere aus Fußgelenk und Hüfte hob die Ferse früh, bremste und kam für
  die Hüfte nicht mehr nach (3,1 Grad). Was das eine mehr braucht, klingt jetzt aus, statt zu verschwinden. Vor dem
  Abtasten von Konstanten den Verlauf der Anteile pro Update ausgeben: Vier Varianten, die am Einsetzen drehten, waren
  umsonst, der Knick saß an der Übergabe.
- **Den Prototyp gegen die ganze Testsuite fahren, bevor Konstanten abgetastet werden.** Runde 239: Die Gruppen sind
  ebener Boden. Erst die Tests zeigten, was der Eingriff über Trümmer (ein Standknie über 120 Grad) und auf der Treppe
  tut (hier ein Gewinn: 1,7 statt 26,9 Grad). Die Ausgaben aller Tests alt gegen neu vergleichen, nicht nur, welche
  fallen: Die Treppe stand nur in einer Zahl, die kein Test prüft.
- **Ein Maß eines Tests in einer Kopie des Tests nachmessen.** Runde 239: Kopie von `test/` im Arbeitsordner, der eine
  Test mit einer Ausgabe pro Update hinter einer Umgebungsvariable, gegen alte und neue Bibliothek gebunden. So war der
  Abstieg vom Trümmerstück in Minuten gefunden. Die Kopie mit den Headern der Bibliothek bauen, gegen die sie gebunden
  wird.
- **Ein Feld, das der Versuch der Figur gibt, steht im Versuchsbaum ohne Schalter im Header.** Runde 239: Tests und
  Werkzeuge, die `figure.h` lesen, werden ohne die Schalter des Versuchs gebaut und sähen sonst die Felder dahinter an
  anderer Stelle.
- **Ein Skript, das Dokumente ändert, hält an, wenn sein Anker fehlt.** Runde 239 fand den Absatz der README von Runde
  238 unverändert: Das Skript suchte einen Text über einen Zeilenumbruch hinweg und tat still nichts. Jeder Anker mit
  `assert`, und Absätze vor dem Suchen zu einer Zeile machen.
- **Eine Bedingung als Verhältnis zum alten Stand hängt davon ab, wie schlecht der alte Stand in der frischen Gruppe
  gerade war.** Runde 240 verlangte, dass das Becken höchstens 0,6-mal so viel ruckt wie vorher, nach 0,48 in der
  Entwicklung. Frisch waren es 0,64, bei 0,74 mm über der Figur der Bibliothek, und die Runde war verfehlt. Wo es ein
  festes Maß gibt, hier die Figur der Bibliothek im selben Lauf, steht es in der Bedingung vorn und das Verhältnis mit
  Luft daneben.
- **Was außerhalb der Regel liegt, trotzdem auf den frischen Gruppen ansehen.** Runde 240 hielt bis auf eine Zeile ihre
  Regel, und die gezeigten Zeilen sagten: Beine in 23 von 23 Läufen daneben, und in der Schutzgruppe 10 statt 0. Der
  Preis stand in der Regel, aber kleiner, als er frisch war. Daraus wurde Runde 241.
- **Eine Schutzgruppe braucht einen Zwilling in der Entwicklung.** `fresh240n` (der Stand der Bibliothek als Clip) lief
  nur frisch. Dass das Messwerkzeug auch dort einen eigenen Clip gibt und die Figur damit seit Runde 240 als eine mit
  eigenem Stand zählt, zeigte erst der frische Lauf.
- **Den Hebel an der Größe prüfen, die er bewegen soll, bevor er eingebaut wird.** Runde 241: Das Abrollen über die
  Zehen für das Fußgelenk eines ausgedrehten Fußes war in drei Dimensionen gebaut, bevor eine Kurve „Roll gegen Grad
  daneben“ zeigte, dass 52 Grad Abrollen 9 Grad bringen und im Stand jedes Abrollen schadet. Die Kurve kostet eine Zeile
  Ausgabe im Versuchsbaum.
- **Eine Grenze als Projektion ist stetig, eine Suche nicht.** Der Fuß, der zur nächsten erlaubten Stellung dreht und
  auf seiner tiefsten Ecke stehen bleibt, braucht keinen Zustand und ruckt nicht; die Suche nach der Rolle pendelte und
  fiel in einem Update auf null.
- **Neuer Code in einer heißen Funktion kostet auch Figuren, die ihn nie erreichen.** Zweimal in Runde 240 und 241: gcc
  band wegen einer Funktion, die nur beim Laden läuft, an heißer Stelle weniger ein (0,6 bis 0,7 %), und hielt Variablen
  im Speicher, deren Adresse ein seltener Zweig weitergab (0,4 %). Seltenes steht mit `NB_COLD` für sich und bekommt
  Werte, keine Adressen heißer Variablen. Die Befehle zählen und die Größen der Funktionen mit `nm -S` vergleichen,
  bevor die Abschlussläufe starten.
- **Ein Verhalten nur dort ändern, wo es gebraucht wird, wenn Tests anderswo fallen.** Die Regeln für die Beine für jede
  Figur mit eigenem Stand ließen 5 Tests fallen, deren Figuren in ihrem Stand gehen. Für die Figur, deren Stand nur ihr
  Idle-Clip ist, bleibt jede andere Figur Zeile für Zeile gleich, und genau das prüft die Regel.
- **Die frischen Läufe decken den Bereich ab, für den entwickelt wurde, oder die Regel nennt ihn.** Runde 237: Die Hüfte
  im Schwung war bis 4,8 m/s entwickelt, dem Renntempo der Demo; die frischen Läufe gingen bis 5,2 m/s, wo die Hüfte
  schon am stehenden Fuß über ihre Grenze geht. Z4 verfehlt, 42 statt höchstens 19 Läufe und 6,0 statt 5 Grad. Vor dem
  Festschreiben die schnellsten und langsamsten frischen Läufe gegen die Entwicklung halten und entweder dort entwickeln
  oder das Ziel auf den Bereich begrenzen.
- **Einen Eingriff am Bein einzeln messen, bevor er mit anderen läuft, und stetig bauen.** Runde 237: Drei Eingriffe auf
  einmal ließen ein Schienbein über alle bekannten Läufe 52 statt 30 mm rucken, 32 Tests fielen. Einzeln zeigte sich,
  dass Arm, Vorlage und Abstand nichts kosten und jeder der drei am Bein beim Abheben und Aufsetzen schlagartig griff.
  Was am Boden nicht gilt, muss beim Abheben von dem ausgehen, was das Bein gerade hat (`hipHeld`), und vor dem Landen
  dorthin zurück, wo der Schwung es hat.
- **Eine Bedingung der Geometrie an Beispielen von beiden Seiten prüfen.** Runde 237: „Der Knöchel liegt höchstens ein
  Schienbein vom Knie an der Grenze“ sollte heißen, die Hüfte ist im Bereich. Das stimmt nur, wenn der Knöchel weiter
  hinten liegt als die Grenze; ein gestrecktes Bein 10 Grad hinter der Hüfte verletzt die Bedingung und ist im Bereich.
  Zwei Fassungen lösten darum beim Gehen falsch aus, 47 bis 76 statt 15 mm.
- **Die Befehle zählen, sobald der Prototyp steht, nicht erst vor der Regel.** Runde 237: Der Raum jedes Gelenks, in
  jedem Update gerechnet, kostete 3,2 %. Eine Vorprüfung, die ohne Wurzel sagt, dass sicher Raum ist, brachte es auf 0,6
  %, bei denselben Tabellen; danach `cost_functions.py` lesen, die Kosten stehen dort Funktion für Funktion.
- **Liefert der Nutzer mitten in einer Runde Material, es kopieren, kurz messen und sagen, was es ist.** Runde 237: drei
  Aufnahmen in einer Stunde. Jede in ein eigenes neues Verzeichnis, mit `footwork235.py` Tempo und Schritt, zwei Sätze
  an den Nutzer, und die laufende Runde zu Ende bringen; das Einbauen ist die nächste Runde.
- **Vor einer Runde „nur eine Grenze anheben“ messen, was hinter der Grenze liegt.** Runde 236: „Im Stand bleiben bis
  Kampftempo“ sah nach einer Konstante aus. Dahinter lagen drei Bremsen (quer 0,6 m/s, 50 Grad Mitdrehen, rückwärts 0,3
  m/s), ein Gang, der bei dem Tempo nie lief, und das Verlassen, das auf das Mitdrehen gebaut war. Dem Nutzer die Größe
  nennen, bevor er wählt, nicht „kleinste Runde“.
- **Eine Aufnahme und die Figur mit demselben Werkzeug messen.** Runde 236: `FOOTDUMP` und `footwork235.py` geben für
  beide dieselben Größen; so zeigte sich in einer Messung, dass der Nachstellschritt bei 1,1 m/s dem Kämpfer schon
  gleicht, sobald die Bremsen weg sind, und was noch fehlt (Standzeit 0,3 statt 0,75 des Zyklus).
- **Das Prüfskript nicht bearbeiten, während ein Lauf es benutzt.** Runde 236: Die Shell liest ein Skript beim Ausführen
  weiter; neue Gruppen in `check202.sh` mitten im Gesamtlauf gaben einen Syntaxfehler in einer Gruppe.
- **Ändert der Nutzer die Richtung, die laufende Runde parken, nicht fertig erzwingen.** Runde 236: Messung, Rezept des
  Versuchs als Patch mit den Schaltern, Zahlen und offene Stellen in Roadmap und Optimierungen, die neue Richtung in
  `CLAUDE.md`, dann die nächste Runde nach der neuen Richtung.
- **Zeigt die Kostenzählung des Prototyps mehr als die Grenze, vor der Regel sparsamer bauen und neu messen.** Runde
  235: Die erste Fassung der Kniedrehung kostete 0,28, 0,77 und 0,65 % mehr Befehle. Dieselbe Idee mit sparsamerer
  Rechnung wurde eine neue Variante mit neuem Namen, über alle bekannten Gruppen neu gemessen, und erst sie der Prototyp
  der Regel. Den Rest nach Funktionen teilen: 0,21 bis 0,26 % war die Rechnung, der Rest Bodensuche und Beinstellung für
  die andere Haltung, und so steht es in der Regel.
- **Weicht die Objektdatei des sauberen Baus von der des Prototyps ab, die Tabellen Datei für Datei vergleichen.** Runde
  235: Eine Hilfsfunktion statt des eingebetteten Blocks gab ein anderes, kleineres `figure.o`. Dieselbe Rechnung in
  derselben Reihenfolge schreibt dieselben Tabellen, aber das zeigt erst `cmp` über alle 242 Dateien. Sind die
  Objektdateien gleich, genügt deren Vergleich.
- **Fragt der Nutzer nach echten Grenzen, nachschlagen und mit dem Skelett vergleichen, mit Quellen.** Runde 235: Die
  Grenzen von `nbMakeHumanoidBones` sind die Normalwerte der Neutral-Null-Methode und stimmen mit CDC und AAOS auf
  wenige Grad. Der Vergleich fand, was fehlt: Das gebeugte Knie eines Menschen dreht 30 bis 40 Grad nach außen, das der
  Figur ist ein Scharnier. Das erklärte, warum Messstände mit weit ausgedrehtem Fuß schon im Stehen neben ihren Grenzen
  liegen.
- **Eine Aufnahme zuerst messen, dann mit dem vergleichen, was die Figur tut.** Runde 235: 15 Sekunden eines Kämpfers,
  eigenes Material des Projekts, zeigten in Zahlen den größeren Fehler hinter „unrealistisch“: Er bleibt bis 1,4 m/s in
  seinem Stand und dreht nichts in Laufrichtung, die Figur verlässt den Stand bei 0,55 m/s und dreht Becken und Beine 70
  Grad. Rohdaten kommen nicht ins öffentliche Repository, solange der Nutzer das nicht freigibt.
- **Eine Zahl in der Regel gegen die Daten prüfen, bevor sie festgeschrieben ist.** Runde 235: „Stände bis 60 Grad
  stehen in ihren Grenzen“ war vereinfacht, einer mit 55 Grad liegt 3,5 Grad daneben, und neun mit 61 bis 68 Grad stehen
  darin. Die Regel bleibt, wie sie ist; die Berichtigung steht in der Roadmap.
- **Wird ein Lauf schlechter, steht das im Bericht, auch wenn die Regel es zulässt.** Runde 235: 18 von 10 866 bekannten
  Läufen der Figur im Stand haben ein Gelenk mehr als ein Grad weiter neben seiner Grenze als vorher, bis 11,8 Grad, 10
  298 weniger weit. Die Regel ließ 1 von 100 zu und sagte das vorher; `CLAUDE.md` nannte bis dahin „kein Lauf“.
- **Stille Wartezeit ist für den Nutzer nicht von einem Hänger zu unterscheiden.** Runde 235: Während der Messungen alle
  paar Minuten ein Satz mit „Kurz:“, was läuft und was als Nächstes kommt; Fragen des Nutzers zuerst und direkt
  beantworten, dann weiterarbeiten.
- **Die Frage des Nutzers auf der Ebene beantworten, auf der er sie stellt.** Runde 234: „Was fehlt dann noch, das vor
  dem Feintuning stehen sollte?“ meinte Systeme, Muskeln zum Beispiel. Die Antwort war eine Messung der Haltungen,
  richtig und nützlich, aber nicht die Frage; der Nutzer musste nachfragen. Erst die Frage in einem Satz wiedergeben,
  dann antworten, und was darüber hinaus gemessen ist, als Zusatz kennzeichnen.
- **Eine Funktion mehr in `figure.c` kostet Befehle im Gang.** Runde 234: `nbFigure_CheckPose` dort, ohne eine geänderte
  Zeile im Update, und der Compiler bettete anderswo anders ein, 0,009 bis 0,025 % mehr Befehle. Neues, das der Gang
  nicht braucht, kommt in eine eigene Datei; danach die Objektdateien mit denen der Runde davor vergleichen (`cmp
  out/vb/<alt>/*.o`): Sind sie gleich, sind Kosten und Tabellen bewiesen gleich.
- **Nach einer Änderung nur an Kommentar und Umbruch die Objektdateien vergleichen statt neu messen.** Runde 234:
  Variante neu gebaut unter neuem Namen, alle `.o` Byte für Byte gleich, die Tabellen der Variante davor gelten.
- **Kosinus, Sinus und Arkustangens von Box3D sind Näherungen.** Runde 234: `b3MakeQuatFromAxisAngle` für 20 Grad dreht
  20,2, `b3Atan2` liegt bis 0,04 Grad daneben, und Box3D hält die Grenze von 40 Grad eines Kegels bei 40,4. Ein Test,
  der einen Winkel erwartet, baut seine Drehung mit `sinf` und `cosf` und lässt ein halbes Grad zu.
- **Ein Build-Log ohne Warnungen kann ein Log ohne Bau sein.** Runde 234: Das Log von Runde 232 hatte keine Zeile
  „Building C object“, es war ein Lauf, in dem nichts mehr zu bauen war. Frisch gebaut zeigt gcc 13 in Box3D 14
  Warnungen (`-Wmaybe-uninitialized` in `dynamic_tree.c`), in der Bibliothek keine. Warnungen in einem frischen
  Verzeichnis zählen und nach Verzeichnis trennen.
- **Winkel messen, nicht nur Wege.** Runde 234: Über 30 Runden haben alle Werkzeuge die Rucke von Knie, Knöchel und
  Becken in Millimetern gemessen, keines die Winkel der Gelenke. So blieb ungesehen, dass das Knie immer in
  Blickrichtung beugt, während Becken und Füße 70 bis 90 Grad in Laufrichtung zeigen: die Hüfte bis 60 und das Fußgelenk
  bis 78 Grad über ihren Grenzen in fast jedem Lauf mit festem Blick, die Oberschenkel bis 140 mm ineinander. `HUMAN=1
  check202.sh` und `human234.py` messen jede Haltung gegen die Grenzen des Skeletts, `clips234.c` die Clips. Jede Runde
  fährt das über ihre Gruppen, vor der ersten Variante und auf dem Prototyp: Eine Haltung, die kein Mensch einnimmt, ist
  ein Fehler, auch wenn nichts ruckt.
- **Fragt der Nutzer nach dem Grundsätzlichen, zählen statt aufzählen.** Runde 234: Auf „was fehlt dann noch?“ gab eine
  Liste aus dem Kopf nichts her; eine Prüfung über alle bekannten Läufe gab in einer Stunde eine Rangfolge mit Zahlen
  und die Ursache der größten Zeile.
- **Ein Hebel, der eine Grenze des Körpers nachgeben lässt, ist kein Gewinn.** Runde 233 hielt frisch jede Zeile ihrer
  Regel, harte Läufe rückwärts 13 statt 28, und wurde nicht gebaut: Der Hebel ließ die Grenze des Fußgelenks am Boden
  nachgeben, und der Nutzer hat festgelegt, dass jede Bewegung menschenmöglich sein muss (`CLAUDE.md`). An der
  verfolgten Stelle zuerst fragen, ob die Haltung möglich ist. Ist sie es nicht, 37 bis 55 Grad im Fußgelenk, ein Bein
  auf 99,98 % gestreckt, dann ist das die Ursache, und der Gang muss eine mögliche Haltung wählen; den Sprung daneben zu
  glätten behandelt die Folge.
- **Die harten Läufe auch nach der Richtung zählen, nicht nur nach dem, was das Bein tut.** Runde 233: Vier Klassen
  sahen ähnlich groß aus, spät im Schwung, Abheben, stehend, Landen. Nach dem Weg im Stand gezählt (`leave233.py`)
  verließen 145 von 173 harten Läufen den Stand rückwärts. Vor der ersten Variante jede Achse der Gruppen einmal
  auszählen.
- **Legt der Nutzer „weiter suchen“ fest, die verbliebenen Läufe der besten Variante verfolgen.** Runde 233: Zwei
  Prototypen mit Preis lagen vor. In den härtesten Läufen der besseren stand in jeder Zeile dieselbe Größe, der
  angehobene Knöchel; der dritte Hebel kam aus dieser Liste, nicht aus einer neuen Idee.
- **Eine Bedingung für „nach dem Verlassen“ am ersten Schritt aus dem Stehen prüfen.** Runde 233: `stanceWalks == false`
  gilt auch im ersten Update des Gangs im Stand; eine Kappe griff dort und ein Schienbein ruckte 63 statt 14 mm, in den
  Wegen ohne Wechsel des Tempos, die die Gruppen des Verlassens nicht zeigen. Jede Variante läuft vor dem Vergleich über
  alle bekannten Gruppen, nicht nur über die des Themas.
- **Bleiben stetige Wege nicht Bit für Bit, bekommt der Schutz Grenzen statt Gleichheit.** Runde 233: Ein Eingriff, der
  jedem Schwung einer Figur mit eigenem Stand gilt, ändert diese Wege. S2 der Regel misst dann, dass kein Weg mehr als
  2,0 mm am Schienbein, 1,0 mm am Becken oder 1,0 mm an der Sohle verliert.

## Arbeiten in der Cloud

- Lange Läufe als Hintergrundaufgabe, nicht mit `sleep` darauf warten. Während Zeiten gemessen werden, nichts Schweres
  daneben.
- Einen Hintergrundjob, der auf einen anderen wartet, über seine Prozessnummer beenden und nachsehen, dass er weg ist:
  Ein nur halb beendeter Job hat in Runde 123 später Ergebnisse überschrieben.
- Die Maschine kann neu starten: vor langen Messungen `git diff` als Patch sichern, unterbrochene Messungen ganz neu.
- Ausgaben kurz halten (`cut`, `grep`, `tail`), der Nutzer zahlt die Token. Zwischenstände mit „Kurz:“.
- Commits: `user.name=Claude`, Trailer `Co-Authored-By: Claude <noreply@anthropic.com>` und `Claude-Session`, kein
  Modellname, nie Geschichte umschreiben. Kommentare englisch und auf 120 umbrochen, `(b3Vec3){` bleibt eng.
- `clang-format` läuft dort nicht, Version 18 kennt einen Schlüssel der `.clang-format` nicht und meldet dann auch
  keine Warnung: Längen neuer Zeilen mit Python prüfen, Kommentare 120 mit Tab als 1, Code 130 mit Tab als 4. Nie
  ganze Dateien neu umbrechen, nur die eigenen Blöcke: Bestehende Zeilen sind zum Teil länger (Runde 127).
- Was nur im Arbeitsordner der Sitzung liegt, ist nach ihr weg, und was nur im Kontext stand, nach der nächsten
  Zusammenfassung. Vor dem Ende einer Runde kommen ins Repository: die Werkzeuge, die eine Entscheidung getragen haben,
  das Rezept jedes gemessenen, nicht gebauten Prototyps (Funktion, Größe, Zahl) in Roadmap und Optimierungen, und jede
  Berichtigung einer schon gemeldeten Zahl.
- Auf die CI mit einer geplanten Erinnerung warten, nicht mit einer Warteschleife. Nach grüner CI das Zip laden, seine
  Prüfsumme mit der von GitHub vergleichen und es dem Nutzer geben.
- Das Repository ist öffentlich: keine Namen von Nutzerkonten aus Pfaden übernehmen, `<Nutzer>` schreiben, keine
  E-Mail-Adressen.

## Quellen

Aus anderen Projekten nur Ideen, nie Zahlen. Ziele aus der Literatur (Maße des Menschen, Gangdaten) mit Quelle. Nie
benutzen: den GTA-Gist mit durchgesickertem Code, die Repositories von NaturalMotion. DMS/Delirium ist GPL-3 und
`AshimPoudel7/ProceduralLocomotion` hat keine Lizenz: nur Ideen.
