# Die Figur für ProtoMotions

Der Nutzer hat am 7. Dezember 2026 entschieden, für einen gelernten Regler
[ProtoMotions](https://github.com/NVlabs/ProtoMotions) von NVIDIA zu nehmen, wie es ist (Code unter Apache-2.0), und es
nicht nachzubauen. ProtoMotions trainiert auf einer NVIDIA-Grafikkarte ein Netz, das einen Körper einer vorgegebenen
Bewegung nachführt. Von uns braucht es drei Dinge: den Körper, eine Konfiguration dazu und die Bewegungen. Dieser Ordner
liefert alle drei. Nichts aus ProtoMotions kommt in die Bibliothek.

Geprüft ist alles hier gegen ProtoMotions 3.1.0 (Commit `ad3be4d`), auf der CPU mit MuJoCo: ProtoMotions lädt den
Körper, packt die Bewegungen und baut seine Trainingsumgebung damit. Das Training selbst läuft nur mit Grafikkarte und
ist hier nicht gelaufen.

## Was hier liegt

| Datei | |
|---|---|
| `export_mjcf.c` | schreibt die Figur von `nbMakeHumanoidBones` als MuJoCo-Modell (MJCF), das Format, aus dem ProtoMotions seine Körper liest |
| `nebenan_humanoid.xml` | was das Werkzeug für 1,8 m und 74 kg schreibt, zum direkten Verwenden |
| `nebenan.py` | die Konfiguration für ProtoMotions, nach dessen eigener für den SMPL-Körper; der Dateiname ist der Name des Körpers, `--robot-name nebenan` |
| `check_mjcf.py` | lädt das Modell mit MuJoCo und stellt es neben die Knochen der Bibliothek (`tools/mannequin/bones.json`) |
| `export_motion.py` | schreibt eine Bewegung aus einer BVH-Datei, wie `tools/mannequin/make_clip.py` sie liest, oder aus einer C3D-Datei von CrowdDNA auf das Modell, 30 Bilder je Sekunde |
| `export_cmu.py` | rechnet die Aufnahmen von CMU mit Stolpern, Ausrutschen, Stürzen und Aufstehen auf das Modell um, mit dem ganzen Körper auf dem Boden und ohne die Stellen, an denen die Aufnahme ein Gelenk verlor (E16) |
| `export_crowddna.py` | dasselbe für alle Versuche von CrowdDNA, mit `--jobs` auf mehreren Kernen, und je Versuch der Stoß der Stange (`NAME.push.json`, `pushes.csv`): Zeit, Impuls, Richtung, getroffener Knochen, Höhe (E16) |
| `export_100style.py` | dasselbe für den ganzen Datensatz 100STYLE, jede Bewegung von ihrem ersten guten Bild bis zum letzten (`Frame_Cuts.csv`) |
| `to_proto.py` | macht aus diesen Dateien die Bewegungsdateien von ProtoMotions, mit dessen eigenen Funktionen; läuft in dessen Umgebung |
| `smoke_env.py` | baut die Trainingsumgebung von ProtoMotions für die Figur auf der CPU und rechnet einige Schritte; läuft in dessen Umgebung |
| `sim/nebenan_sim.c`, `sim/nebenan_sim.h` | die Figuren der Bibliothek in Box3D als gemeinsame Bibliothek für einen Trainer: viele Figuren in mehreren Welten, je Welt ein Thread |
| `sim/sim_check.c` | prüft sie ohne Python: Ein zweiter Lauf und ein Lauf mit allen Figuren in einer Welt enden bitgleich |
| `sim/nebenan/env.py` | der Zugang dazu aus Python, braucht nur numpy |
| `sim/nebenan/simulator.py` | der Simulator `nebenan` für ProtoMotions |
| `sim/nebenan/faster.py` | spart, was ProtoMotions für niemanden rechnet oder die Grafikkarte unnötig oft fragt, mit demselben Netz am Ende; der Simulator setzt es beim Anmelden ein |
| `sim/test_faster.py` | prüft, dass niemand das Weggelassene liest und die Prüfungen auf ungültige Zahlen dasselbe melden wie die von ProtoMotions |
| `sim/nebenan/repeatable.py` | sorgt dafür, dass derselbe Stand beim Training mit demselben Netz endet, auf das Bit: torch wählt die Anordnung einer Summe beim Übersetzen nicht mehr nach der Zeit; der Simulator setzt es beim Anmelden ein |
| `sim/test_repeatable.py` | prüft das auf der Grafikkarte an zwei Summen |
| `sim/test_springs.py` | prüft, dass die Federn, die ein Rezept setzt, auch nach dem Fortsetzen eines Trainings und in der Datei des Netzes gelten |
| `sim/test_follow.py` | prüft, dass die Bewegung im Training der Figur so nachgeht wie die Animation in der Bibliothek, mit den Zahlen aus deren Quelltext, und dass die Belohnung an der Haltung misst, die das Netz davor sah: `python sim/run.py sim/test_follow.py mimic_match8.py ~/nebenan_t8d.pt`, ohne Grafikkarte |
| `sim/test_slip.py` | prüft den Abzug für rutschende Füße: rechnet das Rutschen aus den Körpern des Simulators neu, mit den Ecken des Fußes aus `nebenan_humanoid.xml`, und vergleicht es mit dem, was das Training abzieht: `python sim/run.py sim/test_slip.py mimic_match8.py ~/nebenan_t8d.pt`, ohne Grafikkarte |
| `sim/run.py` | startet ein Skript von ProtoMotions mit diesem Simulator |
| `sim/test_sim.py`, `sim/rate_sim.py` | stellen die gemeinsame Bibliothek neben die Kinematik von ProtoMotions und messen ihr Tempo |
| `export_tracker.py` | schreibt das trainierte Netz aus einem Checkpoint als Datei für die Bibliothek (`nbCreateTracker`) und eine Bewegung dazu, und stellt die Rechnung der Bibliothek neben die von ProtoMotions; das Netz darf eine, zwei oder drei Haltungen seiner Bewegung voraus sehen; läuft in dessen Umgebung über `sim/run.py` |
| `sim/track_check.c` | `nebenan_track_check`: Eine Figur der Bibliothek folgt mit diesen beiden Dateien der Bewegung, ohne ProtoMotions und ohne Python, und muss beim zweiten Lauf und mit vier Threads bitgleich enden; `--box` legt einen Kasten als Boden, `--no-self-collision` lässt die Knochen durcheinander hindurch |
| `sim/gait_check.c` | `nebenan_gait_check`: der Gang der Bibliothek als Bewegungen im Format von `motion.bin`, ein festes Programm aus Stehen, Gehen, Rennen, Anhalten, Rückwärts, Seitwärts und Kurve oder zufällig gesteuert (`--corpus`); mit `--track` folgt die Figur dabei mit einem Netz ihrer eigenen Animation (`nbFigure_TrackAnimation`) |
| `export_gait.py` | macht aus diesen Dateien Bewegungen wie die von `export_motion.py`, 30 Bilder je Sekunde, für `to_proto.py`, und prüft sie gegen das Modell |
| `merge_motions.py` | legt gepackte Bewegungsdateien von ProtoMotions zu einer zusammen, etwa den Gang der Bibliothek und 100STYLE |
| `survey_motions.py` | sagt je Bewegung dieser Dateien, wie schnell und wohin sie geht, wie oft sie anhält, wie stark sie sich dreht und wie weit sie Scharniere über ihren Bereich führt, mit `--coverage` wie viele Sekunden es von jeder Richtung und jedem Tempo gibt, für eine Steuerung über Aufnahmen (F101) |
| `export_bank.py` | schreibt je Stil von 100STYLE eine Bank der Bewegungen für die Bibliothek (`nbCreateMotionBank`), geschnitten und auf die Knochen gebracht wie die Bewegungen des Trainings, mit der Wurzel im Raum der Aufnahme und den Kontakten der Füße (F101) |
| `sim/bank_check.c` | `nebenan_bank_check`: lädt Bänke, prüft jedes Bild gegen die Datei und ein zweites Laden und gibt Speicher, Ladezeit, Gelenkgrenzen und die Füße je Bewegung aus |
| `sim/limit_check.c` | `nebenan_limit_check`: wie weit die Gelenke der Bänke gehen, je Gelenk und Achse gegen die Grenzen der Figur, mit Verteilung und Anteil der Bilder über der Grenze; die Füße gegen die Grenzen, die dem Knie des Bilds folgen (`nbCheckPoseJoint`, bis 19. Dezember 2026 die weiteste Spanne) |
| `sim/hand_check.c` | `nebenan_hand_check`: die Handgelenke der Bänke, einmal wie die Figur sie heute zerlegt (erst beugen, dann drehen) und einmal mit der Drehung im Unterarm vor dem Beugen, wie beim Menschen |
| `sim/arms_check.c` | `nebenan_arms_check`: wie tief die Knochen der Bänke ineinander liegen, je Bank mit und ohne Arm und die häufigsten Paare; mit `--out DIR` schreibt es jede Bank mit herausgedrehten Armen (`nbHumanoidArmsOut`) dorthin und misst sie noch einmal |
| `sim/match_check.c` | `nebenan_match_check`: eine gesteuerte Figur nach einer Bank gegen eine mit dem Gang der Bibliothek, im Programm von `nebenan_gait_check`, zufällig gesteuert oder viele für die Kosten, und mit `raw` das Rutschen der stehenden Füße in den Aufnahmen (F101, R3); mit `corpus` nimmt es die zufällig gesteuerte Figur als Bewegungen im Format von `nebenan_gait_check --corpus` auf, für Training 5; mit `--track` und `--push` stößt es die Figur, wie ein Training sie stößt; mit `--track` und `--toggle` wechselt die Figur zwischen Netz und Animation, und es misst den Ruck beim Wechsel (F103 E4); mit `--track`, `--getup` und `getup ANZAHL` steht die Figur nach zufälligen Stürzen mit dem Netz auf, und es zählt, wie oft das gelingt (E11 R3) |
| `training5.sh` | schreibt die Bewegungen von Training 5: die 30 Stile als Aufnahmen und je Stil 8 Bewegungen von 60 s nach seiner Bank, in einer Datei |
| `mimic_match.py` | das Experiment `mimic` von ProtoMotions mit einer Auswertung so streng wie die Bibliothek: verloren, wo ein einziger Körper mehr als 0,5 m daneben liegt, bis 60 s je Bewegung; von `motion-matching-1` übernommen |
| `average_trackers.py` | das Mittel der Netze mehrerer Checkpoints eines Trainings als eine Datei für die Bibliothek, nach `tracking-v4-astra`; braucht nur Python 3 |
| `pick_checkpoint.py` | misst jeden Checkpoint eines Trainings in der Bibliothek, nach den Bänken zufällig, wie mit einem Gamepad und auf Wunsch mit Stößen gesteuert, und sagt, welcher ins Spiel kommt; auch neben einem laufenden Training (F103 B9) |
| `training6.sh` | schreibt die Bewegungen von Training 6: die Aufnahmen von Training 5 und je Stil 8 Bewegungen nach seiner Bank wie dort und 4 mit schweren Wechseln, alle in Stücken von 10 s, in einer Datei |
| `cut_motions.py` | schneidet die Bewegungen eines Ordners in Stücke von höchstens 10 s, die sich um mindestens 1 s überlappen, je Bewegung so wenige wie möglich, gleich lang und gleichmäßig verteilt; braucht nur numpy |
| `mimic_match6.py` | das Experiment von Training 6: `mimic_match.py` mit einem Kritiker, der bis 1 s voraussieht, leichten Stößen und Erkundung je Bewegung |
| `training7.sh` | schreibt die Bewegungen von Training 7: die Aufnahmen von Training 5 und je Stil 4 Bewegungen nach seiner Bank zufällig gesteuert, 4 mit schweren Wechseln und 4 wie mit einem Gamepad, mit der Bibliothek von `tracker-fresh-ghost`, in Stücken von 10 s |
| `vary_npz.py` | spiegelt die Bewegungen eines Ordners links gegen rechts (`--mirror`) und schneidet sie auf Wunsch in Stücke; vom Agenten der Runden (Runde 258), braucht nur numpy |
| `training8.sh` | schreibt die Bewegungen von Training 8: die von Training 7 neu, ohne die kaputte Stelle von `LimpLeft_BR`, mit den Kontakten der Füße an der Sohle und jede auch gespiegelt |
| `training9.sh` | schreibt die Bewegungen von Training 9 (E11 R3): die von Training 8d und dazu je Stil 20 Stürze der Figur in der Bibliothek, aufgestanden nach der Bank zum Aufstehen aus der Lage, die die Ragdoll einnahm (`nebenan_match_check getup`), gespiegelt und geschnitten |
| `getup_back.py` | nimmt aus den Bewegungen zum Aufstehen die Stücke heraus, die auf dem Rücken beginnen: für ein Netz, das von dort noch nicht aufsteht und sie zuerst allein üben muss, und um nachzusehen, ob die Rückenlage im Training bleibt. `training9.sh` ruft es auf. Mit `--unseen` kommt ein Drittel der Stürze zum Messen in eine eigene Datei, mit `--learned` keiner, den ein Netz schon gelernt hat |
| `mimic_match7.py` | das Experiment von Training 7: `mimic_match6.py` mit dem Ende einer Übung erst bei 0,75 m und kräftigeren Stößen |
| `mimic_match8.py` | das Experiment von Training 8: `mimic_match7.py` mit Korrekturen auf die Animation statt ganzer Gelenkwinkel und einer Belohnung für Hände und Füße, seit dem 25. Dezember 2026 mit halber Dämpfung der Federn, einer Bewegung, die der Figur nachgeht, und drei Haltungen voraus statt einer, seit dem 31. Dezember 2026 mit einem Abzug für rutschende Füße; Training 8d lernte ohne ihn |
| `sim/nebenan/residual.py` | die Korrektur-Aktion für ProtoMotions: die Steuerung, die dem Simulator die Haltung der Bewegung einen Schritt voraus gibt und die Bewegung mit `follow` der Figur nachgehen lässt wie die Bibliothek ihre Animation, und die Aktion ohne den Versatz der Gelenke |
| `shared_std.py` | macht einen Checkpoint mit Erkundung je Bewegung für einen Warmstart auf anderen Bewegungen bereit: eine gemeinsame Erkundung, das Mittel der Zeilen |
| `sim/nebenan/rewards.py` | Belohnungen, die ProtoMotions nicht hat: `compute_ends_rew`, die Lage einzelner Körper wie Hände und Füße je für sich, und `compute_foot_slip`, wie schnell Füße rutschen, die der Boden trägt; beide von `mimic_match8.py` benutzt |
| `sim/nebenan/evaluator.py` | `LeanMimicEvaluator`: die Auswertung von ProtoMotions, die je Bewegung nur die Orte der Körper und die Ausgaben des Netzes hält und keine nachgespielten Bewegungen schreibt, 1,5 statt 6,5 GB auf der Karte für 8d; von `mimic_match8.py` benutzt |
| `widen_critic.py` | macht einen Checkpoint von `mimic_match.py` für einen Warmstart von `mimic_match6.py` bereit: der Kritiker bekommt Eingaben dazu |

## Wie die Figur übersetzt ist

- **Achsen.** Die Bibliothek hat y oben und z vorn, MuJoCo z oben, und ProtoMotions führt seine Körper mit x vorn. Ein
  Punkt (x, y, z) der Bibliothek ist in der Datei (z, x, y).
- **Körper.** Jeder der 19 Knochen ist ein Körper mit demselben Namen, Leerzeichen als Unterstriche (`upper_arm_left`),
  mit seiner Form (Kapsel oder Quader, der abgerundete Quader mit seinen Außenflächen), seiner Masse und seiner Reibung.
- **Gelenke.** Die Wurzel hat ein freies Gelenk. Ein Scharnier der Bibliothek (Ellbogen, Knie) ist ein Scharnier mit
  seinem Bereich. Ein Kugelgelenk ist drei Scharniere hintereinander um die x-, die y- und die z-Achse des Körpers,
  `_x`, `_y` und `_z` am Namen des Knochens. So hat ProtoMotions die Gelenke seiner menschlichen Körper, und es nimmt
  die drei Winkel zusammen als eine Drehung. Zusammen 46 Scharniere.
- **Grenzen.** Jedes der drei Scharniere hat den Bereich, den die Bibliothek um diese Achse hat: Die Achsen der
  Gelenkrahmen der Figur liegen entlang denen ihrer Knochen. Dazwischen begrenzt die Bibliothek das Schwenken mit einer
  Viertelellipse, drei Bereiche sind ein Kasten darum: Schräg lässt die Datei mehr zu als die Bibliothek. Das ist eine
  Näherung, und sie ist beim Zurückholen eines gelernten Reglers in die Bibliothek zu beachten. Grenzen, die dem Knie
  folgen (`nbBoneDef::lowerSwingYBent`, die Fußspitze), stehen mit ihrer weitesten Spanne in der Datei; die
  Bibliothek im Simulator hält sie für das Knie, wie es steht.
- **Kraft.** Jedes Scharnier trägt das größte Drehmoment, das seine Motoren in der Bibliothek haben
  (`nbFigureMotors::maxTorque` mal `nbBoneDef::strength`), als `actuatorfrcrange`, wo ProtoMotions es liest, und als
  Motor.
- **Höhe.** Die Wurzel steht 0,98 m über dem Boden, so hoch, dass die Sohlen mit gestreckten Beinen aufstehen. Die
  Standhöhe der Bibliothek ist 0,96 m, ihre Figur steht mit leicht gebeugten Knien.

Was in `nebenan.py` steht, gehört dem Trainer und nicht der Bibliothek: wie steif und wie gedämpft seine Motoren ein
Gelenk halten, nach Körperteil so, wie ProtoMotions es für seinen SMPL-Körper hat (Beine 800 und 80, Rumpf 1000 und 100,
Hals, Kopf und Arme 500 und 50, Hände 300 und 30), dieselbe Zusatzträgheit 0,02 an jedem Gelenk (keine, halb und doppelt
so viel lernen am 26. Dezember 2026 nicht besser), und 30 Entscheidungen je Sekunde, jeder zweite Schritt der
Bibliothek. Die Datei folgt `protomotions/robot_configs/smpl.py` von ProtoMotions (NVIDIA, Apache-2.0), Herkunft und
Änderungen stehen in ihrem Kopf; diese Werte bleiben in diesem Ordner und kommen nicht in die Bibliothek.

## Geprüft

Mit MuJoCo allein (`check_mjcf.py`, `export_motion.py --check`):

- 19 Körper, 46 Scharniere, 46 Motoren, 52 Freiheitsgrade, 74,000 kg. Jeder Körper liegt in Ruhe höchstens 9,2e-9 m
  neben dem Knochen der Bibliothek, die Sohlen reichen bis 0,0000 m.
- Drei Sekunden Gehen aus 100STYLE, Bild für Bild nach den Winkeln eingestellt: Die Körper liegen höchstens 1e-15 m
  neben den Knochen, wie `make_clip.py` sie hat.

Mit ProtoMotions selbst:

- Es liest das Modell (19 Körper, 46 Gelenkkoordinaten) und führt `nebenan` unter seinen Körpern.
- `to_proto.py` rechnet mit seinen Funktionen aus unseren Dateien seine Bewegungsdateien. Die Körper darin liegen
  höchstens 5e-7 m neben dem von MuJoCo eingestellten Modell, und seine Gelenkkoordinaten ergeben, von ihm
  zurückgerechnet, dieselben Drehungen (Abweichung 1,6e-6).
- Sein Werkzeug packt die Bewegungen zu einer Bibliothek.
- `smoke_env.py`: Die Umgebung seines Rezepts `examples/experiments/mimic/mlp.py` baut sich mit der Figur, setzt sie in
  eine Bewegung und rechnet 60 Schritte, alle Werte endlich. Ohne gelerntes Netz fällt die Figur dabei, das ist richtig
  so.
- Dasselbe mit seinem Simulator Newton auf der CPU (`smoke_env.py <motions>.pt 30 newton`, Newton 1.0.0 mit den
  Versionen aus `requirements_newton.txt`): Die Umgebung baut sich und rechnet 30 Schritte, alle Werte endlich.
- Unebener Boden: Mit dem Rezept `examples/experiments/mimic/mlp_complex_terrain.py` (Hänge, Treppen, Trittsteine,
  Hindernisse, raues Gelände, dazu eine Höhenkarte um die Figur als Eingabe des Netzes) baut sich die Umgebung mit der
  Figur ebenfalls und rechnet, mit MuJoCo und mit Newton (`smoke_env.py <motions>.pt 30 newton
  examples/experiments/mimic/mlp_complex_terrain.py`). Korrigiert am 7. Dezember 2026: Das prüft nur, dass sich die
  Umgebung mit der Höhenkarte baut. Die Simulatoren MuJoCo und Newton von ProtoMotions 3.1.0 legen eine flache Ebene in
  die Physik, das Dreiecksnetz des Geländes bekommen nur IsaacGym und IsaacLab: Mit Newton sieht das Netz ein Gelände,
  auf dem die Figur nicht steht. Loser Schutt, der unter den Füßen nachgibt, kommt in keinem Simulator von ProtoMotions
  vor: Den gibt es nur in der Physik der Bibliothek. Für beides wird Box3D ein Simulator von ProtoMotions, F96 und F97
  in `docs/Roadmap.md`.
- Der ganze neutrale Stil von 100STYLE, acht Bewegungen, 657,7 Sekunden, geht durch diese Kette; die gepackte
  Bibliothek hat 27 MB. Der ganze Datensatz wäre etwa hundertmal so viel: Für eine Grafikkarte mit wenig Speicher hat
  ProtoMotions `scripts/subset_motion_lib.py`.

Nicht geprüft: das Training. `train_agent.py` verlangt eine Grafikkarte.

## Der Weg zum Training

Auf einem Rechner mit NVIDIA-Karte, ProtoMotions nach seiner Anleitung installiert
(<https://nvlabs.github.io/ProtoMotions/>), `<PM>` sein Ordner, `<N>` dieser hier:

```
cp <N>/nebenan.py <PM>/protomotions/robot_configs/
cp <N>/nebenan_humanoid.xml <PM>/protomotions/data/assets/mjcf/
```

Die Bewegungen: 100STYLE (<https://zenodo.org/records/8127870>, CC BY 4.0, 1,5 GB) entpacken, dann aus dem Wurzelordner
dieses Repos, mit `numpy`:

```
python3 -I tools/protomotions/export_100style.py --jobs=8 <100STYLE> tools/protomotions/nebenan_humanoid.xml <npz>
```

15 Sekunden Bewegung brauchen etwa 4 Sekunden auf einem Kern, der ganze Datensatz einige Stunden; das Skript macht da
weiter, wo es aufgehört hat. Mit `--styles=Neutral,Angry` nur diese Stile. Dann in der Umgebung von ProtoMotions, aus
`<PM>`:

```
python <N>/to_proto.py protomotions/data/assets/mjcf/nebenan_humanoid.xml <npz> <motions>
python protomotions/components/motion_lib.py --motion-path <motions> --output-file <motions>.pt --device cpu
python <N>/smoke_env.py <motions>.pt
python protomotions/train_agent.py --robot-name nebenan --simulator isaaclab \
  --experiment-path examples/experiments/mimic/mlp.py --experiment-name nebenan_mimic \
  --motion-file <motions>.pt --num-envs 4096 --batch-size 16384
```

`smoke_env.py` braucht MuJoCo in der Umgebung (`pip install -r requirements_mujoco.txt`). Bei zu wenig Speicher der
Grafikkarte rät ProtoMotions zu `--num-envs 1024`.

## Schritt für Schritt: das erste Training unter Windows

Über WSL2, das Linux, das Windows selbst mitbringt, und mit dem Simulator `nebenan` von unten. Direkt unter Windows
geht es nicht: ProtoMotions nennt in seinem `pyproject.toml` nur Linux als Betriebssystem. Windows bleibt, wie es ist,
und reicht die Grafikkarte an das Linux durch.

Geprüft ist dieser Weg unter Linux ohne Grafikkarte, bis zu einem kurzen Training auf der CPU (siehe „Geprüft“ beim
Simulator). Am 7. Dezember 2026 ist er auf dem Rechner des Nutzers gelaufen, unter WSL2 mit Ubuntu 24.04, Python 3.12
und der RTX 4070 SUPER, bis zum Training. Dafür brauchte der Simulator eine Korrektur: Er las beim Start die Grenzen der
Gelenke mit numpy, und mit der Karte liegen die auf ihr. In den ersten 64 Runden, je etwa 4 Sekunden, wurden die
Episoden von 13,9 auf 17,3 Schritte des Reglers länger, bei um die 6 400 Schritten je Sekunde; die Karte rechnete dabei
zu etwa 85 %, die 16 Kerne der CPU zu gut 10 %.

1. **Windows vorbereiten.** Den aktuellen NVIDIA-Treiber einspielen. Dann in einer PowerShell als Administrator
   `wsl --install -d Ubuntu-24.04`, neu starten, Ubuntu aus dem Startmenü öffnen und Benutzername und Passwort wählen.
   Alles Weitere wird in diesem Ubuntu-Fenster getippt.
2. **Die Karte prüfen.** `nvidia-smi` muss die Karte zeigen. Zeigt es sie nicht, geht dieser Weg nicht.
3. **Werkzeuge:**

```
sudo apt update && sudo apt install -y git build-essential cmake python3-venv python3-pip
```

4. **Beide Repos holen**, ProtoMotions auf dem Stand, gegen den hier geprüft ist. Ohne `git-lfs` bleiben seine großen
   Dateien Platzhalter; sie werden nicht gebraucht.

```
cd ~
git clone -b active-ragdoll-248 https://github.com/Holz231/Nebenan.git
git clone https://github.com/NVlabs/ProtoMotions.git
git -C ProtoMotions checkout ad3be4df7d0841c30d2cb1e26d2a60262ce43b6d
```

5. **Den Simulator bauen und prüfen.** Die beiden Zeilen des Prüfprogramms müssen mit `the same to the bit: yes, all in
   one world the same: yes` enden.

```
cd ~/Nebenan
cmake -S . -B build-sim -DCMAKE_BUILD_TYPE=Release -DNEBENAN_PROTOMOTIONS_SIM=ON -DNEBENAN_TESTS=OFF \
  -DNEBENAN_BENCHMARK=OFF -DNEBENAN_DEMO=OFF
cmake --build build-sim --parallel --target nebenan_sim nebenan_sim_check
./build-sim/bin/nebenan_sim_check
cp build-sim/bin/libnebenan_sim.so tools/protomotions/sim/
```

6. **Die Python-Umgebung.** Die letzte Zeile muss `True` und den Namen der Karte ausgeben.

```
cd ~/ProtoMotions
python3 -m venv .venv && source .venv/bin/activate
pip install --upgrade pip
pip install torch
pip install -e .
python -c "import torch; print(torch.cuda.is_available(), torch.cuda.get_device_name(0))"
```

7. **Die Figur eintragen:**

```
cp ~/Nebenan/tools/protomotions/nebenan.py protomotions/robot_configs/
cp ~/Nebenan/tools/protomotions/nebenan_humanoid.xml protomotions/data/assets/mjcf/
```

8. **Die Bewegungen.** Entweder selbst machen, siehe „Der Weg zum Training“, oder die fertige Datei des neutralen
   Stils nehmen, acht Bewegungen und 657,7 Sekunden, falls sie vorliegt. Unter WSL2 liegt der Windows-Ordner
   `Downloads` unter `/mnt/c/Users/<Nutzer>/Downloads/`:

```
cp /mnt/c/Users/<Nutzer>/Downloads/nebenan_100style_neutral.pt ~/
```

9. **Der Probelauf**, auf der CPU, etwa eine Minute. Am Ende stehen zwei Zeilen: `60 steps with zero actions: ... all
   finite: True` und `64 figures: ... steps of the controller a second`.

```
python ~/Nebenan/tools/protomotions/sim/run.py ~/Nebenan/tools/protomotions/smoke_env.py \
  ~/nebenan_100style_neutral.pt 60 nebenan examples/experiments/mimic/mlp.py 64
```

10. **Das Training.** Es schreibt nach `results/nebenan_mimic/`, darunter `last.ckpt`, das Netz. Jede Runde meldet
    sich mit `Epoch N, collecting data...` und `Epoch N, training...`; mit Strg+C hört es auf.

```
python ~/Nebenan/tools/protomotions/sim/run.py protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
  --experiment-path examples/experiments/mimic/mlp.py --experiment-name nebenan_mimic \
  --motion-file ~/nebenan_100style_neutral.pt --num-envs 1024 --batch-size 4096 --headless true
```

Die Physik rechnet dabei auf den Kernen der CPU, die Karte das Netz. `--num-envs 1024 --batch-size 4096` sind
Startwerte, keine gemessenen: Dauert das Sammeln einer Runde lange, weniger Figuren; ist die CPU nicht ausgelastet,
mehr. In einer neuen Sitzung braucht es vor Schritt 9 und 10 wieder `cd ~/ProtoMotions && source .venv/bin/activate`.

11. **Zusehen.** In einem zweiten Ubuntu-Fenster, dann im Browser von Windows `http://localhost:6006`:

```
cd ~/ProtoMotions && source .venv/bin/activate && pip install tensorboard
tensorboard --logdir results/nebenan_mimic
```

Worauf es ankommt: `info/episode_length` und `info/episode_reward` sollen steigen. Eine Episode endet, wenn die Figur
zu weit von der Bewegung abkommt; am Anfang sind das um die zehn Schritte des Reglers, eine Drittelsekunde.
`times/fps_last_epoch` sagt, wie viele Schritte des Reglers je Sekunde alle Figuren zusammen schaffen. Wie lange es
dauert, bis die Figur geht, ist nicht bekannt: Mit diesem Körper und dieser Physik hat noch niemand trainiert.

Bleibt es an einer Stelle hängen: die letzten 30 Zeilen der Ausgabe aufheben. Sie sagen, an welchem Schritt.

## Ohne Linux: WSL2 unter Windows mit Newton

Der ältere Weg, mit dem Simulator Newton von ProtoMotions statt `nebenan`. Er trainiert nur auf der Ebene, siehe
„Geprüft“.

ProtoMotions nennt in seiner Anleitung weder Windows noch WSL. Für seinen Simulator IsaacLab verlangt es Linux, für
Newton nur Python ab 3.10, eine NVIDIA-Karte und den Treiber ab 545. Newton ist darum der Simulator, mit dem es unter
WSL2 gehen sollte, dem Linux, das Windows selbst mitbringt; geprüft ist das nicht, weder hier noch von ProtoMotions.
Windows bleibt dabei, wie es ist.

1. In Windows den aktuellen NVIDIA-Treiber einspielen, dann in einer PowerShell als Administrator `wsl --install` und
   neu starten. Das richtet Ubuntu ein.
2. In Ubuntu muss `nvidia-smi` die Karte zeigen. Zeigt es sie nicht, geht dieser Weg nicht.
3. In Ubuntu, nach der Anleitung von ProtoMotions für Newton:

```
sudo apt update && sudo apt install -y git git-lfs python3-venv python3-pip build-essential
git clone https://github.com/NVlabs/ProtoMotions.git && cd ProtoMotions
python3 -m venv .venv_newton && source .venv_newton/bin/activate
pip install torch --index-url https://download.pytorch.org/whl/cu124
pip install "newton[sim]==1.0.0"
pip install -e . && pip install -r requirements_newton.txt
```

4. Weiter wie oben unter „Der Weg zum Training“, mit `--simulator newton` statt `isaaclab`, und der Probelauf als
   `python <N>/smoke_env.py <motions>.pt 30 newton`.

Der Rechner des Nutzers hat eine RTX 4070 SUPER mit 12 GB Speicher (Stand 7. Dezember 2026). Als Anfang dafür: nur der
neutrale Stil (`--styles=Neutral`, 27 MB gepackt) und `--num-envs 1024 --batch-size 4096`, die kleinere Zahl von
Umgebungen, zu der ProtoMotions bei knappem Speicher rät, im selben Verhältnis wie sein Beispiel. Das sind Startwerte,
keine gemessenen: Läuft es, mehr Umgebungen und mehr Stile; meldet die Karte vollen Speicher, weniger.

Geht es so nicht, bleiben zwei Wege: Ubuntu neben Windows installieren, das ist der Weg, den ProtoMotions beschreibt,
oder eine Grafikkarte in der Cloud mieten. Ohne NVIDIA-Karte im Rechner bleibt nur die Cloud.

## Box3D als Simulator von ProtoMotions

ProtoMotions trainiert in einem Simulator, und seine eigenen sind IsaacGym, IsaacLab, Newton und MuJoCo. In `sim/` liegt
ein fünfter, `nebenan`: die Figuren der Bibliothek in Box3D. Das Netz lernt dann in der Physik, in der es später läuft,
auf dem Gelände von ProtoMotions als echtem unebenem Boden, und loser Schutt wird möglich (F96 und F97 in
`docs/Roadmap.md`). ProtoMotions selbst bleibt unverändert. Die Physik rechnet auf den Kernen der CPU, die Grafikkarte
trainiert nur das Netz.

**Wie er gebaut ist**

- **Die Figur ist die des Spiels.** Jede Figur kommt aus `nbCreateFigure` mit den Knochen von `nbMakeHumanoidBones`:
  Körper, Formen, Massen, Gelenke und Grenzen sind die der Bibliothek. Eine stehende Figur der Bibliothek wird an ihrer
  Animation entlang bewegt; hier sind ihre Knochen dynamische Körper, die nur Box3D rechnet.
- **Die Gelenke zieht die Feder von Box3D** mit begrenztem Drehmoment zu einem Ziel, der Motor des Spiels. Das Netz
  gibt die Ziele vor (`ControlType.BUILT_IN_PD`).
- **Steifigkeit und Dämpfung von ProtoMotions** werden zu dem, was Box3D kennt: Die Frequenz der Feder kommt aus der
  Regel der Bibliothek für eine Steifigkeit in N m/rad, das Dämpfungsmaß ist Dämpfung mal Kreisfrequenz durch die
  doppelte Steifigkeit. Ein Kugelgelenk hat eine Feder für seine drei Koordinaten, sie brauchen dieselben Werte.
- **Mehrere Welten, je Welt ein Thread.** Die Figuren einer Welt gehen durcheinander hindurch und berühren nur den
  Boden. Wie viele Welten es sind, ändert kein Ergebnis.
- **Die Figur stößt an sich selbst**, wie in der Bibliothek: Knochen, die kein Gelenk verbindet, kollidieren
  (`nbRigDef::selfCollision`). Bis Runde 250 gingen sie hier durcheinander hindurch, und ein so gelerntes Netz verliert
  in der Bibliothek die meisten Bewegungen, siehe „Der dritte Fund“ unter „Das Netz in der Bibliothek“.
- **Der Boden ist das Gelände von ProtoMotions** als Dreiecksnetz in jeder Welt, flach oder mit Hängen, Treppen,
  Trittsteinen und Hindernissen, so wie es IsaacGym und IsaacLab bekommen. Er hat die Reibung des Geländes, die Formen
  der Figur haben die der Bibliothek, und Box3D nimmt die Wurzel aus dem Produkt der beiden, welchen Combine-Mode das
  Gelände auch nennt.
- **Achsen und Gelenkkoordinaten sind die des Modells**: x vorn, z oben, ein Scharnier als Winkel, ein Kugelgelenk als
  Drehvektor. Die Simulatoren von ProtoMotions lesen die drei Zahlen eines Kugelgelenks als drei Scharniere
  nacheinander, das ist bei ihnen eine Näherung.
- **Der Takt ist der des Spiels**: 60 Schritte je Sekunde mit 8 Teilschritten (bis zum 26. Dezember 2026 mit 4), der
  Regler mit 30. `test_sim.py` prüft, dass der Simulator so viele nimmt wie die Bibliothek (`nbGetSubStepCount`).

**Bauen**, aus dem Wurzelordner des Repos:

```
cmake -S . -B build-sim -DNEBENAN_PROTOMOTIONS_SIM=ON -DNEBENAN_TESTS=OFF -DNEBENAN_BENCHMARK=OFF -DNEBENAN_DEMO=OFF
cmake --build build-sim --config Release --target nebenan_sim nebenan_sim_check
```

Das gibt `build-sim/bin/libnebenan_sim.so` unter Linux und `build-sim\bin\Release\nebenan_sim.dll` unter Windows (mit
MinGW `build-sim\bin\libnebenan_sim.dll`, seit dem 16. Dezember 2026 mit der Laufzeit von MinGW darin, sonst fand
Python sie nicht), und daneben `nebenan_sim_check`, das die Bibliothek ohne Python prüft. Die Datei gehört neben `sim/run.py`, oder ihr Pfad
in die Variable `NEBENAN_SIM_LIBRARY`. Für Windows liegt die fertige DLL im Demo-Download der CI, im Ordner
`protomotions`.

**Starten**, aus dem Wurzelordner von ProtoMotions, mit `<N>` für `tools/protomotions`:

```
python <N>/sim/run.py <N>/smoke_env.py <motions>.pt 60 nebenan examples/experiments/mimic/mlp.py 64
python <N>/sim/run.py protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
  --experiment-path examples/experiments/mimic/mlp.py --experiment-name nebenan_mimic \
  --motion-file <motions>.pt --num-envs 1024 --batch-size 4096
```

Mit `examples/experiments/mimic/mlp_complex_terrain.py` statt `mlp.py` steht die Figur auf unebenem Boden, und das Netz
bekommt die Höhenkarte um sie.

`run.py` meldet den Simulator bei ProtoMotions an, das die Namen seiner eigenen fest im Code hat, und startet dann das
genannte Skript. Die erste Zeile ist der Probelauf und hier gelaufen. Die zweite, das Training, verlangt eine
Grafikkarte von NVIDIA; hier ist sie nur mit einem auf die CPU gezwungenen Trainer gelaufen, siehe „Geprüft“.

Derselbe Stand mit derselben Saat endet auf derselben Grafikkarte mit demselben Netz, auf das Bit, auch nach einer Pause
(`sim/nebenan/repeatable.py`, seit dem 25. Dezember 2026). Vorher kam eines von zwei Netzen heraus, je nachdem, welche
Anordnung einer Summe torch beim Übersetzen gerade schneller fand.

Der Simulator legt eine Welt je Prozessorkern an, höchstens 128. Mit einer anderen Zahl von Welten bewegt sich manche
Figur etwas anders, und das Training endet mit einem anderen Netz. Wer einen Lauf auf einem Rechner mit anders vielen
Kernen wiederholen will, setzt `worlds` in `NebenanSimParams` auf die Zahl des ersten. Bis zum 30. Dezember 2026
startete das Training mit mehr als 16 Kernen nicht.

**Geprüft**, auf einer VM mit 4 Kernen, ohne Grafikkarte:

- `nebenan_sim_check`: 6 Figuren stehen eine Sekunde auf ihren Federn; ein zweiter Lauf und ein Lauf mit allen Figuren
  in einer Welt enden bitgleich. Die CI baut und prüft das unter Windows und Linux.
- `sim/test_sim.py` gegen die Kinematik von ProtoMotions, 64 Figuren in zufälligen Posen: Die Körper liegen höchstens
  9,5e-7 m neben denen, die ProtoMotions aus denselben Koordinaten rechnet; Gelenkkoordinaten und Geschwindigkeiten
  kommen zurück, wie sie gesetzt sind (3,6e-7 und 2,5e-6). Ohne Schwerkraft hält die Figur eine Pose auf 2e-5 rad und
  folgt neuen Zielen. Das gelesene Drehmoment der Federn zieht an allen Scharnieren und Kugelgelenken zum Ziel.
- In der Trainingsumgebung von ProtoMotions steht die Figur nach einem Reset unter einem Millimeter neben der Bewegung
  (0,7 und 0,9 mm in zwei Läufen), mit MuJoCo 15,5 mm; auf ganzen Bildern der Bewegung 1,2e-6 m. Die 15,5 mm sind die
  Näherung von oben.
- Die Geschwindigkeiten der Körper, die aus den Gelenkgeschwindigkeiten einer Bewegung folgen, liegen im Mittel 0,011
  m/s und 0,019 rad/s neben den Unterschieden von Bild zu Bild, bei 1,0 rad/s im Mittel. Neben den
  Körpergeschwindigkeiten der Datei selbst liegen sie bis 1,2 m/s: ProtoMotions glättet die über drei Bilder und die
  Gelenkgeschwindigkeiten nicht, auch in seinem eigenen Umrechner.
- Die Umgebung rechnet mit Aktionen null für alle Figuren zusammen 4 142 Schritte des Reglers je Sekunde mit 64
  Figuren und 9 102 mit 256, auf dem Gelände des Rezepts 3 273 und 7 750. Ohne ProtoMotions, nur Ziele setzen, rechnen
  und lesen (`sim/rate_sim.py`), sind es mit 64 Figuren 41 754 Schritte der Physik je Sekunde in 4 Welten und 11 959 in
  einer, bitgleich.
- Unebener Boden. `nebenan_sim_check` lässt die Figuren auch auf einem Dreiecksnetz mit handhohen Wellen stehen, wieder
  bitgleich. Das Gelände des Rezepts `mlp_complex_terrain.py`, 2,0 Millionen Dreiecke auf 220 mal 250 m und bis 8,3 m
  hoch, ist in 1,3 bis 1,6 s angelegt und braucht etwa 520 MB, einmal für alle Welten. 64 Figuren, aus 2 m darauf
  fallen gelassen, liegen nach vier Sekunden alle auf dem Boden, keine darunter, und rechnen so schnell wie auf der
  Ebene. In der Umgebung von ProtoMotions stehen 64 Figuren nach einem Reset auf Boden zwischen 1,0 und 6,3 m Höhe, die
  Wurzel 0,96 bis 1,09 m über dem Boden unter ihr, und liegen 60 Schritte später, ohne Netz gefallen, auf ihm.
- Ein kurzes Training, mit dem Trainer von ProtoMotions für diesen Lauf auf die CPU gezwungen: 29 Runden mit 64
  Figuren laufen durch, Daten sammeln, lernen und das Netz speichern, mit etwa 1 100 Schritten des Reglers je Sekunde.
  Gelernt ist damit nichts, die Episoden wurden von 9,6 auf 10,6 Schritte länger. Mit der Grafikkarte des Nutzers
  läuft es seit einer Korrektur in `_check_model`, siehe „Schritt für Schritt“.
- Mit den Gelenkkoordinaten der Bewegung als Ziel und sonst nichts folgen die Gelenke im Mittel auf 0,05 bis 0,08 rad,
  und die Figur fällt nach etwa einer halben Sekunde: Ohne Netz hält sie nichts im Gleichgewicht, das ist richtig so.

**Noch nicht da**

- **Loser Schutt**, Trümmerteile, die unter den Füßen nachgeben: Schritt 2 von F97. Fester unebener Boden ist da.
- **Dinge in der Szene, Projektile, die treffen, Drehmomente als Aktionen** und die veränderte Masse der Domain
  Randomization. Stöße auf die Figur, Treffer auf einzelne Knochen und eine wechselnde Reibung (`friction_range`) gibt
  es.
- **Reibung der Figur.** Ihre Formen haben die Reibung der Bibliothek, nicht `default_robot_friction` aus der
  Konfiguration von ProtoMotions.
- **Die Federn.** Die Werte in `nebenan.py` sind die des SMPL-Körpers von ProtoMotions, Dämpfung ein Zehntel der
  Steifigkeit. Für die Figur sind das Dämpfungsmaße von 6 bis 9,4; die Motoren des Spiels haben 1. Ohne Korrekturen des
  Netzes kommen die Gelenke damit 67 ms nach der Aufnahme an. Das Rezept von 8d nimmt seit dem 25. Dezember 2026 nur die
  halbe Dämpfung, damit lernt ein Netz in kurzen Läufen schneller („Federn verglichen“ in `docs/Roadmap.md`). Doppelt
  und halb so steife Federn sind am 26. Dezember 2026 verglichen: Von sechs solchen Netzen stürzt eines so oft wie die
  heutigen, fünf mindestens 30 % öfter („Steifigkeit verglichen“ ebenda).
- **Die Grenzen der Gelenke** vergleicht ProtoMotions beim Start mit denen des Simulators. Die gemeinsame Bibliothek
  gibt sie nicht ein zweites Mal heraus, der Vergleich prüft hier nichts.
- **Exaktes Zurücksetzen.** Box3D behält die Impulse des letzten Schritts: Eine zurückgesetzte Figur weicht im ersten
  Schritt 0,7 mm von einem frischen Lauf ab.
- **Ein Fenster.** Der Simulator hat keins; die Figuren zeigt die Demo.
- **Windows ohne WSL2.** Die DLL baut und prüft die CI. Ob ProtoMotions selbst unter Windows läuft, ist nicht getestet.

## Das Netz in der Bibliothek (F99)

Seit Runde 249 lädt die Bibliothek ein Netz, das ProtoMotions mit dem Simulator `nebenan` trainiert hat, und eine Figur
folgt damit einer Bewegung: `nbCreateTracker` liest die Datei des Netzes, `nbFigure_TrackMotion` legt die Figur in das
erste Bild der Bewegung, mit dynamischen Knochen, und alle 1/30 s entscheidet das Netz, wohin die Federn die Gelenke
ziehen. Der Zustand heißt `nb_figureTracked`. Trümmer und andere Körper stoßen die Knochen, wie Box3D es gibt, das Netz
antwortet auf das, was es sieht, und `nbFigure_Knockdown` macht die Figur zum Ragdoll. Das Netz rechnet die Bibliothek
selbst, in C mit fester Reihenfolge und eigener Reihe für tanh, ohne ONNX Runtime und ohne die libm. Aus ProtoMotions
kommt nur die Datei, kein Code.

So kommt das Netz in die Bibliothek, aus dem Ordner von ProtoMotions in dessen Umgebung:

```
python ~/Nebenan/tools/protomotions/sim/run.py ~/Nebenan/tools/protomotions/export_tracker.py \
  --checkpoint results/nebenan_mimic/last.ckpt --out tracker.bin --motion-out motion.bin --motion 0
```

`export_tracker.py` liest den Checkpoint, wie ProtoMotions ihn für die Inferenz lädt, und nimmt nur Netze an, die die
Bibliothek rechnen kann: die Normalisierung der Eingaben mit ihrer Klammer, Schichten aus Linear und ReLU, die Ausgabe
über tanh auf die Bereiche der Gelenke. Die Datei `NBTRACK1` trägt dazu den Takt der Entscheidungen, die Federn der
Gelenke und die Höhe, in der das Training die Figur absetzt. `motion.bin` (`NBMOTION`) ist eine Bewegung der
Bewegungsdatei des Trainings, in jedem Takt der Entscheidungen alle Körper mit Lage, Drehung, Geschwindigkeit und
Drehgeschwindigkeit, schon in den Achsen der Bibliothek. Mit `--check 150` (der Vorgabe) spielt das Skript die Bewegung
in ProtoMotions mit dem Netz ab und lässt die Bibliothek neben jeder Entscheidung mitrechnen.

Ein Netz sieht eine, zwei oder drei Haltungen seiner Bewegung voraus, die in einer, zwei und drei Entscheidungen (seit
dem 25. Dezember 2026, davor immer eine). Wie viele, folgt aus der Zahl seiner Eingaben, 785, 1127 oder 1469, die Datei
braucht dafür kein neues Format, und `nbTrackerInfo.poseCount` sagt es. Jede weitere Haltung sind 342 Zahlen, die Orte
und Drehungen aller Körper ohne Geschwindigkeiten, wie `build_max_coords_target_poses` sie gibt. Mehr als drei gehen
nicht: So weit läuft die Animation den Knochen voraus (`NB_TRACK_LEAD`), und jede weitere hieße, dass die Figur 1/30 s
später auf die Steuerung antwortet. Ein Netz mit drei Haltungen rechnet auf dem Ryzen 7 7800X3D 408 statt 354 µs je
Entscheidung. Eine ältere Bibliothek lädt es nicht.

Dann ohne ProtoMotions, gebaut mit dem Simulator-Baustein:

```
cmake -S . -B build-sim -DCMAKE_BUILD_TYPE=Release -DNEBENAN_PROTOMOTIONS_SIM=ON
cmake --build build-sim --target nebenan_track_check
build-sim/bin/nebenan_track_check tracker.bin motion.bin 10
```

Die Demo zeigt die Figur in der Szene „Gelerntes Netz“, mit beiden Dateien im Ordner `protomotions` neben
`nebenan_demo` oder mit `--track ORDNER`.

**Geprüft**, mit dem neuesten Checkpoint des ersten Trainings beim Nutzer am 7. Dezember 2026 und der Bewegung 0:

- Die Bibliothek rechnet über 449 Entscheidungen, was ProtoMotions rechnet: die Eingaben bis 5,7e-6 genau, normalisiert
  bis 6,9e-6, die Ausgabe des Netzes bis 8,3e-7 und die Ziele der Gelenke bis 1,4e-6 rad.
- Die Bewegung der Datei liegt auf der, die ProtoMotions dem Netz zeigt: die Lagen bis 1,5e-5 m, die Geschwindigkeiten
  bis 1,8e-5 m/s, die Drehungen bis 5e-4. Das Letzte liegt an ProtoMotions: Seine Interpolation der Drehungen gibt bei
  fast gleichen Drehungen deren Mitte zurück. Die Datei nimmt darum die Bilder der Bewegung selbst, wo ihr Takt der der
  Entscheidungen ist.
- Eine Figur der Bibliothek folgt der Bewegung alle 10 s innerhalb von 0,5 m, wo das Training eine Episode abbricht,
  höchstens 0,273 m daneben, und liegt über die ersten 1,5 s wenige Millimeter neben der Figur in ProtoMotions. In
  ProtoMotions bleibt das Netz die ganzen 15 s der Bewegung innerhalb von 0,5 m.
- Ein zweiter Lauf und ein Lauf mit vier Threads enden bitgleich. Unter Linux und mit MSVC unter Windows gibt
  `nebenan_track_check` dieselben Zahlen aus.
- Eine Entscheidung kostet auf einem Kern 0,4 bis 1,6 ms, das Netz hat sechs Schichten mit 1024 Neuronen; 10 s der Welt
  rechnen in 0,2 s.

**Zwei Funde.** Erstens der Boden. Auf einem Kasten verliert die Figur der Bibliothek die Bewegung nach 8,70 s, auf
einem flachen Dreiecksnetz gar nicht. Das Gelände von ProtoMotions ist ein Dreiecksnetz, auf dem Kasten stehen die Füße
etwa 5 mm tiefer, und das Netz hat auf dem Dreiecksnetz gelernt. `nebenan_track_check` und die Demo legen darum ein
flaches Dreiecksnetz als Boden, `--box` nimmt den Kasten. Zweitens die Höhe beim Start. ProtoMotions setzt die Figur 5 cm
über die Bewegung (`ref_respawn_offset`). Ohne diesen Abstand folgte die Figur kürzer; die Datei des Netzes trägt ihn mit.

**Der dritte Fund: die Selbstkollision.** Am 7. Dezember 2026, mit dem Checkpoint des ersten Trainings nach mehr als
1000 Epochen, über alle 8 Bewegungen des neutralen Stils von 100STYLE, jede von ihrem ersten bis zu ihrem letzten Bild.
„Ganz“ heißt: die ganze Bewegung innerhalb von 0,5 m, dahinter steht der größte Abstand.

| Bewegung | Länge | ProtoMotions | Bibliothek | Bibliothek mit `--no-self-collision` |
| --- | ---: | --- | --- | --- |
| ID | 15,0 s | ganz | ganz, 0,123 m | ganz, 0,123 m |
| SW | 89,6 s | ganz | ganz, 0,340 m | ganz, 0,340 m |
| FR | 64,5 s | ganz | verloren nach 10,75 s | ganz, 0,398 m |
| TR1 | 107,9 s | ganz | verloren nach 13,77 s | ganz, 0,358 m |
| SR | 45,4 s | ganz | verloren nach 2,03 s | ganz, 0,318 m |
| FW | 118,6 s | ganz | verloren nach 8,70 s | ganz, 0,458 m |
| BR | 85,7 s | ganz | verloren nach 51,37 s | ganz, 0,334 m |
| BW | 130,9 s | ganz | verloren nach 42,33 s | ganz, 0,242 m |

Die Ziele der Gelenke liegen dabei über etwa 16 000 Entscheidungen höchstens 4,5e-6 rad neben denen von ProtoMotions;
das Netz rechnet also richtig. Der Unterschied war der Körper: Der Simulator ließ die Knochen einer Figur durcheinander
hindurch, die Bibliothek lässt sie aneinanderstoßen, und das Netz hatte gelernt, Arme und Beine durch den Körper zu
führen. Ohne die Selbstkollision folgt die Bibliothek allen 8 Bewegungen ganz, bitgleich bei einem zweiten Lauf und mit
vier Threads. Seit Runde 250 stößt die Figur auch im Simulator an sich selbst; mit demselben Netz verliert ProtoMotions
dann SR nach 2,00 s und FR nach 10,77 s, fast wie die Bibliothek (2,03 s und 10,75 s). `nebenan_track_check` nimmt
mit `--no-self-collision` den alten Körper, die Vorgabe ist der der Bibliothek.

**Das zweite Training**, ab Runde 250, mit Selbstkollision: ein Warmstart vom Netz des ersten Trainings (Epoche 1600),
mit eigenem Namen und eigener Kopie des Simulators, aus dem Ordner von ProtoMotions:

```
NEBENAN_SIM_LIBRARY=~/nebenan_train_self/libnebenan_sim.so \
python ~/Nebenan/tools/protomotions/sim/run.py protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
  --experiment-path examples/experiments/mimic/mlp.py --experiment-name nebenan_mimic_self \
  --checkpoint results/nebenan_mimic/last.ckpt \
  --motion-file <motions>.pt --num-envs 1024 --batch-size 4096 --headless true
```

Der Warmstart nimmt die Gewichte, nicht den Zustand des alten Trainings; ein neuer Start mit demselben Namen setzt ab
`results/nebenan_mimic_self/last.ckpt` fort. Die Auswertung von ProtoMotions alle 200 Epochen: in der ersten scheitern
FR, TR1 und SR, bei Epoche 200 nur noch SR, bei 400 und 600 keine mehr.

**Gelungen.** Mit dem Checkpoint der Epoche 680, nach 43 Minuten, folgt die Bibliothek mit ihrer Vorgabe, also mit
Selbstkollision, allen 8 Bewegungen ganz, jede vom ersten bis zum letzten Bild:

| Bewegung | Länge | ProtoMotions | Bibliothek | Bibliothek mit `--no-self-collision` |
| --- | ---: | --- | --- | --- |
| ID | 15,0 s | ganz | ganz, 0,098 m | ganz, 0,098 m |
| SW | 89,6 s | ganz | ganz, 0,316 m | ganz, 0,312 m |
| FR | 64,5 s | ganz | ganz, 0,338 m | ganz, 0,338 m |
| TR1 | 107,9 s | ganz | ganz, 0,376 m | ganz, 0,343 m |
| SR | 45,4 s | ganz | ganz, 0,296 m | ganz, 0,306 m |
| FW | 118,6 s | ganz | ganz, 0,259 m | ganz, 0,258 m |
| BR | 85,7 s | ganz | ganz, 0,378 m | ganz, 0,378 m |
| BW | 130,9 s | ganz | ganz, 0,276 m | ganz, 0,280 m |

Jeder Lauf endet bei einem zweiten Lauf und mit vier Threads bitgleich. Die Ziele der Gelenke liegen über alle
Entscheidungen höchstens 5,3e-6 rad neben denen von ProtoMotions, eine Entscheidung kostet auf einem Kern 0,44 bis
0,54 ms. Das Netz braucht die Selbstkollision nun nicht mehr zu meiden: Ohne sie liegen die Abstände fast gleich.

**Beim Exportieren während des Trainings:** Die gemeinsame Bibliothek, die das Training geladen hat, nie überschreiben,
sonst bricht das Training mit einem Bus error ab, so geschehen am 7. Dezember 2026. Ein Training lädt darum besser eine
eigene Kopie, auf die `NEBENAN_SIM_LIBRARY` zeigt, und ein neuer Build ersetzt die Datei nur über eine neue Datei und
`mv`. Ein Training, das abbricht, macht ProtoMotions beim nächsten Start ab `last.ckpt` weiter.

## Der Gang der Bibliothek als Ziel (F99, Runde 251)

Bis Runde 250 kam die Zielbewegung aus einer Datei. Seit Runde 251 folgt eine Figur auch ihrer eigenen Animation, also
dem, was Steuerung, Gang und Clips der Bibliothek aus ihr machen: `nbFigure_TrackAnimation`. Die Animation läuft dabei
weiter, bewegt aber keine Knochen mehr. Als Geist läuft sie eine Entscheidung (1/30 s) vor den Knochen her, und in
jeder Entscheidung sieht das Netz ihre Pose als das Ziel einer Entscheidung voraus, so wie im Training das Bild der
Bewegung eine Entscheidung voraus. Die Geschwindigkeiten des Ziels kamen aus dem Unterschied zur Pose ein Update davor;
seit dem 13. Dezember 2026 läuft der Geist drei Entscheidungen voraus, siehe „Training gegen Bibliothek“.
Wie weit die Figur daneben liegt, misst die Bibliothek in jeder Entscheidung gegen das Ziel der Entscheidung davor
(`nbFigure_GetTrackError`). Liegt ein Knochen mehr als 0,5 m daneben, wo ProtoMotions eine Episode abbricht, fällt die
Figur als Ragdoll, steht auf wie jede Figur und ist danach wieder animiert; ein Spiel ruft dann wieder
`nbFigure_TrackAnimation`. Ebenso fällt sie, wenn der Geist seinen Boden verliert. Steuern (`nbFigure_Steer`), Clips
(`nbFigure_PlayClip`) und Gangclips (`nbFigure_SetGaitClips`) wirken auf den Geist wie sonst auf die Figur.

Die Demo zeigt es in der Szene „Spielfigur“ mit „Netz (ProtoMotions)“ oder `--network`: Die Tasten steuern die Figur wie
sonst, das Netz bewegt ihre Knochen. `tracker.bin` liegt dafür im Ordner `protomotions` neben `nebenan_demo`. Rennen
geht dort höchstens mit 3 m/s, so schnell lief der Gang, auf dem das Netz gelernt hat.

**Der Vortest.** Das Netz der Epoche 680 aus Runde 250 kannte nur 100STYLE. `nebenan_gait_check` zeichnete den Gang
der Bibliothek in einem festen Programm auf, mit 0,8 m/s Gehen und 1,4 m/s Rennen wie im neutralen Stil, und
`nebenan_track_check --box` ließ das Netz jedem Teil folgen:

| Teil | Länge | 0,8 und 1,4 m/s | 0,6 und 1,1 m/s |
| --- | ---: | --- | --- |
| Stehen | 3 s | ganz, 0,078 m | ganz, 0,078 m |
| Gehen | 8 s | ganz, 0,335 m | ganz, 0,293 m |
| Rennen | 6 s | ganz, 0,267 m | ganz, 0,232 m |
| Anhalten | 3 s | verloren nach 0,48 s | verloren nach 0,75 s |
| Rückwärts | 6 s | verloren nach 3,10 s | ganz, 0,278 m |
| Seitwärts | 6 s | verloren nach 2,40 s | verloren nach 1,55 s |
| Kurve um 90° | 6 s | ganz, 0,307 m | ganz, 0,287 m |
| alles am Stück | 45 s | verloren nach 26,88 s | verloren nach 17,95 s |

Vorwärts im Tempo von 100STYLE hielt das Netz also mit, beim Anhalten und seitwärts nicht. Darum lernt es seitdem auch
auf dem Gang der Bibliothek.

**Die Bewegungen des Gangs.** `nebenan_gait_check DIR --corpus 24 60 1` steuert die Figur 24-mal 60 s lang zufällig,
mit Teilen von 1,5 bis 5 s: Stehen, Drehen auf der Stelle, Gehen mit 0,3 bis 1,6 m/s, Rennen mit 1,6 bis 3,5 m/s, beide
manchmal in einer Kurve, und mit festem Blick seitwärts, rückwärts und schräg mit 0,3 bis 1,2 m/s. `export_gait.py`
macht daraus Bewegungen wie die von 100STYLE und stellt die Knochen aus ihnen neu: In 18 von 43 224 Bildern liegen sie
mehr als 1 cm neben der Datei, höchstens 3,9 cm. Das sind Schritte, in denen die Bibliothek das Becken auf einmal um
bis zu 45° dreht, wenn die Figur von vorwärts auf rückwärts oder seitwärts wechselt; Box3D erreicht eine so große
Drehung eines kinematischen Körpers in einem Schritt nicht genau. Und die Bibliothek führt die Beine über die Bereiche
der Gelenke: die Hüfte bis 25,9°, das Fußgelenk bis 17,7°. ProtoMotions nimmt solche Bilder trotzdem als Ziel. Gepackt
wie 100STYLE und mit dessen neutralem Stil zusammengelegt:

```
build-sim/bin/nebenan_gait_check corpus/bin --corpus 24 60 1
python3 -I ~/Nebenan/tools/protomotions/export_gait.py protomotions/data/assets/mjcf/nebenan_humanoid.xml \
  corpus/bin corpus/npz
python ~/Nebenan/tools/protomotions/to_proto.py protomotions/data/assets/mjcf/nebenan_humanoid.xml corpus/npz \
  corpus/motions
python protomotions/components/motion_lib.py --motion-path corpus/motions --output-file corpus/library_gait.pt \
  --device cpu
python ~/Nebenan/tools/protomotions/merge_motions.py nebenan_100style_gait.pt nebenan_100style_neutral.pt \
  corpus/library_gait.pt
```

**Das dritte Training** ist ein Warmstart vom zweiten (Epoche 1510) auf diesen 32 Bewegungen, unter dem Namen
`nebenan_mimic_gait`, sonst wie das zweite: `--experiment-name nebenan_mimic_gait --checkpoint
results/nebenan_mimic_self/last.ckpt --motion-file nebenan_100style_gait.pt`. Die Auswertung von ProtoMotions bei den
Epochen 200, 400 und 600: alle 8 Bewegungen von 100STYLE ganz, von den 24 des Gangs ein bis zwei. Eine Bewegung des
Gangs ist 60 s lang, und ganz heißt kein einziges Mal 0,5 m daneben.

**Geprüft**, am 8. Dezember 2026:

- Der Geist geht denselben Weg wie die Animation ohne Netz: Im festen Programm endet er jeden Teil auf denselben
  Zentimeter, etwa das Gehen bei 6,33 m und das Rückwärtsgehen bei 11,45 m.
- Er gibt dem Netz dasselbe wie eine Datei: Mit demselben Netz verliert die Figur die ersten sechs Bewegungen des Gangs
  nach 0,63, 10,07, 4,80, 0,60, 7,37 und 3,00 s, als Datei abgespielt nach 0,62, 10,02, 4,78, 0,58, 7,33 und 2,97 s.
- Mit dem Netz des dritten Trainings, `nebenan_gait_check --track` auf flachem Kasten, mit Sturz, Aufstehen und
  wieder Folgen wie im Spiel:

| | Epoche 270 | Epoche 660 |
| --- | --- | --- |
| festes Programm, 45 s | 1 Sturz beim Anhalten, im Mittel 0,167 m daneben | kein Sturz, im Mittel 0,190 m, höchstens 0,422 m |
| 12 neue zufällige Bewegungen, je 30 s | 40 Stürze, keine ohne | 35 Stürze, keine ohne, im Mittel 0,182 m |
| 6 Bewegungen des Trainings, je 60 s | | 36 Stürze, keine ohne |

- Ein Unit-Test mit dem ausgedachten Netz: Die Figur folgt ihrer Animation, während sie gehen soll, das Netz verliert
  sie, sie fällt, steht auf und folgt wieder, bitgleich mit einem und mit vier Threads. Der alte Test von
  `nbFigure_TrackMotion` ergibt denselben Hash wie vorher.
- In der Demo unter Windows: Die Spielfigur geht vom Netz geführt auf die Treppe zu, fällt dort, das Netz hat Treppen nie
  gesehen, steht vom Rücken auf und folgt wieder dem Netz.

**Noch nicht da:** Ein Netz, das dem zufällig gesteuerten Gang länger als einige Sekunden folgt; das Training läuft
weiter. Treppen, Rampen und unebener Boden, denn das Netz lernt auf flachem Boden. Der Übergang aus einem Sturz zurück
in das Netz ohne Aufstehen. Gemessen gegen den Regler von heute ist nichts.

## Training 4: nur Aufnahmen, 30 Stile von 100STYLE

Der berechnete Gang des dritten Trainings hatte Fehler in Wirbelsäule und Armen, und das Netz lernte sie mit. Seitwärts,
rückwärts, Anhalten und Drehen auf der Stelle, woran das zweite Netz scheiterte, gibt es in 100STYLE als echte
Aufnahmen, in jedem Stil alle acht Arten: `FW`, `FR`, `BW`, `BR`, `SW`, `SR`, `ID` und `TR1`. Training 4 lernt darum nur
Aufnahmen, 30 Stile, die zu Spielfiguren passen, 240 Bewegungen, 19 503 s, also 5,4 Stunden und etwa 30-mal so viel
wie der neutrale Stil allein. Ganz 100STYLE wären 100 Stile und 18,8 Stunden. Der Datensatz ist von Ian Mason,
Sebastian Starke und Taku Komura (<https://zenodo.org/records/8127870>, CC BY 4.0).

Aus Ubuntu (WSL2), mit `~/Nebenan` als diesem Repo und `~/ProtoMotions` mit seiner Umgebung `.venv`:

1. 100STYLE holen und entpacken, einmal, 1,5 GB, entpackt 3,2 GB. Ubuntu hat oft kein `unzip`, Python entpackt
   genauso. Die Stile liegen danach eine Ebene tiefer, in `~/100STYLE/100STYLE`:

```
cd ~ && wget https://zenodo.org/records/8127870/files/100STYLE.zip
mkdir -p ~/100STYLE && python3 -I -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" \
  ~/100STYLE.zip ~/100STYLE
```

2. Exportieren. Der `python3` von Ubuntu hat kein `numpy`, der von ProtoMotions schon. Mit 12 Jobs auf 16 Kernen
   6,5 Minuten, 905 MB:

```
cd ~/Nebenan
~/ProtoMotions/.venv/bin/python -I tools/protomotions/export_100style.py --jobs=12 --styles=Neutral,Angry,Proud,\
Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide,HandsInPockets,\
ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk,LimpLeft,LimpRight,Swat,\
ShieldedLeft,ShieldedRight,Punch ~/100STYLE/100STYLE tools/protomotions/nebenan_humanoid.xml ~/corpus4/npz
```

3. Für ProtoMotions packen, 805 MB:

```
cd ~/ProtoMotions && source .venv/bin/activate
python ~/Nebenan/tools/protomotions/to_proto.py protomotions/data/assets/mjcf/nebenan_humanoid.xml ~/corpus4/npz \
  ~/corpus4/motions
python protomotions/components/motion_lib.py --motion-path ~/corpus4/motions --output-file ~/nebenan_100style_30.pt \
  --device cpu
```

4. Probelauf, etwa eine Minute; am Ende muss `all finite: True` stehen:

```
python ~/Nebenan/tools/protomotions/sim/run.py ~/Nebenan/tools/protomotions/smoke_env.py \
  ~/nebenan_100style_30.pt 60 nebenan examples/experiments/mimic/mlp.py 64
```

5. Das Training, ein Warmstart vom zweiten, nicht vom dritten, das den fehlerhaften Gang gelernt hat:

```
NEBENAN_SIM_LIBRARY=~/nebenan_train_self/libnebenan_sim.so \
python ~/Nebenan/tools/protomotions/sim/run.py protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
  --experiment-path examples/experiments/mimic/mlp.py --experiment-name nebenan_mimic_style \
  --checkpoint results/nebenan_mimic_self/last.ckpt \
  --motion-file ~/nebenan_100style_30.pt --num-envs 1024 --batch-size 4096 --headless true > ~/train4.log 2>&1
```

Ganz 100STYLE: in Schritt 2 `--styles=…` weglassen. Der Export macht da weiter, wo er aufgehört hat, die 30 Stile
bleiben also.

**Gestartet** am 8. Dezember 2026 auf einer RTX 4070 SUPER mit 12 GB: Der Probelauf ergab `all finite: True` mit 5385
Schritten des Reglers pro Sekunde für 64 Figuren. Das Training belegt etwa 5,5 GB der Grafikkarte, eine Epoche dauert
etwa 8 s. In den ersten Epochen übersprang ProtoMotions dreimal die Updates des Netzes (`clip_frac` über 0,6), wie
nach einem Warmstart zu erwarten, danach nicht mehr.

Die Auswertung von ProtoMotions alle 200 Epochen: in der ersten 151 der 240 Bewegungen verloren, bei 200 noch 53, bei
1000 noch 28, bei 2000 noch 11, ab 3000 nur noch 0 bis 6, jedes Mal andere, bei 6400 und 6800 keine. Etwa 1000
Epochen in der Stunde.

**Geprüft**, am 9. Dezember 2026, mit dem Checkpoint der Epoche 6000 und zum Vergleich den letzten des zweiten und
des dritten Trainings, alle drei über `export_tracker.py` in der Bibliothek von Runde 254. Die Bibliothek rechnet in
jedem über 150 Entscheidungen, was ProtoMotions rechnet, die Ziele der Gelenke höchstens 1,7e-6, 3,6e-6 und
5,6e-6 rad daneben.

- **Aufnahmen, die kein Netz gesehen hat.** Vier Stile, die nicht unter den 30 sind, March, OnPhoneLeft, Zombie und
  BentKnees, jeder mit allen acht Arten, 32 Bewegungen, wie oben exportiert und gepackt und mit
  `export_tracker.py --motion-file … --motion i --check 0` als Dateien der Bibliothek. `nebenan_track_check` lässt das
  Netz jeder 30 s lang folgen, auf dem Boden des Trainings:

| Netz | ganz gehalten | |
| --- | ---: | --- |
| zweites Training | 3 von 32 | OnPhoneLeft und Zombie verloren nach 0,17 bis 1,38 s, BentKnees nach 1,47 bis 5,97 s, fünf von March nach 2,12 bis 18,27 s |
| drittes Training | 15 von 32 | alle 16 von OnPhoneLeft und Zombie verloren nach 0,15 bis 0,45 s, March_BR nach 10,07 s |
| **Training 4** | **32 von 32** | höchstens 0,158 bis 0,408 m daneben |

- **Der Gang der Bibliothek**, `nebenan_gait_check --track`, mit Sturz, Aufstehen und wieder Folgen:

| | zweites Training | drittes Training | Training 4 |
| --- | --- | --- | --- |
| festes Programm, 0,8 und 1,4 m/s | 5 Stürze | keiner | 5 Stürze, beim Gehen, Rennen und in der Kurve; Anhalten, rückwärts und seitwärts ohne |
| festes Programm, 0,6 und 1,1 m/s | 3 Stürze | keiner | 1 Sturz, beim Anhalten |
| 12 zufällige Bewegungen je 30 s, Saat 2 | 50 Stürze | 32 | 48, davon 16 beim Gehen und 23 beim Rennen |

Das dritte Netz hat auf genau diesem Gang gelernt. Training 4 folgt echter Bewegung, auch fremder, aber dem berechneten
Gang kaum besser als das zweite: Die Schwäche liegt jetzt im Gang, den die Bibliothek ausrechnet, nicht im Netz.

**Noch nicht da:** Die ungesehenen Bewegungen ganz, nicht nur 30 s, und auf anderem Boden als flachem. Wechsel von
einem Clip in den nächsten. Danach eine Steuerschicht, die passende Clips nimmt, statt den Gang selbst zu berechnen,
und eine IK hinter dem Netz, die seine Vorgaben an den Boden anpasst (F101 in der Roadmap).

## Die Bank der Bewegungen (F101, Runde 256)

Für die Steuerung über Aufnahmen (F101 in der Roadmap) hält eine Bank die Aufnahmen eines Stils, so wie das Netz von
Training 4 sie gelernt hat. Ein Spiel lädt sie einmal mit `nbCreateMotionBank`, und viele Figuren teilen sie. Die
Bänke schreibt `export_bank.py` aus dem entpackten 100STYLE, eine Datei je Stil, mit `numpy`:

```
python3 -I tools/protomotions/export_bank.py --jobs=4 --styles=Neutral,Angry ~/100STYLE/100STYLE banks
```

Ein Stil braucht auf einem Kern um die anderthalb Minuten, ohne `--styles` schreibt das Werkzeug alle 100. Was die
Bibliothek daraus macht, prüft `nebenan_bank_check`, gebaut wie `nebenan_track_check`:

```
cmake --build build-sim --target nebenan_bank_check
build-sim/bin/nebenan_bank_check banks/*.nbbank
```

Er vergleicht jedes Bild mit der Datei und mit einem zweiten Laden und gibt Speicher, Ladezeit, die Gelenke über ihren
Grenzen und die Füße je Bewegung aus. Auf 28 Stilen, die beim Bau nicht angefasst waren, kommt jedes Bild bitgleich
zurück, und ein zweites Laden rechnet jedes Merkmal bitgleich aus. Eine Bank braucht 433 Bytes je Bild, ein Stil mit
20 000 Bildern 8,7 MB, und lädt in rund 45 ms. Im Gehen steht ein Fuß rund zwei Drittel der Zeit, im Rennen rund die
Hälfte. 38,5 Prozent der Bilder führen ein Gelenk mehr als 5 Grad über die Grenzen der Figur, meist die Füße. Die
Zahlen je Stil stehen in der Roadmap bei F101 unter „R2, die Bank der Bewegungen“.

## Die Steuerung über die Bank (F101, Runde 257)

Mit `nbFigure_SetMotionBank` geht eine gesteuerte Figur nach einer Bank statt nach dem berechneten Gang der Bibliothek:
Alle 0,15 s sucht sie das Bild, dessen nächste Sekunde am besten dazu passt, wohin das Spiel sie mit `nbFigure_Steer`
steuert, geht über den Boden, wie die Wurzel der Aufnahme geht, und blendet beim Wechsel weich über. Noch ohne IK und
ohne Netz. Seit dem 13. Dezember 2026 sucht sie früher, wenn die Steuerung sich deutlich ändert, siehe „Früher
suchen, wenn die Steuerung sich ändert“. Was sie tut, misst `nebenan_match_check`:

```
cmake --build build-sim --target nebenan_match_check
build-sim/bin/nebenan_match_check --bank banks/Neutral.nbbank program 0.77 1.40
build-sim/bin/nebenan_match_check --bank banks/Neutral.nbbank random 6 30 7
build-sim/bin/nebenan_match_check --bank banks/Neutral.nbbank raw
build-sim/bin/nebenan_match_check --bank banks/Neutral.nbbank cost 32 10 1
```

Ohne `--bank` geht die Figur mit dem Gang, zum Vergleich. `program` nimmt Tempo für Gehen und Rennen, hier den Median
von FW und FR des Stils. `tools/measure/eval257.py` misst damit die Zeilen von Runde 257 über viele Bänke. Auf 12
Stilen, die beim Bau nicht angefasst waren, erreicht die Figur 56 von 58 Teilen des Programms in 1,2 s, liegt 0,087 m/s
neben dem Tempo, ihre stehenden Füße rutschen im Median 0,002 m/s mehr als in den Aufnahmen, und 32 Figuren kosten je
Schritt etwa so viel wie mit dem Gang. Die Zahlen stehen in der Roadmap bei F101 unter „R3, die Steuerung über die
Bank“.

## Training 5: Aufnahmen und Bewegungen nach den Bänken (F101, verkürzt)

R4 (Runde 258) verfehlte eine Zeile: Mit dem Netz von Training 4 fiel die Figur nach den Bänken beim Anhalten,
rückwärts und seitwärts 9-mal, mit dem Gang 19-mal. Das Netz folgt Aufnahmen, kennt aber die Wechsel der Steuerung
nicht. Training 5 lernt darum auch auf ihnen, verkürzt gegenüber R6: flacher Boden, ohne IK, von Grund auf ohne
Warmstart.

**Die Arme springen nicht mehr.** Bis hierher drehte `tools/mannequin/make_clip.py` Oberarm und Hand bei fast
gestrecktem oder leicht überstrecktem Ellbogen um bis zu 180° in einem Bild, weil die Ebene des Scharniers dort nicht
bestimmt ist (`LeanBack_FR`: 163 Bilder, `Angry_TR1`: 523). Die BVH-Dateien drehen kein Gelenk um mehr als 16 bis 37°
in 1/30 s. Training 4 und die Bänke lernten auf diesen Armen. Seitdem nimmt `limb_aheads` je Glied die Ebene, in der
es gebeugt ist, und lässt einen gestreckten Arm darin. Über die 30 Stile sinken die Bilder mit Sprüngen über 90° von
1591 auf 6, die Bank-Bewegungen von 804 auf 2; die übrigen stehen so in den BVH-Dateien (`LimpLeft_BR`, `Akimbo_SW`).

**Die Bewegungen** schreibt `training5.sh`, etwa eine halbe Stunde: die 30 Stile von Training 4 als Aufnahmen und je
Stil 8 Bewegungen von 60 s, zufällig nach seiner Bank gesteuert (`nebenan_match_check corpus`, Saaten 101 bis 130,
nicht die der Messungen), 480 Bewegungen, 33 904 s. Die sechs ungesehenen Stile von R4 bleiben draußen. Dann:

```
cd ~/ProtoMotions && source .venv/bin/activate
NEBENAN_SIM_LIBRARY=~/nebenan_train_self/libnebenan_sim.so python ~/Nebenan/tools/protomotions/sim/run.py \
  protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
  --experiment-path ~/Nebenan/tools/protomotions/mimic_match.py --experiment-name nebenan_mimic_t5s \
  --motion-file ~/nebenan_100style_bank_v2.pt --num-envs 1024 --batch-size 4096 --headless true
```

Unter WSL2 muss dabei ein `wsl.exe` verbunden bleiben, sonst fährt die VM herunter und das Training endet ohne
Meldung, auch unter `setsid nohup`.

**Der Geist geht den Knochen nach.** Wie auf `motion-matching-1` für die Schicht aus Clips geht der Geist einer Figur,
die nach einer Bank mit einem Netz ihrer Animation folgt, ihren Knochen über den Boden nach, mit einer Halbwertszeit
von 0,25 s (`NB_TRACK_PULL` in `figure_steer.c`, wie bei DReCon; seit Training 6 0,4 s mit einem Sicherheitsnetz,
siehe „Wiedereinstieg, Wendegrenze, Geist und Haltezeit“). R4 mit dem Netz von Training 4 auf den Bänken mit den neuen
Armen:

| | zufällig, nach den Bänken | zufällig, Gang | Programm, Bänke | Gang | Anhalten, rückwärts, seitwärts |
| --- | ---: | ---: | ---: | ---: | ---: |
| alte Arme (Runde 258) | 267 | 336 | 18 | 45 | 9 |
| neue Arme | 272 | 336 | 12 | 45 | 8 |
| neue Arme, Geist folgt | 196 | 336 | 12 | 45 | 5 |

Bitgleich bleibt alles, auch mit vier Threads. Die Arme waren also nicht der Grund der Stürze, der Abstand zwischen
Geist und Körper zum Teil schon.

**Stand:** Bis Epoche 1774 auf der milden Auswertung von ProtoMotions (zuletzt 264 der 480 Bewegungen verloren, 81 der
Aufnahmen und 183 nach den Bänken), seit dem 10. Dezember 2026 um 5:04 weiter vom eigenen Checkpoint mit
`mimic_match.py` als `nebenan_mimic_t5s`, die Epochen von dort an neu gezählt. In der strengen Auswertung verlor das
Netz bei Epoche 1 noch 346 der 480 Bewegungen (114 Aufnahmen, 232 nach den Bänken), bei Epoche 2000 279 (54, 225), bei
Epoche 8000 165 (21, 144).

**Zwischenmessungen mit R4.** Mit dem Netz eines Checkpoints, wie oben auf den Bänken mit den neuen Armen und mit dem
Geist, der den Knochen folgt, die 12 Stile und Saaten von R4 (`tools/measure/eval258.py`):

| | Training 4 | Epoche 1000 | Epoche 2000 | Epoche 8000 |
| --- | ---: | ---: | ---: | ---: |
| Stürze zufällig, nach den Bänken | 196 | 167 | 159 | **70** |
| Stürze zufällig, mit dem Gang | 336 | 288 | 240 | 204 |
| Stürze im Programm, nach den Bänken | 12 | 11 | 9 | **0** |
| Stürze im Programm, mit dem Gang | 45 | 14 | 11 | 5 |
| davon Anhalten, rückwärts, seitwärts | 5 | 4 | 4 | **0** |
| `OnPhoneLeft`, zufällig | 14 | 34 | 33 | 12 |

Mit Epoche 8000 halten alle Zeilen von R4: bitgleich, auch mit vier Threads; zufällig 70 Stürze nach den Bänken gegen
204 mit dem Gang; im Programm keiner nach den Bänken gegen 5, beim Anhalten, rückwärts und seitwärts keiner; die
Knochen im Mittel 0,193 m neben dem Ziel, mit dem Gang 0,179 m. Die Saaten und Stile von R4 sind damit dreimal
benutzt, nicht ausgesucht, jedes Mal der neueste Checkpoint; eine Bestätigung auf frischen Sätzen steht aus.

**`OnPhoneLeft`, ungesehen.** Mit Epoche 2000 fiel die Figur hier 33-mal statt 14-mal mit Training 4. In 29 der 33
Fälle stand sie, das Becken im Median 0,10 m neben dem Ziel, und nur die linke Hand blieb etwa 0,4 m unter dem Ohr;
die Bibliothek lässt die Figur fallen, wo ein einziger Knochen mehr als 0,5 m daneben liegt. Der linke Oberarm ist in
dem Stil fast immer um etwa 1,1 rad gehoben und der Ellbogen um 2,37 bis 2,55 rad gebeugt (Grenze 2,53). Im Training
ist der Ellbogen in 0,1 % der Bilder mehr als 2,34 rad gebeugt, und 69 % der Bilder von `OnPhoneLeft` liegen mehr als
0,3 rad von jeder Haltung des linken Arms im Training entfernt, bei den fünf anderen ungesehenen Stilen höchstens 1 %.
Keiner von 14 Stilen von 100STYLE mit erhobenen oder gebeugten Armen (`BeatChest`, `GracefulArms`, `Waving`,
`ArmsAboveHead`, `OnPhoneRight` und andere) deckt die Haltung ab. Mit Epoche 8000 fällt die Figur dort trotzdem nur
noch 12-mal.

**Arme aus dem Sturz herausgenommen, nicht eingebaut.** Zählen die Knochen der Arme beim Verlust nicht mit oder erst
ab 1 m (beides gleich), fällt die Figur mit Epoche 2000 zufällig 148- statt 159-mal und im Programm 4- statt 9-mal,
mit Epoche 8000 aber 77- statt 70-mal und im Programm 2- statt 0-mal; mit Training 4 203- statt 196-mal. Mit dem Gang
fällt die Figur mit Training 5 dann öfter (300 statt 240, 252 statt 204). Die Bibliothek bleibt darum, wie sie ist.

**Wo die Figur mit Epoche 8000 noch fällt.** Auf der frischen Saat 31, 12 zufällige Bewegungen von 30 s je Stil, 144
zusammen: 102 Stürze, 68 % beim Rennen, 72 % in den ersten 0,6 s nach einem Wechsel der Steuerung, in 70 % ein Fuß am
weitesten daneben, das Becken in 81 % weniger als 0,3 m. Rennen und um mehr als 135° gewendet fiel die Figur nach 14
von 24 solchen Wechseln, ohne Wechsel der Richtung fast nie. Dieselben Teile ohne Netz zeigen, was die Animation
verlangte: Nach dem Wechsel beschleunigte ihr Becken bis 17 m/s², ihre stehenden Füße rutschten bis 7 m/s, und die
Stürze stiegen mit der Beschleunigung, unter 4 m/s² nach 0,2 % der Wechsel, über 13 m/s² nach 57 %. In 100STYLE
bleibt ein rennendes Becken in 99 von 100 Bildern unter 7,7 m/s². Der Grund: Die Vorausschau, nach der die Bank sucht,
sollte die neue Geschwindigkeit mit einer Zeitkonstante von 0,1 s erreichen, gewendet aus 2,5 m/s am Anfang mit etwa
50 m/s², und die Suche ging in eine Aufnahme, die schon andersherum lief.

**Die Vorausschau bremst wie ein Läufer.** Seitdem ändert sich ihre Geschwindigkeit höchstens um 5 m/s², seit
Training 6 um 3 m/s² (`NB_MATCH_ACCEL` in `src/figure_match.c`, `MatchEaseTest`, siehe unten); kleine Änderungen folgen
weiter der Zeitkonstante, eine volle Wende im Rennen dauerte damit etwa eine Sekunde, mit 3 m/s² anderthalb.
Ausgesucht auf der Saat 31, bestätigt auf der Saat 41, Training 5, Epoche 8000:

| | Saat 31 | Saat 41 | R3 |
| --- | ---: | ---: | --- |
| bis dahin | 102 | 96 | hält, 55 von 56 Teilen in 1,2 s |
| höchstens 8 m/s² | 77 | | hält, 54 von 56 |
| **höchstens 5 m/s²** | **56** | **46** | hält, 54 von 56 |
| höchstens 3 m/s² | 46 | | hält, 54 von 56, ein Stil mit dem Rutschen an der Grenze |
| Zeitkonstante 0,25 s statt 0,1 | 78 | | verfehlt, 50 von 56 |

R4 mit der Grenze: bitgleich, auch mit vier Threads; zufällig 33 Stürze nach den Bänken gegen 204 mit dem Gang (vorher
70); im Programm 2 gegen 5 (vorher 0), beim Anhalten, rückwärts und seitwärts keiner. Die Bewegungen von Training 5
sind noch mit der Vorausschau von vorher aufgenommen. Eine Korrektur in `nbMatchFadeRotation`, die die Geschwindigkeit
des Versatzes nahe einer halben Drehung nicht mehr aus der Differenz zweier Rotationsvektoren nimmt (dort drehte ein
Arm bis 370 rad/s), änderte auf der Saat 31 nichts Messbares, 99 statt 102 Stürze, und ist nicht eingebaut.

**Neu aufgenommen und weiter trainiert.** Die 240 Bewegungen nach den Bänken sind seit dem 10. Dezember 2026 mit der
Grenze aufgenommen, mit denselben Saaten; keine verließ ihre Animation (`~/nebenan_100style_bank_v3.pt`). Training 5
lief darauf vom Checkpoint der Epoche 9964 weiter, als `nebenan_mimic_t5b` und nach einem Abbruch vom letzten
Checkpoint als `nebenan_mimic_t5c`, zusammen etwa 9100 Epochen, und wurde am 11. Dezember 2026 bei Epoche 7433 von
`nebenan_mimic_t5c` angehalten. In der strengen Auswertung verlor das Netz von den neuen Bewegungen nach den Bänken am
Anfang 79 der 240 (von den alten zuletzt 137), ab etwa Epoche 3800 von `nebenan_mimic_t5c` nur noch 45 bis 65, ohne
weiter zu fallen; von den Aufnahmen 4 bis 14. Beide Netze mit der Grenze, die 12 Stile von R4, je 12 zufällige
Bewegungen von 30 s auf den Saaten 51 und 41:

| Stürze zufällig, nach den Bänken | Epoche 8000, Bewegungen von vorher | Epoche 7000 von `nebenan_mimic_t5c` |
| --- | ---: | ---: |
| R4, Saat 11 | 33 | **24** |
| Saat 51, frisch | 47 | **41** |
| Saat 41 | 46 | 46 |

R4 mit Epoche 7000: bitgleich, auch mit vier Threads; zufällig 24 Stürze nach den Bänken gegen 168 mit dem Gang; im
Programm aber 3 nach den Bänken gegen 2 mit dem Gang, einer davon beim Anhalten. Damit verfehlt R4 diese Zeile. Alle
drei kommen von `Angry`, je einer im Stehen, im Gehen und beim Anhalten; die übrigen elf Stile fallen im Programm
nicht. Die Knochen liegen im Mittel 0,174 m neben dem Ziel, mit dem Gang 0,163 m. Das Netz folgt auch dem Gang besser,
im Programm fällt die Figur damit 2- statt 5-mal. Weiteres Training auf denselben Bewegungen brachte zufällig etwa 12 %
weniger Stürze. Die meisten übrigen kommen von `Zombie` (15 bis 16 je Saat; auf der Saat 31 verlor die Figur dort
meist den rechten Arm), `Drunk` (8 bis 12) und `Angry` (5 bis 8).

## Runde 261: Training 5 auf frischen Sätzen

Die Runden 259 und 260 wurden nicht mit dem Netz gemessen: Ihre Zeilen der Steuerung ohne Netz verfehlten je eine
Zeile, und der Nutzer entschied beide Male, erst zu verbessern. Seitdem dreht die Steuerung über die Bank eine Figur um
ihren stehenden Fuß (`nbMatchPivot`), geht in der Aufnahme, die spielt, nicht um eine halbe Sekunde oder weniger zurück
(`NB_MATCH_REWIND`) und kommt aus dem Stand leichter in Gang (`NB_MATCH_START`). Die Regel steht in
`docs/Regeln/RULE261.txt`: dieselben Zeilen wie R4, mit dem Netz von Training 5, auf zwölf Stilen, die keine Runde je
benutzt hat und kein Netz gesehen hat, und der Saat 83; dazu die Zeilen der Steuerung von R3, ohne Netz, die in der
Cloud laufen. Auf dem PC, in Ubuntu (WSL2), mit einem Checkpoint, der vor dem ersten Lauf feststeht; danach wird auf
diesen Sätzen kein anderer gemessen:

```
cd ~/Nebenan && git fetch origin && git checkout active-ragdoll-258 && git pull
cmake -S . -B build-sim -DCMAKE_BUILD_TYPE=Release -DNEBENAN_PROTOMOTIONS_SIM=ON -DNEBENAN_TESTS=OFF \
  -DNEBENAN_BENCHMARK=OFF -DNEBENAN_DEMO=OFF
cmake --build build-sim --target nebenan_match_check
mkdir -p ~/r261 && ls -la ~/ProtoMotions/results/nebenan_mimic_t5s/ | tee ~/r261/checkpoint.txt
cd ~/ProtoMotions && source .venv/bin/activate
python ~/Nebenan/tools/protomotions/sim/run.py ~/Nebenan/tools/protomotions/export_tracker.py \
  --checkpoint results/nebenan_mimic_t5s/last.ckpt --out ~/r261/tracker.bin --check 0
cd ~/Nebenan
STYLES=WalkingStickLeft,OnToesBentForward,HighKnees,Robot,Roadrunner,Quail,Morris,SlideFeet
STYLES=$STYLES,DragLeftLeg,DragRightLeg,Cat,Lunge
~/ProtoMotions/.venv/bin/python -I tools/protomotions/export_bank.py --jobs=12 --styles=$STYLES ~/100STYLE/100STYLE \
  ~/r261/banks
~/ProtoMotions/.venv/bin/python -I tools/measure/eval261.py build-sim/bin/nebenan_match_check ~/r261/tracker.bin \
  ~/r261/banks/*.nbbank | tee ~/r261/result.txt
```

`build-sim` ist ein eigener Ordner; die Bibliothek, die ein laufendes Training geladen hat, wird nicht angefasst.
Gebraucht werden `~/r261/result.txt` und `~/r261/checkpoint.txt`.

## Hände, Füße und Haltezeit hinter dem Netz

Nach `tracking-v4-astra`, einem lokalen Branch des Nutzers vom 11. Dezember 2026 (Commit 42eca38 auf 6de383e). Dort
half Astra dem Netz von `nebenan_mimic_match3`, Aufnahmen zu folgen, mit vier Mitteln: das Netz ein zweites Mal
seitenverkehrt gerechnet und beide Entscheidungen gemittelt, eine Rückkopplung auf die Ziele der Gelenke, Hand und Fuß
über ihre Glieder und das Mittel mehrerer Checkpoints. Nach den Bänken gemessen, mit dem Netz von Training 5
(`nebenan_mimic_t5c`) auf den 12 Bänken von R4, je Saat und Stil 12 zufällig gesteuerte Bewegungen von 30 s;
ausgesucht auf den Saaten 31 und 67, bestätigt auf 73, 79 und 89. Übernommen sind zwei:

- **Hand und Fuß.** Folgt eine Figur ihrer Animation, drehen Schulter und Ellbogen ihre Ziele ein wenig so, dass die
  Hand näher an ihre Stelle in der Animation kommt, Hüfte und Knie ebenso für den Fuß (`nbTrackReachTurn` in
  `src/figure_track.c`, `NB_TRACK_REACH_HAND` 0,8 und `NB_TRACK_REACH_FOOT` 0,45 wie bei Astra). Höchstens 0,26 rad je
  Gelenk und Entscheidung; Federn und Drehmomente bleiben. Eine Figur, die einer Aufnahme folgt
  (`nbFigure_TrackMotion`), bleibt ohne; Astra maß es dort mit `nebenan_mimic_match3`: im Mittel 5,23 statt 5,84 cm.
  Seit dem 29. Dezember 2026 nur noch die Hand: Netze nach dem Rezept von 8d stürzen ohne das Nachgreifen der Beine
  seltener.
- **Die Haltezeit.** Die Figur fällt erst, wo ein Knochen 0,2 s (seit Training 6 0,3 s) lang mehr als 0,5 m von dort
  liegt, wohin das Netz ihn schickte, sofort, wo das Becken mehr als 0,5 m oder ein Knochen mehr als 0,75 m
  danebenliegt (`nbTrackLost`, `NB_TRACK_HOLD`, `NB_TRACK_FAR`). Diese ist nicht von Astra.

Dazu `average_trackers.py`, das Mittel der Netze mehrerer Checkpoints als eine Datei für die Bibliothek, hier aus den
Epochen 5000, 6000, 7000 und 7433:

```
python3 tools/protomotions/average_trackers.py ~/tracker_avg.bin e5000.bin e6000.bin e7000.bin last.bin
```

| Saaten 79 und 89, 144 min | Stürze | Tempo daneben | Richtung daneben | Rutschen | Abstand im Mittel | weitester Knochen |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| bis dahin, Epoche 7433 | 123 | 0,31 m/s | 8,6° | 0,075 m/s | 0,172 m | 0,50 m |
| Mittel der vier Netze, Hand und Fuß | 69 | 0,27 m/s | 8,1° | 0,072 m/s | 0,160 m | 0,50 m |
| **dazu die Haltezeit** | **35** | **0,25 m/s** | **7,9°** | 0,073 m/s | 0,162 m | 0,74 m |

Auf den Saaten 67 und 73: bis dahin 118 Stürze, das Mittel allein 103, Hand und Fuß allein 110, beides 86. Bitgleich
blieb alles, auch mit vier Threads; die Bibliothek gibt auf den Saaten 79 und 89 Bit für Bit dieselben Ausgaben wie der
Versuchsbau, in dem die Mittel ausgesucht wurden. Im festen Programm von R4 fällt die Figur mit dem Mittel der Netze
nach den Bänken nicht, mit dem Gang einmal beim Anhalten. Die Haltezeit ändert, was als Sturz zählt: Für höchstens
0,2 s kann eine Hand oder ein Fuß bis 0,75 m danebenliegen, ob man das sieht, ist nicht geprüft.

Nicht übernommen: das seitenverkehrte Netz (es rechnet das Netz zweimal, 0,5 bis 0,9 ms mehr je Entscheidung und
Figur, und hatte auf den Saaten 67 und 73 mit beidem 91 statt 86 Stürze), die Rückkopplung (auf der Saat 31 88 Stürze
wie bis dahin, mit den anderen Mitteln mehr), andere Stärken für Hand und Fuß (0,4 und 1,6, 0,25 und 0,9: nicht
besser) und ein Geist, der den Knochen mit 0,15 statt 0,25 s nachgeht (`NB_TRACK_PULL`): mit der Haltezeit 17 statt 35
Stürze auf den Saaten 79 und 89, aber die Richtung 8,5 statt 7,9° daneben und die Füße 0,077 statt 0,073 m/s; das ist
mit dem nächsten Training noch einmal zu messen. Unit-Tests: `TrackLostTest` und `TrackReachTest`, die Prüfsumme von
`TrackAnimationTest` ist neu.

## Rumpf und Arme folgen den Winkeln der Animation

Nach `tracking-v4-astra` vom 12. Dezember 2026 (Commit 36844f8). Astras Rückkopplung für Aufnahmen hat drei Teile:
Das Netz sieht seine Fehler größer, als sie sind; die Ziele der Gelenke von Rumpf und Armen drehen sich zu den Winkeln
der Aufnahme; die der Beine ebenso. Nach den Bänken hatte sie am 11. Dezember als Ganzes nichts gebracht, siehe oben,
dort aber nur nach Stürzen beurteilt. Jetzt jeder Teil für sich, mit Händen, Füßen und Haltezeit von oben, dem Mittel
der Netze von Training 5 und den 12 Bänken von R4, je Saat und Stil 12 gesteuerte Bewegungen von 30 s; einmal zufällig
gesteuert wie bisher (`random`) und einmal wie von einem Spieler mit Gamepad (`pad`, neu in `nebenan_match_check`: die
Figur blickt, wohin sie geht, hält einen Weg 2 bis 8 s, biegt ihn oft, wechselt ihn in der Hälfte der Teile um
höchstens 45° und in zwei von zehn um 120 bis 180°). Ausgesucht auf den Saaten 31 und 67:

| Saaten 31 und 67, 144 min je Steuerung | Stürze zufällig | Stürze Gamepad | Abstand im Mittel | Rutschen |
| --- | ---: | ---: | ---: | ---: |
| bis dahin | 28 | 34 | 0,160 / 0,172 m | 0,076 / 0,115 m/s |
| ganze Rückkopplung | 36 | 52 | 0,142 / 0,151 m | 0,090 / 0,134 m/s |
| nur die größeren Fehler für das Netz | 40 | 37 | 0,152 / 0,159 m | 0,090 / 0,133 m/s |
| nur die Ziele, alle Gelenke | 27 | 38 | 0,149 / 0,161 m | 0,075 / 0,116 m/s |
| nur die Ziele, Rumpf und Arme | 36 | 31 | 0,151 / 0,163 m | 0,075 / 0,116 m/s |

Abstand und Rutschen zufällig / Gamepad. Die größeren Fehler lassen die Füße rutschen und die Figur öfter fallen, die
Ziele der Beine ließen sie auf vier weiteren Saaten unter dem Gamepad öfter fallen (95 statt 71). Übernommen ist der
dritte Teil ohne die Beine: Folgt eine Figur ihrer Animation, drehen die Gelenke von Bauch bis Kopf ihr Ziel um 0,15
und die der Arme um 0,75 dessen, was das Gelenk vom Winkel der Animation entfernt ist, höchstens um 0,25 rad
(`nbTrackFollowTurn`, `NB_TRACK_FOLLOW_TRUNK`, `NB_TRACK_FOLLOW_ARM`); ganz, wo kein Knochen weiter als 0,16 m von der
Animation liegt, jetzt oder drei Entscheidungen später, gar nicht ab 0,36 m, und über eine halbe Sekunde wieder
(`nbTrackFollowWeight`). Werte wie bei Astra. Auf acht Saaten, auf denen nichts ausgesucht wurde (79, 89, 103, 113,
127, 131, 137, 139), 576 min je Steuerung:

| | Stürze zufällig | Stürze Gamepad | Abstand im Mittel |
| --- | ---: | ---: | ---: |
| bis dahin | 106 | 143 | 0,159 / 0,173 m |
| **Rumpf und Arme** | 96 | 150 | **0,150 / 0,164 m** |

Der Abstand ist auf jeder der acht Saaten und in beiden Steuerungen kleiner, um 8 bis 10 mm. Die Stürze sind gleich:
zusammen 246 statt 249, je Saat einmal mehr und einmal weniger (unter dem Gamepad auf den ersten vier Saaten 82 statt
71, auf den zweiten vier 68 statt 72). Tempo, Richtung und Rutschen bleiben. Bitgleich blieb alles, auch mit vier
Threads; die Bibliothek gibt auf den Saaten 79 bis 113 Bit für Bit dieselben Ausgaben wie der Versuchsbau, im festen
Programm von R4 fällt die Figur nach den Bänken nicht. Die doppelten Anteile für Rumpf und Arme brachten auf den Saaten
31 und 67 noch 2 mm und sind nicht übernommen, das seitenverkehrte Netz auch hier nicht (auf den Saaten 31 und 67 30 statt 28 Stürze
zufällig und 42 statt 34 unter dem Gamepad, 5 mm näher). Eine Figur, die einer Aufnahme folgt (`nbFigure_TrackMotion`), bleibt ohne.
Unit-Tests: `TrackFollowTest`, die Prüfsumme von `TrackAnimationTest` ist neu.

Was der Gamepad-Lauf sonst zeigt, über sechs Saaten und 36 min je Stil vor dieser Änderung: 75 von 105 Stürzen in
`Angry`, `Drunk` und `Zombie`, 80 von 105 im Rennen; in `Neutral`, `Old`, `Crouched`, `BentKnees`, `Proud` und
`LeanLeft` zusammen 7 in 216 min. Nicht geholfen hat, die Bank mit den Füßen oder dem Tempo des simulierten Körpers
suchen zu lassen (62 Stürze bis dahin, 68 und 63 damit, Saaten 79 bis 113).

## Training 6: schwere Wechsel, kurze Stücke, ein Kritiker mit Vorausschau, Stöße (F103)

Nach den Messungen mit Training 5 fiel die Figur vor allem kurz nach einem Wechsel der Steuerung, meist beim Rennen und
bei Wenden um mehr als 135°. Training 6 setzt dort an, als Warmstart von Training 5 (`nebenan_mimic_t5c`, Epoche
7433), mit vier Punkten aus F103:

- **B7, schwere Wechsel.** `nebenan_match_check corpus DIR COUNT SECONDS SEED hard` steuert in Teilen von 0,6 bis 2,5 s
  dorthin, wo die Figur fiel: in drei von zehn eine Wende von 120 bis 180° im Rennen, in einer eine von 60 bis 120°, in
  zwei ein kurzes Stehen zum Antreten, in zwei Gehen oder Rennen in beliebiger Richtung, in zwei seitlich oder
  rückwärts mit gehaltener Blickrichtung.
- **B3, kurze Stücke.** `cut_motions.py` schneidet jede Bewegung in Stücke von 10 s, die sich um 1 s überlappen.
  Seit dem 17. Dezember 2026 sind die Stücke einer Bewegung gleich lang (höchstens 10 s) und gleichmäßig verteilt,
  bei gleich vielen Stücken: Bis dahin endete das letzte mit der Bewegung und überlappte das vorletzte um bis zu 9 s,
  so lagen in den Daten von 8d 13,9 % der Zeit der Stile und 14,2 % der Bänke doppelt, jetzt 9,5 und 9,1 % (CrowdDNA
  3,6 und 0,4 %); 327 Stichproben sind Bild für Bild ihre Bewegung.
  ProtoMotions gewichtet ganze Bewegungen danach, ob seine Auswertung sie hielt; in Stücken trifft das die schweren
  Stellen statt einer ganzen Minute.
- **B6, der Kritiker sieht voraus.** `mimic_match6.py` lässt die Vorlage 1/3, 2/3 und 1 s voraus veröffentlichen; der
  Kritiker liest sie ohne Geschwindigkeiten (`critic_future_poses`, 1026 Zahlen), das Netz wie bisher nur die nächste
  Entscheidung. `widen_critic.py` macht einen Checkpoint von `mimic_match.py` dafür bereit: Die erste Schicht des
  Kritikers bekommt Spalten aus Nullen, er urteilt am Anfang wie vorher.
- **B2, leichte Stöße** alle 2 bis 5 s, bis 0,3 m/s quer, 0,1 m/s nach oben und 0,3 rad/s um jede Achse; dazu
  **B4, Erkundung je Bewegung** (`StdMode.PER_MOTION`). Für die Bibliothek ändert beides nichts: `export_tracker.py`
  nimmt nur das Netz des Mittelwerts mit denselben Eingaben wie bisher.

**Die Bewegungen** schreibt `training6.sh`, etwa eine Stunde: die Aufnahmen und Bänke von Training 5 (`make_clip.py` und
`export_bank.py` sind seitdem gleich), je Stil 8 Bewegungen von 60 s wie in Training 5 (Saaten 101 bis 130), jetzt mit
der Steuerung von heute (Drehung um den stehenden Fuß, leichteres Antreten), und 4 von 60 s mit schweren Wechseln
(Saaten 201 bis 230); keine verließ ihre Animation. Zusammen 4784 Stücke, 2264 aus den Aufnahmen und 2520 nach den
Bänken, 47 674 s mit den Überlappungen. Dann:

```
cd ~/ProtoMotions && source .venv/bin/activate
python -I ~/Nebenan/tools/protomotions/widen_critic.py results/nebenan_mimic_t5c/last.ckpt ~/t6/t5c_last_wide.ckpt 1026
NEBENAN_SIM_LIBRARY=~/nebenan_train_self/libnebenan_sim.so python ~/Nebenan/tools/protomotions/sim/run.py \
  protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
  --experiment-path ~/Nebenan/tools/protomotions/mimic_match6.py --experiment-name nebenan_mimic_t6 \
  --checkpoint ~/t6/t5c_last_wide.ckpt \
  --motion-file ~/nebenan_t6.pt --num-envs 1024 --batch-size 4096 --headless true
```

`mimic_match6.py` schreibt die strenge Auswertung von `mimic_match.py` selbst aus, weil ProtoMotions eine Kopie der
Experimentdatei aus seinem Ordner der Ergebnisse lädt, in dem `mimic_match.py` fehlt.

**Stand:** gestartet am 11. Dezember 2026 um 20:29, rund 800 Epochen in der Stunde auf der RTX 4070 SUPER, die
Grafikkarte mit 11,9 von 12 GB belegt (Training 5: 6,3 GB). In der ersten strengen Auswertung, gleich nach dem Laden,
verlor das Netz 336 der 4784 Stücke, 19 aus den Aufnahmen und 317 nach den Bänken. Die Zahlen sind mit denen von
Training 5 nicht vergleichbar, weil jedes Stück höchstens 10 s lang ist statt bis 60 s.

**Verlauf:** Am 12. Dezember um 04:29 beendete ein Neustart von Windows Update den Lauf bei Epoche 6259. Fortgesetzt
ist er seit 06:42 unter seinem eigenen Namen vom Stand von 04:29 (Epoche 6260), mit Optimierern, Normierung der
Belohnung und den Gewichten der Stücke. Wer einen Lauf fortsetzt, startet ihn mit demselben `--experiment-name` noch
einmal: Ein neuer Name mit `--checkpoint` lädt nur die Gewichte, und das Netz wurde so in 1100 Epochen schlechter (41
bis 45 verlorene Stücke nach den Bänken davor, 82 bis 169 danach; der Versuch `nebenan_mimic_t6b` ist verworfen). Die
strenge Auswertung: 317 verlorene Stücke nach den Bänken in Epoche 1, 245 in 1200, 143 in 3000, 41 bis 45 um 6000, 29
bis 38 von 6800 bis 8000; aus den Aufnahmen 4 bis 9.

**Gemessen** mit der Bibliothek von `tracker-reach-hold` wie oben, 12 zufällig gesteuerte Bewegungen von 30 s je Stil
und Saat, Stürze:

| | Training 5, Mittel aus 4 | Training 6, Epoche 3000 | Epoche 8000 | Mittel aus 6000, 7000, 8000 |
| --- | ---: | ---: | ---: | ---: |
| Stile von R4, Saaten 79 und 89 | 35 | 37 | 13 | **10** |
| ungesehene Stile von Runde 261, Saat 97 | 15 | 16 (Mittel aus 2000, 3000) | | **7** |

Bitgleich 12 von 12, im festen Programm von R4 kein Sturz nach den Bänken, der fernste Knochen im Mittel 0,159 statt
0,162 m. Mit der Bibliothek dieses Stands (Rumpf und Arme, siehe oben) auf den acht Saaten 79 bis 139, 576 min je
Steuerung, das Mittel aus 6000, 7000 und 8000 gegen das Mittel von Training 5:

| | Stürze zufällig | Stürze Gamepad | Abstand im Mittel | Tempo daneben, Gamepad |
| --- | ---: | ---: | ---: | ---: |
| Training 5 | 96 | 150 | 0,150 / 0,164 m | 0,39 m/s |
| **Training 6** | **33** | **53** | 0,150 / 0,172 m | 0,43 m/s |

Zwei Drittel weniger Stürze in beiden Steuerungen und auf jeder Saat. Unter dem Gamepad liegt der fernste Knochen 7 mm
weiter und das Tempo 0,04 m/s weiter daneben, die Richtung 5,0 statt 5,5° näher; ob das daher kommt, dass die Figur
dort jetzt weiterrennt, wo sie vorher fiel, ist nicht geprüft. Von den 53 Stürzen unter dem Gamepad sind 21 in
`Drunk`, 11 in `Angry`, 9 in `OnPhoneLeft`, 8 in `Zombie`, je 2 in `March` und `WideLegs`, keiner in den anderen sechs
Stilen.

## Wiedereinstieg, Wendegrenze, Geist und Haltezeit

Mit dem Netz von Training 6 fiel die Figur fast nur noch an zwei Stellen: gleich wieder nach dem Aufstehen, und eine
halbe bis anderthalb Sekunden nach einem Wechsel der Steuerung, meist im Rennen. Fünf Agenten suchten je eine Richtung,
mit eigenen Schaltern im Test-Build, ausgesucht auf den Saaten 31, 67, 41 und 53; ein zweiter Agent prüfte jeweils Code
und Zahlen nach. Eingebaut auf `tracker-fresh-ghost`:

- **Wiedereinstieg vom Körper aus.** Wo eine Figur nach der Bank anfängt, oder wieder, nachdem sie aufstand oder einen
  Clip spielte, sucht die Bank ihr erstes Bild nach den Füßen und dem Tempo, die die Figur hat (`nbMatchOwnFeatures` in
  `src/figure_match.c`, `MatchFreshTest`), nicht mehr nach dem Bild, das sie zuletzt spielte. Das war nach einem Sturz
  meist eines im Rennen, und die Animation lief im Mittel mit 1,2 m/s los, während der Körper gerade stand. Beim Start
  des Folgens zählen die Füße dort, wo sie vor dem Anheben um 5 cm standen (`nbTrackStartLift`). Ohne diese Suche läuft
  die Figur in `MatchFreshTest` in einer halben Sekunde 1,45 m los, mit ihr steht sie.
- **Wendegrenze 3 statt 5 m/s²** (`NB_MATCH_ACCEL`). Die Animation allein läuft an und korrigiert so schnell wie
  vorher; eine Wende im Rennen dauert etwa 0,15 s länger, Anhalten 0,07 bis 0,1 s, Anlaufen rückwärts und seitwärts
  0,13 bis 0,2 s. Formen der Grenze nur fürs Bremsen, nach dem Tempo oder auf dem Ruck waren nicht besser.
- **Der Geist geht den Knochen mit 0,4 statt 0,25 s nach,** mit 0,1 s, solange der fernste Knochen mehr als 0,3 m
  danebenliegt, voll ab 0,45 m (`NB_TRACK_PULL`, `NB_TRACK_PULL_SHORT` in `src/figure_steer.c`, `nbTrackPullWeight` in
  `src/figure_track.c`, `TrackPullTest`). Allein, ohne das Sicherheitsnetz, fiel die Figur öfter.
- **Haltezeit 0,3 statt 0,2 s** (`NB_TRACK_HOLD`, `TrackLostTest`). Das ändert, was als Sturz zählt: Für höchstens 0,3 s
  kann eine Hand oder ein Fuß bis 0,75 m danebenliegen.
- **Ein Fehler:** Eine Figur, die schon nach der Bank ging und dann einem Netz übergeben wurde, suchte in diesem Update
  ein zweites Mal frisch; jetzt nicht mehr. Die Messungen ändert das nicht.

Auf den acht Saaten 79 bis 139, mit dem Netz von Training 6 (Mittel der Epochen 6000, 7000 und 8000), 576 min je
Steuerung, zwölf Stile von R4:

| | Stürze Gamepad | Stürze zufällig | gleich nach dem Aufstehen | Tempo daneben (Gamepad / zufällig) |
| --- | ---: | ---: | ---: | ---: |
| bis dahin | 53 | 33 | 14 | 0,43 / 0,23 m/s |
| Wiedereinstieg, Grenze 3 | 16 | 22 | 1 | 0,43 / 0,23 m/s |
| Wiedereinstieg, Grenze 3,5 | 17 | 22 | | 0,43 / 0,23 m/s |
| dazu Geist 0,4 s | 18 | 25 | | 0,39 / 0,21 m/s |
| dazu Geist 0,4 s mit Sicherheitsnetz | 13 | 7 | | 0,39 / 0,21 m/s |
| Wiedereinstieg, Grenze 3, Haltezeit 0,3 s | 5 | 14 | | 0,43 / 0,23 m/s |
| **alles, Grenze 3** | **5** | **5** | 0 | 0,39 / 0,21 m/s |
| alles, Grenze 3,5 | 6 | 12 | 0 | 0,39 / 0,21 m/s |

Der fernste Knochen liegt in allen Zeilen im Mittel 0,17 / 0,15 m daneben, die Richtung bei Gamepad 4,4 statt 5,0°. Das
Sicherheitsnetz senkt die Zahl der Stürze zum Teil von selbst, weil der Geist zum Körper rückt; dass Tempo und Richtung
dabei genauer werden, spricht für einen echten Gewinn. Ein Test eines der Agenten wirft die Figur alle 2,5 s um: Bis
dahin fiel sie nach 43 von 348 Aufstehern innerhalb einer Sekunde wieder, mit Wiedereinstieg und Grenze 3 nach 4 von
337.

Die eingebaute Bibliothek lieferte dieselben Läufe wie der Test-Build mit denselben Werten, bitgleich, auch mit vier
Threads. Danach fand ein Gegenleser, dass der Wiedereinstieg beim Start des Folgens die Füße 5 cm zu hoch maß: Die
Bibliothek hebt die Knochen dann an, wie das Training seine Figuren, und die Suche lief schon mit angehobenen Knochen.
Behoben mit `nbTrackStartLift`, gemessen auf den acht Saaten und auf acht weiteren, 149 bis 181:

| 16 Saaten, 1152 min je Steuerung | Stürze Gamepad | Stürze zufällig |
| --- | ---: | ---: |
| bis dahin | 91 | 56 |
| alles, Füße 5 cm zu hoch | 13 | 17 |
| **alles, so eingebaut** | **10** | **18** |

Tempo, Richtung und Abstand der Knochen gleich in beiden Zeilen. Im festen Programm von R4 fällt die Figur nach keiner
der zwölf Bänke, bitgleich auch mit vier Threads. R3 (`eval257.py`, die Bank ohne Netz auf den zwölf frischen Stilen)
hält in jeder Zeile: 59 von 60 Teilen sprechen in 1,2 s an, das Tempo liegt 0,086 m/s daneben, die Füße rutschen nicht
mehr als in den Aufnahmen, der stärkste Ruck 50,6 m/s², im Mittel 32,8. 281 Unit-Tests; neue Prüfsummen in
`MatchFigureTest` und `TrackAnimationTest`.

Nicht eingebaut: Die Bank sucht dauerhaft mit den Füßen des Körpers (62 gegen 68 und 63 Stürze auf den Saaten 79 bis
113), das Tempo begrenzt auf das, was die Bank eines Stils enthält (der fernste Knochen in `Drunk` 0,16 statt 0,20 m,
aber das Tempo 0,54 statt 0,40 m/s daneben), 0,3 s Stillstand nach dem Aufstehen (0,4 s später ansprechbar), teurere
unruhige Aufnahmen in der Suche, längeres Überblenden und seltenere Sprünge (kein Beleg).

**Training 6 bis Epoche 10000.** Angehalten am 12. Dezember um 13:21. Mit Wiedereinstieg und Grenze 3 auf denselben
acht Saaten:

| Netz | Stürze Gamepad | Stürze zufällig | fernster Knochen |
| --- | ---: | ---: | ---: |
| Mittel aus 6000, 7000, 8000 | 16 | 22 | 0,169 / 0,148 m |
| Epoche 9000 | 16 | 24 | 0,165 / 0,144 m |
| Mittel aus 7000, 8000, 9000 | 20 | 18 | 0,166 / 0,143 m |
| Mittel aus 8000, 9000 | 20 | 15 | 0,166 / 0,143 m |

Gleich viele Stürze, die Knochen 3 bis 5 mm näher. Epoche 10000 ist nicht gemessen.

**Treffer.** In der Demo fiel eine Figur, die das Netz führte, von einem Treffer ab 50 N s sofort als Ragdoll, und einer
darunter tat ihr nichts: `nbFigure_ApplyHit` behandelte sie wie eine Figur, die animiert steht, deren Knochen der
Treffer nicht erreicht, und ließ sie ab dem Impuls für einen Niederschlag fallen. Seitdem verteilt sich jeder Treffer
über ihre Knochen wie bei einer Ragdoll (`nbSpreadHit`), und das Netz fängt ihn ab, oder die Figur fällt nach der Regel
von `nbTrackLost`; Trümmer und Explosionen stoßen ihre Knochen ohnehin schon in Box3D (`TrackHitTest`). Ein Treffer auf
die Brust alle 3 s, solange die Figur seit mindestens 1 s folgt, Gamepad, Neutral, Old, Proud und Angry auf den Saaten
31 und 67, Anteil der Treffer, nach denen sie innerhalb von 1,5 s fiel: 20 und 40 N s 1 von 1051, 50 N s 1 %, 60 N s 5
%, 80 N s 33 %, 120 N s 98 %. Ein Stoß mit dem ganzen Impuls auf der Brust allein (`NB_DIAG_PUSH` im Test-Build) warf
sie öfter um: 40 N s 2 %, 60 N s 28 %, 80 N s 94 %; Training 5 war dort nicht schlechter. Das Training beendet eine
Episode schon bei 0,5 m, die Bibliothek lässt bis 0,75 m und 0,3 s zu; das Netz hat also nie geübt, von dort
zurückzukommen, und nur leichte Stöße gekannt.

## Training 7: Bewegungen der heutigen Steuerung, späteres Ende, kräftigere Stöße

Warmstart von Training 6, Epoche 10000, am 12. Dezember 2026 um 15:08 gestartet (`nebenan_mimic_t7`). Drei Änderungen:

- **Die Bewegungen nach den Bänken neu,** mit der Bibliothek von `tracker-fresh-ghost` (Wiedereinstieg vom Körper,
  Wendegrenze 3 m/s²): je Stil 4 Bewegungen von 60 s zufällig gesteuert (Saaten 301 bis 330), 4 mit schweren Wechseln
  (401 bis 430) und 4, wie ein Spieler mit einem Gamepad steuert (`nebenan_match_check corpus DIR COUNT SECONDS SEED
  pad`, neu, 501 bis 530). Keine verließ ihre Animation. Zufällig steht die Figur 27 % der Zeit, geht 24 %, rennt 27 %
  und geht 22 % seitlich oder rückwärts; mit den schweren Wechseln rennt sie 53 %, mit dem Gamepad 56 %. Zusammen mit
  den Aufnahmen wieder 4784 Stücke, 2264 und 2520 (`training7.sh`).
- **Eine Übung endet erst bei 0,75 m** statt 0,5 m (`mimic_match7.py`), so weit, wie die Bibliothek eine Figur gehen
  lässt; das Netz soll lernen, von dort zurückzukommen. Die strenge Auswertung zählt eine Bewegung weiter bei 0,5 m als
  verloren, vergleichbar mit Training 5 und 6.
- **Kräftigere Stöße** nach MetaTron: alle 1,5 bis 4 s bis 0,5 m/s quer, 0,15 m/s nach oben und 0,4 rad/s um jede Achse,
  statt 0,3 m/s alle 2 bis 5 s.

Training 6 lernte die Erkundung je Bewegung, 4784 Zeilen, die zu den Bewegungen von Training 6 gehören; ProtoMotions
weist sie für eine andere Datei ab. `shared_std.py` macht daraus eine gemeinsame, das Mittel der Zeilen (−2,90, die
Zeilen lagen zwischen −2,92 und −2,84), und jede neue Bewegung beginnt damit. Dann:

```
cd ~/Nebenan && bash tools/protomotions/training7.sh
cd ~/ProtoMotions && source .venv/bin/activate
python -I ~/Nebenan/tools/protomotions/shared_std.py results/nebenan_mimic_t6/epoch_10000.ckpt ~/t7/t6_10000_shared.ckpt
NEBENAN_SIM_LIBRARY=~/nebenan_train_self/libnebenan_sim.so python ~/Nebenan/tools/protomotions/sim/run.py \
  protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
  --experiment-path ~/Nebenan/tools/protomotions/mimic_match7.py --experiment-name nebenan_mimic_t7 \
  --checkpoint ~/t7/t6_10000_shared.ckpt \
  --motion-file ~/nebenan_t7.pt --num-envs 1024 --batch-size 4096 --headless true
```

Ein Probelauf über drei Epochen lief sauber; die gespeicherte Konfiguration hat die Grenze 0,75 und die Stöße wie oben.
**Angehalten am 12. Dezember 2026 um 17:32 bei Epoche 1690,** nach zweieinhalb Stunden, weil die Figur mit dem Netz
öfter fiel als mit Training 6. Gemessen bei Epoche 1000 mit der Bibliothek von „Wiedereinstieg, Wendegrenze, Geist und
Haltezeit“ auf den acht Saaten 149 bis 181, 288 Minuten je Steuerung, ein einzelner Checkpoint gegen das Mittel der
Epochen 6000 bis 8000 von Training 6:

| | Stürze Gamepad | Stürze zufällig | fernster Knochen (Gamepad / zufällig) |
|---|---:|---:|---:|
| Training 6, Mittel | 6 | 7 | 17,3 / 15,0 cm |
| Training 7, Epoche 1000 | 18 | 20 | 17,0 / 15,6 cm |

Treffer auf die Brust (`NB_DIAG_PUSH`, Neutral, Old, Proud und Angry, zwei Saaten): bei 50, 60, 80, 100 und 120 N·s fiel
die Figur nach 1, 4, 30, 75 und 98 % der Treffer, mit Training 6 nach 1, 5, 33, 83 und 98 %. Die strenge Auswertung im
Training verlor von 4784 Stücken 46 beim Start, 304 bei Epoche 1000 und 286 bei Epoche 1400, auch von den Aufnahmen (5,
63, 79), die sich nicht geändert hatten.

Vermutet, nicht belegt: die Grenze von 0,75 m. Das Training beendet eine Episode erst dort, gleich wie lange ein Knochen
zwischen 0,5 und 0,75 m liegt; die Bibliothek zählt einen Sturz, wenn ein Knochen 0,3 s über 0,5 m liegt, sofort beim
Ankerknochen über 0,5 m und bei jedem Knochen über 0,75 m (`nbTrackLost`). Im Training durfte das Netz also, was im
Spiel ein Sturz ist. Dazu sieht es dort kaum, wie weit es weg ist: seine Eingaben werden bei fünf Streuungen gekappt,
beim Becken sind das 0,35 bis 0,57 m. `mimic_match8.py` hat dieselbe Grenze und dieselben Stöße geerbt; vor seinem Start
ist zu entscheiden, ob es die Regel der Bibliothek bekommt (entschieden: 0,5 m, siehe Training 8). Das Training nimmt
SIGINT nicht an, es endet mit SIGTERM; `last.ckpt` wird alle paar Epochen geschrieben.

## Weitere Gelenkgrenzen (13. Dezember 2026)

Auf Wunsch des Nutzers, mit F94 der Roadmap (jede Bewegung menschenmöglich) als Rahmen. `nebenan_limit_check` über alle
704 384 Bilder der Bänke der 36 Stile von `training8.sh`: In 36,2 % lag ein Gelenk mehr als 5 Grad über seiner Grenze.
Fast alles waren drei Stellen. Das Fußgelenk drehte die Zehen in 8,5 % (links) und 16,3 % (rechts) der Bilder mehr als 5
Grad über die 15 nach innen und 10 nach außen, von 2 bis 98 % der Bilder zwischen 22 nach außen und 19 nach innen: Das
Knie der Figur ist ein Scharnier, die Drehung des Unterschenkels, die ein Mensch im gebeugten Knie hat, bleibt am Fuß.
Der Kopf neigte sich in 2,8 % mehr als 2 Grad über seine 20 zur Seite, bis 34; der Hals beugte sich in 3,0 % über seine
25 nach vorn, bis 30, und steht in der Mitte der Aufnahmen 18 Grad vorgebeugt.

Geweitet, in `nbMakeHumanoidBones` (`src/figure.c`): das Fußgelenk auf 25 Grad nach innen und außen, der Kopf auf 30 zur
Seite, der Hals auf 35 nach vorn. Zusammen beugen Hals und Kopf damit 60 Grad vor und 55 zur Seite, so weit wie ein
Mensch mit dem Kinn auf der Brust; das Fußgelenk nimmt die Drehung von Knie und Fuß zusammen. Danach liegt in 9,6 % der
Bilder ein Gelenk mehr als 5 Grad daneben, fast nur noch Hände und Arme in Stilen wie Akimbo, ShieldedLeft und
ArmsBehindBack. Die Hände blieben, wie sie sind: Die Aufnahmen kippen sie bis 55 Grad zum Daumen, ein Handgelenk kann
25; das ist eher die Umrechnung (der Unterarm ist ein Scharnier ohne Drehung) als Bewegung.

Was sich änderte. Eine umgeworfene Figur sackt jetzt auf die Knie, Kopf am Boden, das Becken 0,44 m hoch, und kippt erst
nach 3,5 statt 1,2 s flach; schon 5 Grad mehr Drehung des Fußes nach außen reichen dafür. Sie steht daraus wie vorher
auf. `FigureGetUpRoomTest` wartet darum 6 statt 2,5 s mit dem Aufstehen; `PoseCheckJointTest` und `PoseCheckBonesTest`
prüfen die neuen Grenzen. Acht Prüfsummen der Tests mit bewegter Figur sind neu (Muskeln, Wand, Folgen, Steuern,
Gang-Clips, Figur, Netz, Netz mit Animation), die der Welt, der Bank und des Seitwärtsgehens sind gleich. Alle Tests
bestehen unter Linux und Windows (MinGW), und jede Prüfsumme, die ein Test mit einem festen Wert vergleicht, ist auf
beiden gleich. Eine, die nur ausgegeben wurde, unterschied sich, schon vor dieser Änderung und von ihr unberührt: die
des Stocks, der den Oberarm hebt (`FigureHoldArmTest`), Linux 0x82d31181, Windows 0x529e0010. Ursache war der Test,
nicht die Bibliothek: Er führte den Stock mit `sinf` und `cosf` der C-Bibliothek, und die von glibc und von MinGW
unterscheiden sich für einige seiner Winkel im letzten Bit (Prüfsumme über alle 690 Winkel 0x365e1f79 gegen 0x3b4d2a66;
`b3ComputeCosSin` von Box3D gibt auf beiden 0x5d4b3751). Jetzt nimmt er `b3ComputeCosSin` und prüft seine Prüfsumme
gegen einen festen Wert, 0xa8eb4650 auf beiden Systemen; danach sind alle 32 ausgegebenen Prüfsummen unter Linux und
Windows gleich. Die Bibliothek selbst nimmt aus der C-Mathebibliothek nur `sqrtf` und `fmodf`, die IEEE auf jedem System
exakt vorschreibt. Etwa 50 Stellen der Tests nehmen ihre Eingaben noch aus `sinf` und `cosf`; ihre Tests prüfen
Schwellen oder kommen auf beiden Systemen gleich heraus. Regel für neue Tests mit Prüfsumme: Eingaben aus
`b3ComputeCosSin`, nicht aus der C-Bibliothek; ebenso ein Spiel, das Läufe über Plattformen hinweg gleich abspielen
will. Weiter durchgesehen am 13. Dezember 2026: Alle Sortierungen der Bibliothek (`qsort`) ordnen vollständig, gleiche
Schlüssel gibt es nicht, also hängt die Reihenfolge nicht von der C-Bibliothek ab; Bibliothek und Box3D bauen mit
`-ffp-contract=off`, mit MSVC `/fp:strict`; Zufall und Uhrzeit nimmt die Bibliothek nicht. Mit Visual Studio
(`build.bat`) rechnete Box3D unter `/fp:precise` anders, siehe „Bekannte Punkte abgearbeitet“, Punkt 8; seit
`/fp:strict` sind GCC unter Linux, MinGW und Visual Studio unter Windows bitgleich.

Mit dem Netz von Training 6, das die alten Grenzen gelernt hat, auf den acht Saaten 149 bis 181, je 288 Minuten: 1 und 3
Stürze (Gamepad, zufällig) gegen 0 und 3 mit den alten Grenzen, der fernste Knochen gleich (15,0 und 13,7 cm). Kein
Unterschied über das Rauschen hinaus; nutzen kann die Grenzen erst ein Netz, das mit ihnen lernt.

Offen: `NB_KNEE_ANKLE_TWIST`, der Anteil, den der eigene Gang der Bibliothek dem Fußgelenk gibt, ist noch 10 Grad, die
alte Grenze nach außen; die Figur des Trainings in ProtoMotions bekommt das neue Modell erst mit dem nächsten Training.

## Drehung im Unterarm (gemessen und eingebaut am 13. Dezember 2026)

Gemessen mit `nebenan_hand_check` über dieselben 36 Bänke wie oben (704 384 Bilder), auf Wunsch des Nutzers. Nach den
neuen Grenzen gehen vor allem noch die Hände über ihre Grenzen, und zwar beim Abknicken zum Daumen hin (bis 55 Grad
statt 25), kaum beim Drehen. Die Figur dreht die Hand mit dem Unterarm um 80 Grad, aber im Handgelenk nach dem Beugen:
Das Kugelgelenk der Hand zerlegt seine Drehung in erst Beugen, dann Drehen um die Hand selbst. Beim Menschen dreht sich
der Unterarm (Speiche um Elle) vor dem Handgelenk. Beide Zerlegungen haben dieselbe Drehung und gleich viel Beugung, nur
zeigt die Beugung beim Menschen in eine andere Richtung, um die Drehung weitergedreht.

| Handgelenk | links über der Grenze | rechts |
|---|---:|---:|
| heute (erst beugen, dann drehen) | 4,47 % | 2,82 % |
| Drehung im Unterarm vor dem Beugen | 1,51 % | 2,01 % |
| dazu Beugen bis 70 Grad in beide Richtungen (heute 55 und 60) | 0,79 % | 1,77 % |
| dazu Beugen bis 75 Grad | 0,67 % | 1,70 % |

Anteil der Bilder, in denen die Hand mehr als 5 Grad über ihren Grenzen steht. Am meisten gewinnen ShieldedLeft (55 auf
0,1 %), ShieldedRight (14 auf 0), OnPhoneLeft (8 auf 0) und Akimbo links (97 auf 15 %). Zum Daumen hin geht die linke
Hand danach höchstens bis 29 statt 55 Grad (99,5 % der Bilder). Schlechter werden Heavyset links (1,7 auf 8,7 %) und
ArmsBehindBack rechts (0 auf 6,7 %); Akimbo rechts bleibt bei 60 %. Ein menschliches Handgelenk beugt sich 70 bis 80
Grad zur Handfläche und zurück, die Figur bisher 55 und 60.

**Eingebaut**, auf Wunsch des Nutzers. Box3D bekommt dafür eine Grenze, die zuerst dreht und dann beugt
(`b3SphericalJointDef::swingAfterTwist`): Die Drehung bleibt dieselbe, nur die Beugung wird in dem Rahmen gemessen, in
den die Drehung den Unterarm gebracht hat. Gerechnet wird über die Umkehrung des Gelenks, die Box3D schon kann
(`b3GetOrderedSwingLimitSeparation`). Die Bibliothek setzt das an beiden Händen (`nbBoneDef::swingAfterTwist`), dazu
Beugen bis 70 Grad in beide Richtungen; Haltungsprüfung, Begrenzen der Ziele (`nbLimitJointRotation`) und
`nebenan_limit_check` rechnen in derselben Reihenfolge. Die Aufzeichnung von Box3D hat dafür Version 11.

- **Gemessen:** `nebenan_hand_check` liest mit der neuen Hand genau die vorhergesagten 0,79 und 1,77 %, höchstens
  0,015 Grad neben der Rechnung über das gedrehte Gelenk. Über alle Gelenke stehen in 7,1 statt 9,6 % der Bilder der 36
  Bänke Gelenke mehr als 5 Grad über ihren Grenzen.
- **Test:** `SwingAfterTwistTest`: Die Grenze misst wie die gedrehte Beugung (1,2e-7 rad Abstand), ihre Richtung stimmt
  mit kleinen Drehungen nachgemessen, und ein um 1 rad gedrehter Stab, in 16 Richtungen kräftig angestoßen, geht
  höchstens 0,58 Grad über den Rand. Sieben Prüfsummen mit bewegter Figur haben sich geändert (Wand, Folgen, Steuern,
  Gangclips, Figur, Tracker, Tracker mit Animation), alle unter Linux und Windows gleich; alle Tests bestehen auf beiden.
- **Trainingsmodell:** `nebenan_humanoid.xml` ändert sich nur in den Beugegrenzen der Hände (±70 Grad). Die Reihenfolge
  der drei Achsen dort bleibt: ProtoMotions führt ein Kugelgelenk als Drehvektor, der hängt von keiner Reihenfolge ab.
- **Trainingsdaten:** bleiben gültig. Die Bänke kommen aus den Aufnahmen und die Bank-Bewegungen aus der Animation, nicht
  aus der Physik: Mit der neuen Hand aufgenommen sind Akimbo (Saat 317) und ShieldedLeft (Saat 328) Byte für Byte
  dieselben wie in `~/v8/bin`.
- **Mit dem Netz von Training 6** (Mittel der Epochen 6000 bis 8000), auf den 12 Bänken von R4 und den Saaten 149 bis
  181, gegen denselben Stand davor: mit dem Gamepad 1 und 1 Sturz, wild 3 und 3, an denselben Stellen; Genauigkeit
  gleich (wild 0,204 statt 0,205 m/s neben dem Tempo, sonst auf die dritte Stelle gleich). Die Hand schadet dem alten
  Netz nicht; ob sie nutzt, zeigt erst ein Netz, das mit ihr lernt. Die zwölf Stile von R4 halten die Hände ohnehin
  meist innerhalb der Grenzen.

Für ein neues Training braucht es den neuen Simulator und das neue Modell; das Modell liegt schon in ProtoMotions (das
vorige unter `~/nebenan_humanoid_vor_unterarm.xml`). Training 8 ist nicht neu gestartet.

## Umrechnung der Aufnahmen und die Grenzen der Arme (untersucht und behoben am 13. Dezember 2026)

Auf Wunsch des Nutzers, weil die rechte Hand von der Drehung im Unterarm weniger gewann als die linke. Gemessen wird
jede Seite für sich; die Spiegelung der Trainingsdaten bleibt (Entscheidung des Nutzers).

**`make_clip.py` rechnet beide Seiten gleich.** Eine Aufnahme gespiegelt umgerechnet gibt an jedem Kugelgelenk die
gespiegelte Umrechnung, auf 0,000 Grad (Akimbo_FW). Das ist eine Prüfung des Werkzeugs, keine Messung der Aufnahmen.

**Die Handgelenke der Aufnahmen, je Seite.** In den rohen BVH-Dateien, vor jeder Umrechnung, über die 100 Stile im
Stand (ID): wie weit ein Gelenk im Mittel einer Datei von der Grundhaltung der Aufnahme weg steht, Median über die
Dateien. Linkes Handgelenk 10 Grad, rechtes 19, beide mit einer Streuung von 9 bis 12 Grad über die Dateien; Sprunggelenke
6 und 7. **Versucht, nicht übernommen:** jedem Handgelenk seine eigene mittlere Haltung abziehen, wie bei einem schief
sitzenden Sensor. Die Hände gehen danach öfter über ihre Grenzen, nicht seltener (Akimbo links 15 auf 49 %, Heavyset
links 9 auf 29, ArmsBehindBack links 4 auf 29 %): Die mittlere Haltung ist eine Haltung der Hand, kein Fehler.

**Die Schulter.** Wo die Arme über ihre Grenzen gingen, je Seite nach der Beugung des Ellbogens aufgeteilt
(`NB_DUMP_ARMS=1 nebenan_limit_check`): Bei ArmsBehindBack hält die linke Hand die rechte hinter dem Rücken. Die Drehung
von Oberarm und Hand zusammen bleibt bei 65 bis 117 Grad; ist der Ellbogen 30 bis 60 Grad gebeugt, liegt sie im Oberarm
(109 Grad nach innen im Median, alle Bilder über der Grenze von 90), fast gestreckt in der Hand (71 Grad). Die rechte
Hand bleibt in allen Bildern in ihren Grenzen. Mit verschränkten Armen (ArmsFolded) dreht der linke Oberarm 91 Grad
nach innen. Die Person dreht den Oberarm also wirklich weiter als 90 Grad nach innen; das Problem lag in der Grenze der
Schulter, nicht in der Hand.

| Innendrehung der Schulter | alle Bänke über einer Grenze | ArmsBehindBack, linker Oberarm | ArmsFolded |
|---|---:|---:|---:|
| 90 Grad (bis heute) | 7,1 % | 31,4 % | 7,4 % |
| 100 | 6,8 % | 28,2 % | 0 |
| **110 (jetzt)** | 6,3 % | 5,3 % | 0 |
| 120 | 6,2 % | 0,2 % | 0 |

Dazu die Hand: um ±90 statt ±80 Grad mit dem Unterarm drehen (ein Unterarm 80 bis 90 Grad je Richtung) und 30 statt 25
Grad zum Daumen abknicken (ein Handgelenk 20 bis 30). Was zum Daumen über 30 hinausging, lag fast nur in drei Stilen:
Akimbo rechts (29 Grad im Median, die Hand auf der Hüfte), ArmsBehindBack beide Seiten und Heavyset links (bis 32).

| Über allen 36 Bänken, mehr als 5 Grad über der Grenze | vorher | jetzt |
|---|---:|---:|
| Bilder mit irgendeinem Gelenk darüber | 7,1 % | **4,7 %** |
| Hand links / rechts | 0,79 / 1,77 % | 0,26 / 0,50 % |
| Oberarm links | 0,99 % | 0,13 % |
| Akimbo, Hand links / rechts | 15,2 / 59,6 % | 8,7 / 18,6 % |
| ArmsBehindBack, irgendein Gelenk | 43,4 % | 7,7 % |
| Heavyset, irgendein Gelenk | 11,5 % | 2,5 % |

Kein Gelenk liegt danach in mehr als 1,5 % der Bilder über seiner Grenze (der rechte Fuß zur Seite 1,46 %). Offen bleibt
Akimbo: rechts knickt die Hand auf der Hüfte bis 34 Grad zum Daumen, links beugt sie sich bis 98 Grad zur Handfläche
und dreht in 0,5 % der Bilder um 157 Grad. Diese Grenzen bleiben menschlich, dort folgt die Figur nicht ganz.

**Die Achse von Ellbogen und Knie** schätzt `limb_aheads` je Datei und je Seite aus den Bildern, in denen das Glied um
30 Grad oder mehr gebeugt ist; bei den Knien streut sie über alle Dateien nur 2 bis 3 Grad, bei den Armen ruhen 192 der
400 Schätzungen auf 1 bis 99 Bildern. **Versucht, nicht übernommen:** die Achse eines Arms mit den Bildern des anderen
geschätzt, gespiegelt. Mit der Schulter bei 110 Grad gibt das bei ArmsBehindBack fast dasselbe (Oberarm 5,4 statt 5,3 %,
Hand 0,2 statt 1,5 %), bei neun anderen Stilen nichts. Jede Seite bleibt für sich geschätzt (der Versuch:
`~/t8/make_clip_pooled.py`).

**Die Winkel in `export_motion.py`** zerlegen ein Kugelgelenk in drei Achsen nacheinander und springen am Oberarm, wo die
mittlere Achse 90 Grad erreicht: 1325 Sprünge über 1 rad in den 585 095 Bildern der Bewegungen von Training 8, fast alle
in Punch (Arme vorgestreckt). **Versucht, nicht übernommen:** jedes Bild die drei Winkel nächst denen des Bildes davor.
Bei 90 Grad in der Mitte sind erste und dritte Achse eins, und die Winkel laufen weg (Punch_BR bis 7363 Grad, und noch
209 statt 359 Sprünge). Drei Achsen haben dort keine stetige Lösung. Das Training nimmt diese Winkel nicht:
`to_proto.py` gibt ProtoMotions jedes Kugelgelenk als Drehvektor. Sie gehen nur in die Meldung, wie weit eine Bewegung
über den Grenzen liegt, und in `--check`.

**Geändert:** `src/figure.c` (Grenzen von Oberarm und Hand), `nebenan_humanoid.xml` (Bereiche von `upper_arm_*_z`,
`hand_*_y`, `hand_*_z`, auch in ProtoMotions eingesetzt), `nebenan_limit_check` (`NB_DUMP_ARMS`). Die Trainingsdaten
bleiben gültig: Die Bank-Bewegungen kommen aus der Animation, ohne Grenzen. Sieben Prüfsummen mit bewegter Figur haben sich wieder geändert, unter Linux und Windows gleich; alle
Tests bestehen auf beiden. Das Netz von Training 6 auf den 12 Bänken von R4 und den Saaten 149 bis 181: mit dem
Gamepad 1 Sturz, wild 3, an denselben Stellen und mit derselben Genauigkeit wie vorher.

## Bekannte Punkte abgearbeitet (13. Dezember 2026, nachts)

Auf Wunsch des Nutzers „erst alles fixen, von dem wir wissen“: fünf offene Punkte, jeder gemessen. Training 8 bleibt
dafür angehalten.

**1. Sprünge von Oberarm und Hand beim schnellen Strecken.** Streckt sich ein Ellbogen schnell, im Schlag von Punch von
58 auf 9 Grad in zwei Bildern, sprang die Ebene des Arms in `make_clip.py` (`limb_aheads`) von der eigenen Beugung auf
die geschätzte Achse der Aufnahme, und 40 bis 60 Grad Drehung wanderten in einem Bild von der Schulter in die Hand und
zurück. In den rohen Aufnahmen dreht sich dort kein Gelenk mehr als 24 Grad je Bild. Jetzt dreht sich die Ebene eines
fast gestreckten Arms gegen den Oberarm um höchstens `PLANE_RATE` = 2 Grad je Bild, ein gebeugter so schnell, wie seine
eigene Ebene zählt; die Beine bleiben, wie sie sind. Gezählt: Drehungen von Oberarm oder Hand um mehr als 40 Grad von
einem Bild zum nächsten, und wie weit der Unterarm der Figur neben der Linie Ellbogen–Handgelenk der Aufnahme zeigt
(98 % der Bilder darunter):

| Grad je Bild | Punch_BR | Punch_TR1 | Elated_FW | Unterarm daneben (Punch_BR, Punch_TR1, Elated_FW) |
|---|---:|---:|---:|---|
| vorher | 72 | 107 | 26 | 8,7, 8,4, 9,5 Grad |
| 1 | 3 | 35 | 4 | 8,0, 7,5, 8,7 |
| **2** | **6** | **36** | **5** | **8,1, 7,7, 8,8** |
| 3 | 9 | 37 | 5 | 8,2, 7,8, 8,8 |
| 5 | 12 | 39 | 5 | 8,2, 8,0, 8,8 |
| 10 | 29 | – | 7 | 8,6, –, 9,1 |
| 20 | 44 | – | 9 | 8,7, –, 9,3 |

Akimbo_ID, Neutral_FW und LeanBack_FR ändern sich nicht (0 Sprünge, der Unterarm gleich weit daneben). 1 Grad bringt
kaum weniger als 2 und hält die Ebene doppelt so lange fest; 2 ist genommen. Die restlichen Sprünge in Punch_TR1 sind
die Hand selbst. Die Trainingsdaten müssen dafür neu geschrieben werden (siehe unten).

**2. Die Kniedrehung im eigenen Gang.** Steht ein Fuß der gesteuerten Figur gedreht, nahm das Fußgelenk davon bis zu
`NB_KNEE_ANKLE_TWIST` = 10 Grad, so weit, wie der Fuß der Figur die Zehen nach außen drehte, den Rest die Hüfte. Seit
„Weitere Gelenkgrenzen“ dreht er sie 25 Grad. Über die Tests gemessen:

| Fußgelenk nimmt | Beine ineinander, 24 Wenden um 90 Grad im Gehen | Gelenk über der Grenze, seitwärts mit fester Richtung, Gehen / Rennen |
|---|---:|---|
| 10 Grad (vorher) | 38 mm | 0,6 / 2,1 Grad |
| 15 | 24 | 1,0 / 3,7 |
| **20** | **9** | **3,1 / 5,8** (der Fuß) |
| 25 | 8 | 5,2 / 7,9 |

20 Grad sind genommen: die Beine fast nicht mehr ineinander, der Fuß nur wenig über seiner Grenze. Alle Tests
bestehen, keine Prüfsumme ändert sich.

**3. Die Netzdatei sagt, wofür das Netz gelernt hat.** Bisher standen in der Datei nur die Zahl der Knochen und
Gelenkkoordinaten. Ein Netz entscheidet aber für die Antwort genau dieser Körper bei genau diesem Takt: Eine Welt mit
30 Schritten je Sekunde, eine andere Schwerkraft oder eine größere Figur nahm jedes Netz an. `export_tracker.py`
schreibt jetzt Version 3 (Winkel) und 4 (Korrekturen) mit Schritten je Sekunde, Teilschritten, Schwerkraft, Standhöhe
und Masse der Figur (für Training 8: 60, 4, 10, 0,96 m, 74 kg). `nbFigure_TrackMotion` und `nbFigure_TrackAnimation`
lehnen ein Netz ab, wo eins davon um mehr als ein Prozent abweicht, bevor sie die Figur anfassen. Dateien der Versionen
1 und 2, wie die Netze von Training 6 in der Demo, gehen weiter ohne Prüfung. Neuer Test `TrackerPhysicsTest`: das
passende Netz folgt, abgelehnt bei 30 Schritten, 2 Teilschritten, Mondschwerkraft, 10 % größer und 10 % schwerer, und bei
der Welt auf 30 Schritten. Mit dem Netz von Training 8 (Epoche 405) geprüft: Bibliothek und ProtoMotions rechnen über
30 Entscheidungen dasselbe (Ziele der Gelenke 6e-7 rad auseinander); `average_trackers.py` mittelt die neuen Dateien.

**4. Wechselnde Bodenreibung im Training.** Bisher lernte das Netz auf einem Boden mit einer Reibung. Der Simulator
kann jetzt jeder Figur bei jedem Zurücksetzen eine eigene geben (`friction_range` in `sim/nebenan/simulator.py`,
`nbsim_set_friction`): ein Faktor auf die Reibung zwischen Figur und Boden, gleichverteilt im Bereich; Box3D nimmt die
Wurzel aus dem Produkt der beiden Reibungen, also bekommt jede Form der Figur ihre Reibung mal dem Quadrat des Faktors.
`mimic_match8.py` nimmt 0,5 bis 1,25 (`FRICTION`), an den Sohlen etwa 0,47 bis 1,19 statt 0,95, von nassen Fliesen bis
rauem Beton. Neuer Test `sim/test_friction.py`: Eine liegende, steife Figur, mit 2 m/s angeschoben, rutscht in 1,5 s
bei Faktor 0,3, 0,6, 1 und 1,5 genau 1,039, 0,520, 0,312 und 0,205 m, umgekehrt zum Faktor, wie es sein muss; Faktor 1
gibt die Reibung der Bibliothek bitgleich zurück. Das Rezept lädt (Probelauf mit vier Figuren auf der CPU, Faktoren
0,50 und 1,24 bei den ersten beiden). Die Domain Randomization von ProtoMotions für Reibung bleibt abgelehnt: Sie setzt
Bereiche je Form und Mischregel, die Box3D so nicht hat.

**5. Die Demo im Ordner** `Gamepad-Demo` ist neu gebaut (13. Dezember, 04:30): neue Figur mit Unterarm-Drehung und den
Grenzen von heute, Start auch aus Ordnern mit Umlauten, die Punkte 2 und 3. Die alte liegt als
`nebenan_demo_alte_figur.exe` daneben, mit „Demo alte Figur.cmd“. Beide laufen mit Netz und Bänken 600 Bilder ohne
Fehler; ohne Netz kommt eine andere Prüfsumme heraus, die neue Demo führt also mit dem Netz. Die Bänke im Ordner sind
noch die alten.

**Geprüft:** alle Tests unter Linux und Windows (MinGW), alle 32 Prüfsummen auf beiden gleich.

**6. Eine zweite kaputte Aufnahme: Akimbo_SW.** Jedes Gelenk der 288 Aufnahmen der 36 Stile Bild für Bild gedreht (17 s
mit 14 Prozessen): Nur in zwei Dateien dreht sich ein Gelenk in 1/60 s um mehr als 45 Grad, in LimpLeft_BR (Brust,
Hals, Kopf, linkes Handgelenk, schon übersprungen) und in Akimbo_SW, wo das linke Handgelenk von Bild 3179 auf 3180 um
161 Grad umschlägt und über 35 Bilder zurückdreht, ein Fehler des Anzugs. `skip_frames.py` lässt jetzt auch die Bilder
3140 bis 3240 von Akimbo_SW aus.

**Die Daten neu geschrieben** (05:31): `training8.sh` mit diesem Stand nach `~/v8b` und `~/nebenan_t8b.pt`, die alten
unter `~/v8` und `~/nebenan_t8.pt` bleiben. 9570 Stücke, 95 367 s (vorher 9568 und 95 347 s: Akimbo_SW zerfällt in zwei
Teile); keine der 360 Bewegungen nach den Bänken verlässt ihre Animation. Drehungen von Oberarm oder Hand um mehr als 40
Grad von einem Bild zum nächsten, über alle Bilder einer Bank: Punch 743 → 215, Elated 128 → 28, Akimbo 7 → 3;
ArmsBehindBack 9, Neutral 7, ShieldedLeft und Heavyset 0 wie vorher. Gelenke mehr als 5 Grad über ihrer Grenze in 4,7 %
der Bilder wie vorher, Hände links 0,26 und rechts 0,50 % wie vorher. Ein neues Training 8 nimmt `~/nebenan_t8b.pt`.
Die Demo im Ordner hat jetzt die 36 neuen Bänke (die alten 12 als `banks_alt`) und läuft mit Neutral, Punch und Akimbo
600 Bilder ohne Fehler.

**7. Der Boden unter dem Ankerknochen.** Das Training zeigt dem Netz die Höhe des Beckens über dem Boden genau darunter
(`get_ground_heights` des Geländes von ProtoMotions). Die Bibliothek nahm bisher den Boden unter dem Geist, geglättet,
oder den, den die Bewegung angibt. Jetzt fragt sie vor jeder Entscheidung den Boden senkrecht unter dem Ankerknochen ab
(`nbTrackGroundUnder` in `figure.c`, von 0,1 m darüber bis 3 m darunter, jede Form außer Figuren); findet sie keinen,
bleibt es beim alten Wert. Auf flachem Boden sind beide Höhen gleich bis unter 0,1 µm (5682 Entscheidungen, Drunk,
Saat 181); die winzigen Abweichungen genügen, dass die Läufe anders weitergehen. Mit dem Netz von Training 6 auf den
acht Saaten 149 bis 181: vorher 1 und 3 Stürze (Gamepad, zufällig), jetzt 1 und 4, dieselben Stürze und einer mehr bei
Drunk, Saat 181; Tempo, Richtung, Rutschen und fernster Knochen gleich. Rauschen auf flachem Boden; der Gewinn liegt auf
Stufen und Rampen, wo das Netz jetzt die Höhe sieht, die es im Training kannte. Neuer Test `TrackGroundTest`: Sagt eine
Bewegung, ihr Boden liege 0,3 m tiefer, sieht das Netz trotzdem den Boden, auf dem die Figur steht; 5 m über allem
behält es, was die Bewegung sagt. Die Prüfsummen von `TrackFigureTest` und `TrackAnimationTest` sind neu.

**8. Visual Studio rechnete anders, und Figuren explodierten.** Gebaut mit Visual Studio 2022 (17.14, `build.bat`)
gingen die Tests nicht durch: In `FigureCatchTest` flog eine Figur nach 70 N s 12 m weit, bis ihre Zahlen ungültig waren
(NaN), und der Benchmark `figures` stürzte unter Windows nach 4 s ab (Zugriffsverletzung), nachdem zehn Figuren beim
Umfallen instabil wurden. Gefunden mit einem Programm nur aus Box3D: Eine Kette aus vier Kugeln an Scharnieren lag nach
dem ersten Schritt mit GCC und mit Visual Studio verschieden, und zwar weit über das letzte Bit hinaus. Box3D Datei für
Datei ohne Optimierung gebaut: Allein `revolute_joint.c` macht den Unterschied, darin allein `b3SolveRevoluteJoint`.
Unoptimiert (`/Od`), ohne Einbetten (`/Ob0`), mit `/O1` oder mit `/fp:strict` rechnet Visual Studio bitgleich zu GCC; mit
`/O2` und seinem Standard `/fp:precise` nicht, und `/arch:AVX2` ist es nicht (ohne AVX2 dasselbe). Im Maschinencode
der Funktion fehlen mit `/fp:precise` 130 Multiplikationen und 56 Additionen; ob das ein Fehler des Optimierers ist oder
eine Freiheit, die `/fp:precise` sich nimmt, bleibt offen. Behoben: Die oberste `CMakeLists.txt` setzt für MSVC
`/fp:strict` für alle Ziele (Box3D, Bibliothek, Tests, Demo, Benchmark), statt `/fp:precise` nur für die Bibliothek.
Danach bestehen unter Visual Studio alle Tests, und alle 31 Prüfsummen der Tests sind dieselben wie mit GCC unter
Linux und MinGW unter Windows. Im Benchmark `figures` ist mit `/fp:strict` keine Zeit messbar verloren (in den
Abschnitten, die mit `/fp:precise` noch liefen, 0,006 bis 0,08 ms je Schritt hier wie dort). Die CI baut unter Windows
mit Visual Studio und lässt die Tests laufen; dort dürfte `FigureCatchTest` bisher gescheitert sein, nachgesehen habe ich
nicht.

**9. Sonst unter Visual Studio.** Visual Studio warnt an 42 Stellen, dass eine Variable eine gleichnamige äußere
verdeckt (C4456). Ein Prüfer hat jede gelesen: keine versteckt einen Fehler, jede innere wird nur in ihrem Block
gebraucht, einige haben einen anderen Typ als die äußere. In `solver.c` von Box3D kommt der Zähler der Schritte (64 Bit)
in eine Zahl mit 32 Bit (C4244); das läuft erst nach 2^31 Schritten über, bei 60 Schritten je Sekunde nach 414 Tagen.
Dass Bank und Bewegung derselben Aufnahme bei ungerader Länge ein Bild verschieden lang sind, ist kein Fehler: die Bank
hat 60 Bilder je Sekunde, die Bewegung 30.

## Auffangen statt fallen (F103 E2, 13. Dezember 2026)

Folgt eine Figur ihrer Animation nach einer Bank, ging die Animation bisher weiter, wie gesteuert, auch wenn ein Treffer
den Körper einen Schritt davon weggeworfen hatte; blieb ein Knochen 0,3 s über 0,5 m von seinem Ziel oder ging er über
0,75 m, fiel die Figur (`nbTrackLost`). Jetzt fängt die Animation den Körper auf: Liegt bei einer Entscheidung ein
Knochen mehr als 0,5 m (`NB_TRACK_LOST`) von dort, wohin das Netz ihn schickte (`nbTrackStraying`),

- übernimmt die Animation die Haltung der Körper (`nbTakeBodyPose`: Gelenke, Becken, Höhe; der Rahmen bleibt),
- sucht in der Bank wie beim Wiedereinstieg vom Körper aus, mit den Füßen, wo sie sind, und dem Tempo des
  Schwerpunkts statt dem der Kapsel (`nbMatchCatchFeatures`): ein Bild, das dorthin geht, wohin der Körper fliegt,
  etwa ein Ausfallschritt,
- und blendet von der Haltung des Körpers in dieses Bild über (`nbMatchJump` wie beim Start).
- Das Netz geht ab seiner nächsten Entscheidung auf die neue Haltung, nicht erst nach den zwei Entscheidungen, die der
  Geist vorausläuft (`nbTrackCaught`). Wie weit er den Knochen bis dahin nachgegangen war, zählt seit dem 25. Dezember
  2026 nicht mehr mit, siehe „Nach dem Auffangen“ in `docs/Roadmap.md`. Seit dem 31. Dezember läuft der Geist von der
  aufgefangenen Haltung aus sofort wieder voraus, statt 0,1 s zu stehen. Nach harten Treffern spart das ein Drittel bis
  die Hälfte der Stürze, siehe „Balance nach Treffern“ ebenda.

Höchstens alle 0,1 s (`NB_MATCH_CATCH_GAP`), und nicht, wo das Becken weniger als 0,6 m über dem Rahmen liegt
(`NB_MATCH_CATCH_LOW`): Einen Körper am Boden fängt sie nicht auf. Die Regeln für einen Sturz bleiben, wie sie sind.
`nbFigureInfo::matchCatches` zählt mit, `nebenan_match_check` gibt es als `catches` aus.

**Gemessen** mit dem Netz von Training 6 (Mittel der Epochen 6000 bis 8000), den 12 Bänken von R4, je Stil und Saat 12
Bewegungen von 30 s, wie mit dem Gamepad und zufällig gesteuert. Ein Mess-Build stieß die Brust alle 3 s mit einem
Impuls (`NB_DIAG_PUSH` wie in „Treffer“), sobald das Netz die Figur 1 s führte, und verfolgte jeden Treffer 2 s lang:
fiel sie, stand sie danach wieder aufrecht (Kopf weniger als 25° neben der Senkrechten über dem Becken, Becken über
0,7 m) oder keins von beiden. Gesucht auf den Saaten 31, 67, 149 und 151, bestätigt auf 191, 193, 197 und 199 (je
Steuerung 288 Minuten), ohne Treffer auf acht Saaten 191 bis 229 (576 Minuten):

| frische Saaten, Gamepad / zufällig | vorher | Auffangen |
|---|---:|---:|
| 80 N s auf die Brust: gefallen | 74 / 73 % | **36 / 30 %** |
| 80 N s: nach 2 s wieder aufrecht | 21 / 22 % | **53 / 57 %** |
| 80 N s: erst nach mehr als 1,5 s gefallen | 0 / 0 | 24 / 18 von 4700 |
| 60 N s auf die Brust: gefallen | 14 / 12 % | **7 / 4 %** |
| 60 N s: nach 2 s wieder aufrecht | 73 / 74 % | 79 / 81 % |
| Stöße der ganzen Figur bis 1 m/s (`--push 1.0 0.2 1.0`): Stürze | 43 / 40 | 41 / 20 |
| ohne Treffer: Stürze | 2 / 1 | 1 / 1 |
| ohne Treffer: Knochen im Mittel neben dem Ziel | 15,1 / 13,7 cm | 15,1 / 13,7 cm |
| ohne Treffer: rutschende Füße | 0,114 / 0,073 m/s | 0,114 / 0,073 m/s |
| ohne Treffer: aufgefangen | – | alle 34 / 17 min |

Die Figur fängt sich also wirklich und fällt nicht nur später: Von 4700 Treffern mit 80 N s fielen 24 erst nach mehr
als 1,5 s. Sie geht dabei länger schief: Mit 80 N s war der Kopf zusammen 1131 statt 445 s mehr als 45° geneigt,
während das Netz sie führte, und das Becken 21 s unter 55 cm, vorher nie; wie das aussieht, zeigt erst die Demo.

**Auf den Saaten 31 bis 151 gesucht** (80 N s, Gamepad, gefallen und nach 2 s aufrecht):

| Variante | gefallen | aufrecht |
|---|---:|---:|
| vorher | 73 % | 22 % |
| nur die Suche vom Körper, alle 0,5 s, ab 0,35 m | 70 % | |
| dazu die Haltung des Körpers | 58 % | |
| dazu das Netz sofort auf die neue Haltung | 61 % | |
| alle 0,2 s | 47 % | |
| dazu das Tempo des Schwerpunkts | 43 % | |
| alle 0,1 s, ab 0,35 m | 38 % | |
| alle 0,1 s, ab 0,45 m | 35 % | 54 % |
| ab 0,5 m (gewählt) | 36 % | 53 % |
| ab 0,45 m, ohne das Netz sofort auf die neue Haltung | 39 % | 50 % |
| ab 0,45 m, ohne das Tempo des Schwerpunkts | 36 % | 52 % |
| ab 0,45 m, dazu den Rahmen unter das Becken | 35 % | 53 % |
| ab 0,45 m, das Ziel des Netzes auf die Lage der Knochen | 32 % | |
| ab 0,45 m, nicht wo der Kopf mehr als 40° geneigt ist | 50 % | 43 % |
| ab 0,45 m, nicht wo er mehr als 30° geneigt ist | 58 % | 36 % |

Nicht übernommen: den Rahmen unter das Becken zu setzen (im Rauschen, und die Kapsel spränge an Wänden vorbei), das Ziel
des Netzes auf die Lage der Knochen zu setzen (weniger Stürze, aber das hieße, die Regel von `nbTrackLost` am Ziel statt
an der Figur zu messen: das Becken lag dann 64 statt 35 s unter 55 cm), und eine Grenze für die Neigung (weniger
aufgefangen). 0,5 m statt 0,45 m, weil es dieselbe Grenze ist, ab der ein Knochen als verloren zählt, bei gleichem
Ergebnis und weniger Auffangen.

**Geprüft:** Der neue Test `TrackCatchTest` lässt eine Figur nach einer stehenden Bank mit dem ausgedachten Netz
folgen und stößt ihre Brust mit 80 N s: Sie wird zweimal aufgefangen, nur nachdem ein Knochen mehr als 0,5 m
danebenlag, die beiden mindestens 10 Schritte auseinander, und gleich danach liegt die Haltung des Geists um sein
Becken höchstens 3,4 cm neben der Haltung der Knochen um ihres. Ein Lauf mit vier Threads endet bitgleich. Alle übrigen
Prüfsummen bleiben, wie sie waren. Die Bibliothek ohne Schalter rechnet bitgleich wie der Mess-Build mit Auffangen.

## Die Bank meidet schwere Bilder (F103 E1, 13. Dezember 2026): versucht, nicht übernommen

Die Idee: Aus langen Läufen lernt die Bank, welchen ihrer Bilder das Netz schlecht folgt, und jedes Bild bekommt in der
Suche (`nbBankCost`, `nbBankSearch`) einen Aufschlag. Unter ähnlich passenden Bildern wählt die Steuerung dann die, denen
der Körper folgen kann.

**Gelernt** mit einem Mess-Build (eigener Worktree, nicht eingecheckt): `nebenan_match_check` schrieb für jedes Bild der
Bank auf, wie weit die Knochen 0,1 s nachdem es spielte von ihrem Ziel lagen, für jeden Sprung den Abstand der halben
Sekunde danach, und für jeden Sturz und jedes Auffangen die Bilder davor. Netz von Training 6 (Mittel der Epochen
6000 bis 8000), die 12 Bänke von R4, ohne Treffer, 60 eigene Saaten (1001 bis 1060), je Stil 12 Bewegungen von 30 s,
wie mit dem Gamepad und zufällig gesteuert: 144 Stunden, 827 000 Sprünge.

- **Es gibt ein klares Muster.** Teilt man die Saaten in zwei Hälften, liegen die Abstände je Bild (über 1/3 s
  geglättet) in beiden fast gleich: Korrelation 0,86 bis 0,96 je Stil, nach dem, was Tempo und Drehung erklären, noch
  0,85 bis 0,96; der Abstand nach einem Sprung je Ziel 0,87 bis 0,97.
- **Die Bilder unterscheiden sich stark:** In Neutral liegen die Knochen bei den leichtesten 10 % der Bilder 8,5 cm
  neben dem Ziel, bei den schwersten 10 % 16,5 cm, in Zombie 17,4 und 26,5 cm. Tempo und Drehung des Bildes erklären
  davon nur einen Teil (Korrelation 0,22 in LeanLeft bis 0,69 in Proud).
- **Stürze ohne Treffer sind zum Lernen zu selten:** 23 in 144 Stunden, 334 Mal aufgefangen. Gelernt wurde deshalb aus
  dem Abstand.

**Aufschlag:** je Bild, wie viel weiter als die Mitte der Bank die Knochen lagen, in Metern (zur Mitte gezogen, wo wenig
gemessen ist, darunter null), mal einer Stärke. Die Schranken der Blöcke der Suche nehmen den kleinsten Aufschlag des
Blocks mit, so bleibt die Suche genau. Gemessen auf den Saaten 31, 67, 149 und 151 (je Steuerung 288 Minuten), mit
Auffangen:

| ohne Treffer, Gamepad / zufällig | Abstand im Mittel | aufgefangen | Tempo daneben |
|---|---:|---:|---:|
| ohne Aufschlag | 14,8 / 13,7 cm | 5 / 19 | 0,346 / 0,214 m/s |
| Stärke 30 | 14,5 / 13,5 cm | 2 / 9 | 0,358 / 0,221 m/s |
| Stärke 100 | 14,2 / 13,3 cm | 8 / 10 | 0,374 / 0,230 m/s |
| Stärke 300 | 13,8 / 13,0 cm | 2 / 15 | 0,419 / 0,250 m/s |

| Treffer von 80 N s auf die Brust | gefallen | nach 2 s wieder aufrecht |
|---|---:|---:|
| ohne Aufschlag | 35,8 / 31,6 % | 53,2 / 55,7 % |
| Stärke 30 | 35,4 / 31,2 % | 54,2 / 56,5 % |
| Stärke 100 | 34,8 / 30,8 % | 56,2 / 56,4 % |
| Stärke 300 | 33,2 / 30,4 % | 56,2 / 57,3 % |

Stürze ohne Treffer: 0 bis 2 je Variante, daraus ist nichts zu lesen.

**Auch versucht:**

- **Aufschlag aus dem Abstand nach Sprüngen** (Stärke 3 und 10) und **aus dem Anteil, in dem ein Knochen mehr als 0,3 m
  danebenlag** (Stärke 3 bis 30): kein besserer Tausch als oben.
- **Nur, was über Tempo und Drehung hinausgeht**, damit die Bank nicht das Rennen meidet, wenn Rennen gefragt ist (Stärke
  100 und 300): 14,5 / 13,4 und 14,3 / 13,4 cm, Tempo daneben 0,359 / 0,221 und 0,373 / 0,226 m/s, mit Treffern bei
  300 gefallen 34,0 / 31,1 %. Derselbe Tausch wie oben, nicht besser.
- **Der Aufschlag nur, wo die Knochen schon danebenliegen**, ab 0,2 oder 0,3 m, voll 0,1 m darüber (Stärke 300 und
  1000): Ohne Treffer folgt und reagiert die Figur wie ohne Aufschlag, mit Treffern fällt sie genauso oft (35,7 / 30,8 %
  ab 0,2 m, 36,9 / 30,9 % ab 0,3 m, 36,0 / 32,2 % mit Stärke 1000).

**Nicht übernommen:** Der Gewinn ist ein Tausch, kein Geschenk. Mit Stärke 300 folgt die Figur 5 bis 7 % genauer und
fällt nach Treffern 1,2 bis 2,6 Prozentpunkte seltener, trifft aber das gesteuerte Tempo um 17 bis 21 % schlechter; bei
Stärke 100 liegt der Gewinn an Stürzen im Rauschen. Dass der Aufschlag nur dann nichts bringt, wenn er erst in der Not
greift, zeigt, woher der Gewinn kommt: Die Figur geht dauernd ruhiger und langsamer, als gesteuert. Dazu gehörten zu
jedem Netz und jeder Bank eine Stunde Läufe und eine Datei mit den Aufschlägen. Die Spieler sollen die Figur aber
steuern, und sie soll reagieren.

**Was bleibt:** Welche Bilder schwer sind, ist sehr verlässlich zu messen. Statt sie zur Laufzeit zu meiden, könnte das
Training sie öfter zeigen: ProtoMotions zieht heute ganze Bewegungen öfter, die schlecht laufen
(`failed_motions`), aber nicht die schweren Stellen darin. Siehe F103 E1 in der Roadmap.

## Den Sturz kommen sehen (F103 E3, 13. Dezember 2026)

Die Idee der Roadmap: Die Figur merkt, dass sie fällt, und fällt geplant. Sie stützt sich ab, statt plötzlich zur
Ragdoll zu werden.

**Wie eine geführte Figur heute fällt.** Gemessen mit einem Mess-Build (eigener Worktree, nicht eingecheckt): Netz von
Training 6 (Mittel der Epochen 6000 bis 8000), die 12 Bänke von R4, mit Auffangen, alle 3 s ein Treffer von 80 N s auf
die Brust, Saaten 31, 67, 149 und 151, je Steuerung (wie mit dem Gamepad / zufällig) 288 Minuten. Für jeden Sturz wurde
aufgeschrieben: wann Kopf oder Brust den Boden berühren, ob vorher schon eine Hand oder das Becken unten war, ob der
Kopf vor der Brust aufkommt und wie schnell, und wie weit sich die Ragdoll in dem Moment schützt und abstützt.

- **Vorhersagen lässt sich ein Sturz kaum.** Ein Knochen liegt erst 0,13 bis 0,15 s vor dem Sturz mehr als 0,3 m
  daneben. Was davor eng wird, fängt seit E2 das Auffangen.
- **Die Figur fällt schlaff.** Der Oberkörper ist nach 0,38 s unten, in 42 / 37 % der Stürze kommt der Kopf vor der
  Brust auf, mit rund 4 m/s.
- **Der Grund:** Eine Ragdoll hält nur so viel Kraft, wie sie schnell ist (`strengthPerSpeed` 0,1 je m/s, bis
  `fallStrength` 0,8). Eine Figur, die aus dem Gehen kippt, ist langsam. Mit 2 m/s hat sie ein Viertel ihrer Kraft im
  Fallen und hält Arme und Rumpf kaum.

**Gebaut:** Eine Figur, die fällt, während das Netz sie führt, hält in ihrer ersten Sekunde die volle Kraft des Fallens
(`NB_FALL_AWARE` in `figure.c`), wie ein Mensch, der den Sturz kommen spürt. Ein Betäuben durch einen Treffer zieht
weiter davon ab. Danach, und für jede andere Ragdoll, gilt die Kraft nach dem Tempo wie bisher.

| Treffer von 80 N s, Gamepad / zufällig | vorher | volle Kraft 1 s |
|---|---:|---:|
| der Kopf kommt vor der Brust auf | 42,1 / 36,7 % | 27,6 / 20,7 % |
| vor dem Oberkörper ist eine Hand unten | 76,6 / 65,9 % | 70,0 / 51,2 % |
| vor dem Oberkörper ist das Becken unten | 31,0 / 43,3 % | 29,6 / 41,9 % |
| der Oberkörper ist unten nach | 0,38 / 0,37 s | 0,55 / 0,53 s |
| der Kopf kommt auf mit | 4,02 / 3,98 m/s | 3,92 / 4,02 m/s |
| nach dem Treffer gefallen | 35,8 / 31,6 % | 35,5 / 31,7 % |

Auf vier frischen Saaten (191, 193, 197 und 199) dasselbe: Kopf vor der Brust 41,9 / 39,0 % statt 30,0 / 23,2 %,
Oberkörper unten nach 0,55 statt 0,38 s, gefallen 35,6 / 31,9 % statt 36,2 / 30,4 %. Der Preis: Die Hände sind etwas
seltener zuerst unten; die Figur kommt öfter zuerst mit der Brust auf, langsamer als vorher mit dem Kopf.

**Auch versucht und nicht übernommen** (Kopf vor der Brust, Gamepad / zufällig, gegen 27,6 / 20,7 % mit voller Kraft):

- **Volle Kraft 0,5 s:** 31,0 / 21,6 %, der Kopf kommt aber mit 4,09 / 4,12 m/s auf. **2 s:** 28,5 / 22,4 %, nicht
  besser als 1 s.
- **Die Arme sofort ausbreiten** statt über eine Sechstelsekunde (`NB_PROTECT_RATE`): 28,1 / 21,9 %. Ohne volle Kraft
  allein 44,3 / 36,1 %, also nichts.
- **0,6 statt 0,35 s nach dem Boden vorausschauen:** 26,1 / 19,6 %, im Rauschen.
- **Die Gefahr schon ab 0,5 statt 1,5 m/s spüren:** 26,9 / 22,0 %.
- **Sich abstützen, wohin sie auch fällt**, nicht nur nach vorn: 37,5 / 42,6 %, schlechter.
- **In der ersten Sekunde voll schützen**, als wüsste sie, dass sie fällt: 40,4 / 32,4 %, zusammen mit Abstützen in jede
  Richtung 33,2 / 37,9 %, beides schlechter.

Gefallen ist die Figur in allen Varianten gleich oft (34,8 bis 36,2 / 30,6 bis 32,2 %).

**Offen:** Der Kopf kommt fast immer irgendwann auf, mit rund 4 m/s, und die Arme stützen beim ersten Aufkommen nur zu
einem Drittel ab (`brace` 0,33 / 0,24). Besser abstützen hieße wohl: Clips, die zum Boden greifen, oder ein Netz, das
das Fallen lernt (PHC in der Roadmap).

**Schritte und Stand nach Treffern.** Die Frage vom 13. Dezember 2026: breit stehen statt mit den Füßen zusammen, und
nicht so schnelle, kleine Schritte wie ein Roboter. Gemessen auf denselben Läufen. Ein Fuß steht, wo sein tiefster Punkt
weniger als 3 cm über dem Boden ist und er langsamer als 0,3 m/s geht; ein Aufsatz zählt, wo er mehr als 5 cm weiter
wieder steht.

| 12 Stile, Gamepad / zufällig | Aufsätze je s | Weg seit dem letzten Aufsatz desselben Fußes | beide Füße stehen | quer auseinander |
|---|---:|---:|---:|---:|
| die Aufnahmen allein, ohne Netz | 2,27 / 2,08 | 1,17 / 0,76 m | 6 / 23 % | 21 / 20 cm |
| mit Netz, nicht nach Treffern | 2,41 / 2,67 | 0,82 / 0,49 m | 7 / 18 % | 24 / 24 cm |
| mit Netz, 2 s nach Treffern | 3,59 / 3,80 | 0,68 / 0,47 m | 3 / 9 % | 26 / 25 cm |

- **Die Füße stehen nicht zu eng.** Mit Netz stehen sie 3 bis 5 cm weiter auseinander als in den Aufnahmen.
- **Die Schritte sind zu häufig und zu kurz.** Nach Treffern setzt die Figur die Füße 50 % öfter auf als sonst und steht
  kaum auf beiden. Schon ohne Treffer hebt das Netz die Füße etwa doppelt so oft über 4 cm wie die Aufnahmen (gezählt
  in Neutral, Drunk, Zombie und Old: 1,86 / 1,27 statt 0,98 / 0,52 je s).
- **Kein Schalter der Bibliothek ändert das.** Seltener auffangen (alle 0,25 oder 0,5 s statt alle 0,1 s): 3,60 / 3,83
  und 3,49 / 3,71 Aufsätze je s nach Treffern, aber gefallen 42,9 / 36,7 und 48,4 / 45,9 % statt 35,8 / 31,6 %. Beim
  Auffangen mit halbem oder drei Vierteln des Tempos des Körpers suchen, die Füße stärker zur Animation ziehen (0,8 und
  1,2 statt 0,45) oder die Beine zu den Winkeln der Animation (0,15 und 0,4): 2,56 bis 2,61 / 2,39 bis 2,42 gehobene
  Schritte je s nach Treffern statt 2,61 / 2,42, gefallen 35,9 bis 38,3 / 31,1 bis 34,3 %.
- **Das hastige Treten kommt vom Netz** (nachgemessen am 14. Dezember 2026: nur bei Treffern, die stärker sind als die
  Stöße im Training, siehe „Wie stark ein Treffer sein darf“). Abhilfe wäre im Training: eine Strafe für schnell
  wechselnde Ausgaben (`compute_action_rate_l2` von ProtoMotions, in deren Rezepten `mlp_bm_l2c2.py` und
  `anatomical_soma_fsq_mimic.py` mit Gewicht −0,1) und eine höhere Strafe für Fußkontakte, die nicht zur Aufnahme passen
  (heute −0,1). Nicht in Training 8 aufgenommen: Dort ändern sich schon drei Dinge (Korrekturen statt Winkel, Hände und
  Füße, die Reibung); mit einer vierten wäre nicht mehr zu sehen, was was bewirkt.

## Zurück in die Animation (F103 E4, 13. Dezember 2026)

Die Idee der Roadmap: Das Netz führt nur die Figuren, bei denen es zählt (nah an der Kamera, getroffen, auf Schutt),
alle anderen laufen als Animation. Bisher gab es nur den Hinweg, `nbFigure_TrackAnimation`: Eine geführte Figur blieb
beim Netz, bis sie fiel.

**Gebaut:** `nbFigure_StopTracking` gibt eine Figur, die nach einer Bank ihrer Animation folgt, an die Animation zurück,
sobald sie ruhig ist.

- **Ruhig** heißt: Eine halbe Sekunde lang lagen bei jeder Entscheidung alle Knochen und der Ankerknochen höchstens
  0,2 m neben der Stelle, zu der die Entscheidung davor sie schickte (`NB_TRACK_CALM_NEAR` und `NB_TRACK_CALM_TIME` in
  `figure_track.c`). Sonst gibt die Funktion `false` zurück und ändert nichts; das Spiel fragt im nächsten Update wieder.
- **Der Wechsel** geschieht im nächsten Update der Figur, nach dem Schritt der Physik: Die Kapsel rückt unter das
  Becken, die Knochen werden wieder kinematisch, und die Animation blendet über 0,6 s von der Haltung und den
  Geschwindigkeiten des Körpers ein (`nbMatchFromBody` in `figure_match.c`). Ein Sturz vor diesem Update hebt den
  Wechsel auf.
- **Wieder zum Netz** geht es mit `nbFigure_TrackAnimation`, auch mitten im Gehen.
- **Nur nach einer Bank.** Mit dem berechneten Gang oder während eines Clips gibt die Funktion `false` zurück, siehe
  „Versucht und verworfen“.

**Rechenzeit:** 16 Figuren nach einer Bank kosten animiert 0,27 bis 0,29 ms je Schritt der Welt, vom Netz geführt 3,9
bis 4,1 ms (ein Thread, je drei Läufe von 20 s, `nebenan_match_check [--track NETZ] --bank BANK cost 16 20 5`). Eine
animierte Figur kostet also rund ein Fünfzehntel. Seit E5 rechnen die Netze auf allen Threads der Welt, mit 8 Threads
sind es 1,5 ms, siehe „Die Netze aller Figuren auf allen Kernen“.

**Gemessen** mit `nebenan_match_check --track NETZ --bank BANK --toggle 3 3`: Die Figur folgt 3 s dem Netz, wird dann in
jedem Update gefragt, bis sie zurückgeht, ist 3 s animiert, und das Netz übernimmt wieder. Netz von Training 6 (Mittel
der Epochen 6000 bis 8000), die 12 Bänke von R4, Saaten 31 und 67, je Steuerung (wie mit dem Gamepad / zufällig) 144
Minuten. Der **Ruck** ist die größte Änderung der Geschwindigkeit eines Knochens zwischen zwei Updates, in m/s². Gezählt
wird der größte Ruck in den 40 Updates (0,67 s) nach einem Wechsel, gegen Fenster gleicher Länge an anderer Stelle. Die
Werte sind Mittel über die 24 Läufe, je Lauf Median / 95. Perzentil der Fenster.

| Ruck in m/s², Gamepad / zufällig | Median | 95. Perzentil |
|---|---:|---:|
| alle Knochen, nach dem Wechsel zur Animation | 101 / 89 | 170 / 168 |
| alle Knochen, nach dem Wechsel zum Netz | 99 / 90 | 201 / 191 |
| alle Knochen, sonst (meist unter dem Netz) | 82 / 74 | 166 / 170 |
| alle Knochen, Fenster nur in der Animation | 72 / 64 | 121 / 131 |
| Becken, nach dem Wechsel zur Animation | 17,3 / 13,5 | 27,9 / 27,5 |
| Becken, nach dem Wechsel zum Netz | 25,1 / 20,2 | 47,8 / 40,5 |
| Becken, sonst | 21,2 / 17,0 | 35,0 / 33,8 |

- **Wechsel:** 1340 / 1418 Mal zurück zur Animation, 1330 / 1406 Mal wieder zum Netz. Kein Sturz in den 2 s nach einer
  Übernahme durch das Netz, in allen Läufen zusammen 0 / 1 Sturz. Auf frischen Saaten waren es 5 Stürze nach 5457
  Übernahmen, siehe „Bestätigt“ und „Stürze nach der Übernahme“.
- **Wartezeit:** In 20 von 24 Läufen je Steuerung geht die Figur im Median sofort zurück (unter 0,1 s). Die Ausnahmen
  sind Stile, die selten innerhalb von 0,2 m liegen: Zombie wartet im Median 27,7 / 2,6 s, March 6,2 / 0,8 s; Drunk und
  OnPhoneLeft gehen im Median sofort, im schlechtesten Zwanzigstel nach 13,6 und 2,8 s (Gamepad). Animiert war die Figur
  42 / 46 % der Zeit, 50 % wären das Höchste.
- **Bitgleich** mit einem und mit vier Threads in allen 48 Läufen.
- **Die Grenzen:** Der typische Ruck nach dem Wechsel zur Animation ist rund ein Fünftel größer als sonst (in 22 / 21
  von 24 Läufen über dem Median der anderen Fenster), die Spitzen sind gleich (das 95. Perzentil liegt in 11 / 9 von 24
  Läufen darüber, am deutlichsten bei Angry und WideLegs mit rund 250 gegen 150 bis 220). Das Becken ist beim Wechsel
  ruhiger als sonst. Stehende Füße rutschen in den 0,67 s nach dem Wechsel im Median mit 0,33 / 0,20 m/s, über den
  ganzen Lauf mit 0,14 / 0,08 m/s: Die Bank hat keine IK, die Füße gehen von dort, wo der Körper sie hatte, dorthin, wo
  die Aufnahme sie hat.

**Bestätigt auf vier frischen Saaten** (191, 193, 197 und 199, dieselben 12 Bänke, je Steuerung 288 Minuten, Gamepad
/ zufällig):

| Ruck in m/s², Gamepad / zufällig | Median | 95. Perzentil |
|---|---:|---:|
| alle Knochen, nach dem Wechsel zur Animation | 101 / 88 | 167 / 166 |
| alle Knochen, nach dem Wechsel zum Netz | 102 / 89 | 196 / 186 |
| alle Knochen, sonst | 82 / 74 | 167 / 168 |
| Becken, nach dem Wechsel zur Animation | 18,5 / 13,9 | 29,2 / 27,6 |
| Becken, nach dem Wechsel zum Netz | 27,3 / 19,8 | 49,1 / 41,2 |
| Becken, sonst | 21,7 / 17,2 | 35,7 / 34,2 |

- **Wie auf den Test-Saaten:** 2680 / 2826 Mal zurück, 2657 / 2800 Mal wieder zum Netz, animiert 42,5 / 46,3 % der
  Zeit. Der Median nach dem Wechsel zur Animation liegt in 44 / 41 von 48 Läufen über dem der anderen Fenster, das 95.
  Perzentil in 22 / 18. Stehende Füße rutschen nach dem Wechsel im Median mit 0,33 / 0,21 m/s, über den ganzen Lauf
  mit 0,15 / 0,08 m/s. Alle 96 Läufe bitgleich mit einem und mit vier Threads.
- **Wartezeit:** In 33 / 40 von 48 Läufen im Median sofort. Zombie wartet im Median 18,6 / 2,5 s, March 4,6 / 0,5 s;
  Drunk 0,4 / 0 s (95. Perzentil 9,5 / 3,1 s), OnPhoneLeft 0,2 / 0 s (4,7 / 2,2 s).
- **Anders als auf den Test-Saaten:** 2 / 3 Stürze in den 2 s nach einer Übernahme durch das Netz, also 5 nach 5457
  Übernahmen. Ohne Wechsel fiel die Figur auf denselben Saaten in 288 Minuten je Steuerung 0 / 0 Mal (mit dem alten
  Anheben 1 / 0 Mal), die Knochen lagen 0,150 / 0,137 m neben ihrem Ziel.

**Stürze nach der Übernahme.** Die fünf Stürze (OnPhoneLeft zweimal, March, LeanLeft, Drunk) kamen 0,47 bis 1,07 s nach
der Übernahme, das Becken ging dabei mit 0,7 bis 2,3 m/s. Mit dem alten Anheben um 5 cm fiel die Figur auf denselben
Saaten nach keiner von 5457 Übernahmen. Das sah aus, als schütze das Anheben, deshalb ist es nachgemessen
(Mess-Build mit Schaltern, dieselben 96 Läufe, je rund 5450 Übernahmen):

| Anheben bei der Übernahme | Stürze in 2 s | Becken-Ruck danach, Median / 95. (Gamepad) | weiter als 0,4 / 0,5 / 0,6 m |
|---|---:|---:|---:|
| keins (gebaut) | 5 | 27 / 49 | 61 / 13 / 6 |
| nur, was ein Fuß tiefer als 1,5 cm im Boden steckt | 4 | 33 / 90 | nicht gemessen |
| so weit, wie der tiefste Fuß im Boden steckt | 2 | 54 / 143 | 53 / 13 / 5 |
| immer 2 cm | 1 | 85 / 92 | 55 / 11 / 2 |
| immer 5 cm (bis 13. Dezember) | 0 | 194 / 200 | 61 / 16 / 7 |

Die letzte Spalte zählt die Übernahmen, nach denen der fernste Knochen in der ersten Sekunde weiter als 0,4, 0,5 und
0,6 m von seinem Ziel lag. Der Median dieser größten Abweichung ist 0,172 m ohne Anheben und 0,175 m mit 5 cm.

- **Die Füße stecken im Boden, aber daran liegt es nicht.** Die Animation nach einer Bank hat keine IK: Bei der
  Übernahme lag die tiefste Ecke eines Fußes im Median 1 cm im Boden, im schlechtesten Zwanzigstel 3,3 cm, einmal
  7,9 cm. Steckt ein Fuß tiefer als 4 cm, liegt ein Knochen danach öfter weiter als 0,4 m daneben (4,0 % von 124
  Übernahmen gegen 0,7 % von 2755 mit höchstens 1 cm). Mit dem Anheben um 5 cm, bei dem kein Fuß im Boden bleibt, ist
  es bei denselben Augenblicken genauso (2,2 gegen 0,7 %). Der Augenblick ist schwer, nicht das Eindringen: Der Fuß
  steckt dort tief, wo die Figur schnell geht und sich abdrückt.
- **Das Tempo zählt.** Ohne Anheben lag ein Knochen weiter als 0,4 m daneben nach 0,4 % der Übernahmen im Stand
  (unter 0,3 m/s), 0,7 % bis 1 m/s, 1,2 % bis 1,5 m/s, 1,9 % bis 2,5 m/s und 3,1 % darüber (65 Übernahmen). Die Stürze
  selbst häufen sich im Rennen nicht: 2 nach 1597 Übernahmen über 1,5 m/s, 3 nach 3860 anderen.
- **Dieselbe Übernahme, einmal so und einmal anders.** Die Läufe sind bitgleich, also lässt sich ein Lauf bis zu einer
  Übernahme wiederholen und nur dort das Anheben ändern. 829 Übernahmen ohne Anheben (alle 314 mit mehr als 0,3 m und
  jede zehnte der anderen) noch einmal mit 5 cm: Von den 4 Stürzen in der ersten Sekunde fiel die Figur 3 Mal wieder,
  dazu einmal, wo sie vorher nicht fiel; weiter als 0,5 m 12 statt 13 Mal; bei den 515 gewöhnlichen Übernahmen lag sie
  mit Anheben 81 Mal um mehr als 2 cm weiter daneben und 38 Mal näher. Umgekehrt 917 Übernahmen mit 5 cm noch einmal
  ohne: 241 Mal näher, 91 Mal weiter, weiter als 0,5 m 11 statt 16 Mal, kein Sturz. Zur Kontrolle 42 Übernahmen
  unverändert wiederholt: alle gleich.
- **Ergebnis:** Das Anheben rettet die Stürze nicht, sie kommen vom Augenblick der Übernahme; die 5 gegen 0 waren
  verschiedene Verläufe, nicht die Wirkung des Anhebens. Es bleibt ohne Anheben. Mit dem Netz von Training 6 endet
  etwa eine von 1600 Übernahmen in einem Sturz (5 von 8193 auf sechs Saaten). Ein Spiel, das wählen kann, gibt die
  Figur dem Netz, während sie langsam ist.

**Das Anheben um 5 cm entfällt**, wenn eine Figur beginnt, ihrer eigenen Animation zu folgen. Bisher hob
`nbFigure_TrackAnimation` die Knochen an, wie das Training seine Figuren über eine Bewegung setzt (`ref_respawn_offset`).
Eine Figur, die das Netz im Gehen übernimmt, fiel danach zurück auf ihre Füße: In Neutral (Gamepad, Saat 31) ruckte das
Becken nach der Übernahme mit 193 / 197 m/s² (Median / 95. Perzentil), ohne Anheben mit 19 / 35, sonst 19 / 33. Mit
Stößen wie in Training 7 (`--push 0.5 0.1 0.5 1.5 4`, 12 Bänke, Saaten 31, 67, 149 und 151, rund 6960 / 6710 Stöße) fiel
die Figur ohne Anheben 0 / 1 Mal, mit Anheben 1 / 1 Mal, die Knochen lagen gleich weit daneben (0,155 / 0,143 m). Für
`nbFigure_TrackMotion` bleibt das Anheben, dort beginnt die Figur wie im Training über dem ersten Bild einer Bewegung.
Die Prüfsummen von `TrackAnimationTest` und `TrackCatchTest` haben sich dadurch geändert.

**Der Weg dahin** (Neutral, Gamepad, Saat 31, 56 bis 64 Wechsel; Ruck nach dem Wechsel zur Animation als Median / 95.
Perzentil / größter):

| Variante | alle Knochen | Becken (Median / 95.) |
|---|---:|---:|
| Wechsel beim Aufruf, Animation beginnt ohne Geschwindigkeit, ruhig ab 0,15 m | 204 / 499 / 704 | 74 / 152 |
| wie oben, mit den Geschwindigkeiten des Körpers | 186 / 399 / 417 | 66 / 128 |
| Wechsel erst im Update der Figur, nach der Physik | 116 / 193 / 225 | 14 / 28 |
| wie oben, ohne Geschwindigkeit | 120 / 235 / 699 | 24 / 60 |
| ruhig ab 0,2 m statt 0,15 m | 109 / 201 / 259 | 17 / 31 |
| jede Richtung der Drehung blendet für sich aus | 106 / 180 / 201 | 17 / 31 |
| wie oben, ohne das verkürzte Ausblenden der Bank | 104 / 158 / 262 | 17 / 31 |
| wie oben, über 0,6 s statt 0,25 s (gebaut) | 96 / 142 / 193 | 17 / 29 |
| wie oben, über 1 s | 96 / 143 / 193 | 17 / 28 |
| zum Vergleich: Fenster an anderer Stelle | 74 / 138 / 203 | 21 / 32 |

Zwei Ursachen machten den Ruck aus. Erstens läuft die Physik im Schritt der Welt vor den Figuren: Beim Wechsel im
Aufruf begann die Animation mit der Haltung von vor dem Schritt, und die Knochen standen ein Update lang still. Zweitens
nimmt die Überblendung der Bank die Geschwindigkeit nur entlang der Achse mit, um die der Körper von der Aufnahme
abweicht. Liegt er nah an der Aufnahme, geht fast die ganze Geschwindigkeit verloren, ein Fuß ruckte im zweiten Update
mit 2 m/s. Für den Rückweg blendet deshalb jede der drei Richtungen für sich aus.

**Versucht und verworfen** (dieselbe Messung, Ruck nach dem Wechsel zur Animation):

- **Die Kapsel stehen lassen**, statt sie unter das Becken zu rücken: 523 / 962 / 990, Becken 443 / 838.
- **Aus der eingefrorenen Haltung überblenden** (`nbStartFade`), statt mit der Überblendung der Bank: 472 / 1045 / 1217,
  Becken 77 / 186.
- **Ohne Bank, mit dem berechneten Gang** (geht nur über die eingefrorene Haltung): 529 / 999 / 1040, Becken 145 / 553
  (Gamepad) und 457 / 1059 / 1199, Becken 34 / 521 (zufällig). Je 2 von 51 und 56 Übernahmen durch das Netz endeten
  in 2 s in einem Sturz, und die Figur fiel 8 / 4 Mal in 6 Minuten. Deshalb gibt es den Rückweg nur nach einer Bank.
- **Eine engere Schwelle für „ruhig“:** Ab 0,15 m wartet die Figur im Median 0,4 s und im schlechtesten Zwanzigstel
  4,3 s, animiert 44 statt 49,5 % der Zeit, der Ruck gleich (116 / 193 / 225). Ab 0,1 m wartet sie 0,8 s und bis
  11,6 s, animiert 31 %; das Becken ist ruhiger (9 / 18), alle Knochen nicht (101 / 199 / 204). Beides gemessen, als
  noch nur eine Achse ausblendete.
- **Länger überblenden, solange nur eine Achse ausblendet** (0,4 und 0,6 s statt 0,25 s): 113 / 191 / 216 und
  114 / 192 / 213 gegen 116 / 193 / 225, keine Wirkung.

**Offen:** Wie es aussieht, zeigt die Demo (Taste N, am Gamepad Y). Die Füße rutschen beim Wechsel, dagegen hülfe eine
IK hinter der Bank (R5 der Roadmap); sie nähme auch die Füße aus dem Boden, in dem sie in der Animation bis zu einigen
Zentimetern stecken. Etwa eine von 1600 Übernahmen durch das Netz endet in einem Sturz, öfter kommt die Figur dabei im
schnellen Gehen weit von ihrer Bewegung ab. Wann das Spiel eine Figur dem Netz gibt und wann es sie zurücknimmt, entscheidet
das Spiel; eine Regel dafür (Abstand zur Kamera, Treffer, Untergrund) ist nicht gebaut. Zombie und March kommen mit dem
Netz von Training 6 selten zur Ruhe.

## Früher suchen, wenn die Steuerung sich ändert (F103 F3, 13. Dezember 2026)

Die Idee der Roadmap: Die Figur sucht alle 0,15 s in ihrer Bank. Ändert das Spiel die Steuerung kurz nach einer Suche,
geht sie bis zu 0,15 s weiter wie bisher. (Bei 60 Updates je Sekunde sind es sogar zehn Updates, 0,167 s: Die Uhr steht
nach neun Updates wegen der Rundung noch bei 1e-8 s.)

**Gebaut:** Hat sich die Steuerung deutlich geändert, seit die Figur zuletzt gesucht hat, sucht sie innerhalb von 0,05 s
wieder, bei 60 Updates je Sekunde im dritten Update mit der neuen Steuerung (`NB_MATCH_STEERED`,
`NB_MATCH_STEERED_TURN` und `NB_MATCH_SOON` in `figure_match.c`).

- **Deutlich** heißt: das gesteuerte Tempo um mehr als 0,3 m/s (für die Figur von 1,8 m, sonst im Maßstab), oder, wo
  die Figur eine Blickrichtung halten soll, diese um mehr als 0,35 rad (20°).
- **Sonst ändert sich nichts:** Ein Wechsel geschieht weiter nur, wenn ein anderes Bild deutlich besser passt
  (`NB_MATCH_BETTER`), und die Vorausschau dreht weiter höchstens so schnell, wie ein Läufer kann (`NB_MATCH_ACCEL`).
- **Nicht gemessen und nicht gebaut:** Dass die Figur neu in Laufrichtung schauen soll oder nicht mehr
  (`faceVelocity`), zählt nicht als Änderung.

**Gemessen** mit `nebenan_match_check`, das dafür eine neue Zeile ausgibt (`answered the steering after …`):

- **Reaktion:** die Zeit, bis das Becken (geglättet) ein Viertel des Wegs von seiner Geschwindigkeit am Anfang des
  Teils zur gesteuerten zurückgelegt hat, für Teile, deren Steuerung mehr als 0,5 m/s woanders liegt.
- **Erster Wechsel:** die Zeit, bis die Figur im Teil zum ersten Mal zu einem anderen Bild der Bank übergeht.

Die 12 Bänke von R4, je Lauf 6 Minuten, gesteuert wie mit dem Gamepad (`pad`) und zufällig (`random`).

**Die Animation allein** (Saaten 31 und 67, je 24 Läufe; Werte Gamepad / zufällig):

| Variante | Reaktion im Mittel | Erster Wechsel, Mittel | Erster Wechsel, Median | Suchen |
|---|---|---|---|---|
| vorher | 0,343 / 0,333 s | 0,192 / 0,134 s | 0,083 / 0,083 s | 56 912 / 54 887 |
| **innerhalb 0,05 s (gebaut)** | **0,310 / 0,296 s** | **0,149 / 0,089 s** | **0,033 / 0,033 s** | **57 474 / 55 789** |
| im selben Update, ab 0,3 m/s und 20° | 0,288 / 0,268 s | 0,129 / 0,059 s | 0 / 0 s | 57 849 / 56 178 |
| im selben Update, ab 0,15 m/s und 10° | 0,288 / 0,268 s | 0,129 / 0,059 s | 0 / 0 s | nicht gezählt |
| im selben Update, ab 0,6 m/s und 40° | 0,289 / 0,269 s | 0,135 / 0,062 s | 0 / 0 s | nicht gezählt |
| im selben Update, ab 1,0 m/s und 60° | 0,296 / 0,277 s | 0,136 / 0,070 s | 0 / 0 s | nicht gezählt |
| im selben Update, frühestens 0,05 s nach einer Suche | 0,298 / 0,277 s | 0,146 / 0,069 s | 0 / 0 s | nicht gezählt |
| stattdessen alle 0,1 s suchen | 0,324 / 0,317 s | 0,166 / 0,107 s | 0,067 / 0,050 s | nicht gezählt |
| stattdessen alle 0,075 s suchen | 0,314 / 0,298 s | 0,152 / 0,087 s | 0,050 / 0,033 s | nicht gezählt |

Das Rutschen stehender Füße (0,203 / 0,070 statt 0,206 / 0,071 m/s), der Abstand zum gesteuerten Tempo und Weg, die
Bilder über einer Gelenkgrenze (1,06 / 2,60 statt 1,08 / 2,71 %) und der größte Ruck blieben in allen Varianten gleich.
Häufiger suchen wechselt öfter: mit 0,1 s 3 und 7 % mehr Wechsel, mit 0,075 s 6 und 9 %, gebaut 1 und 2 %.

**Mit einem Stick, der wandert.** Die Zufallssteuerung springt in einem Update auf den neuen Wert. Ein echter Stick
braucht dafür einige Updates. Mit einer gesteuerten Geschwindigkeit, die sich höchstens mit 50 m/s² ändert, bringt das
Suchen im selben Update nichts mehr über die Wartezeit hinaus, kostet aber mehr Suchen, weil die Schwelle unterwegs
mehrmals überschritten wird:

| Variante | Reaktion im Mittel | Suchen |
|---|---|---|
| vorher | 0,355 / 0,337 s | 56 912 / 54 885 |
| **innerhalb 0,05 s (gebaut)** | **0,310 / 0,297 s** | **57 810 / 56 070** (+1,6 / +2,2 %) |
| im selben Update | 0,307 / 0,296 s | 60 344 / 58 519 (+6,0 / +6,6 %) |
| im selben Update, frühestens 0,05 s nach einer Suche | 0,315 / 0,309 s | 58 412 / 56 715 |
| im selben Update, frühestens 0,1 s nach einer Suche | 0,335 / 0,323 s | 57 582 / 55 762 |
| im selben Update, ab 1,0 m/s und 60° | 0,318 / 0,298 s | 57 886 / 56 195 |

**Mit dem Netz** von Training 6 (Mittel der Epochen 6000 bis 8000). „Aufgefangen“ zählt, wie oft die Animation den
Körper auffing, den das Netz verloren hatte (E2). Je Zeile 96 Läufe, 9,6 Stunden:

| Saaten, Steuerung | Variante | Stürze | Aufgefangen | Reaktion | Fehler im Mittel |
|---|---|---|---|---|---|
| 31 67 149 151 211 223 227 229, Gamepad | vorher | 0 | 8 | 0,477 s | 0,149 m |
| | im selben Update | 3 | 32 | 0,425 s | 0,150 m |
| | innerhalb 0,05 s | 1 | 25 | 0,448 s | 0,150 m |
| 233 239 241 251 257 263 269 271, Gamepad | vorher | 1 | 30 | 0,475 s | 0,150 m |
| | im selben Update | 0 | 11 | 0,424 s | 0,150 m |
| | innerhalb 0,05 s | 0 | 12 | 0,443 s | 0,150 m |
| 31 67 149 151 211 223 227 229, zufällig | vorher | 1 | 32 | 0,441 s | 0,137 m |
| | im selben Update | 3 | 31 | 0,376 s | 0,137 m |
| | im selben Update, frühestens 0,05 s nach einer Suche | 4 | 25 | 0,385 s | 0,138 m |
| | innerhalb 0,05 s | 0 | 19 | 0,402 s | 0,138 m |

Nach den ersten acht Saaten sah es aus, als verlöre das Netz den Körper öfter, wenn die Figur früher sucht (8 gegen 32
und 25 Mal aufgefangen). Acht neue Saaten drehten das um (30 gegen 11 und 12). Es war Zufall der Saaten: Fast jedes
Auffangen kam innerhalb von 2 s nach einer Änderung der Steuerung (auf den frischen Saaten in 79 von 80 Teilen mit
einem Auffangen), meist beim Rennen mit einer Wende über 45°, vorher wie nachher.

**Bestätigt** auf acht frischen Saaten (277 281 283 293 307 311 313 317), die keine Wahl mitbestimmt haben, nur noch
vorher gegen gebaut, je 96 Läufe:

| Steuerung | Variante | Stürze | Aufgefangen | Teile mit Auffangen | Reaktion | Erster Wechsel, Median | Fehler im Mittel |
|---|---|---|---|---|---|---|---|
| Gamepad | vorher | 0 | 27 | 16 | 0,477 s | 0,100 s | 0,149 m |
| | gebaut | 1 | 24 | 17 | 0,446 s | 0,033 s | 0,149 m |
| zufällig | vorher | 3 | 38 | 20 | 0,447 s | 0,083 s | 0,137 m |
| | gebaut | 2 | 38 | 27 | 0,406 s | 0,033 s | 0,138 m |

**Alles zusammen** (288 Läufe Gamepad und 192 zufällig, 48 Stunden): gebaut 4 Stürze und 118 Mal aufgefangen, vorher 5
und 135. Die Figur reagiert mit dem Netz 0,03 s (Gamepad) und 0,04 s (zufällig) früher, die Animation allein 0,03 bis
0,04 s. Das Suchen im selben Update wäre noch 0,02 s schneller, fiel aber in 29 Stunden 6 Mal gegen 2 Mal vorher und
1 Mal mit der Wartezeit; das ist zu wenig, um es sicher zu unterscheiden, und mit einem wandernden Stick bringt es
ohnehin nichts. Alle Läufe bitgleich mit einem und vier Threads.

**Die Grenzen:**

- Der Gewinn ist klein: 0,03 bis 0,04 s von 0,34 s (Animation) und 0,45 bis 0,48 s (mit Netz). Der größere Teil der
  Reaktionszeit ist die Vorausschau, die höchstens mit 3 m/s² dreht, und die Überblendung von 0,25 s, mit dem Netz dazu
  der Geist, der zwei Entscheidungen vorausläuft.
- Zufällig gesteuert hatten auf den frischen Saaten 27 statt 20 Teile ein Auffangen, bei gleich vielen Auffangen (38)
  und 2 statt 3 Stürzen. Auf den acht alten Saaten waren es 19 statt 32 Auffangen. Ein Nachteil ist nicht belegt,
  ausgeschlossen ist er bei so seltenen Ereignissen nicht.
- Der Unit-Test `MatchSteeredTest` prüft den Takt (drittes Update statt bis zum zehnten, kleine Änderungen wie vorher),
  nicht die Reaktion der Figur; die steht nur in den Messungen oben.

## Das Drehen um den Fuß in der Überblendung (F103 F4, 14. Dezember 2026): gemessen, nicht gebaut

Der Verdacht der Roadmap: Dreht die Figur um ihren Standfuß (`nbMatchPivot`), bekommt die Kapsel dafür einen kleinen
Anteil Tempo. Bei einem Wechsel blendet die Kapsel von ihrem ganzen Tempo aus über, samt diesem Anteil, und der neue
Anteil kommt in jedem Update dazu: eine Viertelsekunde lang zählt er doppelt. Das könnte einen Teil des Rutschens
stehender Füße nach Wechseln erklären.

**Gemessen** im Mess-Build (`~/nb-f4`, nicht im Repository), der das Rutschen stehender Füße getrennt zählt: in den
0,25 s nach einem Wechsel (36 % aller Bilder mit stehendem Fuß) und sonst. Die Animation allein, die 12 Bänke von R4,
Saaten 31 und 67, je 24 Läufe von 6 Minuten, Gamepad / zufällig. Die Folge der Bilder ist in allen Varianten dieselbe
(14 009 / 13 996 Wechsel), nur die Kapsel geht anders.

| Variante | Rutschen nach Wechsel, Mittel | Rutschen nach Wechsel, Median | Rutschen sonst, Median | Ruck des Beckens, Mittel | Reaktion |
|---|---|---|---|---|---|
| heute | 0,469 / 0,415 m/s | 0,345 / 0,258 m/s | 0,127 / 0,035 m/s | 35,7 / 38,7 m/s² | 0,310 / 0,296 s |
| F4: der Anteil des Updates davor bleibt aus der Überblendung | 0,467 / 0,414 | 0,343 / 0,257 | gleich | 35,9 / 38,7 | gleich |
| das Tempo der Kapsel samt Anteil geht stetig über den Wechsel | 0,468 / 0,414 | 0,342 / 0,257 | gleich | 35,7 / 38,6 | gleich |
| Gegenprobe: das Tempo der Kapsel gar nicht überblenden | 0,476 / 0,413 | 0,358 / 0,260 | gleich | 80,2 / 98,6 | 0,266 / 0,228 s |

**Ergebnis:** Der Verdacht bestätigt sich nicht. F4 nimmt dem Rutschen nach einem Wechsel 0,002 m/s von 0,345 m/s, unter
einem Prozent; der Median über alle Bilder bleibt bei 0,203 / 0,070 m/s. Die Gegenprobe zeigt, warum: Auch ganz ohne
Überblendung des Tempos rutschen die Füße nach einem Wechsel gleich stark. Das Rutschen kommt also nicht vom Tempo der
Kapsel, sondern davon, dass die Haltung überblendet: Der Fuß steht im neuen Bild woanders als im alten und wandert in
der Viertelsekunde dorthin. Nach einem Wechsel rutscht ein stehender Fuß im Median 0,35 / 0,26 m/s, sonst 0,13 /
0,035 m/s. Dagegen hilft eine IK, die den stehenden Fuß festhält (R5 der Roadmap), nicht die Kapsel. Nicht gebaut, weil
es alle Läufe nach einer Bank auf das Bit ändert und nichts Messbares bringt. Mit dem Netz nicht gemessen.

**Nebenbei gesehen:** Ohne Überblendung des Tempos reagiert die Figur 0,04 bis 0,07 s früher auf die Steuerung, mehr
als F3 brachte, aber das Becken ruckt mehr als doppelt so stark. Ob eine kürzere Überblendung des Tempos (unter 0,25 s)
einen Teil davon ohne den Ruck holt, ist nicht gemessen.

## Aufnahmen von Stößen, Stolpern und Stürzen geladen (14. Dezember 2026): gemessen

Auf Wunsch des Nutzers geladen, die Lizenzen an der Quelle gelesen, siehe E16 der Roadmap. Die Daten liegen auf seinem
PC unter `~/data/` in Ubuntu, nicht im Repo.

**CrowdDNA** (Thomas Chatagnon, Inria, DOI 10.5281/zenodo.10512652, CC BY 4.0; die Prüfsummen gleich denen von Zenodo):
21 Erwachsene (im Mittel 70 kg, 1,74 m), im Stand mit einer Stange auf Schulterhöhe gestoßen, aus 0, 45, 90, 135 und
180°, in drei Stärken, mit und ohne Kopfhörer und Sichtschutz: 1260 Versuche von 2 bis 15 s. Je Versuch 40 Marker am
Körper und 3 an der Stange (C3D, 200 Bilder je s, in mm), die Kraft der Stange, der Schwerpunkt und 41 Gelenkachsen
eines eigenen Körpermodells (CSV). Über alle 1260 gemessen; ein Schritt heißt hier, dass ein Marker an Ferse oder Zehen
10 cm oder weiter von dort kam, wo er in den ersten 0,2 s stand:

| Stärke | Impuls der Stange, Median | Spitze der Kraft | mit Schritt |
|---|---:|---:|---:|
| leicht | 14,6 N s | 50 bis 57 N | 19 % |
| mittel | 22,9 N s | 63 bis 74 N | 52 % |
| stark | 33,4 N s | 81 bis 100 N | 84 % |

Die Winkel der Versuche sagen, wohin die Person gestoßen wird: 0° nach links, 45° nach vorn links, 90° nach vorn (der
Stoß kommt von hinten), 135° nach vorn rechts, 180° nach rechts. Von vorn wird niemand gestoßen. Mit Schritt, je Winkel:

| Stärke | 0° | 45° | 90° | 135° | 180° |
|---|---:|---:|---:|---:|---:|
| leicht | 12 % | 23 % | 36 % | 17 % | 11 % |
| mittel | 49 % | 48 % | 85 % | 48 % | 40 % |
| stark | 94 % | 76 % | 99 % | 75 % | 83 % |

- **Von hinten** kommt am ehesten ein Schritt: stark in 99 % der Versuche, der Schwerpunkt wandert dabei im Mittel 0,69
  m. Von der Seite in 94 und 83 %, schräg von hinten in 76 und 75 %.
- **Die beiden Blöcke NI und SI** (mit und ohne Kopfhörer und Sichtschutz) ändern die Quote kaum: stark von hinten 100 /
  98 %, nach links 90 / 98 %, nach rechts 81 / 86 %.
- **Berichtigt am 14. Dezember 2026:** Hier stand zuerst „von der Seite in 99 %“ und „stark seitlich 98 / 100 %“. Das
  war der Winkel 90°, also der Stoß von hinten; die Zuordnung der Winkel stand da noch nicht fest.
- **Der Bereich passt:** Die Stöße reichen von 0 bis 60,7 N s, genau der Bereich, in dem das Netz von Training 6 vom
  ruhigen ins hastige Treten kippt (siehe „Wie stark ein Treffer sein darf“). Für 80 N s gibt es keine Vorbilder, und
  die Personen stehen, sie gehen nicht.
- **Gelenkwinkel liegen schon bei,** nicht nur Marker, wie E16 zuerst schrieb: aber für ein anderes Körpermodell, mit
  Namen wie `RGlenohumeral_J1`.

**CMU** (mocap.cs.cmu.edu; frei für alle Zwecke, auch in verkauften Produkten, nur die Daten nicht weiterverkaufen; ihre
HTTPS-Seite hat ein unvollständiges Zertifikat, geladen über HTTP): 20 Aufnahmen und die Skelette ihrer 8 Personen, 12
MB, 120 Bilder je s.

- **Doppelt:** 139_16 bis 139_18 sind Byte für Byte 77_16 bis 77_18, es bleiben 17 Aufnahmen.
- **Stolpern bewegt sich durch den Raum,** nicht auf der Stelle: 104_13 (StumbleWalk) 4,5 m in 4,6 s, bis 2,3 m/s; 90_17
  (Ausrutschen) 1,9 m in 5,0 s. 90_18 (Teppich weggezogen) fällt aus dem Stand: die Wurzel in 0,5 s von 1,18 auf 0,28 m.
- **Aufstehen** (140_01 bis 140_09, 77_16 bis 77_18) dauert 5 bis 9 s und endet 0,5 bis 0,9 m vom Ort.
- **Kein Sturz, wie wir ihn brauchen:** 90_16 („fall on face“) ist ein Hechtsprung, die Wurzel steigt von 1,16 auf 1,78
  m; 85_07 und 85_15 sind Akrobatik, 22_12 eine Szene mit zwei Personen.

**Was noch fehlt:** CrowdDNA ist inzwischen auf die Figur umgerechnet, siehe den nächsten Abschnitt. CMU noch nicht: es
kommt als ASF und AMC mit eigenem Skelett, und `make_clip.py` kennt das Skelett von 100STYLE und, seit heute, die
Marker von CrowdDNA. Für das Training müsste der Simulator die Figur stoßen wie in der Aufnahme; Richtung, Zeitpunkt und
Verlauf der Kraft liegen bei CrowdDNA dabei.

## Die Stöße von CrowdDNA auf der Figur (14. Dezember 2026): umgerechnet, noch nicht im Training

Die Versuche von CrowdDNA liegen jetzt als Bewegungen der Figur vor, im Format von `export_motion.py`, jeder mit seinem
Stoß. Die Daten bleiben unter `~/data/crowddna/` auf dem PC, nicht im Repo (CC BY 4.0, die Nennung steht bei E16 der
Roadmap). Marker sind reflektierende Punkte, die auf die Haut geklebt sind; eine Reihe ist eine Person in einem Block,
ein Ordner des Datensatzes.

**Die Werkzeuge:**
- `tools/mannequin/c3dfile.py` liest C3D, das Dateiformat der Marker, ohne fremden Code. Auf allen 1260 Dateien gibt es
  Bit für Bit dieselben Werte wie das Paket `c3d` 0.6.0.
- `tools/mannequin/markers.py` macht aus den 40 Markern auf der Haut die Gelenke des Skeletts von 100STYLE, so dass
  `make_clip.py` sie wie eine BVH-Datei auf die Figur bringt. Die Hüftgelenke legt die Formel von Harrington und anderen
  (2007) aus Breite und Tiefe des Beckens fest, die Schultern liegen 17 % der Schulterbreite unter dem Schulterdach (Rab
  und andere 2002), die übrigen Gelenke in der Mitte ihrer zwei Marker. Weil Marker auf der Haut nie genau sitzen, wird
  jede Reihe einmal ausgerichtet: Becken, Rumpf, Kopf und Füße so, dass die Person in den ersten 0,2 s jedes Versuchs
  aufrecht und flach steht, die Hand so, wie der Unterarm liegt.
- `tools/protomotions/export_crowddna.py` rechnet alle Versuche um, auf 12 Kernen in 3,3 min, und schreibt zu jedem den
  Stoß (`NAME.push.json`, alle zusammen in `pushes.csv`): Beginn, Spitze und Ende der Kraft, Impuls, Richtung,
  getroffener Knochen und Höhe.
- `export_motion.py` nimmt jetzt auch `.c3d`. Für BVH bleibt das Ergebnis gleich, geprüft an Neutral_FW, Angry_FW,
  Punch_BR und Akimbo_FW; bei Punch_BR ändern sich nur die Winkel in `qpos`, siehe unten.

**Was herauskommt:** 1182 von 1260 Versuchen, 2,2 bis 15,3 s lang, zusammen 138 min. 35 davon sind aus ihrem Versuch
herausgeschnitten, weil die Kameras vorher oder nachher Bilder falsch hatten. Abgelehnt sind 78:
- 32, in denen die Kameras die Stange beim Stoß nicht ganz sahen, 13 davon in der Reihe S15_NI;
- 13 mit falschen Bildern während des Stoßes;
- 30 mit weniger als 0,2 s sauberer Zeit vor oder 1,0 s nach dem Stoß;
- 3, in denen der Kraftsensor nichts aufzeichnete (S0_SI/PL0_1, S15_SI/PH90_1, S15_SI/PL180_1).

| Stärke | Bewegungen | Impuls, Median (Bereich) | Spitze der Kraft, Mittel |
|---|---:|---:|---:|
| leicht | 400 | 14,3 N s (6,6 bis 36,3) | 54 N |
| mittel | 399 | 22,2 N s (7,8 bis 47,2) | 68 N |
| stark | 383 | 32,8 N s (14,6 bis 60,5) | 88 N |

- **Ein Stoß dauert** im Median 0,56 s (die Kraft über 5 % ihrer Spitze). Danach steht die Person im Median nach 0,56 s
  wieder ruhig, in 95 % nach 1,62 s, höchstens nach 3,08 s.
- **Getroffen** wird die Brust (958), seltener ein Oberarm (links 93, rechts 72) und die untere Brust (57), je einmal
  Hals und Kopf; das Ende der Stange ist dabei in 1,33 bis 1,58 m Höhe auf die Figur gerechnet. Getroffen ist der erste
  Knochen, den die Stange von ihrem Ende aus trifft, mit den echten Formen der Bibliothek. Bis zum 15. Dezember 2026
  galt der Knochen, dessen Kapsel dem Ende der Stange am nächsten lag: die Oberarme 947-mal, die Brust 224-mal, siehe
  „Gegengelesen: das Netz verlassen, die Stöße im Training“.
- **Die Richtung,** in die die Stange drückt, gegen die Blickrichtung zu Beginn, nach links positiv: im Median 88° beim
  Winkel 0, 43° bei 45, −3° bei 90, −48° bei 135 und −89° bei 180. Sie passt also zur Beschriftung.

**Fehler in den Daten, gefunden und behandelt:**
- **Handgelenke:** In 433 der 2520 Unterarme (432 rechte, meist ganze Reihen, in 15 von 42) tragen die beiden Marker am
  Handgelenk vertauschte Namen. Die Hand der Figur kam dann über ihre Grenze gedreht. Erkannt wird das an der Drehung
  des Unterarms, die dann dort liegt, wo kein Unterarm hindreht; die Namen werden zurückgetauscht.
- **Links und rechts:** In 2 Versuchen haben die Kameras die Namen eines Markerpaars an Becken oder Kopf über den ganzen
  Versuch vertauscht; sie werden zurückgetauscht. Kurze Vertauschungen (1 und 79 Bilder) zählen als falsche Bilder.
- **Falsche Bilder** in 77 Versuchen: ein Marker springt (schneller als 10 m/s), zwei Marker auf einem Knochen laufen
  mehr als 3 cm auseinander, ein Paar wechselt die Seite, oder die Drehung des Unterarms springt.
- **Stange:** In S19_NI/PM180_1 tragen ihre drei Marker vertauschte Namen; sie wird darum an ihren drei Abständen
  erkannt, nicht an den Namen. Ihr Endmarker liegt beim Stoß im Median 15 cm von der Oberfläche des Knochens (95 %:
  24 cm), er sitzt also hinter der Berührstelle; als getroffen gilt der nächste Knochen.
- **Falsch beschriftet:** S5_NI/PH135_2. Stange und Becken sagen beide 45°, nicht 135°. Behalten, mit der gemessenen
  Richtung 44°.

**Prüfungen:**
- **Sprünge:** Die größte Drehung eines Knochens in 1/30 s liegt im Median bei 8,6°, in 99 % unter 25,7°, höchstens bei
  37,7°. Die Bewegungen von 100STYLE in Training 8 haben 21,4, 61,9 und 65,4°.
- **Füße** rutschen im Stand 0,32 bis 1,66 cm/s, weniger als bei 100STYLE (0,73 bis 5,20).
- **Gelenkgrenzen:** 448 der 1182 Bewegungen liegen irgendwo über einer Grenze, im Median um 4,9°, höchstens um 38,6°.
  Meist ist es die Drehung des Fußes gegen das Schienbein um die Senkrechte (links in 249, rechts in 147 Bewegungen).

**Zwei Fehler der Umrechnung behoben:**
- **Ein Arm über der Schulter:** `export_motion.py` zerlegt die Drehung eines Kugelgelenks in drei Scharniere
  hintereinander. Ist ein Arm vorn über die Schulter gehoben, braucht das mittlere mehr als 90°, und das gab die
  Zerlegung nicht her: In S10_NI_PL180_1 hält die Person den rechten Arm vorn, die Hand am Gesicht, und das erste
  Scharnier der Schulter lag 140° über seiner Grenze. Dieselbe Drehung hat immer eine zweite Zerlegung; jetzt nimmt das
  Werkzeug die, die weniger über den Grenzen liegt. Beide geben dieselbe Drehung, auf 20 000 zufälligen Drehungen auf
  2·10⁻¹⁴ genau. Das betrifft nur die Winkel in `qpos` und `past`, nicht `local_rot`, aus dem ProtoMotions die Bewegung
  nimmt: Das Training war nie betroffen. Aber die Angaben, wie weit Bewegungen von 100STYLE über einer Grenze liegen,
  waren zu hoch, bei 25 der 242 Stil-Bewegungen und 40 der 360 Bank-Bewegungen von Training 8 um bis zu 117,5°, bei
  Punch_BR 137,5 statt 16,4°.
- **Abgelehnte Versuche** hinterließen ihre Bewegung, 32 Dateien zu viel: Die Stange wurde erst nach dem Schreiben
  geprüft. Jetzt wird vorher geprüft, und Reste eines Versuchs, der abgelehnt wird, werden entfernt.

**Gerade Beine folgen den Kniemarkern (gebaut):** Für ein gestrecktes Bein ist die Ebene, in der es sich beugt, kaum
bestimmt; `make_clip.py` legt sie für 100STYLE dorthin, wo sich das Bein der Datei beim Beugen hindreht. Bei CrowdDNA
liegt diese Achse je Reihe 2 bis 54° neben der Linie zwischen den beiden Kniemarkern, und so gedreht stand ein ruhiger
Oberschenkel verdreht. Bis zum 19. Dezember 2026 nahm ein gerades Bein einer Markeraufnahme die Linie seiner
Kniemarker; seitdem nimmt es die Ebene des Knies aus dem Fuß wie CMU und 100STYLE (`legs_by_foot`, siehe „Fuß folgt
dem Knie“ in `docs/Roadmap.md`: im Stehen ist der Oberschenkel um sich selbst weniger verdreht als mit den
Kniemarkern, 5,4 statt 13,4° im Median). Vorher nahm es die Linie seiner Kniemarker (`keep_knees` in
`markers.py`), ein gebeugtes wie bisher die Ebene seiner Beugung. Für BVH ändert sich nichts. Auf denselben 1182
Versuchen, sonst mit gleichem Code:

| | bisher | Achse beim Beugen, je Reihe (versucht) | gerade Beine nach den Kniemarkern (gebaut) |
|---|---:|---:|---:|
| Bewegungen über irgendeiner Grenze | 504 | 720 | 448 |
| Oberschenkel über seiner Drehgrenze (links / rechts) | 53 / 83 | 170 / 169 | 14 / 23 |
| Drehung des Oberschenkels zu Beginn, 95 % (links / rechts) | 38 / 43° | 47 / 47° | 26 / 26° |
| Fuß zu Beginn um mehr als 20° gegen das Schienbein gedreht (l. / r.) | 318 / 172 | 522 / 367 | 181 / 134 |

Auf 300 Bewegungen aus zehn Reihen dreht sich ein Oberschenkel in 1/30 s höchstens um 22,2° statt 32,8°, und die
Sprunggelenke der Figur liegen so nah an denen der Aufnahme wie vorher (95 % je Bewegung im Median 4,4 cm, beide Male).

Die Arme sind gleich geblieben: Mit der Linie ihrer Ellbogenmarker ändert sich an ihnen weniger als 1° (auf 240
Bewegungen geprüft), sie behalten ihre Achse.

**Versucht und verworfen:**
- **Die Achse beim Beugen je Reihe als Ausrichtung** (Spalte in der Mitte oben): Gemessen ist sie sauber. Aus den
  Bildern, in denen Knie oder Ellbogen mehr als 30° gebeugt sind, liegt die Achse, um die sie sich beugen, je Reihe
  6 bis 54° (Knie links), 2 bis 42° (Knie rechts) und 5 bis 37° (Ellbogen) neben der Linie der Marker. Danach
  ausgerichtet bleibt je Reihe im Median weniger als 1° übrig. Aber ein ruhig stehendes Bein steht dann verdreht. Die
  Achse wächst mit der Beugung (bei S18_NI links 28° bei 10 bis 20° Beugung, 49° ab 55°), und das Schienbein kippt dabei
  zur Seite. Sie taugt also nicht für das gestreckte Bein. Auch eine Hüftmitte, die aus der Drehung der Knie geschätzt
  wird, hilft nicht: Die Oberschenkel schwingen zu wenig, die Kugel passt mit 0,1 bis 0,4 m Länge nicht.
- **Ein gerades Bein erst ab 15° Beugung in seiner eigenen Ebene,** statt ab 5°. Auf 300 Bewegungen aus zehn Reihen ist
  der Fuß zu Beginn seltener über 25° gedreht (links 1 statt 29), aber über die ganze Bewegung liegen Oberschenkel öfter
  über ihrer Drehgrenze (22 und 16 statt 8 und 8 Bewegungen). Die Füße überschreiten weiter, ein Oberschenkel dreht sich
  in 1/30 s um bis zu 25,9° statt 22,2°, und die Sprunggelenke liegen 2 bis 3 mm weiter von der Aufnahme.

**Offen:**
- **Füße im Stand:** Zu Beginn liegt die Drehung eines Fußes gegen das Schienbein in 181 Bewegungen links und 134 rechts
  über 20°, die Grenze ist 25°. Gemessen: Sie folgt fast ganz der Lage des Fußes zu den Kniemarkern (Korrelation 0,82
  je Reihe). Im Median zeigt der Fuß 9° (links) und 12° (rechts) nach außen, wie bei Menschen üblich, je Reihe aber von
  13° nach innen bis 31° nach außen; in S6 und S17 zeigt der linke Fuß 5 bis 13° nach innen, und der Fuß der Figur
  steht dort an seiner Grenze. Dazu steht das Knie in S6 im Stand 13 bis 17° gebeugt. Ob die Kniemarker dort falsch
  sitzen oder die Leute so stehen, ist nicht geklärt.
- **Der Stoß im Simulator:** gebaut, siehe den nächsten Abschnitt.
- **CMU** ist seit dem 15. Dezember 2026 umgerechnet, siehe „Die Aufnahmen von CMU auf der Figur“.

## Wirkt ein Treffer dort, wo er trifft? (14. Dezember 2026): gemessen und eingebaut

Die Forderung des Nutzers: Ein Stoß soll dort wirken, wo er trifft. Im Spiel trifft ein Treffer, wo das Spiel ihn
meldet (`nbHitDef::bone` und `point`); die festen Stellen der Aufnahmen von CrowdDNA gibt es nur im Training, wo die
Figur diese Aufnahmen nachmacht. Gemessen wurde, wie viel vom Ort des Treffers heute ankommt.

**Der Hebel** (`tools/measure/hit_lever.c`): Ein Treffer mit dem Impuls J am Punkt p ändert den Drehschwung des ganzen
Körpers um seinen Schwerpunkt C um (p − C) × J, wie auch immer die Gelenke ihn danach verteilen, und der getroffene
Knochen beginnt sich um seinen eigenen Schwerpunkt zu drehen. Treffer von 50 N s am Schwerpunkt jedes Knochens und
8 cm daneben in alle Richtungen, vier Richtungen über den Boden, an einer stehenden Figur mit ruhenden Knochen:

- **Ein Impuls am Punkt** gibt genau (p − C) × J (bis 1e-5 N m s).
- **Das Verteilen der Bibliothek** (`nbFigure_SpreadHit`, der Weg von `nbFigure_ApplyHit` für eine Figur im Netz)
  gibt im Mittel 75 % davon: Es fehlen 6,0 von 21,0 N m s, davon 5,3 um waagrechte Achsen (das Kippen, absichtlich
  weggelassen seit F46) und 1,8 um die senkrechte. Am Rumpf kommen 81 bis 91 % an, an der Hand 19 %.
- **Kein getroffenes Glied dreht sich:** Jeder Anteil sitzt am Schwerpunkt seines Knochens. Nur der Rumpf dreht sich, um
  die Wirbelsäule (`nbTwistTrunk`). Ein Treffer am Handgelenk und einer am Ellbogen drehen den Unterarm gleich, nämlich
  gar nicht.

**Mit dem Netz** (Training 6, wie im Abschnitt darüber: 80 N s alle 3 s, 12 Stile, Saaten 31 und 67, Gamepad /
zufällig; gefallen in 1,5 s nach dem Treffer). Vier Wege: das Verteilen von heute, ein Impuls am Punkt des getroffenen
Knochens, eine Kraft am Punkt über einen Schritt von 1/60 s (etwa so lang wie ein Schlag trifft) und über zwei.

| Treffer | Verteilen (heute) | Impuls am Punkt | Kraft 1 Schritt | Kraft 2 Schritte |
|---|---:|---:|---:|---:|
| Brust, Mitte | 20,1 / 17,2 % | 36,1 / 31,3 % | 31,7 / 29,9 % | 31,3 / 24,8 % |
| Brust, 12 cm seitlich | 24,1 / 17,2 % | 42,4 / 37,3 % | 43,4 / 34,6 % | 40,6 / 34,0 % |
| Brust, 15 cm höher | 22,2 / 17,1 % | 65,1 / 64,2 % | 68,6 / 63,8 % | 62,5 / 58,0 % |
| rechter Oberarm | 14,9 / 12,1 % | 35,6 / 24,6 % | 33,1 / 23,2 % | 31,6 / 20,8 % |
| rechter Unterarm am Handgelenk | 75,1 / 72,7 % | 98,6 / 97,9 % | 93,5 / 93,9 % | 83,8 / 82,4 % |

- **Treffer am Punkt sind härter**, weil das Kippen und das Drehen des Glieds nicht mehr fehlen, am meisten hoch an der
  Brust. Das Netz von Training 6 hat solche Treffer nie gesehen; die Stöße von CrowdDNA im Training (E16) wirken schon
  am Punkt, die zufälligen Treffer des Trainings (`nbsim_hit`) gehen durch das Verteilen.
- **Eine Kraft über einen oder zwei Schritte** ist etwas sanfter als ein Impuls auf einmal, weil die Gelenke ihn schon
  während des Treffers weitergeben.

**Die Sturzregel und weggeschlagene Arme.** Nach Treffern am Unterarm fällt die Figur schon heute nach drei von vier
Treffern. Gezählt, wie sie stand, als die Regel sie fallen ließ (Kopf höchstens 25° neben senkrecht über dem Becken,
Becken über 0,7 m): Nach Treffern am Unterarm stand sie in 77 % (Verteilen) und 82 % (Kraft 1 Schritt) dieser Stürze
aufrecht, nach Treffern an der Brust in 0 bis 1 %. Die Regel lässt die Figur fallen, wo ein Knochen 0,3 s mehr als
0,5 m neben seinem Ziel liegt, auch eine weggeschlagene Hand. Zählen die Knochen der Arme für die Regel nicht mit (das
Auffangen E2 und das Nachziehen des Geists sehen sie weiter):

| Treffer | Verteilen, Arme zählen | Verteilen, ohne Arme | Kraft 1 Schritt, Arme zählen | Kraft 1 Schritt, ohne Arme |
|---|---:|---:|---:|---:|
| Brust, Mitte | 20,1 / 17,2 % | 19,8 / 16,9 % | 31,7 / 29,9 % | 31,4 / 29,5 % |
| rechter Oberarm | 14,9 / 12,1 % | 15,9 / 12,4 % | 33,1 / 23,2 % | 29,6 / 19,6 % |
| rechter Unterarm am Handgelenk | 75,1 / 72,7 % | **12,9 / 7,5 %** | 93,5 / 93,9 % | **34,1 / 29,6 %** |

Ohne Treffer ändert es nichts: dieselben 24 Läufe je Steuerung fielen mit und ohne Arme in der Regel nie, die Knochen
im Mittel 0,148 / 0,137 m neben dem Ziel. Mit Training 5 hatte es ohne Treffer gemischt gewirkt, siehe „Arme aus dem
Sturz herausgenommen, nicht eingebaut“.

Gemessen im Mess-Build `tools/measure/hit_ways.patch` (auf 1a69fd8), ohne Treffer und Schalter Bit für Bit wie die
Bibliothek (Drunk, Gamepad, Saat 31: 0xbe54a6e9); die Läufe mit dem Verteilen geben dieselben Ergebnisse wie die des
Abschnitts darüber.

**Eingebaut am selben Tag, beides:**

- **Treffer am Trefferpunkt** (`nbPressHit` in `src/figure.c`): Ein Treffer auf eine Figur im Netz wirkt auf den
  getroffenen Knochen, am Punkt, als Kraft über den nächsten Schritt der Welt (`nbLayHits`, in `nbTakeStep` direkt vor
  `b3World_Step`). Box3D legt die Kraft in jedem Teilschritt an, die Gelenke geben den Treffer weiter, während er
  wirkt, wie ein Schlag von einer Sechzigstelsekunde. Mehrere Treffer vor einem Schritt addieren sich. Neu öffentlich:
  `nbFigure_PressHit` und `nbFigure_LayHits` für einen Simulator, der die Box3D-Welt selbst schrittweise rechnet.
  `nbFigure_SpreadHit` bleibt für Figuren, die sich ohne Netz fangen, und Ragdolls, und zum Vergleich.
- **Sturzregel ohne Arme** (`NB_TRACK_LOST` in `src/figure_track.c`): Die Knochen der Arme zählen weder für die 0,3 s
  über 0,5 m noch für die sofortigen 0,75 m. Das Auffangen E2, das Nachziehen des Geists und
  `nbFigure_GetTrackError` sehen sie weiter.
- **Training gleich:** `nbsim_hit` drückt den Treffer mit `nbFigure_PressHit`, `nbsim_step_world` legt ihn vor dem
  ersten Schritt mit `nbFigure_LayHits` an, wie `nbWorld_Step`. In `mimic_match8.py` enden eine Episode und eine
  Bewegung der Auswertung nach den Körpern ohne die Arme (`FALL_BODIES`, `max_body_pos_error_of` in
  `sim/nebenan/terminations.py`): Bisher beendete eine weggeschlagene Hand die Episode, das Netz konnte nie lernen,
  sie zurückzuholen. Geprüft auf der CPU mit dem Rezept: Treffer kommen an, die Abbruchregel liest die Körper 0 bis 6
  und 13 bis 18.

**Geprüft:**

- `test_sim.py`: Vor dem Schritt hat die Figur nichts vom Treffer, nach ihm genau den Impuls als Schwung (bis
  2,3e-5 N s bei bis zu 78 N s), der Schritt danach fügt nichts hinzu.
- Unit-Tests (Linux, MinGW und MSVC gleich): `FigurePressTest` (40 N s quer am Handgelenk einer schwebenden Figur:
  Drehschwung 4,1 % neben dem des Treffers, der Unterarm dreht mit 54 rad/s; verteilt 70 % daneben, 18 rad/s),
  `TrackLostArmsTest` (Hand oder Unterarm einen Meter weg gehalten: die Figur bleibt im Netz, der fernste Knochen bis
  0,92 m; Schienbein oder Kopf: sie fällt; mit der alten Regel scheitert der Test), `TrackHitTest` (der Treffer wirkt
  erst im nächsten Schritt). Die Prüfsumme von `TrackManyTest` änderte sich durch die Regel ohne Arme, gleich viele
  Stürze; mit der alten Regel kam die alte heraus.
- **Mit dem Netz** (Training 6, wie oben). Ohne Treffer alle 48 Läufe Bit für Bit wie vorher (0xbe54a6e9 bleibt). Mit
  Treffern von 80 N s, gefallen (Gamepad / zufällig):

| Treffer | vorher (verteilt, Arme zählen) | jetzt (am Punkt, ohne Arme) |
|---|---:|---:|
| Brust, Mitte | 20,1 / 17,2 % | 33,9 / 29,9 % |
| Brust, 12 cm seitlich | 24,1 / 17,2 % | 42,8 / 36,9 % |
| Brust, 15 cm höher | 22,2 / 17,1 % | 66,6 / 66,1 % |
| rechter Oberarm | 14,9 / 12,1 % | 28,9 / 19,7 % |
| rechter Unterarm am Handgelenk | 75,1 / 72,7 % | 36,2 / 27,5 % |

  Wie der Mess-Build vorhersagte (Kraft über einen Schritt ohne Arme: Brust 31,4 / 29,5, Oberarm 29,6 / 19,6,
  Unterarm 34,1 / 29,6 %). Treffer sind jetzt härter, ein Netz, das sie im Training erlebt, muss sie erst lernen.

**Neu gefunden, am selben Tag behoben:** Nach Treffern am Unterarm steht die Figur bei 39 % ihrer Stürze noch
aufrecht. 561 dieser 564 Stürze löst die sofortige Regel aus, ein Fuß mehr als 0,75 m neben seinem Ziel (507-mal der
rechte, 54-mal der linke). Nach Treffern an der Brust stehen 0,1 bis 0,6 % der Stürze aufrecht. Gemessen mit
`tools/measure/press_why.patch`, das bei jedem Sturz Regel und Knochen schreibt. Die Ursache war nicht, wie hier
zuerst vermutet, ein großer Schritt, den die Animation nicht hatte, sondern das Maß in der Entscheidung nach einem
Auffangen, siehe den nächsten Abschnitt.

## Die Sofort-Regel nach dem Auffangen (14. Dezember 2026): gemessen und behoben

Nach Treffern am Unterarm stand die Figur bei 39 % ihrer Stürze noch aufrecht, fast immer durch die Sofort-Regel an
einem Fuß (mehr als 0,75 m neben dem Ziel, `NB_TRACK_FAR`, siehe den Abschnitt darüber). Gemessen mit
`tools/measure/far_rule.patch`, das bei jedem Sturz zusätzlich schreibt, wie weit der Knochen eine Entscheidung vorher
lag, wie lange das letzte Auffangen (E2) her ist und wie weit er von der Pose liegt, die die Animation aufgefangen hat:

- Von den 561 Stürzen im Stehen durch die Sofort-Regel an einem Fuß kamen 540 in der ersten Entscheidung nach einem
  Auffangen, weniger als 1/30 s danach. Eine Entscheidung vorher lag der Fuß in diesen 540 Fällen 0,5 bis 0,75 m
  daneben, was das Auffangen auslöst. Gegen die aufgefangene Pose lag der Fuß beim Sturz in 520 Fällen weniger als
  0,3 m daneben. Auch 169 der 192 Stürze durch die Sofort-Regel an einem Fuß, bei denen die Figur nicht mehr aufrecht
  stand, kamen direkt nach einem Auffangen.
- **Die Ursache:** Nach einem Auffangen geht das Netz sofort auf die aufgefangene Pose. In dieser Entscheidung maß die
  Regel die Knochen aber noch gegen das alte Ziel, das vor dem Auffangen galt und von dem der Treffer den Körper
  weggestoßen hatte. So ließ sie eine Figur fallen, die die Animation gerade aufgefangen hatte. Die Vermutung von
  vorher, die Figur fange sich mit einem großen Schritt, den die Animation nicht hatte, war falsch.

**Behoben:** In der Entscheidung nach einem Auffangen misst die Bibliothek die Knochen gegen die aufgefangene Pose
(`nbTrackTakeCatch` in `src/figure_track.c`). Das betrifft nur die Bibliothek; im Training gibt es kein Auffangen.

**Gemessen** wie oben: Netz von Training 6, 12 Stile, Saaten 31 und 67, je 12 Bewegungen von 30 s, Treffer von
80 N·s alle 3 s am Trefferpunkt. Dagegen drei andere Wege: die Füße aus der Sofort-Regel (sie zählen weiter für die
0,3 s über 0,5 m), alle Knochen der Beine aus ihr, und die Sofort-Grenze bei 1,0 statt 0,75 m. Nach 2 s aufrecht
(Gamepad / zufällig):

| Treffer | heute | neu gemessen nach dem Auffangen | Füße aus der Sofort-Regel | Sofort-Grenze 1,0 m | neu gemessen und Füße aus ihr |
|---|---:|---:|---:|---:|---:|
| Brust, Mitte | 54,6 / 57,2 % | **59,7 / 62,2 %** | 58,4 / 59,7 % | 62,0 / 63,4 % | 58,8 / 61,3 % |
| Brust, 12 cm seitlich | 48,4 / 53,2 % | **52,3 / 56,1 %** | 53,0 / 54,9 % | 55,6 / 58,9 % | 52,9 / 56,0 % |
| Brust, 15 cm höher | 26,1 / 24,7 % | **31,3 / 34,0 %** | 27,3 / 26,2 % | 33,8 / 35,0 % | 31,6 / 33,8 % |
| rechter Oberarm | 59,7 / 66,9 % | **63,9 / 67,9 %** | 63,9 / 68,9 % | 64,1 / 70,4 % | 64,7 / 69,0 % |
| rechter Unterarm am Handgelenk | 50,7 / 58,2 % | **60,5 / 63,0 %** | 58,5 / 61,6 % | 60,2 / 62,4 % | 60,2 / 62,8 % |
| mit dem Becken unter 0,55 m im Netz, je Lauf von 6 min (Brust Mitte und höher, Unterarm) | 0,3 bis 0,5 s | 0,9 bis 1,7 s | 0,5 bis 0,6 s | 1,4 bis 2,6 s | 1,0 bis 1,8 s |

Alle Beine aus der Sofort-Regel wirkten wie die Füße (bis auf 1 Punkt gleich). Innerhalb von 1,5 s gefallen, neu
gemessen statt heute: Brust Mitte 27,8 / 23,9 statt 33,9 / 29,9 %, 12 cm seitlich 37,4 / 31,8 statt 42,8 / 36,9 %,
15 cm höher 58,5 / 56,2 statt 66,6 / 66,1 %, Oberarm 23,2 / 17,3 statt 28,9 / 19,7 %, Unterarm 24,5 / 20,3 statt
36,2 / 27,5 %. Davon im Stehen am Unterarm 7,8 / 3,7 statt 44,8 / 31,3 % der Stürze. Der Preis: Später als 1,5 s nach
dem Treffer fiel die Figur nach 0,7 bis 1,7 statt 0,3 bis 0,9 % der Treffer, und eine Figur, die nach dem Auffangen doch
fällt, bleibt etwas länger im Netz (letzte Zeile der Tabelle; am längsten 2,4 statt 1,3 s in einem Lauf). Ohne Treffer
fiel sie in keiner Fassung, der Abstand zur Animation im Mittel gleich (0,147 / 0,139 m), am größten 0,54 / 0,57 statt
0,57 / 0,65 m; 39 der 48 Läufe ohne Treffer Bit für Bit wie heute, die übrigen hatten ein Auffangen.

**Bestätigt** auf den Saaten 307 und 311, die zur Wahl nicht beitrugen (nach 2 s aufrecht, heute → neu, Gamepad /
zufällig): Brust Mitte 55,7 → 60,0 / 61,0 → 63,2 %, 12 cm seitlich 48,4 → 51,7 / 56,6 → 57,5 %, 15 cm höher 28,9 → 34,4
/ 28,1 → 32,9 %, Oberarm 57,9 → 62,0 / 68,1 → 69,0 %, Unterarm 53,3 → 59,8 / 57,9 → 62,4 %. Im Stehen gefallen am
Unterarm 5,3 / 2,5 statt 38,7 / 30,8 % der Stürze. Ohne Treffer nie gefallen, am größten 0,54 / 0,53 statt
0,59 / 0,61 m daneben, mit dem Becken unter 0,55 m im Netz 0,8 bis 1,7 statt 0,3 bis 0,8 s je Lauf.

**Nicht gebaut:**

- **Füße oder Beine aus der Sofort-Regel:** Sie nehmen die Stürze im Stehen fast ganz, aber an der Brust stand die
  Figur damit nach 2 s nur 1 bis 5 Punkte öfter, mit der Abhilfe 3 bis 9. Zusammen mit der Abhilfe kein messbarer
  Gewinn mehr (±1 Punkt): Die übrigen Stürze im Stehen am Unterarm fallen weg (0,2 statt 7,8 / 3,7 %), aber die
  Figur steht nach 2 s nicht öfter.
- **Die Sofort-Grenze bei 1,0 m:** an Brust und Oberarm nach 2 s bis zu 3 Punkte öfter aufrecht als mit der Abhilfe, am
  Unterarm gleich, aber sie behebt die
  Ursache nicht, hält liegende Figuren am längsten im Netz (1,4 bis 2,6 s je Lauf, am längsten 3,9 s), und jenseits von
  0,75 m hat das Netz nie zu führen gelernt, siehe `NB_TRACK_FAR`. Zusammen mit der Abhilfe nicht gemessen.

**Unit-Tests:** `TrackCatchAimTest` schwenkt ein Bein um die Hüfte, bis der Fuß einen halben Meter daneben liegt, die
Animation fängt den Körper auf, dann weiter, bis der Fuß 0,87 m von seinem Platz ist: Die Figur bleibt im Netz (6 von 6
Schritten, der fernste Knochen 0,37 m neben der aufgefangenen Pose); mit dem alten Maß fiel sie in der Entscheidung
nach dem Auffangen. Drei Prüfsummen änderten sich (`TrackAnimationTest`, `TrackManyTest`, `TrackCatchTest`), bei
gleich vielen Stürzen und Auffangvorgängen: Nach einem Auffangen zieht der Geist bei kleinerem gemessenem Abstand
anders nach (`nbTrackPullWeight`). Linux, MinGW und MSVC gleich.

## Gegengelesen: Treffer am Trefferpunkt (14. Dezember 2026)

Ein unabhängiger Prüfer las die beiden Commits des Tages zu Treffern auf Figuren im Netz auf Fehler: a5d451b (Treffer am
Trefferpunkt) und 85512d8 (das Maß nach dem Auffangen). Er fand fünf Fehler. Alle fünf sind am Code nachgeprüft, vier
behoben:

- **Ein Treffer überlebte im Training das Zurücksetzen einer Episode.** ProtoMotions drückt Treffer nach dem Schritt der
  Physik (`_apply_push_if_due`) und setzt erst danach die Episoden zurück, die geendet haben. `nbsim_reset` ließ den
  gedrückten Treffer liegen, und die neue Episode nahm ihn in ihrem ersten Schritt. Bei einem Treffer alle 3 bis 8 s
  geschah das etwa bei jedem 165. Zurücksetzen. Ein Treffer aus dem letzten Schritt des Trainings landete im ersten
  Schritt der Bewertung. **Behoben:** `nbsim_reset` verwirft ihn mit dem neuen `nbFigure_DropHits`, und
  `nbFigure_TrackMotion` verwirft ihn selbst. In `test_sim.py` hinterlässt ein Treffer vor einem Zurücksetzen jetzt
  3·10⁻⁷ N·s.
- **Ein Treffer im Training hatte nie einen Hebel.** `nbsim_hit` setzte ihn 10 cm vor den Schwerpunkt, gegen den
  Impuls, also auf die Linie des Impulses durch den Schwerpunkt. Der getroffene Knochen drehte sich davon nie, anders
  als im Spiel, wo ein Treffer am Handgelenk den Unterarm dreht. **Behoben:**
  - Der Treffer kommt entlang seines Impulses herein, quer dazu um einen Versatz in der Reichweite des Knochens,
    gleichmäßig über eine Scheibe gezogen.
  - Er landet dort, wo dieser Strahl die Oberfläche des Knochens trifft (`b3Shape_RayCast`).
  - Verfehlt der Strahl den Knochen, kommt er mit halbem Versatz näher an der Linie durch den Schwerpunkt herein.

  In `test_sim.py` geht die Linie des Impulses im Median 6,8 cm am Schwerpunkt des Knochens vorbei, höchstens 15,5 cm
  (vorher immer 0). Der Drehimpuls der Figur wächst gegenüber einem Lauf ohne Treffer um Hebel mal Impuls, bis auf 1 %
  von Impuls mal 0,3 m, mit Hebel genauso wie ohne. Geprüft mit Treffern bis 1 N·s: Bei 80 N·s bewegt sich der
  getroffene Knochen schon während des Schritts, und mit ihm der Hebel. Auf der CPU mit dem Rezept von Training 8 kamen
  50 Treffer, alle mit Versatz, im Mittel 0,66 der Reichweite neben der Linie, wie bei gleichmäßiger Verteilung über die
  Scheibe. Wirkung erst mit dem nächsten Training.
- **Ein Programm, das Box3D selbst rechnet, verlor die Treffer auf Figuren im Netz.** Nur `nbWorld_Step` legte sie an.
  Wer nach der Doku `b3World_Step` und `nbWorld_Update` rief, sah sie nie wirken, und sie sammelten sich an.
  **Behoben:** Neu ist `nbWorld_LayHits`. Direkt vor `b3World_Step` gerufen, endet es Bit für Bit wie `nbWorld_Step`
  (`TrackHitStepTest`), und die Doku von `nbWorld_Update` sagt das. Benchmark und Gleichheitstest treffen keine Figuren
  im Netz und waren nicht betroffen.
- **Ein Schlag ging verloren, wenn die Figur im selben Update das Netz verließ** (E4, `nbFigure_StopTracking`). Der
  Schlag einer anderen Figur wird zu Beginn des Updates gedrückt. Danach wurden die Knochen kinematisch, und der nächste
  Schritt legte die Kraft auf kinematische Körper, die nichts davon nehmen. **Behoben:** Mit einem gedrückten Treffer
  verlässt eine Figur das Netz nicht, und `nbFigure_StopTracking` sagt nein. Ohne diese Sperre nahm die Figur im Test
  den Treffer nicht („takes it: 0“), mit ihr schon.
- **Die 0,3-s-Regel nach dem Auffangen.** Seit dem Maß gegen die aufgefangene Pose setzt jedes Auffangen die 0,3 s über
  0,5 m auf null. Eine Figur, die die Animation mit hohem Becken immer wieder auffängt, fällt deshalb nicht mehr nach
  dieser Regel. Gemessen mit `tools/measure/hold_catch.patch`, in dem die 0,3 s über ein Auffangen weiterlaufen:
  - An keiner der fünf Trefferstellen ein Unterschied über 0,2 Punkte, ohne Treffer Bit für Bit gleich.
  - Die Regel löst ohnehin kaum aus: bei 0 bis 6 von 1100 bis 2200 Stürzen. Vor dem Maß nach dem Auffangen war es nach
    Unterarm-Treffern 1 von 1496.
  - Die übrigen Stürze kommen von der Sofort-Regel (0,75 m) und der Regel des Ankerknochens.

  **Nicht geändert**, nur der Kommentar von `NB_TRACK_LOST` sagt es jetzt. Offen: eine Figur, die an einer Wand klemmt.
  Ohne Wände ist das nicht gemessen.

**Dazu gemessen, nicht gebaut: Auffangen und Nachziehen ohne die Arme.** Seit a5d451b zählen die Arme nicht mehr für die
Sturzregel, wohl aber dafür, wann die Animation auffängt (E2), und dafür, wie schnell der Geist nachzieht. Gemessen mit
`tools/measure/catch_arms.patch`, Netz von Training 6, Treffer von 80 N·s, Saaten 31 und 67. Nach 2 s aufrecht
(Gamepad / zufällig):

| Treffer | heute | Auffangen ohne Arme | Nachziehen ohne Arme | beides |
|---|---:|---:|---:|---:|
| Brust, Mitte | 59,7 / 62,2 % | 58,2 / 63,0 % | 58,6 / 61,4 % | 59,1 / 62,1 % |
| rechter Oberarm | 63,9 / 67,9 % | 63,9 / 70,2 % | 63,0 / 69,0 % | 62,4 / 68,2 % |
| rechter Unterarm am Handgelenk | 60,5 / 63,0 % | 60,0 / 61,6 % | 60,3 / 60,8 % | 59,2 / 60,3 % |

Kein klarer Gewinn, am Unterarm eher schlechter. Ohne Treffer fiel die Figur in keiner Fassung. Am 17. Dezember 2026,
nach der Grenze für das Überblenden der Arme, ist das Auffangen ohne die Arme neu gemessen und gebaut: Es nimmt Punch mit
Gamepad das Auffangen, das die Grenze brachte, unter Treffern wieder ohne klaren Unterschied; siehe Roadmap, „Die übrigen
offenen Punkte ohne Training“. Das Nachziehen zählt die Arme weiter mit. Das Gewicht beim Folgen
(`nbTrackFollowWeight`) zählt die Arme mit Absicht mit: Es dreht Rumpf und Arme nur dann zur Animation, wenn der ganze
Körper nahe an ihr ist.

## Gegengelesen: das Netz verlassen, die Stöße im Training (15. Dezember 2026)

Drei unabhängige Prüfer lasen, was am 14. Dezember noch niemand gegengelesen hatte:
- wie eine Figur das Netz verlässt und wieder bekommt: Sturz, Aufstehen, Clips, `nbFigure_StopTracking`, die Demo;
- E5 und F3: die Netze auf allen Kernen und das frühere Schauen der Bank;
- E16 und die Treffer im Training.

Jeder Befund ist am Code oder mit einer eigenen Messung nachgeprüft.

**In der Bibliothek, alle behoben.** Für jeden gibt es einen Test in `test/test_track.c`. Ohne seine Abhilfe scheitert
jeder dieser Tests:
- **Aufgefangen, ohne im Netz zu sein.** `nbTrackStraying` sah nur den letzten Abstand, nicht ob die Figur noch im
  Netz ist. Eine Figur fiel aus dem Netz, stand auf und ging nicht wieder ans Netz. Sie behielt den Abstand von über
  0,5 m aus ihrer letzten Entscheidung, und die Animation fing sie alle 0,1 s auf: im Stehen 30-mal in 3 s, im Gehen
  40-mal in 4 s. **Behoben:** Aufgefangen wird nur eine Figur, die ihrer Animation im Netz folgt. `TrackLeaveTest`
  zählt 0 statt 30.
- **Die Gelenke nach dem Netz.** Das Netz gibt den Gelenken die Zusatzträgheit des Trainings (Armatur 0,02) und hält die
  Knochen wach. Nur `nbFigure_StopTracking` gab beides zurück. Nach einem Sturz aus dem Netz behielten die Gelenke die
  Armatur, und die Knochen schliefen nie wieder. **Behoben:** `nbGiveBackJoints` gibt auf beiden Wegen die Armatur der
  Bibliothek zurück und lässt Schlaf zu.
  - Gemessen mit dem Netz von Training 6, 12 Stilen und Treffern von 80 N·s auf zwei Saaten: Die Stürze bleiben gleich
    (Brust 27,0 / 24,1 statt 27,8 / 23,9 %, Unterarm 25,5 / 21,7 statt 24,5 / 20,3 %, Kopf zuerst gleich oft).
  - Ohne Treffer enden alle 48 Läufe Bit für Bit gleich.
  - Die Prüfwerte von `TrackAnimationTest` (jetzt 0xb227d37b), `TrackManyTest` (0x934a091b) und `TrackStopTest`
    (0x229c30dc) ändern sich, weil darin Figuren aus dem Netz fallen. Ohne das Zurückgeben beim Sturz sind die alten
    Werte wieder genau da.
- **Ein Schlag nach der Bitte, das Netz zu verlassen.** Die Sperre vom 14. Dezember galt nur für einen Treffer, der schon
  vor `nbFigure_StopTracking` gedrückt war. Kam der Schlag danach im selben Update, wurden die Knochen kinematisch und
  nahmen ihn nicht: Bei 300 N·s bewegte sich das Becken 2 cm. **Behoben:** Ein gedrückter Treffer nimmt die Bitte
  zurück, und die Figur bleibt im Netz. `TrackStopHitTest`: Das Becken geht jetzt 2,4 m.
- **Abgelehnt und doch verändert.** `nbFigure_TrackMotion` und `nbFigure_TrackAnimation` holten die Figur erst aus ihrem
  Zustand und prüften danach, ob Netz und Bewegung passen. Eine Figur, die sich gerade fing, ließ so ihren aufrechten
  Halt los, auch wenn der Aufruf dann nein sagte. **Behoben:** `nbTrackCanStart` prüft alles vorher. Abgelehnt läuft die
  Figur Bit für Bit weiter wie ohne den Aufruf (`TrackRefusedTest`).
- **Ein Clip nach der Bank.** Eine Figur ging nach einer Bank und spielte dann einen Clip. Ihre Kapsel bekam weiter das
  Tempo, das die Bank zuletzt wollte: Nach 2 m/s ging sie in einem Clip von 2 s 4,0 m weit. **Behoben:** Sie spielt
  den Clip wie ohne Bank, 0,13 m (ohne Bank 0,07 m; `BankClipTest`).
- **Die Demo.**
  - Ließ sich eine neue Bank nicht laden, während das Netz die Figur führte, zeigte die Demo auf freigegebenen
    Speicher. Jetzt behält sie die alte Bank.
  - N während eines Tritts wechselt erst nach dem Tritt zum Netz.

Die alte Fuß-IK: Auch dieser Prüfer fand keinen Weg, auf dem sie unter dem Netz läuft.

Linux, MinGW und MSVC geben dieselben Werte.

**E5 und F3: kein Fehler.** Mit 1, 3, 8 und 16 Threads derselbe Prüfwert 0x6335ecb7. Der Prüfer fand zwei
Beschleunigungen, die die Bits gleich lassen (`docs/Optimierungen.md`, nicht gebaut):
- den Rechenschritt des Netzes mit AVX2, beim Start gewählt, ohne FMA: etwa 30 % schneller;
- vier Figuren eines Trackers gebündelt: etwa 25 %, beides zusammen 44 %.

Die Suchen der Bank (92 bis 103 µs, bis 290 µs) häufen sich alle 0,15 s. Auf Blöcke verteilt, blieben sie bitgleich.

**Im Training, alle behoben:**
- **Stoßdateien einer alten Umrechnung wurden still übergangen.** `pushes_of.py` übersprang jede Zeile ohne `frame`.
  Mit `CROWD=~/data/crowddna/motions` (Umrechnung von 8298c15, ohne `frame`) bekam das Training keinen einzigen Stoß und
  keinen Fehler. **Behoben:** Es bricht mit einer Meldung ab. Mit den Daten von heute schreibt es dieselbe Datei wie
  vorher, Byte für Byte.
- **Der falsche Knochen für die Stöße.** `surface()` in `export_crowddna.py` nahm jeden Knochen als Kapsel von Anfang
  bis Ende und wählte den, dessen Kapsel dem Ende der Stange am nächsten lag. Becken, Bauch, Rippen, Brust und Kopf sind
  aber abgerundete Quader, die Füße Quader. So bekam meist ein Oberarm den Stoß (947 von 1182), wo die Stange zuerst die
  Brust traf (766 davon). **Behoben:** Der Stoß sitzt dort, wo die Stange von ihrem Ende aus zuerst die echte Form eines
  Knochens trifft. Gesucht wird in Schritten, jeweils so weit, wie die nächste Form entfernt liegt.
  - Jetzt: Brust 958, Oberarme 165, untere Brust 57, Hals und Kopf je 1.
  - In 10 Versuchen geht die Stange auf 0,6 m an der Figur vorbei. Dort bleibt es beim nächsten Knochen
    (`met`: no).
  - Das Ende der Stange liegt im Median 0,18 m vor dieser Stelle, in 9 von 10 Versuchen bis 0,22 m. Die Person war
    breiter als die Figur.
  - Die 1182 Bewegungen sind Byte für Byte gleich geblieben. `check_pushes.py` findet die Stelle bis 2,6 mm.
  - `~/nebenan_t8c.pushes.json` ist neu geschrieben: dieselben 2428 Stücke und Kräfte, aber 1694 mit einem anderen
    Knochen.
  - Die alten Dateien liegen als `~/data/crowddna/motions_e16_capsules` und `~/nebenan_t8c.pushes_capsules.json`.
- **Die Reibung wechselte bei jeder Bewertung.** ProtoMotions sichert für eine Bewertung den Zustand aller Figuren und
  setzt sie danach mit `reset_envs` zurück. Dabei zog `simulator.py` für jede Figur eine neue Reibung, mitten in ihrer
  Episode. **Behoben:** Die Faktoren gehen mit dem Zustand (`save_backend_state`, `restore_backend_state`). Im Probelauf
  stimmt die Reibung jeder Form nach dem Zurückholen genau, obwohl das Zurücksetzen andere zog.
- **Nach jedem Treffer las der Simulator alle Figuren neu.** Das war unnötig, denn `nbsim_hit` drückt die Treffer nur
  und bewegt keinen Körper. Bei 1024 Figuren kostete das ein Neulesen von 6,8 ms, bei einem Schritt von 38 ms auf dem
  ausgelasteten Rechner (der Prüfer maß ohne Last 1,1 von 9,3 ms). Bei so vielen Figuren trifft fast jeder Schritt
  eine. **Weggelassen.** `test_sim.py` besteht wie vorher.

Nicht geändert: Ein Treffer, der vor einer Bewertung gedrückt war, verfällt mit dem Zurücksetzen, wie jeder Treffer
über ein Zurücksetzen. `RecordedPushes` merkt sich beim ersten Schritt, welche Bewegung welchen Stoß hat. Das stimmt
nur, solange das Bewegungsfile nicht in Teilen geladen wird.

**Eine neue Messgröße: „wie ihre Animation“.** Nach einem Treffer zählte bisher „aufrecht nach 2 s“: der Kopf
höchstens 25° neben senkrecht über dem Becken, das Becken über 0,7 m. Rund 12 % der Figuren waren danach weder
aufrecht noch gefallen, vor allem in den Stilen Old, Crouched und Drunk. Von diesen stehen 95 % so, wie es ihre
Animation will. Neu gezählt wird deshalb „wie ihre Animation“: die Neigung höchstens 15° anders als die des Geists, das
Becken höchstens 0,15 m unter seinem. Damit stehen nach 2 s 71 / 74 % statt 61 / 62 % (Brust / Unterarm). Frühere
Vergleiche bleiben gültig, denn sie maßen alle Fassungen mit derselben Regel.

## Stürze nach dem Auffangen: wieder früh und mit den Händen (15. Dezember 2026): gefunden und behoben

Beim Gegenlesen fiel auf: Eine Figur, die aus dem Netz fällt, schlägt heute härter auf als nach E3. Die Ursache ist eine
Änderung vom 14. Dezember (85512d8, „Die Sofort-Regel nach dem Auffangen“). Gefunden durch Bisektion, gemessen mit dem
Netz von Training 6, 12 Stilen, wie mit einem Gamepad und zufällig gesteuert, Saaten 31, 67, 149 und 151. Getroffen
wurde mitten auf die Brust mit 80 N·s:

| Stand | gefallen | Kopf zuerst | Oberkörper unten nach |
|---|---|---|---|
| 5907b77 und 272b80d | 36,6 / 30,5 % | 27,5 / 22,7 % | 0,54 / 0,53 s |
| a5d451b | 36,5 / 30,4 % | 30,7 / 22,8 % | 0,53 s |
| 85512d8 und aac9801 | 29,8 / 27,4 % | 50,3 / 39,9 % | 0,27 / 0,28 s |

„Oberkörper unten nach“ zählt ab dem Moment, in dem die Figur das Netz verlässt.

**Die Ursache.** Das Auffangen (E2) nimmt die Pose des Körpers selbst. Seit 85512d8 misst die Entscheidung nach einem
Auffangen gegen diese Pose. Ein fallender Körper liegt dann nie daneben. Die Animation fing ihn alle 0,1 s wieder auf,
bis sein Becken unter 0,6 m war. Erst dann fiel er, spät, tief und schnell, und E3 hatte keine Zeit mehr für die Hände.
Über alle Läufe fielen von den Körpern, die mit mehr als 75° Neigung aufgefangen wurden, 83 bis 92 % innerhalb von
1,5 s ohnehin, von den aufrechten (bis 15°) 7 bis 28 %.

**Behoben.** Nach einem Auffangen misst die Entscheidung nur noch dann gegen die aufgefangene Pose, wenn der Kopf
höchstens 75° neben senkrecht über dem Becken steht (`NB_TRACK_CATCH_UPRIGHT`). Weiter geneigt gilt wieder das Ziel von
vor dem Auffangen. Gesucht auf den vier Saaten oben, bestätigt auf den frischen Saaten 191, 193, 197 und 199. Die
Werte sind „gamepad / zufällig“:

| Treffer | Grenze | gefallen | wie ihre Animation nach 2 s | Kopf zuerst | Hände zuerst | Oberkörper unten nach | Kopf trifft mit |
|---|---|---|---|---|---|---|---|
| Brustmitte | keine | 31,6 / 25,1 % | 63,9 / 72,0 % | 53,1 / 39,2 % | 50,9 / 41,8 % | 0,26 / 0,30 s | 3,84 / 3,85 m/s |
| Brustmitte | 75° | 31,1 / 27,9 % | 65,7 / 69,7 % | 34,1 / 26,9 % | 72,4 / 54,7 % | 0,43 / 0,44 s | 4,02 / 3,92 m/s |
| Brust, wie die Bibliothek | keine | 28,9 / 22,4 % | 67,0 / 74,6 % | 55,2 / 41,4 % | 51,4 / 40,1 % | 0,26 / 0,29 s | 3,78 / 3,88 m/s |
| Brust, wie die Bibliothek | 75° | 30,6 / 24,0 % | 66,1 / 74,0 % | 33,7 / 26,5 % | 69,6 / 54,3 % | 0,43 / 0,45 s | 3,97 / 3,99 m/s |
| Unterarm | keine | 24,1 / 21,2 % | 70,9 / 75,4 % | 42,3 / 38,3 % | 53,0 / 50,3 % | 0,29 / 0,27 s | 3,72 / 3,67 m/s |
| Unterarm | 75° | 25,9 / 22,1 % | 70,2 / 75,3 % | 31,4 / 28,9 % | 62,9 / 59,0 % | 0,36 / 0,34 s | 3,78 / 3,68 m/s |

- Die Figur fällt nach 0,5 Punkten weniger bis 2,8 Punkten mehr der Treffer.
- 2 s danach steht sie so oft wie ihre Animation, auf 2,3 Punkte genau.
- Der Kopf kommt viel seltener zuerst auf, die Hände öfter. Der Oberkörper braucht 0,1 bis 0,2 s länger bis zum Boden.
- Dafür trifft der Kopf, wenn er trifft, bis zu 0,2 m/s schneller.
- Auf ganz den Stand von E3 kommt die Grenze nicht: Dort fiel die Figur öfter, dafür noch seltener mit dem Kopf zuerst.

**Andere Grenzen, gemessen und nicht gebaut.** Auf den Saaten der Suche, Brustmitte:

| Variante | gefallen | wie ihre Animation | Kopf zuerst | Oberkörper unten nach |
|---|---|---|---|---|
| keine Grenze | 29,8 / 27,4 % | 66,5 / 69,9 % | 50,3 / 39,9 % | 0,27 / 0,28 s |
| 30° | 35,2 / 31,0 % | 61,6 / 67,0 % | 28,8 / 24,3 % | 0,55 / 0,52 s |
| 45° | 36,4 / 29,8 % | 60,8 / 68,7 % | 30,8 / 24,5 % | 0,51 / 0,51 s |
| 60° | 33,9 / 30,4 % | 63,5 / 67,6 % | 28,7 / 23,8 % | 0,48 / 0,48 s |
| **75°** | 32,1 / 27,3 % | 64,8 / 70,7 % | 31,0 / 25,0 % | 0,43 / 0,42 s |
| nur das erste Auffangen einer Reihe, Abstand 0,2 s | 36,0 / 32,1 % | 61,2 / 66,2 % | 30,0 / 19,8 % | 0,56 / 0,53 s |
| dasselbe, Abstand 0,5 s | 37,1 / 31,9 % | 60,2 / 66,3 % | 31,3 / 23,4 % | 0,55 / 0,53 s |

Je enger die Grenze, desto besser fällt die Figur, aber desto öfter fällt sie. 75° behält fast alles, was 85512d8 beim
Stehen gewonnen hat.

**Geprüft:**
- Ohne Treffer enden alle 48 Läufe (12 Stile, beide Steuerungen, Saaten 31 und 67) Bit für Bit gleich.
- Neuer Test `TrackCatchLeanTest`, mit der Netz-Attrappe der Tests: Nach Treffern von 60, 90 und 120 N·s fällt die Figur
  mit dem Becken 0,94, 0,92 und 0,78 m hoch, ohne die Grenze 0,56, 0,63 und 0,60 m. Ohne die Grenze scheitert der Test.
- Der Prüfwert von `TrackCatchTest` ändert sich (jetzt 0x961f85a5). In `TrackLeaveTest` fällt die Figur in Schritt 73
  statt 81. Alle anderen Prüfwerte bleiben.
- Linux, MinGW und MSVC geben dieselben Werte.

Mess-Build: `tools/measure/catch_lean.patch`.

## Die Aufnahmen von CMU auf der Figur (E16, 15. Dezember 2026): umgerechnet, noch nicht trainiert

Die 13 brauchbaren der 20 geladenen Aufnahmen von CMU (siehe „Aufnahmen von Stößen, Stolpern und Stürzen geladen“
oben) liegen jetzt als Bewegungen der Figur vor, im Format von `export_motion.py`: Stolpern (104_13, 91_59),
Ausrutschen (90_17), Sturz aus dem Stand (90_18) und Aufstehen aus Bauch-, Seiten- und Rückenlage (140_01 bis 140_04,
140_08, 140_09, 77_16 bis 77_18). Ohne den Hechtsprung 90_16, die Akrobatik 85_07 und 85_15, die Szene zu zweit 22_12
und die doppelten 139_16 bis 139_18. Die Daten bleiben auf dem PC, nicht im Repo.

**Der Weg:**
- `tools/mannequin/asf_amc.py` liest das Skelett (ASF) und die Bewegung (AMC) und gibt sie `make_clip.py` wie eine
  BVH-Datei; `make_clip.py` kennt dafür die Knochen von CMU (`MAP_CMU`). `export_motion.py` nimmt jetzt auch `.amc`.
- **Boden:** Wer liegt, kniet oder fällt, steht nicht auf den Sohlen. Mit `--floor` (`make_clip.floor`) liegt in jedem
  Bild der tiefste Punkt des ganzen Körpers auf dem Boden, über 0,2 s geglättet, außer wo der Körper der Aufnahme in
  der Luft ist: Dort bleibt er in der Luft. Im Mittel auf die Sohlen gestellt, wie bisher, lag der Körper beim
  Ausrutschen (90_17) bis 0,38 m im Boden.
- **Kaputte Stellen:** Wo die Aufnahme ein Gelenk verlor, dreht es sich schneller als 50 rad/s; ein Mensch dreht ein
  Gelenk hier höchstens mit 20 bis 40. In 104_13 dreht sich der linke Fuß in 50 ms um 170° und zurück (274 rad/s), in
  90_17 das linke Handgelenk mit 156 rad/s, in 140_03 der linke Fuß mit 56, in 91_59 der rechte mit 52. Diese Bilder
  und 0,1 s darum fallen weg, jedes saubere Stück von mindestens 1 s wird geschrieben: von 104_13 nur die ersten
  3,29 s, von 91_59 1,14 bis 2,59 s.
- **Verdrehte Hand (20. Dezember 2026):** In 90_17 steht das linke Handgelenk der Aufnahme bis zu seiner kaputten
  Stelle etwa eine halbe Drehung falsch, im ersten Bild bei 162°, wo dieselbe Person in 90_16 und 90_18 bei 7° und 1°
  beginnt. `export_cmu.py` ruft `export()` mit `hands=[]` auf: `export_motion.hands_round` dreht eine Hand, die in mehr
  als der Hälfte der Bilder eines Stücks mehr als 5° über der Drehung ihres Handgelenks liegt und um eine halbe Drehung
  versetzt in weniger, in jedem Bild um diese halbe Drehung zurück. Das trifft nur die linke Hand von 90_17_0: Sie liegt
  in 0 statt 103 von 103 Bildern über der Grenze, im Median bei 47° statt −133°, und sonst ändert sich keine Zahl. Siehe
  „Linke Hand von 90_17“ in docs/Roadmap.md.
- **Gebeugtes Handgelenk (20. Dezember 2026):** Die Hand der Figur kommt aus `lhand` und `rhand`, die das Handgelenk
  beugen, nicht mehr aus `lwrist` und `rwrist`, die nur den Unterarm um sich selbst drehen. Die Aufnahmen beugen das
  Handgelenk im Median 32° (links) und 37° (rechts); mit gerader Hand war beim Aufstehen in 37 % der tiefen Bilder eine
  Hand der tiefste Knochen und hob den Körper um bis zu 194 mm vom Boden. Genommen wird die Beugung vor und zurück. Die
  Neigung zur Seite nimmt der Leser heraus (`AmcScene.hands` in `tools/mannequin/asf_amc.py`): Sie steht in den Dateien
  bei bis zu 90° und springt in einem Bild ans andere Ende. Jetzt ist eine Hand in 24 % der tiefen Bilder der tiefste
  Knochen und hebt den Körper höchstens 125 mm; die Hände liegen wie vorher in 0,00 und 0,04 % der Bilder über ihren
  Grenzen, das Aufstehen ohne Netz gelingt in 48 von 48 Läufen. Siehe „Handgelenk von CMU beugt sich“ in
  docs/Roadmap.md, dort auch der Rest.
- **Boden der Aufnahme (20. Dezember 2026):** Ob der Körper der Datei seinen Boden berührt, misst `touching` gegen das
  tiefste Ende eines Knochens im Stück, aber nicht tiefer als die Höhe 0 der Datei. In 77_18 legt die Aufnahme den
  linken Daumen 9,7 cm unter ihren Boden; dagegen galten die Füße der stehenden Person als in der Luft, und die Figur
  stand in den letzten 95 Bildern im Mittel 17 mm über ihrem Boden (mit gerader Hand 30 mm). Jetzt steht sie dort −5
  bis +6 mm um den Boden. Ohne Berührung bleiben 19 statt 125 Bilder, die im freien Fall (104_13_0, 90_17_0, 90_18).
  `tools/measure/cmu_touch.py` gibt die Bilder und die Beschleunigung der Wurzel aus. Siehe „Stehende Figur von 77_18
  schwebt nicht mehr“ in docs/Roadmap.md.
- **Hände flach (20. Dezember 2026):** Beim Aufstützen lag die Hand der Figur in 472 von 4700 Hand-Bildern tiefer als
  der übrige Körper, im Median 32 mm, und `make_clip.floor` hob den Körper dort vom Boden, im Mittel der tiefen Bilder
  um 10,2 mm. `export_cmu.py` ruft `export()` dafür mit `flat` auf: `export_motion.hands_flat` dreht jede solche Hand am
  Handgelenk nach oben, bis sie nicht mehr tiefer liegt oder waagerecht ist, höchstens bis zur Grenze des Handgelenks,
  wie die Bibliothek sie misst (`nbsim_joints_past`, `nbCheckPoseJoint`). 380 Hände bekommen die ganze Drehung, 92
  drehen bis zur Grenze und bleiben tiefer (77_17, 77_16, 140_02). Das Heben sinkt auf 2,7 mm, keine Hand liegt weiter
  über ihren Grenzen als vorher, das Aufstehen ohne Netz gelingt in 48 von 48 Läufen. Siehe „Hände flach bis zur Grenze
  des Handgelenks“ in docs/Roadmap.md. Seit das Handgelenk der Figur am selben Abend 90° statt 70° nach hinten beugt
  („Handgelenk 90° nach hinten“), dreht nur noch eine der 472 Hände bis zu einer Grenze. 19 bleiben tiefer, um bis zu
  35 mm, und das Heben sinkt auf 1,3 mm.
- `export_cmu.py` macht das für alle 13 Aufnahmen; `training8.sh` nimmt sie mit `CMU=<Ordner>` dazu, gespiegelt,
  geschnitten und gepackt wie die anderen, ohne Stöße.

```
~/ProtoMotions/.venv/bin/python -I tools/protomotions/export_cmu.py --jobs=12 --bank=$HOME/data/cmu/getup.nbbank \
  ~/data/cmu tools/protomotions/nebenan_humanoid.xml ~/data/cmu/motions
```

Mit `python3 -I` des Systems geht es nicht: Dem fehlt numpy (hier nachgeprüft am 15. Dezember 2026). `--bank=~/...`
schreibt in einen Ordner namens `~`, weil die Shell die Tilde nach `=` nicht ersetzt; darum `$HOME`.

**Geprüft** (hier in der Cloud, mit denselben Dateien von mocap.cs.cmu.edu):

| Was | Ergebnis |
|---|---|
| Richtung von Ober- und Unterarm, Ober- und Unterschenkel gegen die Aufnahme | gleich, 0,0° |
| Rumpf und Hals gegen die Aufnahme | Brust und Kopf in der Welt gleich, 0,0°; Bauch bis Hals verteilt, siehe „Rumpf und Hals verteilt“ |
| Fuß gegen den der Aufnahme | in jedem Bild derselbe feste Winkel (14 bis 22°, die Neigung des Fußes im Skelett von CMU) |
| Aufstehen (140, 77): tiefster Punkt des Körpers über dem Boden | −21 bis +44 mm (hier gemessen, 15. Dezember 2026) |
| Sturz aus dem Stand (90_18) | −71 bis +101 mm |
| Ausrutschen (90_17, bis 3,39 s und ab 3,63 s am Boden) | −29 mm, in der Luft bis 318 mm |
| Stolpern (104_13 bis 3,29 s, 91_59) | −27 bis +95 mm |
| Spiegeln, Schneiden, Packen (`vary_npz.py`, `cut_motions.py`, `to_proto.py`, `motion_lib.py`) | 15 Stücke, gespiegelt 30 Bewegungen, 155,7 s, ohne Fehler |

**Was es bringt und was nicht:** Aufstehen gibt es jetzt neunmal, dazu einen Sturz aus dem Stand und kurze Stücke von
Stolpern und Ausrutschen. Das ist wenig: 156 s gegen 31,3 h im Bewegungsfile von Training 8 mit CrowdDNA. Ein Netz lernt
daraus Aufstehen nur, wenn diese Bewegungen im Training öfter gezogen werden, und im Spiel braucht die Animation, der
das Netz beim Aufstehen folgt, eine Quelle: die Bank zum Aufstehen unten. Der Neustart von Training 8 unter „Training 8“
nimmt sie mit `CMU=` dazu, damit das Netz die Lagen am Boden schon sieht; Aufstehen selbst übt erst Training 9 (E11).

**Die Bank zum Aufstehen (E11, R1):** Mit `--bank=<Datei>` schreibt `export_cmu.py` die Stücke vom Aufstehen dazu als
Bank für die Bibliothek (`NBBANK01`, wie `export_bank.py`, geladen mit `nbCreateMotionBank`), jedes auch gespiegelt
(`make_clip.mirror`; die gespiegelten Bilder geben die Knochen genau gespiegelt, 0,0 m daneben). Hier geprüft mit
`nebenan_bank_check`: 20 Bewegungen, 3920 Bilder, 130,7 s, 1,75 MB, geladen in 8,7 ms, jedes Bild wie in der Datei und
die Merkmale beim zweiten Laden gleich. **Befund bis zum 15. Dezember 2026:** In 83 % der Bilder lag ein Gelenk mehr
als 5° über seiner Grenze, vor allem der Bauch (55 % der Bilder, bis 71°) und der Kopf (57 %, bis 57°), die
Oberschenkel in 21 % (bis 84°). Die Ursachen, je Gelenk gemessen, stehen im nächsten Absatz; seitdem sind es 42,6 %,
fast alle an Hüfte und Füßen.

**Rumpf und Hals verteilt (15. Dezember 2026, hier gemessen):** Bauch und Kopf lagen nicht über ihren Grenzen, weil der
Mensch sich weiter beugt als die Figur darf, sondern weil das Skelett von CMU die Beugung anders auf seine Gelenke legt:
Der untere Rücken (`lowerback`) nimmt fast die ganze Beugung der Wirbelsäule, und der Kopf der Figur nahm die des
oberen Halses (`upperneck`) mit. Die ganze Beugung vom Becken bis zur Brust blieb in allen Aufnahmen bis auf 77_18
(bis 97° nach vorn) in dem, was die vier Knochen des Rumpfs zusammen dürfen (−30 bis +75°), die vom Hals zum Kopf in
−45 bis +55°. `export_motion.spread` (von `export_cmu.py` für Rumpf und Hals benutzt) lässt Brust und Kopf in der
Welt, wie die Aufnahme sie hat, und dreht die Knochen dazwischen um dieselbe Achse wie die ganze Kette: von unten an
jeden so weit, wie seine Gelenke um diese Achse dürfen, den nächsten um den Rest. Danach, mit den Grenzen der
Bibliothek gemessen (`nbCheckJoint`): Bauch 3,0 % der Bilder (bis 8°), Rippen 1,7 % (bis 9°), Hals 2,1 % (bis 13°),
Kopf 0 %. Die Hände liegen im Median 7,4 und 5,8 cm von den Handgelenken der Aufnahme (auf die Figur skaliert), vorher
5,4 und 4,5 cm.

**In der Ellipse (20. Dezember 2026):** Jeder Knochen ging bis an die Grenzen seiner drei Scharniere des Modells, ein
Rechteck, wo die Bibliothek den Schwung in einer Ellipse prüft: der Bauch 25° vor und 9° zur Seite, wo er 25° vor oder
10° zur Seite darf. Seitdem füllt `spread` jeden Knochen nur so weit, wie seine Ellipse und seine Drehung reichen. In
der Bank zum Aufstehen liegt ein Gelenk mehr als 5° über seinen Grenzen in 14,8 statt 19,2 % der Bilder: Bauch 0,26
statt 3,01 %, Rippen 1,02 statt 1,68 %, untere Brust 0 statt 0,36 %, Hals 0,41 statt 2,14 %. Die Hände liegen im Median
7,6 und 6,8 cm von den Handgelenken der Aufnahme, vorher 7,5 und 6,6 cm. Die Arme, danach aus dem Körper gedreht
(`arms_out`), sprangen in 140_04 von Bild 166 auf 167 einmal um 22,5 cm, siehe „Aufsteh-Aufnahmen über den Grenzen“ in
docs/Roadmap.md; am selben Tag behoben, siehe unten und „Arme heraus: um den Knochen herum“ dort.

**Füße an die Grenzen (20. Dezember 2026):** Auf dem Bauch mit aufgestellten Zehen und kniend auf den Fersen legt das
Skelett der Aufnahme in den Knöchel, was bei einem Menschen Zehen und Fuß nehmen, auch über seine eigenen Grenzen: in
der Bank zum Aufstehen lag ein Fuß in 10,8 % der Bilder mehr als 5° über den Grenzen der Figur, bis 31°. `export_cmu.py`
ruft dafür `export()` mit `within=True` auf: `export_motion.feet_within` dreht über `nbsim_feet_within` mit
`nbHumanoidFeetWithin` jeden solchen Fuß an den Rand seiner Grenzen zurück, nach den Beinen und Armen und bevor die
Bewegung auf ihren Boden gestellt wird. Danach liegt kein Fuß mehr über seinen Grenzen und irgendein Gelenk in 9,1 statt
14,8 % der Bilder mehr als 5°. Eine Figur, die der Trainer in so ein Bild setzt, hatte ihre Füße nach 1/30 s im Mittel
9,2° zurückgeworfen, jetzt 1,2°. Nach der Bank steht die Figur ohne Netz in 96 von 96 Stürzen auf wie vorher. Für die
Stile und CrowdDNA gemessen und nicht gebaut, siehe „Füße an die Grenzen ihrer Knöchel“ in docs/Roadmap.md.

**Ellbogen an die Grenze (21. Dezember 2026):** Der Ellbogen der Figur streckt sich 5° über gerade und gibt dort nicht
nach. In den Bänken der 36 Stile lag ein Ellbogen in 4,4 % der Bilder darüber und in 0,74 % mehr als 5°, bis 23,5°, so
wie ihn die Dateien von 100STYLE haben; in der Bank zum Aufstehen in 3,0 und 1,8 %, bis 13,2°, weil ein fast
gestreckter Arm die Ebene seines Ellbogens aus der Hand nimmt. Auf Entscheidung des Nutzers dreht
`export_motion.elbows_within` über `nbsim_elbows_within` mit `nbHumanoidElbowsWithin` jeden solchen Ellbogen
an die Grenze zurück und den Oberarm so, dass das Handgelenk auf seiner Linie von der Schulter bleibt, in `export()` und
in `export_bank.one()` nach den Beinen und vor `arms_out`. Danach liegt in keinem Bild der Bänke ein Ellbogen über der
Streckgrenze, und irgendein Gelenk liegt in 2,0 statt 2,7 % der Bilder der Stile und in 5,8 statt 6,4 % der Bank zum
Aufstehen mehr als 5° über seinen Grenzen. Ein Handgelenk wandert dabei im Median 0,5 mm; in 627 Arm-Bildern der Stile
sind es mehr als 20 mm, höchstens 94 mm, wo `arms_out` danach anders wählt. Nach der Bank steht die Figur ohne Netz in
96 von 96 Stürzen auf wie vorher, und das Netz von Training 6 fällt unter starken Stößen 298- statt 303-mal in 336
Läufen (p = 0,88, kein belegter Unterschied). Ein über 145° gebeugter Ellbogen (0,29 % der Bilder der Stile, bis 5,8°
darüber, fast nur in `Swat`) dreht seit dem 22. Dezember 2026 ebenso zurück, siehe „Zu weit gebeugte Ellbogen“ in
docs/Roadmap.md, und CrowdDNA hat keinen überstreckten Ellbogen. In den Bewegungen, die die Bibliothek nach den
Bänken spielt, lag ein Ellbogen danach noch in 0,97 % der Bilder über der Streckgrenze (vorher 8,8 %), in Läufen von im
Median 3 Bildern. Ursache war der Versatz, der nach einem Sprung der Bank abklingt: Die Bibliothek hielt dabei keine
Grenze. Seit 8832818 hält sie Ellbogen und Knie an ihrer Grenze (`nbMatchHoldHinges`), und in den damit neu
geschriebenen Daten liegt auch nach den Bänken kein Ellbogen mehr über der Streckgrenze. Seit dem 21. Dezember 2026 hält
sie auch jedes Kugelgelenk nach einem Sprung der Bank (`nbMatchHoldJoints`): nur so weit über seinen Grenzen, wie sein
Bild liegt oder der abklingende Rest der Haltung vor dem Sprung. Die Daten von 8d sind damit neu geschrieben. Siehe
„Überstreckte Ellbogen“, „Scharniere nach einem Sprung der Bank“ und „Kugelgelenke nach einem Sprung der Bank“ in
docs/Roadmap.md.

**Hüfte, Rumpf, Hals und Hände an die Grenze (23. Dezember 2026):** Auf Entscheidung des Nutzers nimmt
`export_motion.joints_within` über `nbsim_joints_within` weg, was dort über den Grenzen der Figur liegt, in `export()`
und in `export_bank.one()`, vor `legs_untwist`, `legs_out`, `elbows_within` und `arms_out`: Das Becken kippt vor, wo
sich ein Oberschenkel zu weit nach hinten streckt (`nbHumanoidHipsWithin`), Rumpf und Hals verteilen, was ein Knochen
allein nicht darf (`nbHumanoidTrunkWithin`), und Hände drehen an die Grenze zurück (`nbHumanoidHandsWithin`). In
`Akimbo_SW` und `LimpLeft_BR` lief der Sensor des linken Handgelenks über Sekunden weg; `scene_of` hält es dort in
seiner mittleren Haltung (`hold_drifting`, die Bilder stehen als `DRIFT` in `skip_frames.py`). Mehr als 5° über einer
Grenze liegt ein Gelenk danach in 0,49 statt 2,02 % der Bilder der Stile, in 0,14 statt 0,22 % von CrowdDNA und in 4,64
statt 5,82 % der Bank zum Aufstehen, wo `spread` Rumpf und Hals schon verteilt; nach ihr steht die Figur ohne Netz in 96
von 96 Stürzen auf wie vorher. Siehe „Übrige Gelenke an ihre Grenzen“ in docs/Roadmap.md.

Verworfen: dieselbe Beugung nach den Bereichen der Knochen aufgeteilt statt von unten aufgefüllt. Die Grenzen hielten
ebenso, aber die Brust lag höher und weiter hinten, die Hände 10,5 und 8,7 cm von denen der Aufnahme. Ebenso verworfen,
Winkel für Winkel um die drei Achsen aufgeteilt: Bei 77_18, über 90° gebeugt, wechselte die Zerlegung zwischen zwei
Bildern, die Brust drehte sich um 103° in einem Bild und fiel 13 cm.

**Was übrig ist (gemessen, noch nicht behoben):**
- **Oberschenkel, 18,8 % der Bilder, bis 79°: behoben am 15. Dezember 2026.** An der seitlichen Schwenkung
  (Abspreizen): Der Oberschenkel stand im Median 94° von unten, also waagrecht, zeigte 53° zur Seite, und das Knie war
  125° gebeugt, tiefe Hocke oder Knien mit den Knien nach außen. Die Grenze der Hüfte war eine Ellipse um die Ruhelage
  und ließ ein 90° gebeugtes Bein nur 23° abspreizen. Seitdem liegt sie um den 70° gebeugten Oberschenkel und lässt
  dort 71° zu (siehe „Hüfte um eine Mitte“ in `docs/Roadmap.md`); eine Hüfte liegt in 2,7 statt 21,2 % der Bilder mehr
  als 5° über ihrer Grenze, nur noch weiter zur Seite als 72,5° von der Mitte.
- **Oberarm, 1,3 %, bis 28° verdreht, und Ellbogen, 0,9 %, bis 13° überstreckt.** Bis zum 15. Dezember 2026 waren es
  Oberarm 4,0 % (bis 114°) und Hand 2,3 % (bis 89°), fast nur bei gestrecktem Ellbogen (im Median 12° gebeugt, sonst
  59°) und fast nur am rechten Arm von 140_*: Gestreckt sagt die Aufnahme nicht, wie sich der Oberarm um sich selbst
  dreht, CMU legt die Drehung dann in die Schulter, und das Handgelenk dreht sie zurück. Seitdem nehmen die Arme von CMU
  die Ebene des Ellbogens aus der Hand (`arms_by_hand` in `asf_amc.py`, `make_clip.limb_aheads`): gestreckt die Ebene,
  die die Hand mit ihrer mittleren Drehung gegen den Unterarm gibt; gebeugt, wohin der Arm beugt. Die Hand liegt dabei
  wie in der Aufnahme, die Arme drehen sich nicht schneller als vorher (in 62 und 57 statt 69 und 68 von 2335 Bildern
  um mehr als 15°), und die Bänke von 100STYLE bleiben Byte für Byte gleich. Was bleibt, ist bei gebeugtem Ellbogen
  (71° im Median), also so in der Aufnahme, und gestreckte Arme, die leicht zur anderen Seite beugen. Diese
  überstreckten Ellbogen dreht die Umrechnung seit dem 21. Dezember 2026 an die Grenze zurück, siehe „Ellbogen an die
  Grenze“ oben.
- **Knie: behoben am 15. Dezember 2026.** 2,9 % der Bilder lagen bis 18° über 140°, alle beim Knien auf den Fersen
  (Knie 145 bis 158° gebeugt, Becken 0,3 bis 0,5 m hoch). Menschen beugen das Knie mit eigener Kraft um etwa 140°, mit
  dem Gewicht darauf bis etwa 160°; seitdem beugt es die Figur bis 160° (Bibliothek und Trainingsmodell, das
  `export_mjcf.c` daraus gleich schreibt). Netze, die schon gelernt sind, bleiben gültig: Ihre Datei bringt die
  Spanne jedes Gelenks mit, nach der sie ihre Ausgabe verteilen.
- **Fuß, 12,9 %, die Fußspitze zu weit gedreht; seit dem 16. Dezember 2026 5,3 %.** Bis zum 15. Dezember 2026 stand
  hier, die Sohle kippe zur Seite; das war falsch gelesen. Über der Grenze liegt die Schwenkung um die y-Achse des
  Fußgelenks, und die dreht die Fußspitze nach innen und außen (erlaubt 25° jeweils); das Kippen der Sohle ist die
  Drehung um die Längsachse und liegt fast immer in ihrer Grenze (30° nach innen, 20° nach außen). Die Fußspitze dreht
  in 10,5 % der Bilder zu weit nach außen, in einem halben Prozent bis 42°, und in 3,2 % zu weit nach innen, bis 54°, im
  Liegen und Sitzen mit fast gestrecktem Knie (35° im Median, Becken 0,2 bis 0,3 m) und beim Knien (Knie 128 bis 147°).
  Die Figur hat im Knie ein Scharnier wie CMU; die Drehung des Unterschenkels, die ein Mensch bei gebeugtem Knie hat,
  nimmt ihr Fußgelenk.

  **Gestreckte Beine, behoben am 15. Dezember 2026.** War das Knie weniger als 5° gebeugt, lag jede Fußspitze über ihrer
  Grenze (16 von 16 Füßen in den Bildern der Bank), 40° nach außen gedreht: Wer auf dem Rücken liegt, lässt das ganze
  Bein nach außen fallen, und CMU legt diese Drehung in den Fuß, weil sein Knie ein Scharnier ist. Ein gestrecktes Bein
  dreht sich aber nur in der Hüfte. Seitdem nehmen die Beine von CMU die Ebene des Knies aus dem Fuß (`legs_by_foot` in
  `asf_amc.py`, `make_clip.limb_aheads`): aus der Achse, um die das Fußgelenk beugt, die das Heben und Senken der Zehen
  nicht dreht; gestreckt liegt das Knie in der Ebene, in die die Zehen zeigen, wie in der Ruhelage. Ab 15° Beugung beugt
  das Knie, wo es beugt, wie vorher. Jetzt liegt kein Fuß eines gestreckten Beins mehr über der Grenze (0 von 18); die
  Knie bleiben, wo sie waren (bis 0,02 cm), die Knöchel ebenso ab 15° Beugung und darunter bis 3,1 cm daneben, und die
  Oberschenkel drehen sich nicht schneller als vorher (3 von 3 912 Bildern um mehr als 15°, wie vorher). 100STYLE und
  CrowdDNA nahmen das bis zum 19. Dezember 2026 nicht; seitdem setzen auch `BvhScene` und `MarkerScene`
  `legs_by_foot`, und die Ebene kommt bis 45° Beugung aus dem Fuß statt bis 15° (`FOOT_BENT`), weil die Fußspitze
  gestreckt nur noch 23° nach außen und 10° nach innen drehen darf, siehe „Fuß folgt dem Knie“ in `docs/Roadmap.md`.

  **Was bleibt, 12,6 statt 12,9 %, liegt bei gebeugtem Knie** (Anteil der Füße mehr als 5° über der Grenze, nach der
  Beugung des Knies):

  | Knie gebeugt | Füße | davon über der Grenze | die Fußspitze, im Median |
  | --- | --- | --- | --- |
  | 0 bis 5° | 18 | 0 (vorher 16) | |
  | 5 bis 15° | 94 | 88 | 38° nach außen |
  | 15 bis 60° | 3 174 | 566 | 33° nach außen (25 bis 42°) |
  | 60 bis 130° | 3 882 | 82 | 39° nach innen (bis 67°), |
  | 130 bis 170° | 672 | 252 | beide zusammen |

  Liegend mit leicht gebeugtem Knie zeigt die Fußspitze 33° nach außen gegen die Ebene, in der das Knie beugt, kniend
  und hockend mehr als 60° gebeugt meist nach innen, 39° im Median. Ein Mensch dreht den Unterschenkel bei gebeugtem
  Knie im Knie, bei 90° etwa 30 bis 40° nach außen und 20 bis 30° nach innen, gestreckt kaum ([Physiotutors, Knee
  Passive Range of Motion](https://www.physiotutors.com/wiki/knee-passive-range-of-motion/)); bei der Figur muss das
  Fußgelenk das mitnehmen, und mit 25° in jede Richtung reichte es nicht. Gemessen: Drehte die Fußspitze 30, 35, 40, 45
  oder 50° in jede Richtung, lägen 8,6, 6,7, 5,3, 4,2 und 3,3 % der Füße der Bank mehr als 5° darüber; in der Bank des
  Stils Neutral bei 40° 0,04 statt 0,92 %. Ein weiteres Fußgelenk lässt aber auch ein gestrecktes Bein den Fuß so weit
  drehen, was kein Mensch kann; ein Knie, das sich dreht, wäre ein Umbau der Figur.

  **Fußspitze bis 40°, seit dem 16. Dezember 2026** (auf Wunsch des Nutzers, in Bibliothek und Trainingsmodell, siehe
  „Fußspitze bis 40°“ in `docs/Roadmap.md`): Jetzt liegt ein Fuß in 5,3 statt 12,6 % der Bilder der Bank zum Aufstehen
  mehr als 5° über seiner Grenze, irgendein Gelenk in 19,3 statt 29,1 %; in den Bänken der 36 Stile der linke Fuß in
  0,07 statt 0,71 % und der rechte in 0,12 statt 1,46 %, irgendein Gelenk in 2,9 statt 4,7 %. Was am Fuß bleibt, sind
  vor allem Zehen, die mehr als 40° angehoben sind (2,3 % der Bilder, bis 55°), und kniend Fußspitzen, die mehr als 40°
  nach innen zeigen (1,9 %, bis 55°). Die Bewegungen für das Training ändern sich nicht: Mit dem alten und dem neuen
  Modell umgerechnet haben die 2 350 Bilder von CMU und 58 686 von 100STYLE (Neutral, Zombie, Crouched) Bild für Bild
  dieselben Gelenkwinkel. Mit dem Netz von Training 6 fällt die Figur nach starken Stößen öfter, umso öfter, je weiter
  der Fuß drehen darf: 0,94 Stürze je 100 Stöße bei 25°, 1,04 bei 30° und 35°, 1,11 bei 40° (28 Saaten, kein Zufall),
  fast alle nach Stößen, die einen Fuß weiter als die alten 25° drehten. Ob Training 8, das mit 40° lernt, das behebt,
  ist offen; die Messung steht in „Fußspitze bis 40°“ in `docs/Roadmap.md`, das Werkzeug in `tools/measure`
  (`foot_limit.patch`). Seit dem 19. Dezember 2026 folgt die Grenze dem Knie: gestreckt 23° nach außen und 10° nach
  innen, ab 30° Beugung 45° und 25° (siehe „Fuß folgt dem Knie“ in `docs/Roadmap.md`).

**Aufstehen nach dieser Bank (E11, R2):** `nbFigure_SetGetUp( figure, bank, tracker )` lässt eine gesteuerte Figur,
die liegt, nach der Bank aufstehen: das Bild, das zur Lage passt, durchgespielt bis zum Ende, danach wieder die Bank
zum Gehen. Mit dem Netz von Training 6 klappt es nie (es hat Aufstehen nicht gelernt); ohne Netz, kinematisch, 8 von 8.
Bis ein Netz das Aufstehen gelernt hat (R3), ohne Netz aufrufen: `nbFigure_SetGetUp( figure, bank, NULL )`. Dann
nimmt auch `nbFigure_TrackAnimation` die Figur erst, wenn sie steht. Bis zum 15. Dezember 2026 tat es das sofort, und
die Demo, die das Netz jedes Bild anbietet, gab so das Aufstehen doch dem Netz.

**Nur Bewegungen, die stehend enden (24. Dezember 2026):** Der erste Teil von 140_03 endet liegend, weil die Aufnahme
dort geschnitten ist. Er und sein Spiegelbild bleiben in der Bank, die Bibliothek nimmt sie aber nicht mehr. Bis dahin
tat sie es bei jedem siebten Aufstehen, und an ihrem Ende schoss die Figur hoch. Das galt auch für die Aufnahmen von
`nebenan_match_check getup` für Training 9: 12 von 80 hatten den Ruck, jetzt keine. Siehe „`figure.c` gelesen“ in
docs/Roadmap.md.

**In der Demo:** `getup.nbbank` in den Ordner `banks` neben der Demo legen, zu den Bänken der Stile. Die Demo nimmt
sie nicht als Stil, sondern gibt sie der Spielfigur zum Aufstehen, ohne Netz; im Menü unter dem Stil schaltet
„Aufstehen nach Aufnahmen“ es ab und an. Fehlt die Datei, steht dort „(keine getup.nbbank)“, und die Figur steht mit den
Clips der Bibliothek auf. Es braucht einen Stil (Bank): Nach dem berechneten Gang steht sie wie bisher auf.

**Namensnennung:** Die Seite von CMU bittet darum: Die Daten stammen aus der CMU Graphics Lab Motion Capture Database
(mocap.cs.cmu.edu), aufgebaut mit Mitteln von NSF EIA-0196217.

## Die Stöße von CrowdDNA im Training (E16, 14. Dezember 2026): eingebaut

Eine Figur, die im Training eine Aufnahme von CrowdDNA nachmacht, wird gestoßen wie der Mensch in der Aufnahme: zur
selben Zeit der Bewegung, mit dem Verlauf der Kraft der Stange, in ihrer Richtung, an der Stelle des Knochens, wo die
Stange auflag. Das Netz soll so lernen, sich gegen einen Stoß zu stemmen und sich zu fangen, wie es der Mensch tat;
ohne den Stoß müsste es die Bewegung der Aufnahme mit den eigenen Füßen erzeugen.

**Der Weg:**
- `export_crowddna.py` schreibt in jede `NAME.push.json` jetzt auch das Bild der Spitze, wo das Ende der Stange war,
  wo die Stange den Knochen trifft (in der Welt und im Rahmen des Knochens, seit dem 15. Dezember 2026), die Masse der Person (aus `Anonymous_Anat_Info.csv` des Datensatzes) und den
  Verlauf der Kraft mit 200 Werten je Sekunde. Die Bewegungen bleiben Byte für Byte, wie sie waren (1182 geprüft).
- `cut_motions.py` schreibt `pieces.csv` dazu: aus welcher Bewegung jedes Stück kommt und ab welchem Bild.
- `pushes_of.py` schreibt für jedes Stück mit einem Stoß, wann er darin beginnt und alles, was der Simulator braucht.
  Ein gespiegeltes Stück bekommt den Stoß gespiegelt wie `vary_npz.py --mirror` die Bewegung: Richtung und Stelle in y
  umgedreht, der Knochen der anderen Seite. Von 2432 Stücken haben 2428 einen Stoß; keines schneidet einen Stoß durch.
  Seit dem 17. Dezember 2026, mit den gleichmäßigen Stücken von `cut_motions.py`, haben 2386 einen Stoß, und 16
  schneiden ihn durch: Sie beginnen in ihm oder enden vor seinem Ende, `sim/nebenan/pushes.py` legt den Teil an, der im
  Stück liegt.
- `sim/nebenan_sim.c` hat `nbsim_force`: eine Kraft an einem Punkt eines Knochens, vor jedem Schritt von Box3D neu
  angelegt, bis sie neu gesetzt wird (Box3D vergisst Kräfte nach jedem Schritt).
- `sim/nebenan/pushes.py` rechnet für jede Figur aus, welche Kraft über den nächsten Schritt des Reglers wirkt: das
  Mittel des Verlaufs über diesen Schritt, so dass der ganze Stoß genau den Impuls der Aufnahme gibt.
  `sim/nebenan/simulator.py` legt sie mit `recorded_pushes` vor jedem Schritt an, auch in der Auswertung, weil der Stoß
  zur Bewegung gehört.
- `mimic_match8.py` nimmt die Datei von selbst, wo neben dem Bewegungsfile `NAME.pushes.json` liegt;
  `training8.sh` schreibt sie mit `CROWD=~/data/crowddna/motions_e16`. Ohne die Datei ändert sich nichts.

**Die Stärke:** Die Person hatte eine andere Masse und Größe als die Figur. Die Bewegung behält die Zeit der Aufnahme
und ist um `scale` (Beine der Bibliothek durch die der Person) vergrößert, ihre Geschwindigkeiten also auch. Damit die
Figur genauso aus dem Gleichgewicht kommt, bekommt sie den Impuls der Stange mal `scale` mal ihre Masse (74,0 kg) durch
die der Person (48 bis 101 kg, Median 68).

**Geprüft** (`check_pushes.py`, 60 Versuche und ihre Spiegelbilder):

| Was | Ergebnis |
|---|---|
| Impuls jedes der 2428 Stöße, in Schritten von 1/30 s angelegt | genau der der Aufnahme, bis 5e-5 N s |
| Stelle am Knochen in der Pose der Spitze gegen die Stelle, wo die Stange ihn trifft | 0,2 mm im Mittel, 2,6 mm höchstens (bis zum 15. Dezember 2026 gegen das Ende der Stange: 2,4 mm, 1,1 cm) |
| `test_sim.py`: Kraft 6 Schritte auf einen Knochen, ohne Schwerkraft | Schwung = Kraft mal Zeit, bis 2e-6 N s; die Figuren ohne Kraft Bit für Bit wie in einer Welt ohne |
| Probelauf der Trainingsumgebung (CPU, 64 Figuren, 300 Schritte, ganzes Bewegungsfile) | Stöße zur richtigen Zeit, mit der Kraft einer eigenen Nachrechnung (0,000 N daneben) |
| Die Aufnahmen selbst: Schwerpunkt der Figur in der Pose der Bewegung, vom Beginn bis zum Ende des Stoßes | wird um 0,23 m/s schneller in Stoßrichtung (Median), der Stoß allein gäbe 0,35 m/s |

Die letzte Zeile heißt: Der Stoß erklärt die Bewegung der Aufnahme in Richtung und Größe; den Rest, ein Drittel, hat
der Mensch mit den Füßen abgefangen. Wird die Figur nur von den Federn zur Bewegung gezogen, ohne Netz, schiebt der volle
Stoß das Becken 0,39 m weit statt 0,10 m wie in der Aufnahme, und 20 von 120 fallen (ohne Stoß 4, halb so stark 6,
doppelt 61; mit den Knochen bis zum 15. Dezember 19 und 60): Die Federn allein stemmen sich nicht dagegen. Das soll das Netz lernen.

**Das Bewegungsfile mit CrowdDNA:** `~/nebenan_t8c.pt` mit `~/nebenan_t8c.pushes.json`, die Teile von
`~/nebenan_t8b.pt` (100STYLE und die Aufnahmen nach den Bänken) und dazu 2432 Stücke von CrowdDNA, 12002 Bewegungen,
31,3 h; so, wie `training8.sh` mit `CROWD` es schreibt. **Auf der Grafikkarte geprüft:** vier Epochen von
`mimic_match8.py` mit 1024 Figuren und zwei Auswertungen aller 12002 Bewegungen, ohne Fehler, die Stöße der Aufnahmen
dabei. Die Auswertung hält je Bewegung 11 s an Puffern, 25 % mehr als mit 9570 Bewegungen; die Karte war mit 11,96 von
12,3 GB fast voll, davon 2,3 GB von anderen Programmen unter Windows schon vor dem Start.

**Namensnennung:** Mit CrowdDNA trainierte Netze verlangen sie (CC BY 4.0): Urheber Thomas Chatagnon (Inria), DOI
10.5281/zenodo.10512652, Lizenz CC BY 4.0, die Daten verändert (auf die Figur umgerechnet, gespiegelt, geschnitten,
der Stoß als Kraft auf die Größe und Masse der Figur umgerechnet). „CrowdDNA“ ist der Kurzname hier im Repository; bei
Zenodo heißt der Datensatz „Full Body Motion Capture of Single Individuals Following External Perturbations from
Different Directions“, und so steht er auch in der Zip des Releases vom 31. Dezember 2026.

## Was bei einem Treffer im Netz noch mitläuft (14. Dezember 2026): gemessen

Die Frage des Nutzers: Gibt es im Stoßfall noch Steuerungen, die unnötig sind, nun wo das Netz Stöße und Gleichgewicht
mit Aufnahmen lernt? Für eine Figur im Netz tut die Bibliothek bei einem Treffer (`nbFigure_ApplyHit`) nur dies:

1. **Den Treffer verteilen** (`nbSpreadHit`): jeder Knochen bekommt einen Teil nach Masse und Weg entlang des
   Skeletts, die zwei Teile der Brust zusammen, und ein Treffer neben der Mitte des Rumpfs dreht den Oberkörper
   (`nbTwistTrunk`). Das ist keine Steuerung, sondern wie der Schwung des Treffers in den Körper kommt.
2. **Das Auffangen** (E2): Verliert das Netz einen Knochen, nimmt die Animation die Pose des Körpers und sucht von dort
   ein Bild in der Bank.
3. **Das Nachziehen des Geists** (`NB_TRACK_PULL`): Je weiter die Knochen weg sind, desto schneller geht der Geist
   ihnen nach. Kein Teil des Treffers, gilt immer.
4. **Die Sturzregel:** Ein Knochen 0,3 s über 0,5 m, der Ankerknochen über 0,5 m oder einer über 0,75 m.

Alles andere, was die Bibliothek bei Treffern tut (Zucken, Ausfallschritt über die Füße, Fangschritte im Gleichgewicht,
weichere Gelenke, `knockdownImpulse`), läuft nur bei einer animierten Figur ohne Netz: in der Demo mit N („Steuerung
von vorher“) und für die Zeit zwischen Aufstehen und Rückkehr ins Netz, die die Demo noch im selben Bild beendet.
Unnötig ist es damit nur in einem Spiel ohne diesen Umschalter; es bleibt, weil der Nutzer den Vergleich will.

**Gemessen:** Netz von Training 6 (Mittel der Epochen 8000 bis 10000), 12 Stile, Saaten 31 und 67, Gamepad / zufällig,
alle 3 s ein Treffer von 80 N s aus zufälliger Richtung, sobald das Netz die Figur 1 s geführt hat; gefallen in 1,5 s
danach. Mess-Build vom Stand 6485853 (`tools/measure/hit_paths.patch`), der ohne Treffer Bit für Bit wie die Bibliothek
rechnet (Drunk, Gamepad, Saat 31: 0xbe54a6e9 in beiden).

| Treffer | gefallen | aufrecht 2 s danach |
|---|---:|---:|
| Brust, nur der Knochen, an seinem Schwerpunkt (so maßen alle Messungen davor) | 36,1 / 31,3 % | 53,2 / 55,9 % |
| Brust, durch die Bibliothek, wie im Spiel | **20,1 / 17,2 %** | 66,2 / 69,0 % |
| dasselbe ohne Auffangen (E2) | 42,7 / 44,5 % | 48,1 / 46,2 % |
| Brust, nur der Knochen, ohne Auffangen | 72,6 / 72,2 % | 22,3 / 21,8 % |
| Brust, durch die Bibliothek, ohne Drehen des Rumpfs | 21,9 / 17,7 % | 65,5 / 67,7 % |
| Brust 12 cm neben der Mitte, durch die Bibliothek | 24,1 / 17,2 % | 63,2 / 69,8 % |
| dasselbe ohne Drehen des Rumpfs | 17,4 / 14,0 % | 69,8 / 71,4 % |
| rechter Oberarm, nur der Knochen | 35,6 / 24,6 % | 53,4 / 63,2 % |
| rechter Oberarm, durch die Bibliothek | **14,9 / 12,1 %** | 72,3 / 72,9 % |

Je Zeile 1700 bis 2700 Treffer; ein Unterschied von 2 Prozentpunkten liegt im Rauschen.

- **Das Auffangen ist nicht unnötig:** Ohne es fällt die Figur nach doppelt so vielen Treffern, auch so, wie das Spiel
  trifft (43 und 45 statt 20 und 17 %). Ob ein Netz, das mit den Stößen von CrowdDNA gelernt hat, es noch braucht,
  zeigt erst so ein Netz.
- **Das Drehen des Rumpfs ist keine Hilfe, sondern Physik:** Bei Treffern in der Mitte ändert es nichts. 12 cm daneben
  fällt die Figur ohne es seltener (17 und 14 statt 24 und 17 %), aber nur, weil der Treffer dann den Rumpf nicht
  dreht, wie er einen Körper dreht. Es bleibt; das Training trifft genauso (`nbFigure_SpreadHit` in `nbsim_hit`), das
  Netz lernt es dort. Seit dem Abend desselben Tags wirkt ein Treffer im Netz am Trefferpunkt, in Spiel und Training,
  siehe „Wirkt ein Treffer dort, wo er trifft?“; das Verteilen mit dem Drehen bleibt für Figuren ohne Netz.
- **Alle Treffer-Messungen davor waren zu hart:** Sie gaben den Impuls nur dem Brustknochen, nicht verteilt wie im
  Spiel. So, wie das Spiel trifft, fällt die Figur nach 80 N s etwa halb so oft (Brust 20 statt 36 %, Oberarm 15 statt
  36 %). Ihre Vergleiche untereinander gelten weiter: Das Auffangen halbiert die Stürze in beiden Fällen (73 auf 36 %,
  43 auf 20 %).

## Treffer an einzelnen Knochen im Training (14. Dezember 2026): eingebaut

Die Messung im Abschnitt darunter zeigt: Die Figur tritt hastig und fällt erst nach Treffern, die stärker sind als die
Stöße ihres Trainings. Die Stöße von ProtoMotions geben allen Knochen zugleich dasselbe Tempo, ein Treffer im Spiel
trifft einen Knochen und verteilt sich von dort entlang des Skeletts. Das Training bekommt jetzt Treffer wie im Spiel,
neben den Stößen.

**Was dazukam:**

- **Bibliothek:** `nbFigure_SpreadHit` verteilt einen Treffer genau so über die Knochen, wie eine Figur, die ein Netz
  führt, ihn nimmt (`nbSpreadHit`, mit dem Drehen des Rumpfs), und ändert sonst nichts an der Figur, weder ihren Zustand
  noch die Treffer, die sie sich merkt. Für einen Simulator, der die Knochen selbst rechnet. Sonst ändert sich an der
  Bibliothek nichts. Abgelöst am selben Tag durch `nbFigure_PressHit`: ein Treffer am Trefferpunkt, siehe „Wirkt ein
  Treffer dort, wo er trifft?“.
- **Simulator:** `nbsim_hit` trifft einen Knochen je Figur, 10 cm vor seinem Schwerpunkt gegen den Impuls, etwa wo ein
  Schuss die Oberfläche eines Rumpfs trifft. Dazu `nbsim_masses` und für die Prüfung `nbsim_momentum`. Seit dem Abend
  desselben Tags mit Hebel, quer zum Schwerpunkt, siehe „Gegengelesen: Treffer am Trefferpunkt“.
- **`sim/nebenan/simulator.py`:** `hit_interval_range` und `hit_impulse_range`. Der Knochen wird nach seiner Masse
  gezogen, die Richtung waagrecht und um höchstens 14° geneigt. Die Treffer kommen und gehen mit den Stößen: Die
  Bewertung von ProtoMotions schaltet beide ab, damit sie nur das Folgen misst.
- **`mimic_match8.py`:** alle 3 bis 8 s ein Treffer von 10 bis 80 N s (`HITS`, `HIT_IMPULSE`).

**Geprüft:**

- **Der Impuls kommt an:** Über alle 19 Knochen nimmt die Figur den Treffer bis auf 0,00004 N s als Impuls auf
  (`sim/test_sim.py`). Die erste Prüfung lag bis 0,89 N s daneben, weil sie die Geschwindigkeiten nahm, die der
  Simulator für ProtoMotions am Ursprung der Knochen abliest. Dreht ein Treffer auf den Rumpf den Oberkörper,
  unterscheiden die sich von denen der Schwerpunkte; daher `nbsim_momentum`.
- **Auf der CPU** (`smoke_env.py`, 16 Figuren, 20 s): 53 Treffer, erwartet etwa 58, von 11,5 bis 78,6 N s, um höchstens
  14° geneigt.
- **Auf der Grafikkarte,** 2 Epochen mit einem Treffer alle 0,1 bis 0,3 s: 8128 Treffer erreichten die Bibliothek, von
  10,0 bis 80,0 N s, an allen 19 Knochen.
- **20 Epochen mit und ohne Treffer,** sonst gleich (1024 Figuren, `~/nebenan_t8b.pt`): beendete Schritte 0,0523 /
  0,0518, Episoden 18,2 / 18,4 Entscheidungen, 9171 / 9343 Schritte je s. In diesen Epochen dauert eine Episode 0,6 s,
  ein Treffer kommt frühestens nach 3 s: Der Lauf zeigt nur, dass nichts kaputtgeht und das Training nicht langsamer
  wird, nicht, was die Treffer bewirken.
- **Wann die Treffer fallen:** Die Episoden von Training 6 dauerten 4,8 bis 5,7 s (Epoche 100 bis 10000), die von
  Training 8 in seinen ersten 400 Epochen 0,5 bis 2,4 s. Treffer treffen also erst ein Netz, das schon folgt, und dann
  bei Episoden von 5 s etwa 40 % von ihnen (gerechnet, nicht gemessen).
- **Tests:** Die Unit-Tests der Bibliothek bestehen unter Linux, Visual Studio und MinGW.

**Nicht gemessen:** ob ein Netz, das mit Treffern gelernt hat, ruhiger tritt und seltener fällt. Das zeigt erst Training
8. Für seinen Neustart muss der Simulator dieses Stands nach `~/nebenan_train8/`.

## Wie stark ein Treffer sein darf (14. Dezember 2026): gemessen

Die Frage des Nutzers zu E7: Soll der Körper nicht so bleiben und auf Stöße mit Gleichgewicht reagieren? Das tut er:
Das Gleichgewicht hält das Netz, die Bibliothek fängt mit E2 auf. E7 (weichere Federn an getroffenen Gliedern) änderte
nur, wie weit ein getroffener Arm nachgibt, und das Netz hat weiche Federn nie gesehen. Nicht gemessen und nicht gebaut,
zurückgestellt. Gemessen wurde stattdessen, woher das hastige Treten nach Treffern kommt.

**Die Teile der Belohnung in den Trainings**, aus den Tensorboard-Dateien von ProtoMotions:

- **Eine Strafe für schnell wechselnde Ausgaben gibt es schon** (`compute_action_smoothness` im Rezept `mimic`, Gewicht
  −0,02 auf die Länge der Änderung der verarbeiteten Ausgaben). In Training 6 kostete sie am Ende −0,031 je Schritt bei
  einer Belohnung von 0,91, also gut 3 %. Die Abhilfe, die der Abschnitt zu E3 vorschlug (`compute_action_rate_l2`),
  käme dazu, sie wäre nichts Neues. Am 26. Dezember 2026 gemessen: Beide sehen fast nur das Rauschen des Trainings (1,21
  rad je Entscheidung, das Netz selbst 0,10 bis 0,15), und fünfmal so stark ändert die erste am Ruckeln nichts („Ruckeln
  verglichen“ in `docs/Roadmap.md`).
- **Die Füße passen in Training 8 besser zu den Aufnahmen.** Die Strafe für Fußkontakte, die nicht zur Aufnahme passen,
  zählte bei Epoche 380 bis 405 im Mittel 0,583 (Training 6), 0,622 (Training 7) und 0,433 (Training 8) Abweichungen
  je Schritt. Training 8 hat die berichtigten Fußkontakte der Daten.

**Treffer verschiedener Stärke.** Das Netz von Training 6 (Mittel der Epochen 6000 bis 8000), 12 Stile, Saaten 31 und
67, Gamepad / zufällig, alle 3 s ein Treffer gegen die Brust aus zufälliger Richtung, sobald das Netz die Figur 1 s
geführt hat. Die Figur wiegt 74 kg; im Training stieß der Simulator alle Knochen zugleich an, in Training 6 um bis zu
0,3 m/s je Richtung über den Boden, in Training 8 um bis zu 0,5 m/s.

| Treffer gegen die Brust | 20 N s | 40 N s | 60 N s | 80 N s |
|---|---:|---:|---:|---:|
| Tempo, das er der ganzen Figur gibt | 0,27 m/s | 0,54 m/s | 0,81 m/s | 1,08 m/s |
| gefallen in 1,5 s danach | 0 / 0 % | 0,3 / 0,1 % | 6,7 / 4,7 % | 35,7 / 31,4 % |
| gehobene Schritte je s in 2 s danach (sonst) | 2,05 / 1,42 (1,97 / 1,38) | 2,30 / 1,79 (1,97 / 1,39) | 2,53 / 2,16 (1,89 / 1,35) | 2,63 / 2,41 (1,67 / 1,28) |
| Weg seit dem letzten Aufsatz desselben Fußes, danach (sonst) | 1,13 / 0,86 m (1,17 / 0,87) | 1,01 / 0,73 m (1,18 / 0,88) | 0,91 / 0,65 m (1,14 / 0,86) | 0,83 / 0,62 m (1,03 / 0,76) |
| beide Füße am Boden, danach | 4,6 / 20,1 % | 4,1 / 17,0 % | 3,5 / 13,3 % | 2,6 / 8,6 % |
| aufgefangen (E2) | 5 / 15 | 206 / 147 | 2938 / 2435 | 5901 / 5835 |

- **Im Bereich der Stöße des Trainings tritt die Figur wie sonst.** Nach Treffern von 20 N s fiel sie nie und setzte die
  Füße so oft und so weit wie ohne Treffer.
- **Darüber wächst das hastige Treten mit der Stärke**, und mit ihm die Stürze: bei 80 N s ein Drittel mehr Schritte,
  ein Fünftel kürzer, kaum noch auf beiden Füßen. Die Bibliothek setzt `knockdownImpulse` auf 50 N s, der Tritt der Demo
  geht bis 150 N s: Treffer im Spiel liegen meist über dem, was das Netz geübt hat.
- **Die Abhilfe liegt im Training:** Stöße bis zur Stärke der Treffer im Spiel, möglichst wie ein Treffer an einem
  Knochen statt an allen zugleich. Ob die Figur dann ruhig oder ebenso hastig tritt, zeigt erst ein Training.
  Aufnahmen von Menschen, die geschubst werden und sich fangen, gäben ihr dazu ein Vorbild.

Gemessen im Mess-Build `~/nb-avoid` (Stand von E2 mit abgeschalteten Schaltern), nicht in der Bibliothek von heute: Ohne
Treffer endet derselbe Lauf dort anders auf das Bit (Drunk, Gamepad, Saat 31: 0x75c52156 gegen 0xbe54a6e9). Verglichen
werden nur die Stärken untereinander. Ein Treffer gegen die Brust dreht den Rumpf, ein Stoß im Training nicht; das
Tempo der ganzen Figur ist nur ein grober Vergleich.

**Nachgemessen am selben Tag:** Diese Treffer gingen nur an den Brustknochen, an seinen Schwerpunkt, nicht durch die
Bibliothek. Im Spiel verteilt `nbFigure_ApplyHit` einen Treffer über die Knochen, und die Figur fällt nach 80 N s nur
nach 20 und 17 statt 36 und 31 % der Treffer, siehe „Was bei einem Treffer im Netz noch mitläuft“.

## Rutschen nach einem Wechsel: direkt gemessen, Standfuß festhalten (14. Dezember 2026): gemessen, nicht gebaut

Nach F4 blieb offen, woher das Rutschen stehender Füße nach einem Wechsel kommt. **Direkt gemessen** im Mess-Build
(`~/nb-f4`, nicht im Repository): das Rutschen Update für Update nach einem Wechsel, getrennt nach Füßen, die schon vor
dem Wechsel standen, und solchen, die erst danach aufsetzen. Die Animation allein, 12 Bänke, Saaten 31 und 67, je 24
Läufe von 6 Minuten, Gamepad / zufällig.

- **Die Ursache ist das Überblenden der Haltung.** Ein Fuß, der vor und nach dem Wechsel steht, steht im neuen Bild woanders
  als im alten. Ohne Überblenden der Haltung springt er im ersten Update nach dem Wechsel um 7,5 / 6,8 cm. Mit
  Überblenden wandert er dieselbe Strecke über die Viertelsekunde: insgesamt 9,3 / 8,1 cm, am schnellsten im fünften
  Update mit 0,67 / 0,63 m/s. Nach etwa 0,2 s rutscht er wieder wie sonst (im Mittel 0,28 / 0,14 m/s).
- **Schon die Aufnahmen rutschen.** In den 12 Bänken selbst bewegt sich ein stehender Fuß im Median mit 0,02 bis 0,09 m/s,
  weil er abrollt. Ihn starr festzuhalten wäre falsch.
- **Unter dem Netz ist es klein.** Mit dem Netz von Training 6 rutscht ein stehender Fuß nach einem Wechsel im Median
  0,13 / 0,10 m/s, sonst 0,10 / 0,06 m/s: Die echten Füße haften durch die Reibung, nur der Geist rutscht.

**Versucht: den Standfuß festhalten, indem das Becken ausweicht.** Während die Haltung überblendet, bewegt sich die
Kapsel um so viel in die Gegenrichtung, wie das Überblenden den Standfuß verschiebt, auch gegen das Überblenden des
Tempos der Kapsel, höchstens mit 1,5 m/s und um höchstens 10 m/s² je Sekunde geändert. Dieselbe Idee wie das Drehen
um den Standfuß (`nbMatchPivot`), ohne IK.

| Animation allein | heute | Standfuß festgehalten |
|---|---|---|
| Rutschen nach einem Wechsel, Median | 0,345 / 0,258 m/s | 0,256 / 0,138 m/s |
| Rutschen über alles, Median | 0,203 / 0,070 m/s | 0,167 / 0,053 m/s |
| Reaktion auf die Steuerung | 0,310 / 0,296 s | 0,229 / 0,223 s |
| Ruck des Beckens, Mittel | 35,7 / 38,7 m/s² | 37,6 / 40,0 m/s² |
| Gelenke über der Grenze | 1,06 / 2,60 % | gleich |

Schneller nachgeben (15 m/s²) holt 0,236 / 0,121 m/s und 0,216 / 0,211 s, aber 12 / 9 % mehr Ruck; langsamer (6 m/s²)
0,283 / 0,169 m/s. Ohne das Tempo der Kapsel mitzunehmen 0,284 / 0,184 m/s.

**Mit dem Netz schadet es.** Hält auch der Geist des Netzes den Standfuß fest, fiel die Figur auf denselben Saaten 4 und 3
Mal statt 0, wurde 176 statt 12 Mal aufgefangen, und die Knochen lagen 0,159 statt 0,148 m neben ihrem Ziel. Das Netz
muss einem Becken folgen, das ausweicht, und so etwas kam in seinem Training nie vor; die Füße seines Körpers
rutschten ohnehin kaum.

**Auch nur für rein animierte Figuren nicht.** So gebaut, dass nur eine Figur ohne Netz den Fuß festhält, bleiben die
Läufe mit Netz auf das Bit gleich. Wechselt die Figur aber alle 3 s zwischen Netz und Animation (`--toggle 3 3`, rund
2700 Übernahmen je zwei Saaten), fiel sie in den 2 s nach einer Übernahme öfter: auf den Saaten 31 und 67 6 Mal statt 0,
auf den frischen Saaten 41 und 53 2 Mal statt 3, und wurde über alle vier Saaten 85 statt 54 Mal aufgefangen. Das
Rest-Tempo des Beckens bei der Übernahme sofort zu verwerfen, machte es nicht besser (7 und 4 Stürze, 115 Mal
aufgefangen). Den Fuß auch nach dem Rückweg aus dem Netz festzuhalten, senkte dort das Rutschen von 0,33 / 0,20 auf
0,24 / 0,11 m/s, bei 5 Stürzen nach einer Übernahme auf den Saaten 31 und 67. Der Nutzen ist nur ein Aussehen der
reinen Animation, der Schaden trifft das Netz; deshalb nicht gebaut.

**Was bleibt:** Für rein animierte Figuren würde eine IK der Beine (R5 der Roadmap) den Fuß halten, ohne die Kapsel zu
bewegen, und sollte nur das gezeichnete Bild ändern, nicht den Geist des Netzes. Die Messung nach Updates seit dem
Wechsel steckt im Mess-Build (`NB_FADE0`, `NB_ANCHOR`, `NB_ANCHOR_ANIM`, `NB_ANCHOR_STOP`, `NB_ANCHOR_DROP`, Zeilen `FL`).

## Die Netze aller Figuren auf allen Kernen (F103 E5, 14. Dezember 2026)

Bisher rechnete ein einziger Thread die Netze aller geführten Figuren nacheinander. Jetzt rechnen die Netze aller
Figuren, die im selben Update entscheiden, gleichzeitig auf den Threads der Welt (`nbWorldDef::workerCount`). Das
Ergebnis ist auf das Bit dasselbe wie vorher und mit jeder Zahl von Threads.

**Wo die Zeit blieb** (Mess-Build, Netz von Training 6 mit sechs Schichten von 1024, 16 geführte Figuren, ein Thread):
Eine Entscheidung kostet 0,35 ms im Netz. Von 3,7 ms je Schritt der Welt waren 2,7 ms die Netze, also 73 %. Die Figuren
entscheiden 30-mal in der Sekunde bei 60 Schritten, und Figuren, die zusammen begonnen haben, entscheiden im selben
Schritt: Schritte mit Entscheidung kosteten 6,4 ms, Schritte ohne 1,0 ms.

**Wie es gebaut ist:** Die Entscheidung hat drei Teile. Sehen (`nbTrackSee`): Körper und Animation lesen, die Eingaben
des Netzes füllen; das bleibt in der Schleife über die Figuren. Denken (`nbTrackThink`): das Netz selbst, das nur seine
Eingaben und Gewichte liest und nur in den Speicher seiner eigenen Figur schreibt; das läuft nach der Schleife über
`nbParallelFor` auf allen Threads, ab zwei Figuren. Handeln (`nbTrackAct`): die Gelenkziele setzen, danach der Reihe
nach. Keine Figur liest im Update, wohin die Gelenke einer anderen gehen, deshalb ändert die spätere Reihenfolge nichts.
Eine Figur, die im selben Update fällt, entscheidet wie bisher sofort, bevor sie fällt.

**Gemessen** mit `nebenan_match_check --track NETZ --bank Neutral.nbbank cost FIGUREN SEKUNDEN 5 THREADS` (der Modus
nimmt jetzt die Zahl der Threads und gibt den langsamsten Schritt von hundert und eine Prüfsumme aus), Ryzen 7 7800X3D
mit 8 Kernen, Median aus sechs Läufen von 20 s (16 Figuren) und 10 s (4 und 64 Figuren). Jeweils Mittel / langsamster
Schritt von hundert, in ms je Schritt der Welt:

| Figuren | Threads | vorher | jetzt |
|---|---|---|---|
| 16 | 1 | 3,88 / 8,6 | 3,94 / 10,0 |
| 16 | 2 | 3,70 / 9,2 | 2,41 / 6,2 |
| 16 | 4 | 3,82 / 9,6 | 2,03 / 4,6 |
| 16 | 6 | 3,94 / 9,8 | 1,69 / 3,1 |
| 16 | 8 | 3,81 / 9,5 | 1,49 / 2,7 |
| 16 | 12 | 3,68 / 8,5 | 1,46 / 2,7 |
| 16 | 16 | 3,75 / 8,8 | 1,52 / 2,8 |
| 4 | 1 | 0,96 / 2,3 | 0,97 / 2,4 |
| 4 | 12 | 1,02 / 2,4 | 0,54 / 1,2 |
| 64 | 1 | 16,7 / 40,8 | 16,3 / 39,8 |
| 64 | 12 | 13,8 / 31,5 | 4,15 / 7,3 |

Mit 8 Threads kosten 16 geführte Figuren im Mittel 2,6-mal weniger, der teuerste Schritt 3,5-mal weniger. 64 Figuren
passen mit 12 Threads in ein Bild von 60 Hz (7 ms im teuersten Schritt statt 31 ms).

**Bitgleich:** Fünf Szenen (16 Figuren Neutral und Drunk, 24 Zombie, 2 und 64 Neutral, 10 bis 20 s zufällig gesteuert,
mit Stürzen und Wiederaufstehen) enden mit 1, 3 und 12 Threads in derselben Prüfsumme wie vor E5, ebenso alle 132 Läufe
der Zeitmessung. Neuer Test `TrackManyTest`: sechs Figuren folgen ihrer Animation, fallen 18-mal und werden 12-mal neu
geführt, mit 1, 4 und 8 Threads; seine Prüfsumme stammt aus der Bibliothek vor E5. 290 Tests bestehen unter Linux,
Visual Studio und MinGW mit gleichen Prüfsummen. Der Thread-Prüfer von GCC (ThreadSanitizer) meldet in den Tests
des Netzes keinen Zugriff zweier Threads auf dieselben Daten.

**Die Grenzen**
- **Ein Thread oder eine Figur:** Dann ändert sich nichts, der Unterschied in der Tabelle ist Messrauschen.
- **Der Rest:** Mit 12 Threads kosten 16 geführte Figuren noch 1,46 ms, animiert 0,24 ms. Schritte ohne Entscheidung
  kosten 0,9 bis 1,0 ms; das ist vor allem die Physik der Körper und Gelenke, nicht das Netz. Sehen und Handeln kosten
  zusammen 0,06 ms je Schritt.
- **Alle im selben Schritt:** Figuren, die im selben Update übernommen wurden, entscheiden weiter im selben Schritt.
  Sie auf gerade und ungerade Schritte zu verteilen, würde den teuersten Schritt noch einmal senken, ändert aber, wann
  jede Figur entscheidet, und ist nicht gebaut.
- **Eigene Threads des Spiels:** Gibt das Spiel seine eigenen Tasks vor, müssen dessen Threads Gleitkommazahlen so
  rechnen wie der Hauptthread (Rundung, Denormale), sonst ist das Ergebnis nicht mehr bitgleich. Das gilt für Box3D
  genauso.
- **Nicht gebaut:** Die Netze mehrerer Figuren in einer gemeinsamen Matrixrechnung zu bündeln (D1 der Roadmap).

## Grenze für Sprünge der Bank (18. Dezember 2026): gemessen und eingebaut

Die Suche der Bank fragt vom Bild aus, das die Figur spielt, und weiß nicht, wie ihr Körper geht. Sprang sie auf ein
Bild, dessen Wurzel 1,5 m/s oder mehr neben dem Schwerpunkt des Körpers ging, fing die Animation den Körper nach 24 von
1000 solchen Sprüngen innerhalb von 0,6 s auf, unter 0,5 m/s nach einem von 126 000. Jetzt nimmt eine Figur, die ein
Netz hält, nur ein Bild, dessen Wurzel jetzt und im Mittel über die Drittelsekunde voraus höchstens 0,75 m/s neben dem
Tempo ihres Schwerpunkts geht (`NB_MATCH_REACH` = `NB_MATCH_ACCEL` · `NB_MATCH_FADE`, `nbBankSearchWithin`); liegt keins
innerhalb, das gefundene. Mit dem Netz von Training 6 auf den frischen Saaten der sechs Stile (336 Läufe von 3 Minuten)
ging ein Knochen 17- statt 73-mal 0,4 m oder mehr neben sein Ziel, gefallen ist sie wie vorher nie, aufgefangen wie
vorher zweimal, und sie antwortet 11 ms später auf die Steuerung. Nach Treffern von 80 N s auf die Brust fällt sie so
oft wie vorher (31,6 / 25,5 % statt 31,1 / 25,2 %, in der Streuung). Ohne Netz, und damit für die Bänke und die
Trainingsdaten, ändert sich nichts. Messung, Varianten und das Verworfene in `docs/Roadmap.md` unter „Auffangen nach
Sprüngen der Bank“.

Am 19. Dezember 2026 nachgesehen: Die übrigen Auffangen folgen alle Sprüngen mitten in schnelle Drehungen, bei denen das
Tempo zum Körper passt. Eine zweite Grenze auf die Drehung über die Drittelsekunde voraus (45°) nimmt sie fast ganz, aber
nur ein Viertel der Male 0,4 m daneben, und die Figur antwortet 12 ms später, auf ArmsBySide 32 ms: gemessen, nicht
gebaut. Mit dem Netz von 8d nachsehen.

## Das Netz vier Eingaben auf einmal (19. Dezember 2026): gemessen und eingebaut

`nbTrackForward` rechnet jede Schicht als Bias plus jede Eingabe, die nicht null ist, mal ihre Zeile von Gewichten, der
Reihe nach. Bisher las und schrieb es dafür jede Summe einmal je Eingabe; jetzt sammelt es die Eingaben, die nicht null
sind, und nimmt vier auf einmal. Jede Summe bekommt dieselben Produkte in derselben Reihenfolge, das Ergebnis ist Bit für
Bit dasselbe. Gemessen mit dem Netz von Training 6 (785 Eingaben, sechs Schichten von 1024, 46 Ausgänge) auf dem Ryzen 7
7800X3D:

| | vorher | jetzt |
|---|---:|---:|
| eine Entscheidung (`nbTracker_Act`) | 320 µs | 210 µs |
| 16 geführte Figuren, ein Thread, je Schritt (langsamster von hundert) | 3,57 ms (8,8) | 2,85 ms (6,6) |
| 16 geführte Figuren, 8 Threads, je Schritt (langsamster von hundert) | 1,51 ms (2,39) | 1,32 ms (2,05) |

Gemessen mit `nebenan_match_check --track NETZ --bank Neutral.nbbank cost 16 20 5 THREADS`, je drei Läufe im Wechsel,
alle mit derselben Prüfsumme 0x6a2ac851. Die 310 Tests bestehen unter Linux, MinGW und MSVC mit denselben Prüfsummen. In
einem Testprogramm mit derselben Rechnung: MSVC unter `/fp:strict` 164 statt 243 µs; acht Eingaben auf einmal nicht
schneller als vier; die Entscheidungen von 4 bis 16 Figuren gebündelt mit der Schleife von vorher nur 3 bis 12 %, weil
alle Gewichte (24 MB) in den Cache des Prozessors passen; AVX2 auf vier Eingaben auf einmal noch einmal 1,3- bis
1,5-mal schneller (nicht gebaut, siehe `docs/Optimierungen.md`).

## Training 8c messen: mit und ohne die Korrekturen hinter dem Netz (15. Dezember 2026)

Die Bibliothek legt zwei Korrekturen auf die Ziele des Netzes, wenn es einer Animation folgt: das Mitdrehen
(`nbTrackFollowTurn`, Rumpf ein wenig, Arme stärker zur Animation) und das Nachgreifen (`nbTrackReachTarget`, Arme und
Beine so, dass Hand und Fuß näher an die Animation kommen). Eingestellt wurden sie an den Netzen von Training 5 und 6,
im Training gab es sie nie. Ob sie dem residualen Netz von Training 8c helfen oder schaden, zeigt `nebenan_match_check
--corrections FOLLOW REACH` (1 an, 0 aus; nach `--bank`), in der Bibliothek `nbFigure_SetTrackCorrections`. Ohne die
Option ist alles wie vorher, auf das Bit.

Probelauf hier mit dem Netz von Training 6 (ArmsBySide, 6 × 20 s zufällig, Saat 703): keine Stürze in allen vier
Fällen; die Knochen im Mittel 0,128 m daneben mit beiden, 0,142 ohne beide, 0,138 nur mit dem Mitdrehen, 0,131 nur
mit dem Nachgreifen. Auf dem PC nachgemessen am 15. Dezember 2026, mit dem Netz der Demo und dem Stand nach dem Knie
bis 160°: 0,119, 0,130, 0,127 und 0,123 m, keine Stürze; dieselbe Reihenfolge, alles rund 0,01 m näher. Für
Training 8c auf dem PC, mit dem gewählten Checkpoint als `tracker.bin`, auf frischen Saaten:

```
for c in "1 1" "0 0" "1 0" "0 1"; do for b in ~/v8/banks/*.nbbank; do
  build-sim/bin/nebenan_match_check --track tracker.bin --bank "$b" --corrections $c random 8 30 811 | grep '^all'
done | sed 's/.*falls \([0-9]*\), error \([0-9.]*\).*/\1 \2/' |
  awk -v c="$c" '{ f += $1; e += $2; n += 1 } END { printf "%s: %d falls, error %.3f m\n", c, f, e / n }'; done
```

**Seit dem 29. Dezember 2026 mit kurzen Netzen nach dem Rezept von 8d gemessen:** Das Nachgreifen der Beine schadet,
ohne es stürzen die länger gelernten 17 bis 23 % seltener; das der Arme und das Mitdrehen helfen. Seit demselben Tag
greifen in der Bibliothek nur noch die Arme nach. Zahlen unter „Korrekturen hinter dem Netz gemessen“ in
`docs/Roadmap.md`. Mit dem Netz von 8d wiederholen: Die vier Teile einzeln schaltet `track_corrections.patch`,
verglichen wird mit `track_corrections.py`, beide in `tools/measure`.

## Training 9: aufstehen aus echten Lagen (E11 R3, vorbereitet am 15. Dezember 2026)

**Wozu:** Im Spiel liegt eine gestürzte Figur nie genau wie im ersten Bild einer Aufnahme vom Aufstehen. R2
(`nbFigure_SetGetUp`) sucht das Bild der Bank zum Aufstehen, das am nächsten liegt, und blendet aus der echten Lage in
einer halben Sekunde hinein. Diesen Weg, aus der Lage, die die Ragdoll der Bibliothek einnahm, in die Aufnahme und bis
zum Stehen, hat kein Netz je geübt; das Netz von Training 6 schaffte es in 0 von 8 Stürzen (in der Cloud gemessen,
mit einem Werkzeug, das nicht im Repo liegt; hier nicht nachgemessen). Training 9 übt genau ihn.

**Berichtigt am 15. Dezember 2026:** Seit die Figur beim Aufstehen nach der Bank im Zustand `nb_figureGettingUp` ist
und nicht mehr als animiert zählt, begann `getup` die Aufnahme erst, wenn sie schon wieder stand, und ließ 7 von 8
Stürzen als „woke up standing“ weg (Saat 9151, Neutral, die Bank von CMU). Es beginnt jetzt mit dem Aufstehen nach der
Bank (`nbFigureInfo::getUpAfterBank`): 8 von 8 geschrieben, alle aufgestanden, das Becken zu Beginn 0,11 bis 0,18 m
hoch.

**Die Bewegungen:** `nebenan_match_check --bank STIL --getup BANK getup DIR ANZAHL SAAT` lässt die Figur 1 bis 3 s in
eine zufällige Richtung gehen oder rennen (bis 4 m/s), wirft sie um, in drei von vier Fällen mit einem Treffer von
60 bis 200 N s aus einer zufälligen Richtung auf einen zufälligen Knochen, und nimmt auf, wie sie ohne Netz nach der
Bank zum Aufstehen aufsteht, vom ersten Update des Aufstehens bis sie eine Sekunde steht. Das ist die Animation, der ein
Netz im Spiel nach einem Sturz folgt. `training9.sh` macht das für die 30 Stile mit je 20 Stürzen (Saaten 601 bis 630),
rechnet die Aufnahmen auf das Modell um (`export_gait.py`), spiegelt, schneidet, packt und legt sie hinter die
Bewegungen von Training 8c.

**Seit dem 24. Dezember 2026** hält das Skript an, wenn das Aufnahmeprogramm bei einem Stil abbricht; vorher lief es
weiter und meldete Erfolg. Es verlangt `WORK` und `OUT`, prüft vorher Bänke, Grunddatei und Stöße und schreibt die Arten
der Bewegungen als `.sources` neben die neue Datei.

**Hier geprüft** (mit der Bank von CMU und den Bänken der 30 Stile): 60 von 60 Stürzen aufgestanden und aufgenommen; die
Aufnahmen beginnen flach in der Lage der Ragdoll (Becken meist 0,11 m hoch), gehen in einer halben Sekunde in die
Aufnahme über und enden stehend; 4,1 bis 5,6 s lang. `export_gait.py` stellt die Knochen aus dem Geschriebenen wieder
auf: in 13 von 60 Aufnahmen liegen sie in einzelnen Bildern mehr als 1 cm daneben, höchstens 2,2 cm, beim schnellen
Überblenden aus der Lage (Box3D dreht einen kinematischen Körper nicht ganz genau so weit). Das ganze Skript lief hier
mit 2 Stürzen je Stil von Anfang bis Ende durch: 60 Stürze, 120 Bewegungen mit den Spiegelbildern, 556 s.

**Geschrieben am 25. Dezember 2026:** `~/nebenan_t9.pt`, 600 von 600 Stürzen aufgestanden, 13 234 Bewegungen mit denen
von 8d. Eine erste Fassung vom selben Tag war nicht zu gebrauchen: In 514 ihrer 1 200 neuen Bewegungen lag im Übergang
aus der Lage in die Aufnahme ein Körperteil tiefer als 5 cm im Boden. Seitdem wählt die Bibliothek das Bild auch nach
dem Weg dorthin, und es sind 2 von 1 202, siehe „Aufstehen nach Aufnahmen geht nicht mehr durch den Boden“ in
`docs/Roadmap.md`. `tools/measure/getup_file.py` prüft die Datei. **Neu geschrieben am 27. Dezember 2026,** seit die
Bibliothek eine Figur auf dem Bauch nicht mehr falsch dreht: wieder 600 von 600 Stürzen und 13 234 Bewegungen, das
Becken dreht sich beim Überblenden im Median um 18 statt 51°, in 4 Bewegungen liegt ein Körperteil tiefer als 5 cm im
Boden. Siehe „Aufstehen vom Bauch“ in `docs/Roadmap.md`.

**In kurzen Läufen getestet am 26. Dezember 2026:** Ein Netz lernt mit diesen Bewegungen aufzustehen, das Laufen leidet
nicht. Aus der Bauchlage klappt es schnell, aus der Rückenlage in der Mischung nach 1 360 Epochen noch nie. Siehe
„Aufsteh-Daten kurz getestet“ in `docs/Roadmap.md`. Ob ein Netz aufsteht, messen `nebenan_match_check --track NETZ
--bank STIL --getup BANK getup 10` im Spiel und `tools/measure/getup_net.py` im Trainings-Simulator, dort getrennt nach
Rücken, Bauch und Seite.

**Die Rückenlage zuerst, im Rezept vom 28. bis zum 31. Dezember 2026,** beides Entscheidungen des Nutzers: Vor der
Mischung übte das Netz 340 Epochen lang nur die Stücke, die auf dem Rücken beginnen. Kurz gelernte Netze, die von dort
nie aufstanden, stehen damit im Spiel nach 99 statt 56 % der Stürze in 20 s wieder, das Laufen ruckelt 6 % mehr
(„Rückenlage“ in `docs/Roadmap.md`). Das Netz von 8d kann es schon, dort hilft die Vorübung kaum und schadet nicht,
darum ist sie wieder heraus. `training9.sh` schreibt diese Stücke mit `getup_back.py` weiter als eigene Datei neben die
andere, `~/nebenan_t9_back.pt`: 308 Stücke, 24 Minuten.

**Mit dem Abzug für rutschende Füße, seit dem 31. Dezember 2026:** Kurz geübt, vom Netz von 8d aus und ohne die
Vorübung, steht die Figur im Spiel nach 83 % der Stürze beim ersten Versuch und nach allen in 20 s. Mit der Vorübung
sind es 85 % und wieder alle, das Laufen ist gleich gut. Siehe „Die Vorübung der Rückenlage bringt dem Netz von 8d
wenig“ und „Der Abzug fürs Rutschen ist eingebaut“ in `docs/Roadmap.md`.

**Auf dem PC, mit dem Netz von 8d:**

Die Pfade unten setzen den Neustart von Training 8 unter „Training 8“ voraus (Bewegungen in `~/nebenan_t8d.pt`, Bänke
in `~/v8d/banks`, Ergebnis `nebenan_mimic_t8d`); `~/nb-t8` steht für den Ordner dieses Repos.

1. Die Bank zum Aufstehen schreiben, falls noch nicht geschehen (siehe „Die Aufnahmen von CMU auf der Figur“).
2. Die Bewegungen schreiben (mit 20 Stürzen je Stil 600 Stürze, mit den Spiegelbildern 103 min Aufnahme, in 80 s):

   ```
   BANKS=~/v8d/banks GETUP=~/data/cmu/getup.nbbank BASE=~/nebenan_t8d.pt WORK=~/v9 OUT=~/nebenan_t9.pt \
     bash ~/nb-t8/tools/protomotions/training9.sh
   ```

3. Den Checkpoint von 8d für den Warmstart bereit machen: Er hat Erkundung je Bewegung, und mit anderen Bewegungen weist
   ProtoMotions die Zeilen ab. `shared_std.py` macht daraus eine gemeinsame. Alles ab hier im Ordner von ProtoMotions;
   `train` steht für den Aufruf von Training 8:

   ```
   cd ~/ProtoMotions && source .venv/bin/activate
   export PYTORCH_CUDA_ALLOC_CONF=expandable_segments:True NEBENAN_SIM_LIBRARY=~/nebenan_train8/libnebenan_sim.so
   T=~/nb-t8/tools/protomotions
   train() { python $T/sim/run.py protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
     --experiment-path $T/mimic_match8.py --num-envs 1024 --batch-size 4096 --headless true "$@"; }
   python -I $T/shared_std.py results/nebenan_mimic_t8d/last.ckpt ~/t9_start.ckpt
   ```

4. Training 9. `~/nebenan_t9.pushes.json` liegt neben den Bewegungen, die Stöße von CrowdDNA bleiben an:

   ```
   train --experiment-name nebenan_mimic_t9 --motion-file ~/nebenan_t9.pt --checkpoint ~/t9_start.ckpt
   ```

5. Zwischendurch nachsehen, ob die Rückenlage bleibt. In den kurzen Läufen verlernten Netze einen Teil davon wieder. Das
   Netz eines Checkpoints schreibt `export_tracker.py`; das von 8d hält hier 86 % der Stücke bis 3,5 s:

   ```
   python -I ~/nb-t8/tools/measure/getup_net.py $NEBENAN_SIM_LIBRARY ~/nebenan_t9_back.pt --tracker NETZ.bin
   ```

Am Ende nicht `last.ckpt` nehmen, sondern die letzten Stände mitteln: Das Mittel aus vier Ständen von 8d fällt nach
Treffern von 80 N s in 13 % der Fälle, jeder für sich in 18 bis 29 %. Jeden Stand mit `export_tracker.py` schreiben,
dann `tools/measure/mean_net.py`; danach mit `hits_net.py` und im Spiel vergleichen („Balance nach Treffern“ in
`docs/Roadmap.md`).

**Nur für ein Netz, das vom Rücken noch nicht aufsteht,** kommt zwischen 3 und 4 die Vorübung der Rückenlage, 340
Epochen in höchstens 25 Minuten. Training 9 beginnt dann mit `--checkpoint ~/t9_back.ckpt`:

```
train --experiment-name nebenan_mimic_t9_back --motion-file ~/nebenan_t9_back.pt \
  --checkpoint ~/t9_start.ckpt --training-max-iterations 340
python -I $T/shared_std.py results/nebenan_mimic_t9_back/last.ckpt ~/t9_back.ckpt
```

Denselben Aufruf noch einmal zu geben setzt ein Training fort: Liegt in `results` schon ein `last.ckpt` unter dem Namen,
geht `--checkpoint` dahinter zurück.

**Probe am 28. Dezember 2026:** Die Befehle liefen mit einem kurz gelernten Netz anstelle dessen von 8d, die Vorübung
vier, Training 9 zwei Epochen, beide mit einer ganzen Auswertung. Das Log nennt für die Rückenlage keine Stöße, für die
Mischung 2 384 von 13 234 Bewegungen mit denen von CrowdDNA. Training 9 belegt die Karte bis 11 503 von 12 282 MiB, wenn
Windows und offene Programme davon schon 2 950 nehmen: vorher andere Programme schließen. **Und am 31. Dezember** ohne
die Vorübung, mit dem Netz von 8d: Die Befehle aus 3 und 4 liefen unter einem eigenen Namen zwei Epochen mit einer
ganzen Auswertung; die Karte war bis 11 353 MiB belegt.

**Offen:** Ob das Netz Bauch und Kopf so weit beugen kann, wie die Aufnahmen von CMU es verlangen. In der Bank zum
Aufstehen liegt am 23. Dezember 2026 noch in 4,6 % der Bilder ein Gelenk mehr als 5° über seiner Grenze
(`limit_where.py`): die Oberschenkel zur Seite in je 2,7 %, Hals und Kopf in 0,15 und die vier Knochen des Rumpfs in 0,1
%; Knie, Füße, Arme und Hände in keinem. Hüfte und Rumpf bleiben so, siehe „Grenzen von Schulter, Hüfte und Rumpf“ in
`docs/Roadmap.md`. Ob die Stürze oft genug gezogen werden: ProtoMotions zieht nach Stücken, nicht nach Länge. Zu Beginn
ist jede elfte Ziehung ein Aufstehen (1 202 von 13 234 Stücken). Nach jeder Auswertung sinkt das Gewicht eines Stücks,
das das Netz schafft, um 18 %, und das der übrigen steigt um 22 %. Reicht das nicht, bekommen die Stürze ein höheres
Gewicht.

**In die 12 GB der Grafikkarte passt es**, gemessen am 25. Dezember 2026 mit 1 024 Figuren, einer Epoche und einer
ganzen Auswertung, zuletzt mit drei Haltungen voraus: Die Karte ist höchstens mit 10,5 GB belegt, davon 2,1 GB von
Windows, PyTorch hält höchstens 7,6 GB. Mit einer Haltung waren es 7,3 GB. Gestartet war es mit
`PYTORCH_CUDA_ALLOC_CONF=expandable_segments:True`. Ein Spiel daneben passt nicht mehr dazu.

## Training 8: Korrekturen auf die Animation, Hände und Füße

**Gestartet am 13. Dezember 2026 um 01:32** als `nebenan_mimic_t8`, von vorn, auf `~/nebenan_t8.pt` (9568 Stücke), mit
Commit 4c287bd. Eine Episode endet wieder bei 0,5 m wie in Training 6, nicht bei 0,75 m wie in Training 7 (`TERMINATE`
in `mimic_match8.py`, Entscheidung des Nutzers). Experiment und Simulator kommen aus einem eigenen Arbeitsordner auf
diesem Commit, der stehen bleibt, solange das Training läuft; der Simulator `~/nebenan_train8/libnebenan_sim.so` ist aus
demselben Stand gebaut. Die gespeicherte Konfiguration bestätigt Grenze 0,5, Auswertung über 330 Schritte alle 200
Epochen, `residual` an. Nach den ersten zwölf Epochen 8,4 von 12 GB der Grafikkarte, ohne Fehler.

**Angehalten bei Epoche 229**, 02:00, auf Wunsch des Nutzers: Die Gelenkgrenzen der Figur wurden geweitet (siehe
„Weitere Gelenkgrenzen“ unten), und Training 8 soll mit ihnen lernen. Der Stand liegt unter
`results/nebenan_mimic_t8_alte_grenzen`, das Protokoll unter `~/train8_alte_grenzen.log`, das alte Modell unter
`~/nebenan_humanoid_alte_grenzen.xml`. **Neu gestartet um 02:08** als `nebenan_mimic_t8`, von vorn, mit Commit 4d9d3f4
(Arbeitsordner, Simulator und das Modell in ProtoMotions auf diesem Stand), sonst wie oben. Die Bewegungsdatei bleibt
dieselbe: Die Datenschritte nehmen die Grenzen nur zum Melden, sie kappen nichts, und die Prüfsumme der Bank-Steuerung
ändert sich nicht. Neu sind der Simulator und das Modell in ProtoMotions, aus dem die Größe der Korrekturen je Gelenk
kommt.
**Angehalten auf Wunsch des Nutzers am 13. Dezember 2026 um etwa 03:00, bei Epoche 405** (letzter Stand 02:49), während
der Messung der Handgelenke unten; der Stand liegt in `results/nebenan_mimic_t8`.

**Neustart von vorn (15. Dezember 2026): mit allen Änderungen, den Stößen von CrowdDNA und den Aufnahmen von CMU.**
Entschieden vom Nutzer in der Cloud-Sitzung, dort im Verlauf nachgelesen; gestartet wird nur auf sein Wort. Der
Befehl weiter unten nimmt `~/nebenan_t8.pt`, die Bewegungen ohne CrowdDNA: Damit lernte das Netz nur Gehen und Rennen,
keinen Stoß. So geht es stattdessen, unter neuen Namen (8d), weil `~/nebenan_t8c.pt` und `~/nebenan_t8c.pushes.json`
schon da sind (CrowdDNA ohne CMU, die Stöße am 14. Dezember auf den ersten Knochen umgeschrieben) und das Skript seinen
Arbeitsordner zuerst leert; `~/nb-t8` steht für den Ordner dieses Repos:

1. Den Simulator aus dem Stand, auf dem alles steht, in einen eigenen Ordner bauen, wie unten beschrieben
   (`~/nebenan_train8/libnebenan_sim.so`), und das Modell der Figur nach ProtoMotions legen:
   `cp ~/nb-t8/tools/protomotions/nebenan_humanoid.xml ~/ProtoMotions/protomotions/data/assets/mjcf/`. Seit dem Knie
   bis 160° (f3c3ff7) unterscheidet es sich vom alten in den Grenzen beider Knie; mit dem alten lernte das Netz Knie
   bis 140°, die Bibliothek ließe 160° zu. Hier eingespielt am 15. Dezember 2026, das alte liegt als
   `~/nebenan_humanoid_vor_knie.xml`; Checkpoints von vorher (Training 6, 7 und das angehaltene 8) brauchen es beim
   Export. Seit der Hüfte um eine Mitte (15. Dezember 2026, siehe „Hüfte um eine Mitte“ in `docs/Roadmap.md`)
   unterscheidet es sich auch in beiden Hüften: 20° nach hinten bis 140° nach vorn und 72,5° nach außen bis 45° nach
   innen statt bis 135° nach vorn und 45° nach außen bis 25° nach innen. Hier eingespielt am selben Tag, das Modell
   davor liegt als `~/nebenan_humanoid_vor_huefte.xml`. Seit der Fußspitze bis 40° (16. Dezember 2026) unterscheidet es
   sich auch in beiden Füßen: Die Fußspitze dreht 40° statt 25° nach innen und außen (`foot_left_x`, `foot_right_x`).
   Hier eingespielt am selben Tag, das Modell davor liegt als `~/nebenan_humanoid_vor_fuss40.xml`. Die Bewegungen für
   das Training bleiben gleich, die Umrechnung gibt mit beiden Modellen dieselben Gelenkwinkel. Seit der Fuß dem Knie
   folgt (19. Dezember 2026, siehe „Fuß folgt dem Knie“ in `docs/Roadmap.md`), dreht die Fußspitze im Modell −25° bis
   45° (`foot_left_x`, rechts gespiegelt), die weiteste Spanne bei gebeugtem Knie; die Bibliothek im Simulator hält
   gestreckt 23° nach außen und 10° nach innen. Hier eingespielt am selben Tag, das Modell davor liegt als
   `~/nebenan_humanoid_vor_kniefuss.xml`.
   Seit der Schulter 90° nach außen (20. Dezember 2026, siehe „Schulter 90° nach außen“ in `docs/Roadmap.md`)
   unterscheidet es sich auch in beiden Schultern: Der Oberarm dreht 90° statt 60° nach außen (`upper_arm_left_z`,
   `upper_arm_right_z`). Hier eingespielt am selben Tag, das Modell davor liegt als
   `~/nebenan_humanoid_vor_schulter.xml`.
   Seit dem Handgelenk 90° nach hinten (20. Dezember 2026, siehe „Handgelenk 90° nach hinten“ in `docs/Roadmap.md`)
   unterscheidet es sich auch in beiden Handgelenken: Die Hand beugt sich 90° statt 70° nach hinten (`hand_left_x`,
   `hand_right_x`). Hier eingespielt am selben Abend, das Modell davor liegt als
   `~/nebenan_humanoid_vor_handgelenk.xml`.
   Der Simulator selbst ist hier am 24. Dezember 2026 neu gebaut. Der davor war vom 16. Dezember und hatte die alten
   Grenzen von Schulter, Handgelenk und Fuß. Dabei fiel auf, dass der Fuß bei gestrecktem Knie an seiner Grenze
   zitterte; das ist im Löser behoben, siehe „Der Fuß zitterte an seiner Grenze“ in `docs/Roadmap.md`. Ein Simulator
   von 78c2e0e oder davor, seit dem 19. Dezember, hat den Fehler noch. Zuletzt neu gebaut ist er hier am 30. Dezember
   2026 aus 12de6aa (`~/nebenan_train8/libnebenan_sim_12de6aa.so`, dieselbe Datei wie `libnebenan_sim.so`), mit acht
   Teilschritten.
2. Die Aufnahmen von CMU umrechnen (siehe „Die Aufnahmen von CMU auf der Figur“; die ASF-Dateien liegen neben den
   AMC-Dateien). Hier geschehen am 15. Dezember 2026, mit Rumpf und Hals verteilt; die Bank zum Aufstehen
   kommt mit `--bank` dazu. Seit den Armen aus dem Körper (16. Dezember 2026) und den Beinen auseinander
   (18. Dezember 2026) beide neu umrechnen, CMU wie dort und
   CrowdDNA mit `export_crowddna.py --jobs=12 ~/data/crowddna/unpacked/Push-Recovery-OpenSource
   tools/protomotions/nebenan_humanoid.xml ~/data/crowddna/motions_e16` in einen leeren Ordner; beide brauchen dafür
   die Sim-Bibliothek in `build-sim`.
   Seit der Schulter 90° nach außen (20. Dezember 2026) ebenso, hier geschehen am selben Tag: `nbHumanoidArmsOut` hält
   sich an die Grenzen der Schulter, mit ihnen ändern sich Arme in einer Bewegung von CMU und in 45 von CrowdDNA um mehr
   als 0,001°.
   Seit der verdrehten Hand von 90_17 (20. Dezember 2026, siehe „Linke Hand von 90_17“ in `docs/Roadmap.md`) CMU noch
   einmal, hier geschehen am selben Tag: Nur 90_17_0 ändert sich, CrowdDNA nicht.
   Seit dem gebeugten Handgelenk (20. Dezember 2026, siehe „Handgelenk von CMU beugt sich“ in `docs/Roadmap.md`) CMU
   noch einmal, hier geschehen am selben Tag: Alle 15 Bewegungen und die Bank zum Aufstehen ändern sich, CrowdDNA nicht.
   Seit dem Boden der Aufnahme (20. Dezember 2026, siehe „Stehende Figur von 77_18 schwebt nicht mehr“) CMU noch
   einmal, hier geschehen am selben Tag: 77_18, 140_03_0 und die Bank zum Aufstehen ändern sich.
   Seit den flachen Händen und dem Handgelenk 90° nach hinten (20. Dezember 2026, siehe „Hände flach bis zur Grenze des
   Handgelenks“ und „Handgelenk 90° nach hinten“) CMU noch zweimal, hier geschehen am selben Tag, zuletzt um 21:27: Mit
   dem Handgelenk ändern sich 5 der 15 Bewegungen und die Bank zum Aufstehen, CrowdDNA in keiner Datei.
3. Die Bewegungen schreiben. `WORK` und `OUT` müssen gesetzt sein, ohne sie bricht das Skript seit dem 16. Dezember 2026
   ab; bis dahin leerte es dann `~/v8` und überschrieb `~/nebenan_t8.pt`. Neben `OUT` schreibt es die Stöße
   (`~/nebenan_t8d.pushes.json`) und welche Arten von Bewegungen in der Datei sind (`~/nebenan_t8d.sources`):

   ```
   CROWD=~/data/crowddna/motions_e16 CMU=~/data/cmu/motions WORK=~/v8d OUT=~/nebenan_t8d.pt \
     bash ~/nb-t8/tools/protomotions/training8.sh
   ```

4. Das Training starten, mit `--motion-file ~/nebenan_t8d.pt` und einem neuen Namen, damit der angehaltene Stand in
   `results/nebenan_mimic_t8` bleibt:

   ```
   cd ~/ProtoMotions && source .venv/bin/activate
   PYTORCH_CUDA_ALLOC_CONF=expandable_segments:True NEBENAN_SIM_LIBRARY=~/nebenan_train8/libnebenan_sim.so \
     python ~/nb-t8/tools/protomotions/sim/run.py \
     protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
     --experiment-path ~/nb-t8/tools/protomotions/mimic_match8.py --experiment-name nebenan_mimic_t8d \
     --motion-file ~/nebenan_t8d.pt --num-envs 2048 --batch-size 4096 --headless true
   ```

   Geübt wird auf flachem Boden, auf dem nichts steht (Entscheidung vom 30. Dezember 2026). Das Rezept bricht ab, wenn
   ein anderes Gelände oder eine Szene eingestellt ist.

   Seit dem 30. Dezember 2026 stehen hier 2 048 Figuren statt 1 024: Kurze Netze stürzten damit nach gleicher Lernzeit
   seltener („Fehler und Tempo im Training, zweite Durchsicht“ in `docs/Roadmap.md`). Eine Epoche ist damit doppelt so
   viel Übung, 5 000 geben so viel wie 10 000 von Training 6. Die Karte ist damit fast voll. Zeigt `nvidia-smi` vor dem
   Start mehr als 2 000 MiB belegt, mit `--num-envs 1024` starten, ebenso wenn während des Trainings andere Programme
   die Karte brauchen: Als eine Auswertung sie Mitte Dezember ganz füllte, startete WSL neu („Speicher der Grafikkarte“
   unten). Umstellen geht später nur unter einem neuen Namen mit `--checkpoint`, denn beim Fortsetzen gelten die
   gespeicherten Einstellungen.

   `PYTORCH_CUDA_ALLOC_CONF=expandable_segments:True` hält den Zwischenspeicher von PyTorch zusammen, siehe „Speicher
   der Grafikkarte“ unten; auch beim Fortsetzen setzen. Vor dem Start andere Programme auf der Grafikkarte schließen:
   Das Training braucht bis 9,8 GB (mit 1 024 Figuren 8,9), Windows selbst belegt 1 bis 2,2 GB der 12,3.

   Das Experiment und das Python-Paket `nebenan` des Simulators liest ProtoMotions bei jedem Start, auch beim
   Fortsetzen, aus diesem Ordner: Solange das Training läuft, hier nichts an `tools/protomotions` ändern oder es aus
   einem eigenen Arbeitsordner auf seinem Commit starten (`git worktree add`). `~/Nebenan` steht hier wie überall in
   dieser Datei für dieses Repo auf dem Stand des Branchs `zusammen-2026-12-13`. Auf dem Rechner, auf dem Training 8
   lief, ist das `~/nb-t8`; `~/Nebenan` ist dort eine alte Kopie vom 11. Dezember 2026 ohne `mimic_match8.py`.

`mimic_match8.py` findet die Stöße selbst, wenn `~/nebenan_t8d.pushes.json` neben dem Bewegungsfile liegt
(`recorded_pushes`). Fehlt sie, bricht es seit dem 16. Dezember 2026 ab, wenn `~/nebenan_t8d.sources` CrowdDNA nennt,
und schreibt sonst `pushes of recordings: none` ins Log; bis dahin trainierte es dann ohne Stöße und meldete nichts. Zur
Kontrolle nach dem Start: Im Log steht `pushes of recordings: N of M motions`, und in der gespeicherten Konfiguration
unter `recorded_pushes` der Pfad der Datei.

Nach der ersten Auswertung (Epoche 200) ansehen, vor dem Start nicht messbar:

- **Wie viel die Stücke von CMU bekommen.** Die Aufnahmen von CMU sind 156 s gegen 31,3 h; nach Sekunden lernt das Netz
  Aufstehen damit kaum. Aber die Auswertung von ProtoMotions zieht jede Bewegung, die sie nicht schafft, wieder mit
  vollem Gewicht, jede geschaffte mit 0,82 je Auswertung (`mimic_evaluator.py`): In den letzten Auswertungen von
  Training 6 scheiterten nur 19 bis 31 Bewegungen, und die bekamen zusammen etwa 95 % der Ziehungen. Scheitern die 30
  Stücke von CMU dauerhaft, bekämen sie so rund die Hälfte. In 19,3 % der Bilder der Bank zum Aufstehen liegt ein
  Gelenk mehr als 5° über seinen Grenzen in der Bibliothek (`nebenan_limit_check`, 16. Dezember 2026), am meisten Füße,
  Bauch und Hüfte; dorthin kann die Figur nicht. Dreht man in jedem Bild jedes solche Gelenk auf dem kürzesten Weg zur
  Mitte seiner Grenzen zurück, bis es in ihnen liegt, bewegt sich kein Körper außer den Armen um mehr als 0,27 m (in
  99 % der Bilder höchstens 0,19 m, am weitesten Kopf und Schienbeine; gemessen am 17. Dezember 2026): Die Grenzen
  allein bringen keinen Körper über die 0,5 m, ab denen die Auswertung ein Stück verloren gibt. Ob die Stücke trotzdem
  scheitern, in `results/nebenan_mimic_t8d/failed_motions_epoch_*.txt` nach den Namen von CMU (`104_`, `140_`, `77_`,
  `90_`, `91_`) sehen.

**Speicher der Grafikkarte, gemessen am 17. Dezember 2026.** Die Auswertung von ProtoMotions (`MimicEvaluator`) hielt
je Bewegung neun Reihen von Werten über alle Schritte, 450 Werte je Schritt, auf der Karte; gelesen werden nur zwei:
die Orte der Körper (Glätte der Bewegung) und die Ausgaben des Netzes (deren Glätte). Die übrigen sieben brauchte sie
nur, um jede dritte Auswertung die nachgespielten Bewegungen in eine Datei zu schreiben
(`save_predicted_motion_lib_every`, `results/*/results/predicted_motion_lib_epoch_*.pt`), die keines unserer Werkzeuge
liest: bei Training 6 zusammen 31 GB. Für die 12 032 Stücke von 8d, 301 Schritte, waren das 6,52 GB Puffer neben 4,67
GB Bewegungen (Training 8: 5,70 und 3,95 GB). `mimic_match8.py` nimmt deshalb `nebenan.evaluator.LeanMimicEvaluator`
(`sim/nebenan/evaluator.py`), der nur die beiden Reihen hält (103 Werte je Schritt, 1,49 GB) und keine Datei schreibt.
Gemessen wie das Training (1024 Figuren, Stapel 4096) mit einer Epoche und einer Auswertung, mit den Daten von
04cb504 (die neu geschriebenen mit den gleichmäßigen Stücken sind 0,23 GB kleiner):

| Auswertung | Daten | PyTorch höchstens belegt / mit Zwischenspeicher | Karte höchstens |
|---|---|---|---|
| wie bisher | 30 Stücke von CMU | 1,39 / 1,55 GB | 4,1 GB |
| sparsam | 30 Stücke von CMU | 1,39 / 1,55 GB | 3,4 GB |
| sparsam | alle 12 032 von 8d | 7,37 / 9,07 GB | 11,5 GB |
| sparsam, `expandable_segments` | alle 12 032 von 8d | 7,36 / 7,71 GB | 9,8 GB |
| ebenso, das Rezept vom 25. Dezember mit drei Haltungen voraus | alle 12 032 von 8d, heutige Daten | 6,74 / 7,23 GB | nicht einzeln gemessen |
| ebenso, 1 024 Figuren am 30. Dezember, Windows mit 1,9 GB | alle 12 032 von 8d | nicht abgelesen | 10,8 GB |
| ebenso, 2 048 Figuren | alle 12 032 von 8d | nicht abgelesen | 11,7 GB |
| wie bisher | alle 12 032 von 8d | – | 12,0 GB, dann stürzte WSL ab |

Die Karte samt etwa 1 bis 1,5 GB von Windows. Alle 38 Werte der Auswertung der beiden Läufe mit CMU (zwei Epochen) und
alle 19 der beiden sparsamen mit 8d sind Bit für Bit gleich, ebenso alle übrigen Werte des Trainings; nur die Zeiten
nicht. Die alte Auswertung mit 8d füllte die Karte beim Anlegen ihrer Puffer bis 11 974 von 12 282 MiB, dann startete
WSL neu; der Lauf ist nicht wiederholt. Die frühere Angabe weiter unten, die Auswertung von Training 8 habe mit 60 s
„3,7 GB mehr, als frei waren“ verlangt, war die Größe eines einzelnen Puffers in der Meldung von PyTorch (die Orte der
Körper, 9568 · 1801 · 57 Werte, 3,66 GiB); verlangt hätte sie 31 GB.

Code, Probelauf und Prüfungen vom 12. Dezember 2026, während Training 7 lief. Zwei Änderungen
gegenüber `mimic_match7.py`, beide für genaueres Folgen:

- **Korrekturen statt ganzer Winkel,** wie DReCon und SuperTrack: Die Federn ziehen jedes Gelenk dorthin, wo die
  Bewegung es eine Entscheidung voraus hat (der Knochen gegen seinen Elternknochen, aus den Drehungen der Körper,
  dieselbe Haltung, die das Netz als Ziel sieht), und die Ausgabe des Netzes dreht es von dort weiter: `Ziel = Gelenk
  der Bewegung · exp(Skala · tanh(Ausgabe))`, die Skala wie bisher (ein Scharnier seine ganze Spanne, der Ellbogen
  2,617 rad, das Knie seit seinen 160° 2,877 rad; ein Kugelgelenk je Koordinate das Doppelte seiner größten Grenze,
  höchstens π). Die Bereiche des Modells schneiden dabei keine Haltung ab, sie geben nur diese Skala (gemessen am
  21. Dezember 2026 mit `tools/measure/range_reset.py`, siehe „Kugelgelenke nach einem Sprung der Bank“ in
  `docs/Roadmap.md`). Ein Netz, das nichts
  ausgibt, folgt der Bewegung allein über die Federn. Bisher war das Ziel `Versatz + Skala · tanh(Ausgabe)`, das Netz
  musste jedes Detail der Bewegung selbst nachbauen. Im Training: `nbsim_set_targets_on` in `sim/nebenan_sim.c`,
  `NebenanSimParams.residual` und `sim/nebenan/residual.py`. In der Bibliothek: Version 2 der Datei `NBTRACK1`,
  `nbTrackApply` in `src/figure_track.c` rechnet das Ziel genauso; `export_tracker.py` schreibt Version 2, wo der
  Simulator des Checkpoints `residual` hat. Netze der Version 1 laufen unverändert, die Prüfsummen von `TrackFigureTest`
  und `TrackAnimationTest` sind dieselben.
- **Hände und Füße:** `compute_ends_rew` (`sim/nebenan/rewards.py`), Gewicht 0,3 neben den 0,5 von `gt_rew`, Koeffizient
  −100, jede der vier für sich: 5 cm daneben lassen einem Körper 92 % seines Teils, 10 cm 72 % und 20 cm 26 %. `gt_rew`
  mittelt zuerst über alle 19 Körper, dort kostet eine Hand 15 cm daneben 1 %. Bis zum 30. Dezember 2026 standen hier
  78, 37 und 4 %, das wäre dreimal so streng. Netze, die so streng lernten, waren nicht besser, siehe „Fehler und
  Tempo im Training, zweite Durchsicht“ in `docs/Roadmap.md`.

Am 25. Dezember 2026 kam die **halbe Dämpfung** dazu (`DAMPING` in `mimic_match8.py`): Die Federn der Gelenke haben die
halbe Dämpfung von `nebenan.py`, Dämpfungsmaß 3,0 bis 4,7 statt 6,0 bis 9,4. Training 8 lief noch mit der ganzen. Die
Bibliothek liest die Federn aus der Datei des Netzes, dort ist nichts zu ändern. Wer in einem Rezept an den Federn
dreht, ändert `override_control_info`, nicht nur die Werte der Gelenke: ProtoMotions speichert mit einem Lauf nur das
erste und rechnet das zweite beim Fortsetzen und beim Export neu aus (`sim/test_springs.py` prüft es).

Am selben Tag kamen zwei weitere Änderungen dazu, beide für das gesteuerte Spiel, siehe „Nachgehende Vorlage und drei
Haltungen voraus sind eingebaut“ in `docs/Roadmap.md`. **Die Bewegung geht der Figur nach** (`follow=True`): Sie steht
nicht mehr fest in der Welt, sondern rückt über den Boden der Figur nach, wie es die Bibliothek mit der Animation einer
gesteuerten Figur tut. **Das Netz sieht drei Haltungen voraus** statt einer (`SEEN`). Kurz trainierte Netze stürzen
damit im gesteuerten Spiel 10,3- statt 19,7-mal je Minute, nach der Zählung von damals, die rund ein Sechstel zu hoch
war.

Am 26. Dezember 2026 kamen **acht Teilschritte** dazu (`substeps` in `sim/nebenan/simulator.py`): Box3D rechnet jeden
Schritt von 1/60 s in acht statt vier Teilen, im Training wie im Spiel. Kurz trainierte Netze ruckeln damit 27 % weniger
und stürzen nicht öfter („Acht Teilschritte statt vier“ in `docs/Roadmap.md`). Eine Epoche dauert überschlagen 0,2 s
länger. Netze von davor, die ihre Physik in der Datei tragen, nimmt die Bibliothek nicht mehr an. Verglichen und
**nicht** eingebaut sind am selben Tag Figuren, die im Training wie im Spiel gesteuert werden („Steuerung im Training
verglichen“ in `docs/Roadmap.md`).

Am 31. Dezember 2026 kam der **Abzug für rutschende Füße** dazu (`SLIP` in `mimic_match8.py`, `compute_foot_slip` in
`sim/nebenan/rewards.py`), Entscheidung des Nutzers: Jeder m/s, mit dem ein Fuß über den Boden rutscht, der ihn trägt,
kostet 0,3 der Belohnung. Vorher sah keine Belohnung das Rutschen, und das Netz von 8d schleift die Füße beim Abheben
nach. 400 Epochen damit nehmen mehr als die Hälfte weg („Rutschende Füße“ in `docs/Roadmap.md`). Training 8d lief noch
ohne ihn. Wer 8d unter demselben Namen fortsetzt, lernt weiter ohne: ProtoMotions nimmt dabei die gespeicherten
Einstellungen. Mit dem Abzug lernt es unter einem neuen `--experiment-name` weiter, mit `--checkpoint` auf
`results/nebenan_mimic_t8d/last.ckpt` und derselben Bewegungsdatei.

Drei Dinge sind mit den Änderungen vom 25. Dezember anders. Die Auswertung von ProtoMotions misst an der nachgehenden
Bewegung, ihre Zahlen sind mit denen früherer Trainings nicht zu vergleichen. Ein solches Netz hält eine Bewegung nicht,
die fest in der Welt steht: Wer seine Stücke zählt, nimmt `tools/measure/spring_lag.py --follow`. Und ein Netz von
Training 8 hat weniger Eingaben und lässt sich mit diesem Rezept nicht fortsetzen.

Das Netz von Training 7 gibt ganze Winkel aus, ein Warmstart geht nicht: Training 8 beginnt von vorn, auf neu
geschriebenen Bewegungen (`~/nebenan_t8.pt`, siehe unten). Der Simulator muss aus diesem Stand gebaut sein (`nbsim_set_targets_on`); ein Training,
das läuft, behält seine Bibliothek, wenn die neue in einen eigenen Ordner gebaut wird:

```
cmake -S . -B build-sim -DCMAKE_BUILD_TYPE=Release -DNEBENAN_PROTOMOTIONS_SIM=ON -DNEBENAN_TESTS=OFF \
  -DNEBENAN_BENCHMARK=OFF -DNEBENAN_DEMO=OFF
cmake --build build-sim --target nebenan_sim && mkdir -p ~/nebenan_train8 && cp build-sim/bin/libnebenan_sim.so ~/nebenan_train8/
cd ~/ProtoMotions && source .venv/bin/activate
NEBENAN_SIM_LIBRARY=~/nebenan_train8/libnebenan_sim.so python ~/Nebenan/tools/protomotions/sim/run.py \
  protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
  --experiment-path ~/Nebenan/tools/protomotions/mimic_match8.py --experiment-name nebenan_mimic_t8 \
  --motion-file ~/nebenan_t8.pt --num-envs 1024 --batch-size 4096 --headless true
```

**Die Bewegungen** (`training8.sh`, 13. Dezember 2026, etwa 45 Minuten auf 16 Kernen): die von Training 7, neu
geschrieben. Die 30 Stile als Aufnahmen und je Stil 12 Bewegungen von 60 s nach seiner Bank (4 zufällig, 4 mit schweren
Wechseln, 4 wie mit einem Gamepad gesteuert, dieselben Saaten), ohne die kaputte Stelle von `LimpLeft_BR`
(`skip_frames.py`), mit den Kontakten der Füße an der Sohle (`to_proto.py`), und jede Bewegung auch links gegen rechts
gespiegelt (`vary_npz.py --mirror`). In Stücken von 10 s: 9568, davon 4528 aus den Aufnahmen und 5040 nach den Bänken,
26,5 Stunden, 3,9 GB; Training 7 hatte 4784.

```
cd ~/Nebenan && bash tools/protomotions/training8.sh
```

Geprüft an den neuen Dateien:

- **Gegen die von vorher:** Von 241 Aufnahmen ist nur `LimpLeft_BR` anders (zwei Stücke von 1143 und 1588 Bildern statt
  einem von 2980), von 36 Bänken nur LimpLeft, von 360 Bewegungen nach den Bänken 10, alle LimpLeft. Keine Bewegung nach
  einer Bank verließ ihre Animation.
- **Die Spiegelung:** 309 Paare von Stücken, 92 700 Bilder, durch die Vorwärtskinematik von ProtoMotions: Orte und
  Geschwindigkeiten aller Körper des gespiegelten Stücks sind genau die gespiegelten der anderen Seite (Unterschied 0),
  die Drehungen bis auf 5 · 10⁻⁷, keine Kontaktmarke ist anders.
- **Kontakte:** Die Füße stehen in 61 % der Bilder der Aufnahmen und in 54 % der Bewegungen nach den Bänken.
- **Sprünge:** Kein Körper an Rumpf, Hals, Kopf oder Beinen dreht sich gegen seinen Elternkörper um mehr als 40 Grad von
  Bild zu Bild. Oberarme und Hände tun es in 867 von 584 854 Bildern der Aufnahmen und 161 von 648 000 der Bewegungen
  nach den Bänken, fast alle in Punch (rechter Arm, bis 67 Grad) und Elated (linke Hand, bis 134 Grad). Nicht geprüft,
  ob das schnelle Bewegung ist oder die Umrechnung der Hand.
- **Probelauf auf der Grafikkarte:** vier Epochen mit 1024 Figuren und zwei Auswertungen aller 9568 Stücke, ohne Fehler,
  eine Epoche so lang wie bisher, eine Auswertung etwa drei Minuten. Die Karte ist dabei voll (11,9 von 12 GB, wie bei
  den Trainings 6 und 7). Zuerst reichte der Speicher nicht: Die Auswertung hält je Bewegung und Messgröße einen Puffer
  von `max_eval_steps` Schritten, bisher 60 s, und verlangte mit doppelt so vielen Bewegungen 3,7 GB mehr, als frei
  waren. Die Stücke sind 10 s lang; `EVAL_STEPS` in `mimic_match8.py` ist jetzt 11 s.

**Geprüft:**

- **Der Simulator:** Eine Figur, die in der Haltung ruht, zu der die Federn ziehen, spürt im ersten Schritt kaum ein
  Moment. Haltungen, in die sich die Figur selbst gesetzt hat (Ziele bis 0,3, 0,8 und 1,5 rad): das größte Moment einer
  Feder 0,6, 2,4 und 3,6 N·m, wenn die Haltung als Drehungen der Körper gegeben ist, gegen 1,7, 6,1 und 12,2 N·m als
  Koordinaten (ein Scharnier hat neben seiner Achse Spiel, das eine Koordinate nicht fasst); mit einer Korrektur bis 2,8
  rad zu einer zweiten Haltung 0,2, 0,8 und 2,3 N·m gegen 0,3, 1,2 und 4,7; mit absichtlich falscher Korrektur 37 bis
  228 N·m.
- **Probelauf:** drei Epochen von `mimic_match8.py` mit 64 Figuren auf dem Prozessor (die Grafikkarte hatte Training 7),
  auf acht Bewegungen, ohne Fehler.
- **Die Bibliothek:** `TrackResidualTest`, neu. Ein Netz der Version 2, dessen letzte Schicht null ist, hält eine Figur
  ohne Schwerkraft in der Haltung ihrer Bewegung: nach einer Sekunde ist der Knochen, der am weitesten davon weggedreht
  ist, 0,0000 rad daneben; dieselbe Datei als Version 1 zieht zu den Versätzen der Gelenke, 0,76 rad. Bitgleich bei
  Wiederholung und mit vier Threads. Alle übrigen Tests bestehen wie vorher.
- **Das Vorzeichen der Drehungen,** ein Fehler des ersten Stands (358d401), gefunden beim Gegenlesen: Eine Drehung hat
  zwei Quaternionen, q und −q. Die Bewegungen des Trainings geben jedem Körper seine Drehung mit eigenem Vorzeichen
  (`matrix_to_quaternion` nimmt die größte Komponente positiv), und der Winkel eines Scharniers, `2 · atan2(z, s)`,
  liegt mit dem anderen Vorzeichen eine volle Umdrehung daneben; Box3D zieht die Feder dorthin. In `~/nebenan_t7.pt`
  traf das die Ellbogen in 5,8 und 5,3 % der Bilder und die Knie in 0,4 %, in 2362 der 4784 Bewegungen. An einem Knie
  bei −0,63 rad stand im ersten Schritt das ganze Moment der Feder an, 150 N·m, und nach 0,5 s stand das Knie bei +0,11
  rad. Jetzt nehmen `nbsim_set_targets_on` und `nbTrackApply` die Drehung des Gelenks mit dem Vorzeichen des Knochens in
  Ruhe, wie es ein Netz der Version 1 immer hatte: 11,5 N·m, und das Knie bleibt bei −0,63 rad. `TrackResidualTest`
  spielt die Bewegung auch mit den negativen Quaternionen von vier Körpern: ohne die Korrektur 0,84 rad daneben, mit ihr
  0,0000. Kugelgelenke traf es nicht, Box3D nimmt dort den kürzeren Weg.
- **Bibliothek neben ProtoMotions,** mit dem Netz des Probelaufs (drei Epochen) als Version 2 und der Bewegung 0 von
  `nebenan_100style_neutral.pt`: `export_tracker.py --check 150` gibt Eingaben bis 1,9e-6, Ausgabe bis 7e-8 und
  Korrekturen bis 3,9e-7 rad genau. Die Figur von `nebenan_track_check` liegt über 45 Entscheidungen 0,2 bis 4,8 mm
  neben der in ProtoMotions (`--dump`), ein Netz der Version 1 (Training 7, Epoche 1000) 0,2 bis 7,0 mm; beide verlieren
  die Bewegung mit dem ungelernten Netz nach 1,80 und 1,78 s.
- **Nachgemessen am 16. Dezember 2026,** nach Hüfte um eine Mitte, Knie bis 160°, Fuß bis 40° und den Armen aus dem
  Körper, mit dem Simulator von 02fe4bd und dem Netz von Training 8 (Epoche 405, Version 4): Eingaben bis 4,3e-6,
  Ausgabe bis 5,4e-7, Ziele der Gelenke bis 9,5e-7 rad, auf den Bewegungen 0 und 7 von `nebenan_100style_neutral.pt`.
  Die Figuren liegen über 45 Entscheidungen 0,2 bis 18 mm auseinander. Das Netz von Training 7 gibt mit demselben
  Simulator 0,2 bis 7,0 mm wie am 13. Dezember; die Umbauten haben also nichts auseinandergebracht. Beim Netz von
  Training 8 springt der Abstand beim ersten Aufsetzen eines Fußes (Entscheidung 4, die Füße von 9,7 auf 6,2 cm über
  dem Boden) von 0,24 auf 9,7 mm: Dort steht ein Fuß der einen Figur 0,7 mm tiefer, und ein Kontakt beginnt einen
  Schritt früher. Die Figur von ProtoMotions steht 150 bis 200 m vom Ursprung, die der Bibliothek im Ursprung, also
  rundet float32 verschieden. Der Vergleich der Bewegung, die ProtoMotions dem Netz zeigt, mit der Datei nannte für die
  Drehungen bis 1,48: der Abstand der vier Zahlen, bei q gegen -q (Slerp von ProtoMotions behält das Vorzeichen des
  früheren Bilds) und einer Länge des Slerp in float32 bis 4,3e-5 neben 1. Als Winkel zwischen den normierten Drehungen
  sind es höchstens 0,064°, über alle 8 Bewegungen der Datei; `export_tracker.py` gibt seitdem diesen Winkel aus.
- **Eine Datei der Version 2 mit Versätzen nimmt die Bibliothek nicht:** sie würden jedes Gelenk für immer weiterdrehen.
  `export_tracker.py` schreibt Nullen. `average_trackers.py` mittelt auch Netze der Version 2.
- **Windows:** mit MinGW-w64 (GCC 16.1, MSVCRT) bestehen alle Unit-Tests mit den Prüfsummen von Linux.
  `nebenan_match_check` gibt für Neutral, Drunk und Angry, mit Gamepad und zufällig gesteuert (Saat 149, je sechs
  Minuten, Mittel von Training 6), Zeichen für Zeichen dieselbe Ausgabe wie unter Linux, `nebenan_track_check` schreibt
  für ein Netz der Version 1 und eines der Version 2 über 10 s Byte für Byte dieselben Haltungen. Die drei Prüfprogramme
  bauten dort vorher nicht: `timespec_get` fehlt in MSVCRT. Sie messen ihre Zeit jetzt mit `b3GetTicks`.

**Nicht geprüft:** ob das Training damit lernt und ob die Figur genauer folgt, beides zeigt erst das Training. Die
Tricks hinter dem Netz (Hand- und Fußkorrektur, Rumpf und Arme folgen) drehen das Ziel auch bei Version 2 weiter; ob sie
dort noch helfen, ist neu zu messen. Gewicht und Koeffizient der Hand-und-Fuß-Belohnung sind gesetzt, nicht gesucht. Die
Korrektur reicht bei einem Knie bis ±150°; ob eine kleinere Skala besser lernt, ist offen.

## Den Checkpoint in der Bibliothek wählen (F103 B9)

Die Auswertung von ProtoMotions und die Stürze in der Bibliothek gehen nicht im Gleichschritt. `pick_checkpoint.py`
misst darum jeden Checkpoint `epoch_N.ckpt` eines Trainings in der Bibliothek: Es schreibt das Netz mit
`export_tracker.py` in einen eigenen Ordner und lässt `nebenan_match_check` auf jeder Bank eine Figur zufällig und wie
mit einem Gamepad steuern, je 12 Bewegungen von 30 s, auf den Saaten 307 und 311, die keine Runde und kein Training
benutzt hat. Jede Messung läuft dreimal, die dritte mit vier Threads; wo die drei nicht bitgleich enden, steht `NO`.
Die Ergebnisse stehen in `OUT/results.tsv`, nach Stürzen sortiert; schon gemessene Checkpoints misst es nicht noch
einmal. Mit `--average K` misst es auch das Mittel der Netze der K besten Checkpoints (`average_trackers.py`), so wie
die Netze von Training 5 und 6 in die Bibliothek kamen; mit `--push 0.3 0.1 0.3` (Training 6) oder
`--push 0.5 0.1 0.5 1.5 4` (Training 7) auch mit Stößen als dritte Steuerung.

Neben einem laufenden Training, in einem zweiten Ubuntu-Fenster, mit einer Kopie der Simulator-Bibliothek, nie mit der,
die das Training geladen hat:

```
mkdir -p ~/pick && cp ~/nebenan_train_self/libnebenan_sim.so ~/pick/
cd ~/ProtoMotions && source .venv/bin/activate
python ~/Nebenan/tools/protomotions/pick_checkpoint.py --run results/nebenan_mimic_t8 --banks ~/r4/banks \
  --checker ~/Nebenan/build-sim/bin/nebenan_match_check --sim-library ~/pick/libnebenan_sim.so \
  --out ~/pick/t8 --average 3 --push 0.5 0.1 0.5 1.5 4 --watch 600
```

`--watch 600` sieht alle zehn Minuten nach neuen Checkpoints, bis es mit Strg+C gestoppt wird; ohne misst es einmal,
was da ist. `--every` (voreingestellt 1000), `--from` und `--to` wählen die Epochen, `--jobs` die Zahl der Läufe
nebeneinander. Hört die Zahl der Stürze über einige tausend Epochen auf zu fallen, bringt das Training nichts mehr.

Eine Wahl auf diesen Saaten ist danach keine frische Messung mehr: Die Regel einer Runde nimmt andere Saaten.

Hier geprüft mit zwei Bänken, einer Saat und zwei Checkpoints eines kurzen Trainings auf der CPU: Export, drei
Steuerungen und Tabelle laufen; zwei Checkpoints mit demselben Netz geben dieselben Zahlen, ihr Mittel ist Byte für Byte
dasselbe Netz und gibt sie auch; ein zweiter Aufruf misst nur, was neu ist.

**Stöße in `nebenan_match_check`.** `--push ACROSS UP SPIN [SOONEST LATEST]` stößt die Figur, solange das Netz sie
führt, alle SOONEST bis LATEST Sekunden (voreingestellt 2 bis 5), so wie `nbsim_push` im Training: die ganze Figur
bekommt bis ACROSS m/s je Achse über den Boden, bis UP m/s auf oder ab und dreht sich um ihre Wurzel mit bis SPIN
rad/s je Achse. Es zählt die Stöße, die trafen, und die Stürze in den 2 s nach einem. Die Stöße kommen aus einer
eigenen Saat, für jeden Lauf dieselben; jede Zahl wird in einer eigenen Anweisung gezogen, weil C die Reihenfolge in
einer Initialisierung offen lässt. Ohne `--push` gibt es Byte für Byte aus, was es vorher ausgab; mit Stößen enden zwei
Läufe und vier Threads bitgleich.

## Training gegen Bibliothek: was ein Gegenlesen fand

Am 12. Dezember 2026 haben vier unabhängige Prüfer den Weg vom Training in die Bibliothek gelesen: den Korrektur-Weg von
Training 8, was das Netz sieht und die Physik, den Weg der Daten von der BVH-Datei bis zur Bewegungsdatei, und Linux
gegen Windows. Was sich nachmessen ließ, ist nachgemessen; die Sturzzahlen wie in „Wiedereinstieg, Wendegrenze, Geist
und Haltezeit“ mit dem Mittel der Epochen 6000 bis 8000 von Training 6 auf den Saaten 149 bis 181, 288 Minuten je
Steuerung.

**Behoben:**

- **Das Vorzeichen der Drehungen** bei Netzen der Version 2, siehe „Training 8“.
- **Der Zug des Geists in der Geschwindigkeit.** Der Geist geht den Knochen nach (`NB_TRACK_PULL`), und die
  Geschwindigkeit der Animation, die das Netz sieht, enthielt diesen Zug: 0,5 m/s bei 0,3 m Abstand, 3 m/s bei 0,45 m,
  mehr als die 1,7 m/s, die seine Eingaben fassen. Keine Bewegung eines Trainings geht der Figur nach. `nbTrackPulled`
  nimmt ihn heraus: der fernste Knochen 15,6 statt 17,3 cm von der Animation mit Gamepad-Steuerung und 14,2 statt 15,0
  cm zufällig gesteuert, das Tempo 0,36 statt 0,39 m/s daneben, 7 und 7 Stürze statt 6 und 7.
- **Fußkontakt in den Bewegungen des Trainings.** `to_proto.py` nahm die Schwellen von ProtoMotions für ein Skelett mit
  Zehen: Ursprung des Körpers langsamer als 0,15 m/s und tiefer als 0,1 m. Der Ursprung dieses Fußes ist sein Knöchel, 6
  cm über der Sohle, und bewegt sich beim Abrollen. Im Gehen des neutralen Stils galten 40 % der Bilder als Kontakt, im
  Rennen 16 %, wo die Bank 65 und 53 % stehen sieht; `contact_match_rew` bestrafte einen Fuß, der dort stand. Jetzt wie
  `export_bank.py`, an den Ecken der Sohle: 65 und 50 %. Gilt für Bewegungen, die neu geschrieben werden:
  `~/nebenan_t7.pt` hat die alten Marken, `~/nebenan_t8.pt` (`training8.sh`) die neuen.
- **Eine kaputte Aufnahme.** `LimpLeft_BR.bvh`, Bilder 2640 bis 3057 der Datei: Kopf, linker Arm und linker Fuß springen
  32-mal um mehr als 40 Grad von Bild zu Bild, der Kopf um 160 Grad in 1/30 s. `Frame_Cuts.csv` lässt die Stelle drin,
  sie war in der Bank LimpLeft und in den Bewegungen der Trainings 5 bis 7. `skip_frames.py` nennt sie, `export_bank.py`
  und `export_100style.py` schneiden darum herum (`LimpLeft_BR` und `LimpLeft_BRb`). Keine andere Datei der 30 Stile hat
  einen Sprung an Rumpf, Hals oder Kopf. Für Training 8 sind Bank und Bewegungen neu geschrieben (`training8.sh`).
- **Windows.** Siehe „Training 8“; dazu ziehen in `match_check.c` zwei Zufallszahlen nicht mehr in einem Ausdruck (ihre
  Reihenfolge wählt der Compiler), die Prüfprogramme bauen mit `-ffp-contract=off` wie die Bibliothek, und
  `.gitattributes` hält die Zeilenenden der Skripte. Vier Läufe von `nebenan_match_check` (`random 2 20 7`, `pad 2 20
  7`, mit Bank, mit Bank und Netz) geben vorher und nachher, unter Linux und unter Windows dieselben Prüfsummen.
- **Fußkontakt im Simulator des Trainings** (gefunden von Astra in `new_motion 1`). `nbsim_step` zählte jede Berührung
  eines Knochens als Kraft des Bodens, auch die zweier Knochen der Figur, etwa der Füße, die aneinander vorbeigehen.
  Jetzt zählt nur die Form des Bodens. `sim/test_contacts.py`: Figuren ohne Schwerkraft in 5 m Höhe mit überlappenden
  Füßen melden 0 statt vorher 24 von 128 Fußkontakten, stehende Füße weiter um 1020 N auf der Box und 905 bis 937 N auf
  dem Netz.
- **Reste der letzten Episode nach dem Zurücksetzen** (gefunden von Astra). `nbsim_reset` versetzte die Knochen, ließ
  aber ihre Kontakte, die gespeicherten Impulse der Gelenke und die Drehzahl ihrer Zusatzträgheit stehen. Zwei gleich
  zurückgesetzte Figuren mit verschiedener Vorgeschichte lagen nach einem Schritt von 1/60 s bis 8,3 mm auseinander,
  nach einer Sekunde bis 47,8 mm; jede Episode eines Trainings beginnt so. Zwei Funktionen in der mitgelieferten Box3D,
  `b3Body_ResetContacts` und `b3Joint_ResetDriveState`, verwerfen das für die versetzte Figur allein.
  `sim/test_reset.py`: in vier Szenarien (1,00 und 0,98 m über dem Boden, schwebend, mit Tempo) alle Paare bitgleich,
  andere Figuren derselben Welt unberührt. Die Bibliothek ruft die neuen Funktionen nicht: 281 Unit-Tests und die
  Prüfsummen von `nebenan_match_check` wie vorher. `~/nebenan_train8/libnebenan_sim.so` ist damit neu zu bauen.

**Gemessen, ohne Gewinn:**

- **Der Boden.** Das Training steht auf einem Netz aus Dreiecken, `nebenan_match_check` auf einer Box, 5 mm tiefer
  (`B3_MESH_REST_OFFSET`). Auf einem flachen Netz fiel die Figur 9- und 11-mal statt 6- und 7-mal, bei gleichem Abstand
  der Knochen: im Rauschen, die Box bleibt.
- **Die Reibung des Bodens.** Die Demo hat 0,8, Training und Messung 1,0. Mit 0,8: 6 und 11 Stürze, Abstand gleich.

**Die Geschwindigkeit der Animation,** der Hauptbefund zweier Prüfer:

Die Bewegungen des Trainings haben zu jeder Haltung die Geschwindigkeit, mit der es von ihr weitergeht: `to_proto.py`
nimmt die Differenz zu den nächsten 1, 2 und 3 Bildern bei 30 Hz und davon je Körper die kleinste
(`velocity_max_horizon=3`). Die Bibliothek kennt die Zukunft ihrer Animation nicht und nahm, was der Geist in der
letzten 1/60 s tat (`nbTrackAnimationMoved`). Auf den Aufnahmen des Geists weichen die beiden an Füßen und Händen um 0,4
bis 0,9 m/s ab, im Mittel aller Körper um 0,36 m/s, etwa eine Streuung der Eingabe.

Gemessen mit `nbFigure_TrackMotion`: Das Netz folgt 90 Aufnahmen des Geists von je einer Minute (`~/v7/bin`, je Stil
eine zufällig, eine mit schweren Wechseln, eine mit Gamepad-Steuerung), dieselben Haltungen, nur die Geschwindigkeiten
anders gerechnet. Ohne den Zug des Geists und die Tricks dahinter verliert es dort mehr als im Spiel; der Vergleich
zählt.

| Geschwindigkeit der Haltung aus | verloren von 90 | gefolgt, s von 60 | größter Abstand |
|---|---:|---:|---:|
| den nächsten 1 bis 3 Bildern, die kleinste (Training) | 3 | 58,6 | 0,369 m |
| der letzten 1/60 s (Bibliothek bisher) | 22 | 49,4 | 0,425 m |
| dem letzten 1/30 s | 23 | 49,9 | 0,425 m |
| den letzten 1 bis 3 Bildern, die kleinste | 25 | 49,8 | 0,431 m |
| der nächsten 1/60 s | 15 | 54,5 | 0,405 m |
| dem nächsten 1/30 s | 10 | 56,6 | 0,393 m |
| den nächsten 1 und 2 Bildern, die kleinste | 4 | 59,2 | 0,372 m |

Es zählt, ob die Geschwindigkeit voraus oder zurück schaut, nicht das Filter.

**Der Geist läuft zwei Entscheidungen weiter voraus** (`NB_TRACK_LEAD`, 13. Dezember 2026). Eine Animation, die
gesteuert läuft, kennt ihre Zukunft nicht; also läuft der Geist ihr um zwei Entscheidungen (1/15 s) weiter voraus als
bisher, drei statt einer vor den Knochen. In jeder Entscheidung geht das Netz auf die Haltung, die der Geist zwei
Entscheidungen davor hatte, eine Entscheidung vor den Knochen wie im Training, und bekommt dazu gezeigt, wie die
Animation von dort weiterging: zur Haltung eine und zwei Entscheidungen später, davon je Knochen das Kleinere, ohne den
Zug des Geists. Der Preis: Die Figur folgt der Steuerung 1/15 s später als ihre Animation. Sturzregel, Zug des Geists
und die Korrekturen hinter dem Netz messen gegen die Haltung, auf die das Netz geht; `nbFigure_GetTargetTransforms` gibt
weiter den Geist.

Erst als Schalter im Mess-Build gemessen, Netz und Saaten wie oben (149 bis 181, 288 Minuten je Steuerung):

| Vorlauf über die eine Entscheidung hinaus | Stürze Gamepad | Stürze zufällig | fernster Knochen |
|---|---:|---:|---|
| keiner, Geschwindigkeit der letzten 1/60 s | 7 | 7 | 15,6 / 14,2 cm |
| 1/60 s | 8 | 8 | 15,4 / 14,0 cm |
| 1 Entscheidung (1/30 s) | 3 | 7 | 15,1 / 13,8 cm |
| 2 Entscheidungen (1/15 s) | 0 | 4 | 15,0 / 13,7 cm |
| 3 Entscheidungen (1/10 s) | 2 | 2 | 15,0 / 13,7 cm |

Zwei und drei Entscheidungen bringen gleich viel, zwei kosten weniger Reaktion. So gebaut, fällt die Figur auf denselben
Saaten 0- und 3-mal (andere Reihenfolge zweier Summen, nicht bitgleich mit dem Schalter). Auf acht frischen Saaten (191,
193, 197, 199, 211, 223, 227, 229): 2 und 3 Stürze, wo sie ohne Vorlauf 9- und 14-mal fiel, der fernste Knochen 15,0 und
13,7 cm statt 15,7 und 14,2 cm. `TrackAheadTest` prüft, dass die gezeigte Haltung die des Geists von vor zwei
Entscheidungen ist und die gezeigte Geschwindigkeit die, mit der er von dort weiterging; im Antritt liegt sie bis 0,67
m/s neben der, mit der er dorthin kam. Unit-Tests und zwei Läufe von `nebenan_match_check` mit Netz enden unter Windows
mit denselben Prüfsummen wie unter Linux; die Prüfsumme von `TrackAnimationTest` ist neu.

Nicht versucht: den Geist mit gehaltener Steuerung auf Probe vorausrechnen und zurücksetzen, was die Reaktion ließe, wie
sie war, aber den ganzen Zustand der Animation kopieren müsste. Und der eigentliche Weg, ein Training, dessen Bewegungen
die Geschwindigkeiten haben, die die Bibliothek ohne Vorlauf kennt.

**Offen aus dem Gegenlesen:**

- **Haltungen jenseits der Gelenkgrenzen** (erledigt am 13. Dezember 2026, siehe „Weitere Gelenkgrenzen“ unten). In 35 %
  der Bilder der Aufnahmen liegt eine Koordinate mehr als 5 Grad über
  ihrem Bereich, fast immer die Drehung des Fußes um den Unterschenkel (Bereich 15 Grad nach außen, 10 nach innen). Zwei
  Ursachen, gemessen an Neutral und Angry: In den Aufnahmen dreht sich der Unterschenkel gegen den Oberschenkel um seine
  Länge, 5 bis 95 % der Bilder −9 bis +11 Grad, bei Angry bis −15; das Knie der Figur ist ein Scharnier, `make_clip.py`
  legt Ober- und Unterschenkel in die Ebene des Beins, und die Drehung bleibt am Fuß (Zusammenhang 0,5 bis 0,76 im Gehen
  und Rennen). Und der Fuß der Aufnahme dreht selbst weiter, der rechte des neutralen Gehens −19 bis +4 Grad, an der
  Figur −22 bis +5. Die Bibliothek nimmt das bei ihrem eigenen Gang auf (`NB_KNEE_ANKLE_TWIST`), bei Aufnahmen nicht.
  Bei Netzen der Version 2 zieht die Feder in solchen Bildern gegen den Anschlag. Möglich: die Grenze des Fußgelenks
  weiten, etwa ±25 Grad, was die Figur der Bibliothek ändert; oder bei gestrecktem Bein das Knie mit dem Fuß drehen, was
  alle Bänke ändert.
- **Das Ende einer Episode** von Training 8 (erledigt am 13. Dezember 2026: wieder bei 0,5 m, siehe „Training 8“).
- **Kein Schutz vor anderem Takt, anderer Figur, anderer Schwerkraft** (erledigt: Seit dem 13. Dezember 2026 stehen
  Physiktakt, Teilschritte, Schwerkraft, Größe und Masse in der Datei, und `nbFigure_CheckTracker` nennt den Grund, wenn
  etwas nicht passt). Die Datei des Netzes trug nur seine Entscheidungen je Sekunde. Das Training rechnet 2 Schritte
  von 1/60 s mit 4 Teilschritten je Entscheidung, bei Schwerkraft 10 nach −y, mit einer Figur von 1,8 m und 74 kg;
  `nbTrackFits` prüfte nur die Zahl der Knochen und Koordinaten.
- **Unebener Boden** (erledigt am 13. Dezember 2026, siehe „Bekannte Punkte abgearbeitet“, Punkt 7). Die Höhe über dem
  Boden ist im Training die unter dem Ankerknochen, in der Bibliothek war es die unter der Kapsel des Geists, geglättet.
  Auf flachem Boden dasselbe; das Training kannte nur flachen.
- **`average_trackers.py`** mittelt auch die Normalisierung der Eingaben; zwischen den Epochen 8000 und 10000 von
  Training 6 unterscheiden sich deren Mittel um bis zu 0,63 Streuungen. Die gemittelten Netze sind als Ganzes gemessen,
  `--check` prüft nur einzelne.
- **Die Demo** steht auf Reibung 0,8, mit Treppen, Rampen und anderen Figuren, und ihr Stick geht stufenlos bis 3 m/s;
  `pad` misst 0,8 bis 1,4 und 2,0 bis 2,5 m/s. Lag ihr Ordner unter einem Namen mit Umlaut, brach sie unter Windows beim
  Start ab: `std::filesystem` von MinGW liest schmalen Text als UTF-8, Windows gibt den Pfad aber in seiner Codepage
  (behoben am 13. Dezember 2026 mit `SystemPath` und `SystemText` in `demo/system_info.cpp`; in einem Ordner `Prüfung Ä`
  dieselbe Weltprüfsumme 0x919ddd653a2346cd wie in einem ohne Umlaut, ohne Netz 0xffc96a9836f3af64, ohne Bank
  0x876105308c6a4021).
- **Kleines in den Daten:** die Sohle taucht an der Zehenspitze bis 4,4 cm unter den Boden (die Figur hat kein
  Zehengelenk); Bank und Bewegung derselben Aufnahme sind bei ungerader Länge ein Bild verschieden lang; `dof_pos` einer
  Hand springt in Akimbo bei 180 Grad um (nur beim Zurücksetzen gelesen).

## Versucht und nicht übernommen

Was zwischen dem 11. und 12. Dezember 2026 zur Laufzeit hinter dem Netz versucht wurde und nicht in die Bibliothek kam,
mit den Zahlen, damit es niemand ein zweites Mal versucht, ohne es zu wissen. Wenn nicht anders gesagt mit dem Mittel
der Netze von Training 5 und der Bibliothek von `tracker-reach-hold`, ausgesucht auf den Saaten 31 und 67 (28 Stürze
zufällig gesteuert bis dahin).

- **Eine Hilfskraft am Becken**, die es zum Geist zieht, höchstens 5, 10 oder 25 % des Gewichts: auf den Saaten 31 und
  67 13, 15 und 23 Stürze, auf 79 und 89 aber nur 31 und 29 statt 35, also kaum weniger. Die Figur trifft Tempo und
  Richtung etwas besser (0,22 statt 0,25 m/s, 7,3 statt 7,9°), die Knochen liegen 1 cm näher. Eine unsichtbare Kraft von
  außen; nicht übernommen.
- **Steifere oder stärkere Federn** der Gelenke: 39 und 28 Stürze, beides zusammen 44.
- **Geglättete Entscheidungen** des Netzes: 74.
- **Die Animation wartet**, wenn der Körper zurückfällt: 26.
- **Mehr Netze gemittelt:** aus drei Checkpoints 27, aus sechs 31.
- **Die Beschleunigung des Beckens in der Animation begrenzt** (7 m/s², mit Training 6): allein auf vier Saaten 11 und
  11 Stürze statt 36 und 19, zusammen mit Wiedereinstieg und Wendegrenze 16 zufällig statt 5; die Wendegrenze allein tut
  dasselbe besser.
- **Den Geist mit geglättetem Tempo der Suche ziehen** oder nur nach der Richtung, in die der Körper abdriftet: kein
  Gewinn über die Halbwertszeit mit Sicherheitsnetz.
- **Astras vorausschauende Regelung** (`new_motion 1`, nicht committet): jeder Knochen wird von außen dorthin gezogen,
  wo er in der Aufnahme 0,05 s später ist, bis 80 bis 220 m/s², und die Gelenkziele kommen zu 80 % aus der Aufnahme. Im
  Mittel 0,9 cm daneben, aber die Figur wird dann von unsichtbaren Kräften getragen, ein Stoß richtet kaum etwas aus,
  und sie braucht eine Aufnahme, die vorher feststeht. Für die gesteuerte Figur nicht brauchbar; für feste Aufnahmen wie
  Zwischensequenzen denkbar.

**Arme im Körper.** Geprüft, ob die Bänke Posen verlangen, in denen sich Körperteile der Figur überschneiden (Formen der
Figur von `nbMakeHumanoidBones`, ohne die Rundungen des Rumpfs): mehr als 2 cm in `OnPhoneLeft` in allen Bildern (Hand
und Unterarm in Brust und Kopf, bis 8 cm), in `Old` in 54 % (Unterarme im Becken, bis 9 cm), in `March` 19 %, `Proud`
12 %, `Neutral` 7 %, `Angry` 4 %, `Drunk` 2,5 %, in `Zombie` und `WideLegs` nie. Das erklärt, warum die Arme in
`OnPhoneLeft` und `Old` ständig danebenliegen, nicht aber die Stürze von `Drunk`, `Angry` und `Zombie`. Hände und
Unterarme beim Schreiben der Bänke aus dem Körper zu schieben, ist nicht versucht. **Gebaut am 16. Dezember 2026:**
`export_motion.py` und `export_bank.py` drehen die Arme jeder Bewegung mit `nbHumanoidArmsOut` aus dem Körper (über
`nbsim_arms_out` der Sim-Bibliothek, die dafür in `build-sim` gebaut sein muss, oder wo `NEBENAN_SIM_LIBRARY` hinzeigt).
Mit einem Arm über 2 cm im Körper danach 0,01 % statt 13,1 % der Bilder aller Bänke; Zahlen und Messung mit dem Netz in
`docs/Roadmap.md` unter „Arme aus dem Körper“, die Durchsicht vom selben Abend (winzige Drehungen, doppelt so schnell)
darunter. **Beine auseinander, gebaut am 18. Dezember 2026:** Vor den Armen drehen beide Werkzeuge auch die Beine mit
`nbHumanoidLegsOut` auseinander (über `nbsim_legs_out`), mit den Fußkontakten, die `export_motion.stands` findet; die
lag bis dahin in `export_bank.py` und ist unverändert verlegt (die Bank von WideLegs, deren Beine nie ineinander liegen,
bleibt Byte für Byte gleich). Beine über 5 mm ineinander danach in 0,03 % statt 8,85 % der Bilder aller Bänke; Zahlen
und die Messung mit dem Netz in `docs/Roadmap.md` unter „Beine auseinander“. Seit dem Abend schwingen die Beine
sanfter, die Daten von 8d sind damit neu geschrieben, siehe „Sprünge im Winkel der Beine“ dort. Seit dem 19. Dezember
dreht ein stehendes Bein um eine in der Welt feste Achse, damit sein Fuß nicht rutscht, wo sich das Becken über ihm
dreht; dafür gibt `export_motion.legs_out` im Platz der Wurzel die Drehung der Wurzel in der Welt mit. Die Daten von 8d
und die Aufsteh-Bank sind damit neu geschrieben, siehe „Durchsicht vom 19. Dezember 2026“ dort. Ebenfalls seit dem 19.
Dezember nimmt `nbHumanoidArmsOut` je Bild unter den Drehungen, die von keiner Drehung und von zwölf festen Starts aus
am wenigsten kosten, die, mit der die ganze Bewegung am wenigsten kostet; vorher suchte es jedes Bild von der Drehung
des Bilds davor aus und blieb auf dem Weg, den es einmal genommen hatte. In den 30 Stilen von 8d liegt danach kein Arm
mehr im Körper statt 2 350 Mal, die Hände liegen im Mittel 6,2 statt 13,3 mm neben der Aufnahme. Die Daten von 8d und
die Aufsteh-Bank sind damit neu geschrieben, siehe „Arme heraus: zwei Lösungen“ dort.

Seit dem 20. Dezember sucht `nbHumanoidArmsOut` dazu die Bilder um jeden Sprung seiner Drehungen gemeinsam: Wo eine
Aufnahme einen Arm durch einen Knochen führt, hielt die kleinste Drehung je Bild den Arm vor dem Knochen zurück und
setzte ihn dann auf die andere Seite, jetzt weicht er aus und geht daran vorbei. In 140_04 geht die Hand höchstens 3,8
statt 17,6 cm in einem Bild über die Aufnahme hinaus, in den 36 Bänken geht eine Hand in 3 statt 17 Bildern mehr als
5 cm über die Aufnahme hinaus. Die Daten von 8d, CrowdDNA, CMU und die Aufsteh-Bank sind damit neu geschrieben (10 der
36 Bänke und 344 der 12 032 Bewegungen sind anders), siehe „Arme heraus: um den Knochen herum“ dort.

**Oberschenkel zurück, gebaut am 19. Dezember 2026:** Vor dem Auseinanderdrehen ruft `export_motion.legs_untwist` (in
`export()` und in `export_bank.py`) `nbHumanoidLegsUntwist` über `nbsim_legs_untwist` auf: Ein fast gestrecktes Bein,
dessen Oberschenkel sich über seine Grenze um sich selbst dreht, dreht um die Linie von der Hüfte zum Knöchel zurück,
der Fuß bleibt und nimmt den Rest. In den 36 Stilen liegen die Oberschenkel danach in 0,30 und 0,22 % statt 0,49 und
0,41 % der Bilder mehr als 5° über der Grenze, die Füße unverändert, mit dem Netz von Training 6 kein Unterschied; die
Daten von 8d sind damit neu geschrieben, siehe „Überschuss der Oberschenkel an den Fuß“ in `docs/Roadmap.md`.

**Warum `Drunk` fällt.** Die zufällige Steuerung und das Gamepad verlangen Rennen mit 2 bis 2,5 m/s, aber nur die Bank
von `Angry` hält so ein Tempo; die anderen Stile rennen mit 1 bis 1,5 m/s. Die Suche landet dann immer wieder bei den
wenigen schnellsten Bildern, und das sind in `Drunk` Stolperschritte (`Drunk_TR1`). Das Tempo je Richtung auf das zu
begrenzen, was die Bank eines Stils enthält, lässt die Figur genauer folgen (der fernste Knochen in `Drunk` 0,16 statt
0,20 m), aber langsamer laufen, als sie gesteuert wird (0,54 statt 0,40 m/s daneben); das wäre eine Wahl des Spiels,
nicht der Bibliothek.

## Offen

- **Das Training** und was dabei an der Belohnung nachzustellen ist. Dämpfung, Steifigkeit und Zusatzträgheit der Federn
  sind verglichen und bleiben.
- **Training 8 ist angehalten** (Epoche 405, siehe oben) und startet erst wieder auf Wort des Nutzers, von vorn, mit
  der Figur, den Daten und dem Rezept von heute (siehe „Bekannte Punkte abgearbeitet“). Dann messen bei etwa Epoche
  1000 und 3000 gegen Training 6, mit `pick_checkpoint.py`. Danach Rauschen auf dem Tempo beim Start und Stücke um die Wechsel
  der Steuerung und nach dem Aufstehen. Danach zum Vergleich ADD (`examples/experiments/add/mlp.py` von ProtoMotions),
  das die Gewichte der Fehler selbst lernt statt der von Hand gesetzten Belohnungen.
- **Auffangen statt fallen** (F103 E2 in der Roadmap): gebaut am 13. Dezember 2026, siehe „Auffangen statt fallen“.
  Offen: wie es in der Demo aussieht, wenn die Figur nach einem Treffer schief weitergeht, und ob ein Netz, das mit
  dem Auffangen lernt, noch mehr auffängt.
- **Den Sturz kommen sehen** (F103 E3): zum Teil gebaut am 13. Dezember 2026, siehe „Den Sturz kommen sehen“: Eine
  geführte Figur fällt in ihrer ersten Sekunde mit voller Kraft, der Kopf kommt seltener zuerst auf. Vom 14. bis 15.
  Dezember hob das Maß gegen die aufgefangene Pose das wieder auf, siehe „Stürze nach dem Auffangen“. Offen: Der Kopf
  kommt mit 4 m/s auf, die Arme stützen wenig ab, und das Netz tritt nach Treffern hastig und kurz; dagegen hilft wohl
  nur das Training. Eine Strafe für schnell wechselnde Ausgaben steht dort schon im Rezept, siehe „Wie stark ein Treffer
  sein darf“.
- **Zurück in die Animation** (F103 E4): gebaut am 13. Dezember 2026, siehe „Zurück in die Animation“:
  `nbFigure_StopTracking` gibt eine ruhige Figur an ihre Animation zurück, eine animierte kostet ein Fünfzehntel.
  Offen: die Füße rutschen beim Wechsel, und wann das Spiel wechselt, ist nicht gebaut.
- **Die Bank meidet, was das Netz nicht kann** (F103 E1): versucht am 13. Dezember 2026 und nicht übernommen, siehe
  „Die Bank meidet schwere Bilder“: Der Aufschlag macht die Figur genauer und nach Treffern etwas stabiler, aber nur so
  viel, wie sie langsamer auf die Steuerung antwortet. Offen: die schweren Stellen im Training öfter zeigen.
- **Die Bank im Training:** Bisher lernt das Netz auf aufgenommenen Bewegungen nach den Bänken. Liefe die Steuerung über
  die Bank in ProtoMotions mit, erlebte das Netz die Wechsel so, wie sie im Spiel kommen, mit seinen eigenen Fehlern.
  Der größte Hebel und der größte Umbau, mehrere Tage; Training 7 mit neu aufgenommenen Bewegungen ist der kleine
  Schritt dahin. Seit dem 26. Dezember 2026 gebaut und verglichen: In kurzen Läufen bringt es keinen Gewinn („Steuerung
  im Training verglichen“ in `docs/Roadmap.md`), mit dem Netz von 8d wird es noch einmal geprüft.
- **Die Grenzen der Gelenke in den Aufnahmen** (erledigt am 23. Dezember 2026, siehe „Übrige Gelenke an ihre Grenzen“
  in `docs/Roadmap.md`): Die Umrechnung dreht die Gelenke an ihre Grenzen zurück. In 0,76 % der Bilder von 8d liegt noch
  eines mehr als 5° darüber, meist ein Oberarm in `ArmsBehindBack` oder dessen Spiegelbild, dann die Füße. Beides bleibt
  so, das hat der Nutzer entschieden.
- **Zurück in die Bibliothek** (erledigt): Der eigene Rechenschritt ist seit Runde 249 da, siehe „Das Netz in der
  Bibliothek“; er liest den Checkpoint über `export_tracker.py`, nicht die ONNX-Datei von ProtoMotions
  (`deployment/export_to_onnx.py`). Das Netz folgt heute der Steuerung über die Bank, siehe „Zu F101: R4“ in
  `docs/Roadmap.md`. Dass ein in Newton gelerntes Netz die Figur in Box3D führen müsste, stellt sich mit dem Simulator
  `nebenan` nicht: Das Netz lernt gleich in Box3D.

## Ausprobieren in der Demo

In der Szene der Spielfigur (`--scene 7`) geht die Figur nach einer Bank, und ein Netz kann ihren Körper führen:

```
nebenan_demo --scene 7 --network --track NETZORDNER --banks BANKORDNER --bank Neutral
```

`NETZORDNER` enthält `tracker.bin` aus `export_tracker.py` oder `average_trackers.py`, `BANKORDNER` die `.nbbank` aus
`export_bank.py`. Die Spielfigur hat seit dem 15. Dezember 2026 zwei getrennte Modi, oben unter „Spielfigur“: „Netz
(ProtoMotions)“ mit „Stil (Bank)“ und dem Aufstehen nach Aufnahmen, oder „Berechneter Gang (ohne Netz)“ mit Gangclips,
Kampfstand und Tritt. Im Modus des Netzes sagt eine farbige Zeile, ob das Netz die Figur führt, und wenn nicht, warum:
kein `tracker.bin`, keine Bank, oder ein Netz, das mit anderem Physiktakt, anderer Schwerkraft, Größe oder Masse
gelernt hat, mit den Zahlen aus der Datei (`nbFigure_CheckTracker`, `nbTracker_GetInfo`). Vorher lief die Figur in
solchen Fällen still ohne Netz weiter. Darunter zählt die Anzeige die Stürze und zeigt, wie weit der fernste Knochen
danebenliegt. Steuerung: WASD, Umschalt rennt, Q/E dreht die Kamera, die
rechte Maustaste schaltet das Umsehen mit der Maus; ein Gamepad mit XInput unter Windows, der linke Stick steuert die
Figur, so schnell, wie er gedrückt ist, der rechte die Kamera (`demo/gamepad.c`). Treffer mit der Maus stoßen eine
geführte Figur an, siehe „Treffer“ oben. N oder der Knopf Y des Gamepads wechselt zwischen den beiden Modi, die Szene
beginnt dann neu. Bis zum 15. Dezember 2026 gab N die Figur mitten in der Szene an den berechneten Gang zurück
(`nbFigure_StopTracking`, F103 E4); das bleibt in der Bibliothek, die Demo zeigt es nicht mehr, weil die Figur seit
dem 14. Dezember immer im Netz bleibt.

Unter Windows ohne Visual Studio gebaut mit GCC von WinLibs (MinGW-w64, mit CMake und Ninja):

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEBENAN_TESTS=OFF -DNEBENAN_BENCHMARK=OFF
cmake --build build --target nebenan_demo
```

Neben `nebenan_demo.exe` gehören dann `libgcc_s_seh-1.dll`, `libstdc++-6.dll` und `libwinpthread-1.dll` aus dem
`bin`-Ordner von WinLibs.

## Selbst bauen und prüfen

Aus dem Wurzelordner des Repos, nach einem Build der Bibliothek in `build` (die Pfade der beiden Bibliotheken hängen
vom Build ab):

```
cc -O2 -std=gnu17 -o export_mjcf tools/protomotions/export_mjcf.c -Iinclude -Iextern/box3d/include \
  build/src/libnebenan.a build/extern/box3d/src/libbox3d.a -lm -lpthread
./export_mjcf > tools/protomotions/nebenan_humanoid.xml
pip install --target /tmp/mujoco mujoco
python3 -I tools/protomotions/check_mjcf.py /tmp/mujoco tools/protomotions/nebenan_humanoid.xml \
  tools/mannequin/bones.json
python3 -I tools/protomotions/export_motion.py --from=8.45 --to=11.45 --check=/tmp/mujoco Neutral_FW.bvh \
  tools/protomotions/nebenan_humanoid.xml walk.npz
```

`./export_mjcf 1.7 65` schreibt eine andere Größe und Masse.
