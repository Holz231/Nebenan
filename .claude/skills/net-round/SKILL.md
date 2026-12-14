---
name: net-round
description: How a round of work on the figure driven by the motion bank and the network is done in Nebenan (F101 R1 to R8, F103, F102, the trainings with ProtoMotions), and how the work of other sessions is taken in. Use it whenever a round on src/figure_match.c, src/figure_track.c, the IK behind the network, the bank steering or a training starts or continues; whenever something is measured with nebenan_match_check, pick_checkpoint.py or tools/measure; whenever the user asks what is new, whether something was pushed, or to test or assess a branch of another session (the PC, Claude, ChatGPT or Astra); before writing a rule in docs/Regeln; and right after a context reset in the middle of such a round. For rounds on the computed gait before the bank, see figure-round.
---

# Eine Runde mit Bank und Netz

Seit Dezember 2026 geht eine gesteuerte Figur nach einer Bank aus Aufnahmen (`nbFigure_SetMotionBank`), und ein Netz
aus ProtoMotions führt ihre Knochen (`nbFigure_TrackAnimation`). Mehrere Sitzungen arbeiten zugleich daran: in der
Cloud, auf dem PC des Nutzers (dort laufen die Trainings), und Arbeit aus Sitzungen mit anderen Modellen (Astra,
ChatGPT). Dieser Skill sagt, wie eine Runde dort abläuft, wie gemessen wird und wie fremde Arbeit geprüft wird. Die
Regeln aus `CLAUDE.md` und der Skill `library-first` gelten daneben.

## 0. Erst den Stand holen

Bevor etwas gebaut oder gemeldet wird: `git fetch origin --prune` und die Zweige nach Datum
(`git for-each-ref --sort=-committerdate refs/remotes/origin`). Die Hauptlinie steht in der Roadmap unter dem jüngsten
Abschnitt „Stand der Zweige am …“ (am 13. Dezember 2026: `zusammen-2026-12-13`); neue Arbeit setzt auf ihr auf. Danach
die offenen Punkte in der Roadmap („Offen außer dem Training“) und im README von `tools/protomotions` („Offen“).

Warum: Am 12. Dezember baute eine Sitzung einen Tag lang Training 6 nach, das die Sitzung auf dem PC schon trainiert
hatte. Ein Blick auf die Zweige hätte es gezeigt.

Fremde Zweige (PC, Claude, ChatGPT, Astra) vor dem Übernehmen prüfen und das Ergebnis in die Roadmap schreiben:
- Worauf setzt der Zweig auf (`git merge-base`)? Ein alter Stand heißt Konflikte in `figure_track.c` und Co.
- Baut er etwas doppelt, das es schon gibt?
- Stößt ein Dateiformat oder eine Version zusammen? (Astras Version 2 von `NBTRACK1` ist eine andere als die der
  Hauptlinie.)
- Liegen Binärdateien darin? (Astras `tracking-v4-astra` trägt rund 300 MB; einmal zusammengeführt bleiben sie für immer
  in der Geschichte.)
- Sind die Zahlen auf frischen Sätzen gemessen, mit derselben Regel für einen Sturz wie die Runden?
- Nichts ungefragt zusammenführen; auf die Hauptlinie und fremde Zweige nur mit dem Wort des Nutzers schreiben.

## 1. Die Schritte einer Runde

1. **Nachzeichnen.** Erst messen, wo und warum es schiefgeht, mit dem richtigen Maß (Abschnitt 3). Oft ist das Maß das
   Problem: Das Rutschen „eines stehenden Fußes“ las lange, wo die Animation den Fuß unten hat, nicht wo der Körper
   ihn aufdrückt.
2. **Varianten** in einem Versuchsbau, nicht im Repository: ein eigener Arbeitsbaum (`git worktree`) oder eine Kopie im
   Arbeitsordner. Schalter über eine Umgebungsvariable sind dort erlaubt, aber nie im Repository.
3. **Prototyp** über alle bekannten Sätze, mit dem Vergleich ohne die Änderung auf denselben Saaten (gepaart).
4. **Die Regel** in `docs/Regeln/RULE<Runde>.txt` schreiben und committen, **bevor** ein frischer Lauf startet: jede
   Zeile mit Maß, Grenze und Richtung, die frischen Stile und Saaten mit Namen, wer misst (Cloud oder PC) und mit
   welchem Netz und Checkpoint. Danach ändert sich an der Regel nichts mehr.
5. **Frische Läufe** auf Stilen und Saaten, die keine Runde benutzt hat.
6. **Bauen**, nur wenn jede Zeile hält: Tests, Prüfsummen auf Linux, Windows und macOS, Sanitizer, Doku. Verfehlt eine
   Zeile, nichts bauen: melden und den Nutzer entscheiden lassen. „Erst verbessern“ heißt eine neue Runde mit neuen
   frischen Sätzen; die alten sind danach verbraucht.

Frische Saaten: vorher in `docs/Regeln`, `docs/Roadmap.md` und `tools/protomotions/README.md` nach „Saat“ suchen und
nur nehmen, was nirgends steht. Benutzt sind unter anderem 1 bis 13, 27, 31, 41, 51 bis 97, 101 bis 139, 149 bis 181,
191 bis 230, 301 bis 330 (darunter 307 und 311 für `pick_checkpoint.py`), 401 und 409. Die zwölf Bänke von R4 und die
der Runden 259 bis 261 sind Entwicklungssätze. Bänke mit dem `make_clip.py` des Stands schreiben, der gemessen wird.

## 2. Wer misst was

- **Cloud:** Zeilen ohne Netz, Unit-Tests, Sanitizer, Werkzeuge, Doku. Ein trainiertes Netz gibt es hier nur aus
  `tracking-v4-astra` (`Tracking-Demo/Zombie/tracker.bin`, Training 6, Epoche 6000, in Astras Version 4): die ersten
  24 407 084 Bytes mit Version 1 im Kopf sind das reine Netz der Version 1.
- **PC des Nutzers:** Zeilen mit dem Netz des laufenden Trainings, das Training selbst. Die Befehle stehen im README von
  `tools/protomotions` unter einem eigenen Abschnitt je Runde; gebraucht werden die Ausgabe und welcher Checkpoint.
  Mitten in einem Training ändert sich an Experiment und Simulator nichts.
- Die Bibliothek, die ein laufendes Training geladen hat, nie überschreiben: eigener Bauordner (`build-sim`) und für den
  Export eine Kopie der Simulator-Bibliothek.

## 3. Messen

`nebenan_match_check` (`tools/protomotions/sim/match_check.c`) mit `--track NETZ --bank BANK` und `program`,
`random ANZAHL SEKUNDEN SAAT` oder `pad …` (wie mit einem Gamepad); dazu `--push ACROSS UP SPIN [SOONEST LATEST]`
(Stöße wie im Training), `--toggle AN AUS` (Wechsel zwischen Animation und Netz), `cost` (Zeit je Schritt). Es läuft
jede Form dreimal, die dritte mit vier Threads; „the same“ in der letzten Zeile ist Pflicht. Die Zeile `all` trägt
Stürze, Abstand und Auffangen; die Zeilen darunter das Rutschen.

Fallen, die schon einmal gestochen haben:
- **Rutschen:** Wo die Animation einen Fuß unten hat, ist der Körper oft nicht unten. Das Maß ist das Gleiten an den
  Punkten, mit denen der Fuß in Box3D auf den Boden drückt (`totalNormalImpulse > 0`), ohne die Bahn eines Fußes, der
  über die Zehen abrollt. Getrennt zählen: in den 0,25 s nach einem Wechsel der Bank und sonst.
- **Zeit:** `nbFigure_GetFeetDown` und `matchTime` sind die Zeit der Bank, das Netz folgt der ältesten gespeicherten
  Pose (`NB_TRACK_LEAD` Entscheidungen zurück). Kontakte und Ziele aus derselben Zeit nehmen (Hinweis von Astra).
- **Stürze** sind nur mit derselben Regel vergleichbar (`NB_TRACK_LOST`, `NB_TRACK_HOLD`, `NB_TRACK_FAR`); seit
  7528970 läuft der Geist weiter voraus, Zahlen davor und danach nicht mischen.
- Ein Messwerkzeug darf das Ergebnis nicht ändern: Prüfsumme mit und ohne Messung vergleichen.
- Zufallszahlen in C je Anweisung ziehen, nie mehrere in einer Initialisierung oder einem Ausdruck: Die Reihenfolge ist
  offen, und ein anderer Compiler würfelt anders.

Checkpoints eines Trainings misst `tools/protomotions/pick_checkpoint.py` in der Bibliothek, auf Saaten, die keine
Runde benutzt; eine Wahl dort ist danach keine frische Messung mehr.

## 4. Was nicht geht

- **Keine Kräfte von außen**, die die Figur tragen oder führen: Die Figur trägt ihr ganzes Gewicht selbst und bewegt
  sich aus eigener Kraft (F94, jede Bewegung menschenmöglich). `balance-astra` trug sie im Mittel mit 63 bis 73 % ihres
  Gewichts und ist darum nicht übernommen, ebenso die Hilfskraft am Becken und Astras `new_motion`. Wer eine solche
  Hilfe prüft, zählt die Kraft mit (Kraft von außen über Gewicht) und meldet sie.
- Eine Korrektur hinter dem Netz (IK, `nbTrackReachTarget`, `nbTrackFollowTurn`) prüfen, ob sie gegen eine andere
  arbeitet, bevor eine neue dazukommt; eine IK gibt es einmal (`nbReachAnkle`), keine zweite daneben.
- ProtoMotions so nehmen, wie es ist: Änderungen nur in unseren Experimentdateien, dem Simulator `nebenan` und den
  Werkzeugen.
- Aus anderen Projekten nur Ideen, keine Zahlen und kein Code; Daten nur nach geprüfter Lizenz, nie in das öffentliche
  Repository, was nicht dorthin darf.
- `main` nie ändern. Größere Umbauten auf einem neuen Zweig (`active-ragdoll-<Runde>`). Keine Modellnamen in Commits
  oder Code.

## 5. Melden

Auf Deutsch, das Ergebnis zuerst, dann wie gemessen wurde, eine Tabelle mit und ohne, was hält und was nicht, und die
Einschränkungen (welches Netz, welcher Stand der Bibliothek). Eine offene Entscheidung des Nutzers als Frage am Ende,
allein in ihrem Absatz. Was gemessen und nicht gebaut wurde, kommt mit seinen Zahlen in Roadmap, README und
`docs/Optimierungen.md` (dort wird nichts gelöscht, Verworfenes bleibt mit Grund stehen); was nur im Arbeitsordner
liegt, ist nach der Sitzung weg.
