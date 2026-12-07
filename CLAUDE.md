# Regeln für die Arbeit an Nebenan

Nebenan ist eine Bibliothek: `include/nebenan`, `src` und das ergänzte Box3D in `extern/box3d`. Demo, Benchmark und
Tests sind Programme, die sie benutzen. Ein Spiel bekommt nur die Bibliothek.

## Zuerst die Bibliothek

Jede Optimierung und jedes Verhalten, das ein Programm mit Nebenan brauchen würde, gehört in die Bibliothek. Demo,
Benchmark und Tests rufen es nur auf. In `physik-16` lief die Physik parallel zum Zeichnen nur in der Demo, und ein
Spiel hätte sie nachbauen müssen. Das darf nicht wieder passieren.

- Vor jeder Zeile in `demo/` oder `benchmark/` fragen: Bräuchte ein Spiel mit eigener Engine das auch? Wenn ja, gehört
  es in die Bibliothek, und die Demo ruft es auf.
- In die Demo gehört nur, was ein Spiel selbst macht und eine Physik-Bibliothek nicht kann: Fenster, Zeichnen,
  Kamera, Eingabe, Menü, die Szenen und die Messwerkzeuge.
- Zeichnen heißt Fenster, Shader und Grafikkarte. Was gezeichnet wird und wo, etwa das Mesh einer Figur und die Lagen
  seiner Haut, braucht ein Spiel auch: Es gehört in die Bibliothek. In `active-ragdoll-125` stand die Haut der
  Gliederpuppe nur in der Demo.
- Steht dieselbe Logik in Demo und Benchmark, gehört sie in die Bibliothek.
- Verdächtig ist alles in der Demo, das Threads startet, Zeit misst, um die Welt zu sparen, oder entscheidet, wann die
  Welt etwas tut. Das prüfen, bevor es gebaut wird.
- Wer etwas misst, misst es in der Demo, baut es aber in der Bibliothek.

## Feste Regeln

- Kein Trümmerteil wird gelöscht, keine Kollision wird abgeschaltet, nichts bleibt in der Luft hängen.
- Ergebnisse bleiben deterministisch und bitgleich, mit jeder Zahl von Threads und auf jeder Plattform.
- `main` wird nie geändert. Jede Runde bekommt eine eigene Branch `physik-N`, gepusht mit grüner CI.
- Größere Umbauten nur auf einer neuen Branch. Nichts auf Krampf, es muss Sinn machen.
- In `docs/Optimierungen.md` wird nichts gelöscht. Verworfenes bleibt mit Grund stehen.
- Pull Requests nur auf Auftrag. Keine Modellnamen in Commits oder Code.
- Jede Bewegung einer Figur muss menschenmöglich sein. Kein Gelenk verlässt den Bereich, den ein Mensch erreicht,
  auch nicht für einen ruhigeren Lauf: Wo der Gang oder ein Griff eine unmögliche Haltung verlangt, wählt er eine
  mögliche, und eine Grenze des Körpers gibt nicht nach. Vom Nutzer am 5. Dezember 2026 festgelegt; Runde 233 hielt
  ihre Regel und wurde darum nicht gebaut, weil ihr Hebel die Grenze des Fußgelenks am Boden nachgeben ließ.
- Die Richtung des Spiels, vom Nutzer am 5. Dezember 2026: Elementarkräfte statt Faust- und Waffenkampf, mit der vollen
  Bewegung: Stehen, Gehen und Rennen, danach Springen, Klettern und was sonst an Bewegung dazugehört. Die Spielfigur
  dazu hat er am 6. Dezember 2026 festgelegt: Der Kampfstand ist ihre Idle-Animation, Gehen und Rennen kommen aus den
  Aufnahmen des Projekts (`demo/recorded_walk.h`, `demo/recorded_run.h`). Das ersetzt „Standard ist die normale Figur“
  vom 5. Dezember. Die Figur geht nie im Stand selbst (`stanceWalkSpeed` 0), gebaut mit den Runden 240 und 241. Gehen im
  Stand, Aggro-Stand und Tritt bleiben in der Demo wählbar und werden nicht weiterentwickelt; Runde 236 dazu ist
  gemessen und geparkt.
- Animationen aus Paketen, deren Lizenz das Verwenden im eigenen Programm erlaubt, das Weitergeben aber nur im fertigen
  Programm oder in einem privaten Repository (etwa die Fab Standard License): Weder die Dateien noch Clips daraus kommen
  in dieses öffentliche Repo. Sie liegen in `demo/private/`, das `.gitignore` draußen hält, und die Demo nimmt sie von
  dort, siehe `tools/mannequin/README.md`. Ist ein Paket als „keine Nutzung mit KI“ markiert, wandelt der Nutzer es
  selbst auf seinem Rechner um; die Dateien gehen nicht durch eine Sitzung des Assistenten. Vor dem Verwenden prüft der
  Nutzer, unter welcher Lizenz er das Paket hat. Besprochen am 6. Dezember 2026.
- Die Clips des Projekts (`demo/recorded_walk.h`, `demo/recorded_run.h`, `demo/normal_walk.h`, `demo/aggro_idle.h`)
  werden nicht mehr zum Entwickeln und Messen verwendet und sind nicht mehr der Anfang der Demo. Der Nutzer am 6.
  Dezember 2026: nicht mehr seine Clips verwenden. Entwickelt und gemessen wird mit Clips, die die Bibliothek selbst
  erzeugt, auch künstlich verändert (`tools/measure/style245.h`), und, auf Entscheidung des Nutzers vom 7. Dezember
  2026, mit dem Datensatz 100STYLE (CC BY 4.0), der mit der Namensnennung „The 100STYLE Dataset - Ian Mason“ ins Repo
  darf. Jeder andere Datensatz erst, wenn seine Lizenz an der Quelle geprüft ist. Seit Runde 246 liegen daraus
  `demo/style_walk.h` und `demo/style_run.h` im Repo; die Namensnennung nennt alle drei Urheber, wie die Quelle sie
  führt (Ian Mason, Sebastian Starke, Taku Komura), und steht im Kopf jeder Datei, in `tools/mannequin/LICENSE.txt`
  und im README unter „Lizenzen“.
- Die Grenzen der Figur sind gemessene Werte des Menschen, mit Quelle, nicht Schätzung. Der Nutzer am 5. Dezember 2026:
  nach echten Grenzen des Menschen suchen. So gelesen: Wo eine Grenze fehlt oder abweicht, wird sie nachgeschlagen
  (Neutral-Null-Methode, CDC, AAOS), bevor ein Hebel einen eigenen Wert setzt; der Vergleich steht in der Roadmap, Runde
  235. Der berechnete Gang und Aufnahmen werden an diesen Grenzen gemessen.

## Messen

- Die Bibliothek misst der Benchmark, gepaart gegen die Runde davor, mehrere Runden im Wechsel.
- Die Demo misst der Nutzer auf seinem PC (Ryzen 7 7800X3D) mit dem Knopf „Parallel gegen nacheinander messen“. Auf der
  Cloud-VM zeichnet llvmpipe ohne Grafikkarte, dort sagen Bildzeiten der Demo nichts.
- Ob eine Haltung menschenmöglich ist, misst die Bibliothek selbst: `nbCheckPose`, `nbCheckClip` und
  `nbFigure_CheckPose` geben das Gelenk, das am weitesten über seiner Grenze liegt, und die Körperteile, die am tiefsten
  ineinander liegen. Über alle bekannten Läufe zählt das `HUMAN=1 check202.sh` mit `tools/measure/human234.py`, und
  `humancmp234.py` vergleicht zwei Stände Lauf für Lauf: Eine Runde, die Haltungen ändert, nennt jeden Lauf, der
  schlechter wird, und ihre Regel legt vorher fest, wie viele das sein dürfen (Runde 235: höchstens 1 von 100; es waren
  18 von 10 866 bekannten und 1 von 770 frischen).

## Roadmap

Die nächsten möglichen Schritte stehen mit Gewinn, Voraussetzung und Stand in `docs/Roadmap.md`. Vor jeder neuen Runde
dort nachsehen, nach jeder Runde den Stand nachtragen.

Die Roadmap des Spiels liegt als Referenz in `docs/Referenz/`, als PDF und als Text. Wie Häuser einstürzen sollen, steht
dort in Kapitel 17. Dort liegen auch die Analysen des Nutzers von endorphin, von Delirium Physics und von MuJoCo, je mit
einer Zusammenfassung der Ideen: Für Nebenan gelten daraus nur Ideen, kein Code, keine Zahlen, Formeln oder Formate.

Eine Ausnahme, auf Entscheidung des Nutzers vom 7. Dezember 2026: ProtoMotions von NVIDIA (Code unter Apache-2.0) wird
für einen gelernten Regler genommen, wie es ist, und nicht nachgebaut. Was dafür aus ProtoMotions stammt oder ihm
folgt, seine Konfiguration für unsere Figur mit seinen Werten für Steifigkeit und Dämpfung, liegt in
`tools/protomotions/`, mit Herkunft und Lizenz im Kopf der Datei. In die Bibliothek kommt daraus nichts: Dort gilt
weiter, nur Ideen. Siehe `tools/protomotions/README.md` und F95 in `docs/Roadmap.md`.

## Runden an der Figur

Wie eine Runde an der gesteuerten Figur abläuft, von der Ursache über die festgeschriebene Regel bis zum Bericht, steht
im Skill `figure-round` in `.claude/skills/figure-round/`, mit einer Karte des Codes der Figur und den Fehlern, die schon
einmal gemacht wurden. Vor jeder Runde `active-ragdoll-N` und nach jedem Neustart des Kontexts dort nachsehen.

Vier Fragen daraus gelten bei jeder Runde, seit der Durchsicht von Runde 150, und jede bekommt im Bericht eine Antwort
mit Zahl: vor jedem Vorschlag, wie groß das Thema neben den anderen ist; vor dem Verwerfen einer Variante, ob sie das
Ziel der Runde nimmt und ob sie überhaupt greift; vor dem Festschreiben der Regel, ob der Prototyp das Ziel der Runde
nimmt; nach der Prüfung, ob die Szene der Runde besser wurde. Starts aus dem Stand zählen in Summen einmal je Satz. Was
eine Entscheidung getragen hat und nur im Arbeitsordner oder im Kontext liegt, kommt vor dem Ende der Runde ins
Repository.

## Sprache

Mit dem Nutzer Deutsch, per du. Code und Kommentare auf Englisch, README und `docs/` auf Deutsch.
