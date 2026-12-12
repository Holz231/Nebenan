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
| `export_motion.py` | schreibt eine Bewegung aus einer BVH-Datei, wie `tools/mannequin/make_clip.py` sie liest, auf das Modell, 30 Bilder je Sekunde |
| `export_100style.py` | dasselbe für den ganzen Datensatz 100STYLE, jede Bewegung von ihrem ersten guten Bild bis zum letzten (`Frame_Cuts.csv`) |
| `to_proto.py` | macht aus diesen Dateien die Bewegungsdateien von ProtoMotions, mit dessen eigenen Funktionen; läuft in dessen Umgebung |
| `smoke_env.py` | baut die Trainingsumgebung von ProtoMotions für die Figur auf der CPU und rechnet einige Schritte; läuft in dessen Umgebung |
| `sim/nebenan_sim.c`, `sim/nebenan_sim.h` | die Figuren der Bibliothek in Box3D als gemeinsame Bibliothek für einen Trainer: viele Figuren in mehreren Welten, je Welt ein Thread |
| `sim/sim_check.c` | prüft sie ohne Python: Ein zweiter Lauf und ein Lauf mit allen Figuren in einer Welt enden bitgleich |
| `sim/nebenan/env.py` | der Zugang dazu aus Python, braucht nur numpy |
| `sim/nebenan/simulator.py` | der Simulator `nebenan` für ProtoMotions |
| `sim/run.py` | startet ein Skript von ProtoMotions mit diesem Simulator |
| `sim/test_sim.py`, `sim/rate_sim.py` | stellen die gemeinsame Bibliothek neben die Kinematik von ProtoMotions und messen ihr Tempo |
| `export_tracker.py` | schreibt das trainierte Netz aus einem Checkpoint als Datei für die Bibliothek (`nbCreateTracker`) und eine Bewegung dazu, und stellt die Rechnung der Bibliothek neben die von ProtoMotions; läuft in dessen Umgebung über `sim/run.py` |
| `sim/track_check.c` | `nebenan_track_check`: Eine Figur der Bibliothek folgt mit diesen beiden Dateien der Bewegung, ohne ProtoMotions und ohne Python, und muss beim zweiten Lauf und mit vier Threads bitgleich enden; `--box` legt einen Kasten als Boden, `--no-self-collision` lässt die Knochen durcheinander hindurch |
| `sim/gait_check.c` | `nebenan_gait_check`: der Gang der Bibliothek als Bewegungen im Format von `motion.bin`, ein festes Programm aus Stehen, Gehen, Rennen, Anhalten, Rückwärts, Seitwärts und Kurve oder zufällig gesteuert (`--corpus`); mit `--track` folgt die Figur dabei mit einem Netz ihrer eigenen Animation (`nbFigure_TrackAnimation`), mit `--match` und `--falls` dazu jeder Sturz mit der Aufnahme, die spielte, dem Wechsel davor und wie weit der fernste Knochen 1, 1/2, 1/4 und 1/10 s und einen Schritt vorher daneben lag; mit `--turns` wie schnell die Figur auf der Stelle um 45 bis 170° dreht |
| `export_gait.py` | macht aus diesen Dateien Bewegungen wie die von `export_motion.py`, 30 Bilder je Sekunde, für `to_proto.py`, und prüft sie gegen das Modell |
| `merge_motions.py` | legt gepackte Bewegungsdateien von ProtoMotions zu einer zusammen, etwa den Gang der Bibliothek und 100STYLE |
| `export_motionbase.py` | schreibt Bewegungen von `export_100style.py` als Sammlung für die Schicht aus Clips der Bibliothek (`nbCreateMotionBase`), mit `--mirror` jede dazu gespiegelt; `nebenan_gait_check --match` steuert die Figur dann über diese Sammlung statt über den berechneten Gang |
| `mimic_match.py` | das Rezept `examples/experiments/mimic/mlp.py` von ProtoMotions unverändert, aber mit einer Auswertung so streng wie die Bibliothek: verloren, wo ein Körper mehr als 0,5 m daneben liegt, über bis zu 60 s; für `--experiment-path` |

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
  Näherung, und sie ist beim Zurückholen eines gelernten Reglers in die Bibliothek zu beachten.
- **Kraft.** Jedes Scharnier trägt das größte Drehmoment, das seine Motoren in der Bibliothek haben
  (`nbFigureMotors::maxTorque` mal `nbBoneDef::strength`), als `actuatorfrcrange`, wo ProtoMotions es liest, und als
  Motor.
- **Höhe.** Die Wurzel steht 0,98 m über dem Boden, so hoch, dass die Sohlen mit gestreckten Beinen aufstehen. Die
  Standhöhe der Bibliothek ist 0,96 m, ihre Figur steht mit leicht gebeugten Knien.

Was in `nebenan.py` steht, gehört dem Trainer und nicht der Bibliothek: wie steif und wie gedämpft seine Motoren ein
Gelenk halten, nach Körperteil so, wie ProtoMotions es für seinen SMPL-Körper hat (Beine 800 und 80, Rumpf 1000 und
100, Hals, Kopf und Arme 500 und 50, Hände 300 und 30), dieselbe Zusatzträgheit 0,02 an jedem Gelenk, und 30
Entscheidungen je Sekunde, jeder zweite Schritt der Bibliothek. Die Datei folgt `protomotions/robot_configs/smpl.py`
von ProtoMotions (NVIDIA, Apache-2.0), Herkunft und Änderungen stehen in ihrem Kopf; diese Werte bleiben in diesem
Ordner und kommen nicht in die Bibliothek.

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
- **Der Takt ist der des Spiels**: 60 Schritte je Sekunde mit 4 Teilschritten, der Regler mit 30.

**Bauen**, aus dem Wurzelordner des Repos:

```
cmake -S . -B build-sim -DNEBENAN_PROTOMOTIONS_SIM=ON -DNEBENAN_TESTS=OFF -DNEBENAN_BENCHMARK=OFF -DNEBENAN_DEMO=OFF
cmake --build build-sim --config Release --target nebenan_sim nebenan_sim_check
```

Das gibt `build-sim/bin/libnebenan_sim.so` unter Linux und `build-sim\bin\Release\nebenan_sim.dll` unter Windows, und
daneben `nebenan_sim_check`, das die Bibliothek ohne Python prüft. Die Datei gehört neben `sim/run.py`, oder ihr Pfad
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
- **Dinge in der Szene, Projektile, die treffen, Drehmomente als Aktionen** und die veränderte Reibung und Masse der
  Domain Randomization. Stöße auf die Figur gibt es.
- **Reibung der Figur.** Ihre Formen haben die Reibung der Bibliothek, nicht `default_robot_friction` aus der
  Konfiguration von ProtoMotions.
- **Die Federn.** Die Werte in `nebenan.py` sind die des SMPL-Körpers von ProtoMotions, Dämpfung ein Zehntel der
  Steifigkeit. Für die Figur sind das Dämpfungsmaße von 6 bis 9,4; die Motoren des Spiels haben 1. Was besser
  trainiert, ist offen.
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
Bewegung eine Entscheidung voraus. Die Geschwindigkeiten des Ziels kommen aus dem Unterschied zur Pose ein Update davor.
Wie weit die Figur daneben liegt, misst die Bibliothek in jeder Entscheidung gegen das Ziel der Entscheidung davor
(`nbFigure_GetTrackError`). Bei einem anhaltenden Fehler über 0,5 m oder einem großen Einzelabstand
fällt die Figur als Ragdoll. Die genauen Grenzen stehen unter „Freie Steuerung mit der Korrektur aus Training 6“.
Die Figur steht wieder auf und wird danach animiert. Ein Spiel ruft dann wieder
`nbFigure_TrackAnimation`. Ebenso fällt sie, wenn der Geist seinen Boden verliert. Steuern (`nbFigure_Steer`), Clips
(`nbFigure_PlayClip`) und Gangclips (`nbFigure_SetGaitClips`) wirken auf den Geist wie sonst auf die Figur.

Die Demo zeigt es in der Szene „Spielfigur“ mit „Netz führt“ oder `--network`: Die Tasten steuern die Figur wie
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
wie der neutrale Stil allein. Ganz 100STYLE wären 100 Stile und 18,8 Stunden.

Aus Ubuntu (WSL2), mit `~/Nebenan` als diesem Repo und `~/ProtoMotions` mit seiner Umgebung `.venv`:

1. 100STYLE holen und entpacken, einmal, 1,5 GB, entpackt 3,2 GB. Ubuntu hat oft kein `unzip`, Python entpackt
   genauso. Die Stile liegen danach eine Ebene tiefer, in `~/100STYLE/100STYLE`:

```
cd ~ && wget https://zenodo.org/records/8127870/files/100STYLE.zip
mkdir -p ~/100STYLE && python3 -I -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" ~/100STYLE.zip ~/100STYLE
```

2. Exportieren. Der `python3` von Ubuntu hat kein `numpy`, der von ProtoMotions schon. Mit 12 Jobs auf 16 Kernen
   6,5 Minuten, 905 MB:

```
cd ~/Nebenan
~/ProtoMotions/.venv/bin/python -I tools/protomotions/export_100style.py --jobs=12 --styles=Neutral,Angry,Proud,Strutting,Depressed,Elated,Old,Rushed,Heavyset,Followed,CrowdAvoidance,BigSteps,ArmsBySide,HandsInPockets,ArmsBehindBack,ArmsFolded,Akimbo,BentForward,Crouched,Stiff,Tiptoe,StartStop,LeanBack,Drunk,LimpLeft,LimpRight,Swat,ShieldedLeft,ShieldedRight,Punch ~/100STYLE/100STYLE tools/protomotions/nebenan_humanoid.xml ~/corpus4/npz
```

3. Für ProtoMotions packen, 805 MB:

```
cd ~/ProtoMotions && source .venv/bin/activate
python ~/Nebenan/tools/protomotions/to_proto.py protomotions/data/assets/mjcf/nebenan_humanoid.xml ~/corpus4/npz ~/corpus4/motions
python protomotions/components/motion_lib.py --motion-path ~/corpus4/motions --output-file ~/nebenan_100style_30.pt --device cpu
```

4. Probelauf, etwa eine Minute; am Ende muss `all finite: True` stehen:

```
python ~/Nebenan/tools/protomotions/sim/run.py ~/Nebenan/tools/protomotions/smoke_env.py ~/nebenan_100style_30.pt 60 nebenan examples/experiments/mimic/mlp.py 64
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
einem Clip in den nächsten. Danach eine Steuerschicht, die passende Clips nimmt und sie an Tempo, Richtung und Boden
anpasst, statt den Gang selbst zu berechnen.

## Die Schicht aus Clips: Motion Matching (Branch `motion-matching-1`)

Auf Wunsch des Nutzers am 9. Dezember 2026 („ok, bau jetzt die Steuerschicht aus Clips“): Eine gesteuerte Figur nimmt
ihre Bewegung auf Wunsch aus Aufnahmen statt aus dem berechneten Gang. `nbCreateMotionBase` liest die Sammlung, die
`export_motionbase.py` schreibt, `nbFigure_SetMotionBase` gibt sie einer gesteuerten Figur, NULL führt zurück zum
berechneten Gang. Der Code ist `src/figure_match.c`; die Idee ist die allgemein beschriebene des Motion Matching, kein
Code einer Engine.

- **Was jedes Bild trägt.** Wo beide Füße liegen und wie schnell sie gehen, wie schnell die Hüfte geht, alles im
  Rahmen des Körpers am Boden (das Becken über dem Boden, sein Weg über 7 Bilder geglättet, seine Blickrichtung über
  17); dazu, wo dieser Rahmen in 1/3, 2/3 und 1 s steht und wohin er dann blickt. Jede Gruppe ist auf ihre Streuung
  normiert und gewichtet: Füße 0,75, ihr Tempo 1, die Hüfte 1, die Orte 1, die Blickrichtungen 1,5. Gesucht wird nur
  in Bildern, auf die noch eine Sekunde folgt.
- **Die Suche** läuft alle 0,1 s, und sofort, wenn sich das gesteuerte Tempo um mehr als 0,5 m/s ändert oder die
  Bewegung endet: über alle Bilder der Reihe nach, das laufende zuerst, Gleichstand zum ersten, also deterministisch.
  Bilder derselben Bewegung bis 0,2 s um das laufende herum zählen nicht, dort ist Weiterspielen besser. Die Zukunft,
  die die Steuerung will, ist eine kritisch gedämpfte Feder vom Tempo zum gesteuerten, Halbwertszeit 0,27 s, die
  Blickrichtung 0,2 s.
- **Der Wechsel.** Wo ein anderes Bild gewinnt, spielt die Figur dort weiter, und der Unterschied der beiden Posen samt
  Drehgeschwindigkeiten klingt als gedämpfte Feder mit Halbwertszeit 0,1 s ab (Inertialisierung); ebenso aus der Pose,
  die die Figur beim Start hat, etwa nach dem Aufstehen. Seit dem Nachtraining (siehe unten) auch der Unterschied, wie
  schnell die beiden Bilder über den Boden gehen und drehen, mit Halbwertszeit 0,2 s, und beim Start der Unterschied zum
  Tempo, das die Figur hatte: Vorher nahm sie mit dem neuen Bild sofort dessen Tempo an, aus dem Stand etwa 1,8 m/s in
  einem Update. Ein Unterschied von 1,8 m/s klingt jetzt mit höchstens 4,6 m/s² ab.
- **Nicht schneller als die Aufnahmen.** Will die Steuerung schneller, als irgendeine Aufnahme eine Sekunde lang geht,
  geht die Figur so schnell wie die schnellste, beim neutralen Stil 1,95 m/s; die Sammlung rechnet das beim Laden aus.
  Vorher suchte sie bei 3,5 m/s die schnellsten Bilder, die es gibt, und das sind die härtesten Antritte nach einer
  Wende.
- **Kein Rutschen.** Die Figur geht so über den Boden, wie die Aufnahme ihr Becken bewegt. Nicht die Figur wird zum Weg
  der Steuerung gezogen, sondern der Weg bleibt höchstens 0,5 m vor der Figur; bleibt sie zurück, nimmt die Suche
  schnellere Bilder. Nur ihre Blickrichtung dreht mit Halbwertszeit 0,3 s zur gesteuerten, auch im Stehen, seit dem
  dritten Nachtraining aber nie schneller als 1 rad/s zusätzlich zur Aufnahme (`NB_MATCH_TURN_SPEED`, siehe dort).
- **Die Grenzen der Gelenke.** Die Aufnahmen gehen weit über die Bereiche der Figur: im neutralen Stil die rechte Hand
  bis 97,4° (`SR`), die Füße bis 33,9°. Jedes Gelenk geht darum in seine Grenzen zurück (`nbLimitBoneRotation`, wie in
  der Fallpose). Über 64 zufällige Bewegungen von 60 s liegt danach in 2 von 230 400 Updates ein Gelenk mehr als ein
  Grad daneben, ein Unterarm beim Rennen bis 10,2° neben seiner Scharnierachse, die die Begrenzung nicht anfasst;
  vorher in 46 218.

Die Sammlung, der neutrale Stil mit allen acht Arten, 19 739 Bilder, 658 s, 6,6 MB; die Drehungen geben die Matrizen
der Dateien bis 8,9e-16 zurück:

```
~/ProtoMotions/.venv/bin/python -I tools/protomotions/export_motionbase.py ~/mm/neutral.bin ~/corpus4/npz/Neutral_*.npz
```

Der Rahmen von 1,8 m ist der von `nbMakeHumanoidBones`; eine Figur anderer Größe geht die Wege maßstäblich. Ohne Netz
geht die Figur im festen Programm 8 s lang 6,1 m, rückwärts, seitwärts und in der Kurve, wie gesteuert. Rennen geht
höchstens so schnell, wie die Aufnahmen rennen: `Neutral_FR` im Mittel 1,38 m/s, höchstens 2,02 m/s, das zufällige
Programm will bis 3,5 m/s.

**Gemessen mit Training 4** (Epoche 6000), `nebenan_gait_check --match neutral.bin --track`: das feste Programm mit 0,8
und 1,4, 0,8 und 1,8 sowie 0,6 und 1,1 m/s, und 36 zufällige Bewegungen von 30 s, 12 je Saat 2, 3 und 4, mit Sturz,
Aufstehen und wieder Folgen:

| | Stürze, festes Programm, 3 Läufe | Stürze, 36 zufällige | davon ohne Sturz |
| --- | ---: | ---: | ---: |
| berechneter Gang, drittes Training | | 96 | |
| berechneter Gang, Training 4 | | 141 | |
| Schicht, zur Steuerung gezogen (bis halb so weit wie die Aufnahme geht, höchstens 15 cm daneben) | 3 | 91 | 2 |
| Schicht, nicht gezogen | 1 | 64 | 3 |
| Schicht, nicht gezogen, der Weg höchstens 0,5 m vor der Figur | 1 | 56 | 5 |
| dazu die Gelenke in ihren Grenzen, so gebaut | 1 | 58 | 5 |

Die Schicht halbiert also die Stürze des Netzes. Ohne Gewinn blieben, auf Saat 2 allein mit 29 Stürzen der ersten
Fassung verglichen: die Überblendung mit 0,05 oder 0,2 s (31, 35), die Suche alle 0,2 s (31), das Tempo der Steuerung
mit 0,4 s (29), ein Mindestgewinn vor jedem Wechsel (21 bis 33), das Tempo der Wurzel nach einem Wechsel weich
übergeblendet (25); über alle drei Sätze die Hüfte oder das Tempo der Füße doppelt oder vierfach gewichtet (64 bis
82), jede Aufnahme zusätzlich gespiegelt (68; die Figur ist spiegelgleich, `--mirror` prüft das an jedem siebten Bild
auf 1e-5 m) und die Epoche 8000 statt 6000 (74 statt 64). Die Stürze fallen fast alle auf Übergänge: Spielt die
Schicht die Rennaufnahme ohne Suche durch, folgt das Netz ihr 39 s lang ohne Sturz; Wechsel zwischen Aufnahmen hat es
nie gelernt.

### Nachtraining auf der Schicht (`nebenan_mimic_match`)

Also lernt das Netz die Wechsel: auf dem, was die Schicht ohne Netz ausgibt, wie es die Figur dann führen soll, dazu
weiter auf den 30 Stilen, damit es sie nicht vergisst. Training 4 lief bis Epoche 8860 und kam seit etwa 3000 nicht
mehr weiter; es wurde angehalten, das Nachtraining beginnt von seinem letzten Checkpoint.

Die Bewegungen der Schicht, zufällig gesteuert wie im Vortest, aber mit anderen Saaten: 64 von 60 s mit Saat 21 und 96
von 60 s mit Saat 22, zusammen 160 Bewegungen, 2 h 40 min. Gehen, Rennen, seitwärts und Drehen im Stand wechseln, jede
Bewegung hat also viele Wechsel zwischen Aufnahmen: zusammen 22 min Stehen und Drehen, 48 min Gehen, 34 min Rennen und
41 min seitwärts. Die Gelenke sind schon in ihren Grenzen; in 6 von 576 000 Updates liegt eines mehr als ein Grad
daneben, alle beim Rennen, ein Unterarm bis 10,2° neben seiner Scharnierachse.

```
nebenan_gait_check ~/corpus5/bin2 --match ~/mm/neutral.bin --corpus 64 60 21
nebenan_gait_check ~/corpus5/bin3 --match ~/mm/neutral.bin --corpus 96 60 22
cd ~/ProtoMotions && source .venv/bin/activate
X=protomotions/data/assets/mjcf/nebenan_humanoid.xml
python -I ~/Nebenan/tools/protomotions/export_gait.py $X ~/corpus5/bin2 ~/corpus5/npz        # ebenso bin3 nach npz3
python ~/Nebenan/tools/protomotions/to_proto.py $X ~/corpus5/npz ~/corpus5/motions
python protomotions/components/motion_lib.py --motion-path ~/corpus5/motions --output-file ~/corpus5/library_match.pt --device cpu
python ~/Nebenan/tools/protomotions/merge_motions.py ~/nebenan_100style_match.pt ~/nebenan_100style_30.pt \
    ~/corpus5/library_match.pt ~/corpus5/library_match3.pt
NEBENAN_SIM_LIBRARY=~/nebenan_train_self/libnebenan_sim.so python ~/Nebenan/tools/protomotions/sim/run.py \
    protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
    --experiment-path examples/experiments/mimic/mlp.py --experiment-name nebenan_mimic_match \
    --checkpoint results/nebenan_mimic_style/last.ckpt --motion-file ~/nebenan_100style_match.pt \
    --num-envs 1024 --batch-size 4096 --headless true
```

Die 400 Bewegungen, 240 der Stile und 160 der Schicht, sind 1,2 GB groß. Gestartet am 9. Dezember 2026 um 7:36,
etwa 1000 Epochen in 70 min. Die Auswertung von ProtoMotions, verlorene Bewegungen der Schicht und der Stile:

| Epoche | 1 | 200 | 400 | 600 | 800 | 1000 | 1200 | 1400 | 1600 | 1800 | 2000 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Schicht, von 160 | 120 | 70 | 75 | 79 | 44 | 42 | 43 | 40 | 18 | 22 | 23 |
| Stile, von 240 | 4 | 1 | 0 | 1 | 2 | 2 | 2 | 3 | 1 | 3 | 1 |

**Der Vortest** wie oben, mit der Schicht `neutral.bin`, Stürze je Art Drehen, Gehen, Rennen und seitwärts in den
Sätzen 2, 3 und 4; dazu die vier ungesehenen Stile wie bei Training 4, je 30 s:

| Netz | Stürze, festes Programm | Stürze, 36 zufällige | davon ohne Sturz | je Art | ungesehen ganz gehalten | im Mittel daneben |
| --- | ---: | ---: | ---: | --- | ---: | ---: |
| Training 4 | 1 | 58 | 5 | | 32 von 32 | 0,304 m |
| Nachtraining, Epoche 1000 | 0 | 38 | 14 | 1/4/3/0, 1/6/4/5, 2/6/4/2 | 32 von 32 | 0,291 m |
| Nachtraining, Epoche 2000 | 0 | 37 | 10 | 1/5/4/0, 1/7/4/2, 2/5/4/2 | 32 von 32 | 0,301 m |

Von 1000 auf 2000 Epochen kaum ein Gewinn, obwohl ProtoMotions bei 2000 nur noch 23 der 160 Bewegungen der Schicht
verloren meldete. **Die Auswertung von ProtoMotions ist milder als die Bibliothek:** Sie spielt jede Bewegung nur 600
Schritte, 20 s, und zählt sie erst als verloren, wo die Körper im Mittel mehr als 0,5 m neben der Bewegung liegen
(`mimic_tracking_benchmark`); das Training dagegen bricht ab, wo ein einziger Körper so weit daneben liegt, und so fällt
die Figur der Bibliothek. Von den ersten 12 Bewegungen der Saat 21, auf denen das Netz gelernt hat, zählte ProtoMotions
eine als verloren, in der Bibliothek fiel die Figur in allen zwölf, 31-mal in 12 min. Auswendig gelernt hatte das Netz
sie also nicht, es hielt sie nur nie. Und weil ProtoMotions nach dieser Auswertung gewichtet, welche Bewegungen das
Training nimmt, übte es fast nur die 20, die es für verloren hielt.

**Wo die Figur fiel**, gemeldet an jedem Sturz der 36 zufälligen Bewegungen mit Epoche 2000: alle 37 höchstens 0,47 s
nach einem Wechsel (das allein sagt wenig, die Schicht wechselt etwa dreimal in der Sekunde, siehe unten beim dritten
Nachtraining), 11 davon in `Neutral_FR` zwischen 1,7 und 2,7 s, weitere in `Neutral_FR` um 51 bis 54 s und in
`Neutral_BR` um 16 bis 19 s. Dort wendet die Läuferin am Rand der Aufnahmefläche fast im Stand, mit bis zu 200°/s, und
läuft mit 5 bis 6 m/s² auf 2,18 m/s an, die schnellsten Bilder der Sammlung. Und die Schicht ließ die Figur mit dem
neuen Bild sofort dessen Tempo annehmen: Über 12 Bewegungen ohne Netz beschleunigte das Becken in einem Hundertstel der
Updates mit mehr als 20,3 m/s², höchstens mit 70. Mit dem weichen Tempo und der Grenze bei der schnellsten Aufnahme (siehe
oben) sind es 11,9 und 23, und im festen Programm geht die Figur 8 s lang wie vorher 6,15 m. Das Netz der Epoche 2000,
auf den Sprüngen gelernt, fällt auf der neuen Schicht nicht seltener (41 Stürze, 9 ohne Sturz); es muss sie neu lernen.

### Zweites Nachtraining (`nebenan_mimic_match2`)

Die 160 Bewegungen noch einmal, mit denselben Saaten, auf der neuen Schicht; kein Update liegt mehr als ein Grad über
einer Grenze. Und eine Auswertung so streng wie die Bibliothek, `mimic_match.py`: das Rezept `mimic/mlp.py` von
ProtoMotions unverändert, aber verloren ist eine Bewegung, wo ein Körper mehr als 0,5 m daneben liegt, und gespielt wird
sie bis 60 s. Damit übt das Training die Bewegungen, an denen die Figur in der Bibliothek fällt. Warmstart vom
Checkpoint der Epoche 2600 des ersten Nachtrainings:

```
nebenan_gait_check ~/corpus6/bin2 --match ~/mm/neutral.bin --corpus 64 60 21      # ebenso bin3: 96 60 22
# export_gait.py, to_proto.py, motion_lib.py und merge_motions.py wie oben, nach ~/nebenan_100style_match2.pt
NEBENAN_SIM_LIBRARY=~/nebenan_train_self/libnebenan_sim.so python ~/Nebenan/tools/protomotions/sim/run.py \
    protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
    --experiment-path ~/Nebenan/tools/protomotions/mimic_match.py --experiment-name nebenan_mimic_match2 \
    --checkpoint results/nebenan_mimic_match/last.ckpt --motion-file ~/nebenan_100style_match2.pt \
    --num-envs 1024 --batch-size 4096 --headless true
```

Gestartet am 9. Dezember 2026 um 10:50, etwa 1000 Epochen in 75 min. Die strenge Auswertung, verlorene Bewegungen der
Schicht und der Stile (Epoche 1 noch mit dem Netz der Epoche 2600 des ersten Nachtrainings):

| Epoche | 1 | 200 | 400 | 600 | 800 | 1000 | 1200 | 1400 | 1600 | 1800 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Schicht, von 160 | 126 | 99 | 101 | 79 | 77 | 70 | 70 | 78 | 69 | 56 |
| Stile, von 240 | 12 | 7 | 11 | 11 | 7 | 15 | 11 | 5 | 9 | 8 |

Der Vortest auf der neuen Schicht, wie oben:

| Netz | Stürze, festes Programm | Stürze, 36 zufällige | davon ohne Sturz | je Art | ungesehen ganz gehalten | im Mittel daneben |
| --- | ---: | ---: | ---: | --- | ---: | ---: |
| Nachtraining, Epoche 2000 | 0 | 41 | 9 | | 32 von 32 | 0,301 m |
| Zweites Nachtraining, Epoche 1000 | 0 | 23 | 16 | 1/3/2/2, 0/4/2/1, 1/5/1/1 | 31 von 32 | 0,317 m |
| Zweites Nachtraining, Epoche 2000 | 0 | 27 | 16 | 2/4/1/1, 1/7/0/2, 1/3/4/1 | 31 von 32 | 0,314 m |

Die Stürze fast halbiert, die ungesehenen Stile etwas schlechter: Bei Epoche 1000 verliert das Netz `Zombie_BW` nach
12,3 s, bei 2000 `OnPhoneLeft_SR` nach 3,2 s. Wo die Figur noch fällt, sagt `nebenan_gait_check … --track NETZ
--falls`, an jedem Sturz mit der Aufnahme davor und danach: Alle 23 Stürze der Epoche 1000 kommen höchstens 0,53 s nach
einem Wechsel, 5 davon in `Neutral_FR` zwischen 1,7 und 2,7 s, dem Antritt nach der Wende, weitere je ein bis zwei am
Anfang anderer Aufnahmen und in `Neutral_FW` um 110 s; bei Epoche 2000 ebenso. Dass sie nach einem Wechsel kommen, ist
aber Zufall: Die Schicht wechselt etwa dreimal in der Sekunde, und seltenere Wechsel änderten nichts, siehe unten beim
dritten Nachtraining.

**Auswendig statt allgemein.** Von Epoche 1000 auf 2000 verliert das Netz in der strengen Auswertung 56 statt 70 seiner
160 Bewegungen, im Vortest aber nicht weniger. Mit den Saaten 5, 6 und 7 dazu, 72 Bewegungen von 30 s:

| Netz | Stürze, 72 zufällige | davon ohne Sturz |
| --- | ---: | ---: |
| Nachtraining, Epoche 2000 | 87 | 13 |
| Zweites Nachtraining, Epoche 1000 | 49 | 32 |
| Zweites Nachtraining, Epoche 2000 | 58 | 27 |

Das Netz lernt also seine 160 Bewegungen, aber neue Steuerungen nicht besser.

### Drittes Nachtraining (`nebenan_mimic_match3`)

Darum 160 Bewegungen der Schicht mehr, mit den Saaten 23 (96 von 60 s) und 24 (64 von 60 s), aufgenommen wie die
ersten 160: Die erste Bewegung der Saat 21 nimmt das Werkzeug von heute bitgleich auf. Zusammen 560 Bewegungen, 240 der
Stile und 320 der Schicht, 10 h 45 min, 1,6 GB. Warmstart vom letzten Checkpoint des zweiten Nachtrainings, etwa Epoche
2300:

```
nebenan_gait_check ~/corpus7/bin4 --match ~/mm/neutral.bin --corpus 96 60 23      # ebenso bin5: 64 60 24
# export_gait.py, to_proto.py und motion_lib.py wie oben, dann:
python ~/Nebenan/tools/protomotions/merge_motions.py ~/nebenan_100style_match3.pt ~/nebenan_100style_30.pt \
    ~/corpus6/library_match2.pt ~/corpus6/library_match3.pt ~/corpus7/library_match4.pt ~/corpus7/library_match5.pt
NEBENAN_SIM_LIBRARY=~/nebenan_train_self/libnebenan_sim.so python ~/Nebenan/tools/protomotions/sim/run.py \
    protomotions/train_agent.py --robot-name nebenan --simulator nebenan \
    --experiment-path ~/Nebenan/tools/protomotions/mimic_match.py --experiment-name nebenan_mimic_match3 \
    --checkpoint results/nebenan_mimic_match2/last.ckpt --motion-file ~/nebenan_100style_match3.pt \
    --num-envs 1024 --batch-size 4096 --headless true
```

Gestartet am 9. Dezember 2026 um 13:45, etwa 1000 Epochen in 72 min. Um 20:36 bei Epoche 5689 von außen angehalten
(`KeyboardInterrupt`, kein NaN); die Checkpoints bis Epoche 5000 sind da. Die strenge Auswertung, verlorene Bewegungen
der Schicht und der Stile:

| Epoche | 1 | 1000 | 2000 | 3000 | 4000 | 5000 | 5200 | 5600 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Schicht, von 320 | 101 | 116 | 84 | 67 | 40 | 31 | 26 | 49 |
| Stile, von 240 | 8 | 13 | 9 | 12 | 6 | 9 | 5 | 3 |

Der Vortest mit den Saaten 2 bis 7, 72 Bewegungen von 30 s, und die vier ungesehenen Stile:

| Netz | Stürze, 72 zufällige | davon ohne Sturz | ungesehen ganz gehalten | im Mittel daneben |
| --- | ---: | ---: | ---: | ---: |
| Zweites Nachtraining, Epoche 1000 | 49 | 32 | 31 von 32 | 0,317 m |
| Drittes Nachtraining, Epoche 1000 | 52 | 32 | 32 von 32 | 0,315 m |
| Drittes Nachtraining, Epoche 3000 | 36 | 41 | 28 von 32 | 0,346 m |
| Drittes Nachtraining, Epoche 5000 | 32 | 46 | 31 von 32 | 0,324 m |

Mit doppelt so vielen Bewegungen lernt das Netz die Schicht also langsamer, aber es lernt sie, ohne wie das zweite
Nachtraining nur auswendig zu lernen: Von Epoche 1000 auf 5000 fällt die Figur auf neuen Steuerungen 32- statt 52-mal.

**Seltenere Wechsel helfen nicht.** Die Schicht wechselt etwa dreimal in der Sekunde die Aufnahme, und so kommt jeder
Sturz kurz nach einem Wechsel; dass die Stürze oben alle höchstens eine halbe Sekunde nach einem kamen, sagt darum
nichts. Probiert mit Epoche 1000: Das laufende Bild gewinnt, solange kein anderes um 10, 20 oder 40 % besser passt. Die
Figur fiel 50-, 50- und 48-mal statt 52-mal.

**Die meisten Stürze sind keine.** Mit Epoche 1000 auf den Saaten 2 bis 4, bei jedem der 22 Stürze der Knochen, der
über die Grenze ging, und das Becken: 20-mal ein Fuß oder Schienbein, 13-mal rechts, 7-mal links, zweimal ein Arm. Das
Becken lag dabei 0,17 bis 0,47 m neben dem des Geists, im Median 0,36 m, und kaum tiefer als dort. Die Figur stand also;
sie war nur ihrem Geist davongelaufen, der frei mit seinen Aufnahmen weitergeht, und ein Schritt daneben brachte einen
Fuß über die Grenze von 0,5 m. Eine Sekunde vor dem Sturz lag der fernste Knochen meist 0,2 bis 0,3 m daneben, wie im
Mittel, und in der letzten Viertelsekunde wuchs der Abstand über 0,5 m.

**Der Geist geht der Figur nach.** Seit diesem Stand zieht die Bibliothek den Geist einer Figur, die ihrer Animation auf
Aufnahmen folgt, über den Boden zu ihren Knochen: um den Abstand des Beckens von dort, wohin die Entscheidung davor es
schickte, gemessen bei jeder Entscheidung, mit einer Halbwertszeit (`NB_TRACK_PULL` in `src/figure.c`). Das Ziel folgt
dem Körper, wie bei DReCon (Bergamin et al., 2019). Ausprobiert mit Epoche 1000, ohne neues Training; dazu wie schnell
die Füße der Figur über den Boden gehen, wo sie aufsetzen (`skate_bin.py` über die aufgenommenen Bewegungen):

| Halbwertszeit | Stürze, 72 zufällige | davon ohne Sturz | Füße unten, Median | 90 % | 99 % |
| --- | ---: | ---: | ---: | ---: | ---: |
| ohne Zug | 52 | 32 | 0,052 m/s | 0,270 m/s | 1,052 m/s |
| 1 s | 36 | 41 | | | |
| 0,5 s | 28 | 48 | | | |
| 0,25 s | 17 | 58 | 0,054 m/s | 0,275 m/s | 0,897 m/s |
| 0,1 s | 15 | 57 | 0,060 m/s | 0,282 m/s | 0,974 m/s |
| 0,05 s | 32 | 45 | 0,075 m/s | 0,309 m/s | 1,230 m/s |

Die Bibliothek nimmt 0,25 s: kaum mehr Stürze als mit 0,1 s, und die Füße rutschen nicht mehr als ohne Zug. Gebaut
gibt sie für Epoche 1000 dieselben Zahlen bitgleich wieder; mit Epoche 5000:

| Netz, mit dem Zug | Stürze, 72 zufällige | davon ohne Sturz | je Saat Drehen/Gehen/Rennen/seitwärts | Füße unten, Median | 99 % |
| --- | ---: | ---: | --- | ---: | ---: |
| Drittes Nachtraining, Epoche 1000 | 17 | 58 | 1/2/1/0, 0/1/0/0, 0/0/0/0, 4/2/0/0, 3/1/0/0, 2/0/0/0 | 0,054 m/s | 0,897 m/s |
| Drittes Nachtraining, Epoche 5000 | 12 | 60 | 1/1/1/1, 0/0/0/0, 1/0/0/0, 2/0/1/1, 3/0/0/0, 0/0/0/0 | 0,052 m/s | 1,028 m/s |

Ein Sturz in 3 min statt alle 19 s wie mit Training 4 auf der Schicht (58 Stürze in 36 Bewegungen). Die Stürze, die
bleiben, kommen meist beim Drehen im Stand, 7 der 12. Die ungesehenen Stile spielt `nebenan_track_check` als Bewegung,
ohne Geist; für sie ändert der Zug nichts.

**Nicht schneller drehen, als die Aufnahme dreht.** `--falls` mit Epoche 5000 und dem Zug: 8 der 12 Stürze kamen im
Stehen nach einem großen Wechsel der Blickrichtung, und fast immer spielte dabei `Neutral_FR` um 53 bis 59 s, die
Wende der Läuferin am Rand der Aufnahmefläche, oder der Weg aus ihr in `Neutral_BR` und `Neutral_FW`. Dazu drehte die
Schicht die Figur auf die gesteuerte Blickrichtung zu, mit Halbwertszeit 0,3 s und ohne Grenze. Gemessen ohne Netz
(`nebenan_gait_check … --match … --turns`), eine Drehung im Stand um 170°: auf 10° heran nach 0,62 s, mit bis zu
400°/s, die Füße am Boden. So dreht sich kein Mensch auf der Stelle. Seitdem dreht die Schicht die Figur
höchstens mit 1 rad/s zusätzlich zur Aufnahme (`NB_MATCH_TURN_SPEED`), den Rest der Drehung holt die Suche aus Bildern,
die drehen:

| Grenze der Zusatzdrehung | 170° im Stand, auf 10° heran | schnellste Drehung | Stürze, 72 zufällige, Epoche 5000 mit Zug | davon ohne Sturz |
| --- | ---: | ---: | ---: | ---: |
| keine | 0,62 bis 0,65 s | 400°/s | 12 | 60 |
| 3 rad/s | | | 7 | 65 |
| 2 rad/s | 0,68 bis 0,78 s | 302°/s | 6 | 66 |
| 1 rad/s | 0,83 bis 0,98 s | 239°/s | 6 | 66 |
| 0,5 rad/s | 0,90 bis 1,13 s | 234°/s | | |

Mit 1 rad/s kommt mehr der Drehung aus der Aufnahme, bei ebenso wenigen Stürzen. Ein Unit-Test dreht eine Figur auf
den ausgedachten Bewegungen, die selbst nicht drehen, um 170° und prüft die Grenze. Gebaut, mit Zug und Grenze:

| Netz, mit Zug und Grenze | Stürze, 72 zufällige | davon ohne Sturz | je Saat Drehen/Gehen/Rennen/seitwärts | Füße unten, Median | 99 % | ungesehen ganz gehalten |
| --- | ---: | ---: | --- | ---: | ---: | ---: |
| Drittes Nachtraining, Epoche 1000 | 3 | 70 | 0/0/1/0, 0/0/0/0, 0/0/0/0, 0/1/1/0, 0/0/0/0, 0/0/0/0 | 0,053 m/s | 0,886 m/s | 32 von 32 |
| Drittes Nachtraining, Epoche 5000 | 6 | 66 | 0/1/0/1, 0/0/0/0, 0/0/2/0, 0/0/0/0, 1/1/0/0, 0/0/0/0 | 0,055 m/s | 1,027 m/s | 31 von 32 |

Mit dem Netz der Epoche 1000 fällt die Figur auf der Schicht einmal in 12 min, von 58 Stürzen in 18 min mit Training
4 auf 3 in 36 min. Bei so wenigen Stürzen ist der Unterschied zwischen den Epochen Zufall.

Weiter seit dem 9. Dezember 2026 um 20:56 als `nebenan_mimic_match3b`, Warmstart vom letzten Checkpoint, sonst wie
oben.

### Aufnahmen mit Rückkopplung und Links-rechts-Spiegelung verfolgen

Das Profil für das Netz aus den Epochen 1000, 3000 und 5000 von `nebenan_mimic_match3` verwendet zwei
Auswertungen pro Entscheidung. Das Netz sieht die aktuelle Figur, die Referenz und die vorherige Aktion
auch links-rechts gespiegelt. Die Steuerung spiegelt die zweite Ausgabe zurück und mittelt beide Aktionen.
Eine begrenzte Korrektur der Gelenkziele hilft bei kleinen Abweichungen. Sie wird schwächer, wenn die
aktuelle oder über drei Entscheidungen vorausgeschätzte Abweichung wächst.

Vom Projektverzeichnis aus erzeugt dieser Aufruf das Demo-Profil aus dem bisherigen Export.

```sh
python tools/protomotions/prepare_tracking_profile.py Tracking-Demo/protomotions/tracker.bin Tracking-Demo/Aufnahme/tracker.bin
```

Das Profil wird über `nbCreateTracker` geladen und über `nbFigure_TrackMotion` angewandt.
`nbFigure_GetTargetTransforms` liefert bei einer Aufnahme deren interpolierte Weltpose zur aktuellen
Physikzeit. Szene 8 zeichnet sie als goldene Linien über die Figur. Bei freier Steuerung ergänzt eine
Hand- und Fußkorrektur die einzelne Netzentscheidung.

Das Dateiformat `NBTRACK1` enthält bei Version 2 nach den Gewichten vier float32-Werte für zusätzliche
Positions- und Geschwindigkeitsverstärkung sowie die beiden Abstandsgrenzen in Metern. Darauf folgt
ein Winkelkorrekturfaktor je Knochen in Rig-Reihenfolge. Version 3 ergänzt das Mischgewicht für die
gespiegelte Entscheidung. Das Demo-Profil verwendet 0,5. Die Bibliothek prüft für die Spiegelung die
Gelenkzuordnung, Scharnierachsen und Aktionsbereiche des Humanoiden.

Version 4 ergänzt zwei float32-Werte für die Positionskorrektur an Händen und Füßen. Die Faktoren
betragen im Demo-Profil 0,8 und 0,45. Für jede Hand und jeden Fuß ermittelt der Regler die Abweichung
von der Aufnahme. Er zieht drei Viertel der gemeinsamen Verschiebung am jeweiligen Gelenk ab.
Aus dem Hebelarm zwischen Gelenk und Endpunkt und dem verbleibenden Fehler berechnet er eine
Drehung für das Federziel im Gelenkkoordinatensystem. Ein Zusatz von 0,04 m² im Nenner begrenzt
die Verstärkung bei kurzem Hebelarm. Die zusätzliche Drehung beträgt höchstens 0,26 rad pro Gelenk.
Schulter und Ellbogen führen so die Hand, Hüfte und Knie den Fuß. Die Drehmomentgrenzen gelten weiterhin.

Die Messergebnisse für alle 32 Originale und den Vergleich mit gespiegelten Bewegungen stehen in
[den Hinweisen zur Tracking-Demo](../../Tracking-Demo/Hinweise.txt).

### Eine feste Aufnahme vor dem Abspielen kalibrieren

Die gespiegelte und die ursprüngliche Netzauswertung teilen sich beim Lesen der Gewichte jeden
Eingang einer Schicht. Beide Auswertungen behalten eigene Zwischenwerte und dieselbe
Summationsreihenfolge wie bei zwei einzelnen Durchläufen.

Für einen bereits bekannten Clip kann die Engine mehrere Rückkopplungsprofile vorab simulieren.
Der folgende Aufruf legt die für diese Aufnahme gewählte Trackerdatei an. Er benötigt Python 3
und das zum aktuellen Build gehörende Programm `nebenan_track_check`. Das Skript verwendet die
Python-Standardbibliothek.

```sh
python tools/protomotions/calibrate_recording.py --checker build/bin/nebenan_track_check Tracking-Demo/Aufnahme/tracker.bin Tracking-Demo/Aufnahme/motion.bin calibrated/tracker.bin
```

Die Windows-Demo enthält den Prüfer unter `Tracking-Demo/nebenan_track_check.exe`.
Das Skript misst die vollständige Aufnahme
und ihre Links-rechts-Spiegelung. Ein Profil kommt in die Auswahl, wenn Mittelwert und Spitze
in beiden Richtungen höchstens so groß sind wie beim Ausgangsprofil. Unter diesen Profilen gewinnt
die kleinste Spitze über beide Richtungen. Bei Gleichstand entscheidet die Summe der Mittelwerte.
Die Ausgabe listet alle Messwerte in Zentimetern. Das Schreiben der ausgewählten Datei erfolgt erst
nach erfolgreichem Abschluss. Für die Wiedergabe gehören `tracker.bin` und die zugehörige
`motion.bin` in dasselbe Aufnahmeverzeichnis.

Mit `nebenan_track_check --score tracker.bin motion.bin` gibt ein einzelner Simulationslauf
`mean` und `peak` als JSON in Metern aus. Der Mittelwert umfasst alle 19 Knochen, alle zwei
Physikschritte einschließlich des Startbildes. Die Spitze umfasst jeden Physikschritt bei 60 Hz.

### Mit weiteren Netzen vergleichen

Mit `--candidate` lässt sich ein vollständiger Tracker einschließlich seiner eigenen Parameter
prüfen. Das folgende Beispiel simuliert die Demo-Drehung und ihre Spiegelung.

```sh
python tools/protomotions/calibrate_recording.py --checker Tracking-Demo/nebenan_track_check.exe --candidate Tracking-Demo/Drehung/tracker.bin Tracking-Demo/Aufnahme/tracker.bin Tracking-Demo/Drehung/motion.bin calibrated/tracker.bin
```

Zuerst gewinnt eines der sieben Profile. Danach muss jeder zusätzliche Tracker dessen Mittelwert
und Spitze im Original und in der Spiegelung erreichen oder unterbieten. Mehrere
`--candidate`-Argumente verwenden alle denselben Vergleichswert. Die Auswahl folgt derselben
Rangfolge wie bei der Profilwahl. Bei vollständigem Gleichstand gewinnt der frühere Eintrag.
Die gewählte Datei enthält das gesamte Netz. Die Wiedergabe benötigt einen Tracker pro Aufnahme.

Das Trainingsrezept stammt aus [training-6, Commit 207c33d](https://github.com/Holz231/Nebenan/commit/207c33d83de3c2732c87809b19f7a5998e0d97f0).
Der Tracker in `Drehung` verwendet lokale Exporte aus `nebenan_mimic_t6`, Epochen 200 und 250.
Gewichte, Bias und Eingabemittel sind jeweils das arithmetische Mittel. Für die Streuung je Eingang
gilt `sqrt((s1² + s2²) / 2 + (m1 - m2)² / 4)` mit den exportierten Standardabweichungen s und
Mittelwerten m. Das V4-Profil verwendet 2,45 und 0,23 für Position und Geschwindigkeit.
Die Korrektur klingt zwischen 0,17 und 0,43 m ab. Die Gelenkfaktoren betragen 0 am Becken,
0,15 für Rumpf und Kopf, 0,78 für die Arme und 0,26 für die Beine. Das Spiegelgewicht ist 0,5,
die Korrekturfaktoren für Hände und Füße sind 1,10 und 0,55.

### Den bisherigen Gewinner weiter verbessern

Die Optionen `--refine` und `--refine-with` starten einen zusätzlichen Vergleich nach der bisherigen
Auswahl. Dieser Aufruf reproduziert die Rückwärts-Demo mit dem Windows-Prüfer.

```sh
python tools/protomotions/calibrate_recording.py --checker Tracking-Demo/nebenan_track_check.exe --candidate Tracking-Demo/Drehung/tracker.bin --refine --refine-with Tracking-Demo/Zombie/tracker.bin Tracking-Demo/Aufnahme/tracker.bin Tracking-Demo/Rueckwaerts/motion.bin calibrated/tracker.bin
```

Der Gewinner aus Profilwahl und `--candidate` legt für die letzte Runde vier Obergrenzen fest.
Alle Varianten müssen Mittelwert und Spitze in beiden Richtungen erreichen oder unterbieten.
Die Option `--refine` erzeugt drei Varianten aus dem ursprünglichen V4-Profil.

- `velocity` verstärkt die relative lineare Geschwindigkeit aller Knochen um den Faktor 1,3.
  Dafür teilt das Skript Mittelwert und Standardabweichung dieser Eingänge durch 1,3.
  Die Korrektur wirkt auch dann, wenn die abstandsabhängige Rückkopplung nachlässt.
  Bei March_BR hilft sie. Bei Zombie_TR1 verliert diese Variante die Bewegung.
- `stride` setzt Positions- und Geschwindigkeitsverstärkung auf 1,6 und 0,26 und die Fußkorrektur auf 0,55.
- `trunk` erhöht die Gelenkkorrektur für Bauch, Rippen und unteren Brustkorb auf 0,3.

Mit `--refine-with` lassen sich in derselben Runde weitere vollständige Tracker prüfen.
Der mitgelieferte Tracker in `Zombie` stammt aus `nebenan_mimic_t6/epoch_6000.ckpt`. Die Verstärkungen
für Position und Geschwindigkeit betragen 2,65 und 0,25. Die Korrektur klingt zwischen 0,18 und
0,48 m ab. Die Korrekturfaktoren für Hände und Füße betragen 1,6 und 0,65. Die Gelenkfaktoren und
das Spiegelgewicht entsprechen dem Profil in `Drehung`. Zur Laufzeit lädt die Demo die gewählte Datei.

Im Test über 32 Aufnahmen gewann `velocity` bei March_BR, `stride` bei March_TR1 und `trunk` bei
March_FW, March_SW, March_BW und BentKnees_BR. Epoche 6000 gewann bei BentKnees_FW, Zombie_TR1,
Zombie_FW und Zombie_ID. Für die anderen 22 Clips gewann der bisherige Regler.
Die Ergebnisse der zusätzlichen Startpunkte stehen in den [Demo-Hinweisen](../../Tracking-Demo/Hinweise.txt).

### Spitzen unter 30 cm anstreben

Mit `--peak-cm 30` prüft das Skript den Gewinner zusätzlich am Ursprung der Demo.
Wie `BuildTrackScene` verschiebt es die gesamte Aufnahme um die horizontale Startposition
des Beckens und die Bodenhöhe. Die Verschiebung kann über Rundung und Bodenkontakte den
Verlauf der Simulation beeinflussen. Die Referenz und die simulierte Figur erhalten denselben
Startpunkt. Der Prüfer misst den größten Abstand jedes einzelnen Knochens bei 60 Hz.

```sh
python tools/protomotions/calibrate_recording.py --checker Tracking-Demo/nebenan_track_check.exe --candidate Tracking-Demo/Drehung/tracker.bin --refine --refine-with Tracking-Demo/Zombie/tracker.bin --peak-cm 30 Tracking-Demo/Aufnahme/tracker.bin Tracking-Demo/Rueckwaerts/motion.bin calibrated/tracker.bin
```

Erreicht oder überschreitet eine Spitze die Vorgabe, prüft das Skript vier weitere Profile.
Ein neues Profil muss in beiden Richtungen an beiden Orten strikt unter der Vorgabe bleiben.
Am ursprünglichen Aufnahmeort darf keiner der beiden Mittelwerte steigen. Entscheidend ist
die größte der vier Spitzen, bei Gleichstand die Summe der vier Mittelwerte. Einzelne kleinere
Spitzen können dabei steigen. Falls kein Profil die Vorgabe erfüllt, meldet das Skript dies und
speichert den bisherigen Gewinner. Für die Wiedergabe die zugehörige `motion.bin` neben die
ausgegebene `tracker.bin` legen.

Im Vergleich mit Commit `093006e` wechselten vier von 32 Aufnahmen das Profil. Jedes Profil
gilt jeweils für die komplette Aufnahme und ihre Spiegelung.

| Aufnahme | Profil | Spitze vorher | Spitze danach | Spitze in der Szenenmitte danach |
| --- | --- | ---: | ---: | ---: |
| March_BR | `braking` | 31,54 cm | 28,63 cm | 28,63 cm |
| March_TR1 | `pivot` | 30,92 cm | 28,26 cm | 28,26 cm |
| OnPhoneLeft_TR1 | `soft-ankles` | 31,94 cm | 28,48 cm | 29,41 cm |
| Zombie_TR1 | `arm-swing` | 29,55 cm | 28,70 cm | 28,59 cm |

Die Tabelle zeigt jeweils das Maximum aus Original und Spiegelung. Bei Zombie_TR1 war die
Spitze der zentrierten Wiedergabe von 31,54 cm ausschlaggebend. Bei OnPhoneLeft_TR1 sank die
Spitze im Original von 31,94 auf 26,47 cm und stieg gespiegelt von 28,20 auf 28,48 cm.

Über alle 64 vollständigen Läufe am Aufnahmeort sank der gleich gewichtete Mittelwert von
4,739 auf 4,733 cm. Die größte Spitze betrug dort 28,70 cm und bei den 64 zentrierten Läufen
29,41 cm. Bei zusätzlichen Neustarts am Aufnahmeort nach 15 %, 37 % und 65 % jedes Clips mit
bis zu zwölf Sekunden Laufzeit lagen die Spitzen bei 29,36, 27,54 und 29,63 cm. Diese Messungen
gelten für die geprüften Aufnahmen und Startpunkte.

### Freie Steuerung mit der Korrektur aus Training 6

Bei `nbFigure_TrackAnimation` korrigieren Schulter und Ellbogen die Hände mit Faktor 0,8,
Hüfte und Knie die Füße mit 0,45. Ein Abstand über 0,5 m löst nach 0,2 s einen Sturz aus.
Über 0,75 m an einem beliebigen Knochen oder über 0,5 m am Ankerknochen fällt die Figur sofort.
Bei der Aufnahmeprüfung zählt jeder einzelne Physikschritt für den größten Abstand.

Im Live-Test mit der neutralen Bewegungsdatenbank und dem gemittelten T5c-Netz liefen je zwölf
30-Sekunden-Folgen für die Seeds 41, 79, 89 und 101. Mit der neuen Korrektur und Sturzregel
liefen 48 von 48 Folgen ohne Sturz, zuvor 46. Der größte gemeldete Abstand stieg von 49,4 auf
50,3 cm. Die frühere Regel beendete das Tracking schon bei der ersten Überschreitung von 50 cm.
Die Sturzzahlen sind deshalb nur zusammen mit den jeweiligen Grenzen aussagekräftig.

## Offen

- **Das Training** und was dabei an Steifigkeit, Zusatzträgheit und Belohnung nachzustellen ist.
- **Knie, die unter dem Netz seitlich nachgeben.** Geführt liegt in fast jedem Update ein Knie mehr als ein Grad neben
  seiner Scharnierachse, wo `nbFigure_CheckPose` ab einem halben Grad zählt: Über vier Bewegungen von Training 4 auf
  dem berechneten Gang im Median 1,7°, in einem Zehntel der Bilder über 7°, in einem Hundertstel über 14°, höchstens
  28,5°; animiert dieselben Bewegungen 0,0°. Das Scharnier von Box3D gibt unter den Federn und dem Gewicht nach, im
  Training wie in der Bibliothek, mit jedem Netz und jeder Zielbewegung. Ein Mensch dreht das gebeugte Knie ein paar
  Grad, aber nicht so. Steifere Gelenke ändern die Physik, unter der das Netz gelernt hat.
- **Die Grenzen der Gelenke in den Aufnahmen.** `export_motion.py` meldet, wo eine Aufnahme über die Bereiche der Figur
  geht, im Gehen des neutralen Stils das rechte Fußgelenk um 6,3 Grad. ProtoMotions führt solche Bilder trotzdem als
  Ziel.
- **Zurück in die Bibliothek.** Der eigene Rechenschritt ist seit Runde 249 da, siehe „Das Netz in der Bibliothek“;
  er liest den Checkpoint über `export_tracker.py`, nicht die ONNX-Datei von ProtoMotions
  (`deployment/export_to_onnx.py`). Seit Runde 250 folgt ein Netz mit Selbstkollision allen 8 Bewegungen des
  neutralen Stils, seit Runde 251 eine Figur ihrer eigenen Animation, siehe „Der Gang der Bibliothek als Ziel“. Offen
  sind ein Netz, das dem ganzen Gang folgt, und die Messung gegen den Regler von heute. Dass ein in Newton gelerntes Netz die Figur in Box3D führen müsste, stellt sich mit dem Simulator `nebenan`
  nicht: Das Netz lernt gleich in Box3D.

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
