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

## Ohne Linux: WSL2 unter Windows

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

## Offen

- **Das Training** und was dabei an Steifigkeit, Zusatzträgheit und Belohnung nachzustellen ist.
- **Die Grenzen der Gelenke in den Aufnahmen.** `export_motion.py` meldet, wo eine Aufnahme über die Bereiche der Figur
  geht, im Gehen des neutralen Stils das rechte Fußgelenk um 6,3 Grad. ProtoMotions führt solche Bilder trotzdem als
  Ziel.
- **Zurück in die Bibliothek.** ProtoMotions schreibt das trainierte Netz als ONNX-Datei
  (`deployment/export_to_onnx.py`). Die Bibliothek braucht dafür einen eigenen kleinen Rechenschritt, deterministisch
  wie alles in ihr, hinter einem Schalter und gemessen gegen den Regler von heute. Und sie rechnet anders als die
  Simulatoren von ProtoMotions: Ob ein dort gelerntes Netz die Figur in Box3D führt, ist die eigentliche Frage dieses
  Wegs.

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
