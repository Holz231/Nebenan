# Die Figur für ProtoMotions

Der Nutzer hat am 7. Dezember 2026 entschieden, für einen gelernten Regler
[ProtoMotions](https://github.com/NVlabs/ProtoMotions) von NVIDIA zu nehmen, wie es ist (Code unter Apache-2.0), und es
nicht nachzubauen. ProtoMotions trainiert auf einer NVIDIA-Grafikkarte ein Netz, das einen Körper einer vorgegebenen
Bewegung nachführt. Von uns braucht es zwei Dinge: den Körper und die Bewegungen. Dieser Ordner liefert den Körper.
Nichts aus ProtoMotions kommt in die Bibliothek.

## Was hier liegt

| Datei | |
|---|---|
| `export_mjcf.c` | schreibt die Figur von `nbMakeHumanoidBones` als MuJoCo-Modell (MJCF), das Format, aus dem ProtoMotions seine Körper liest |
| `nebenan_humanoid.xml` | was das Werkzeug für 1,8 m und 74 kg schreibt, zum direkten Verwenden |
| `check_mjcf.py` | lädt das Modell mit MuJoCo und stellt es neben die Knochen der Bibliothek (`tools/mannequin/bones.json`) |
| `export_motion.py` | schreibt eine Bewegung aus einer BVH-Datei, wie `tools/mannequin/make_clip.py` sie liest, auf das Modell: die Lage der Wurzel, die Drehung jedes Körpers gegen seinen Elternkörper und die Winkel der 46 Scharniere, 30 Bilder je Sekunde |

Bauen und prüfen, aus dem Wurzelordner des Repos, nach einem Build der Bibliothek in `build`:

```
cc -O2 -std=gnu17 -o export_mjcf tools/protomotions/export_mjcf.c -Iinclude -Iextern/box3d/include \
  build/src/libnebenan.a build/extern/box3d/src/libbox3d.a -lm -lpthread
./export_mjcf > tools/protomotions/nebenan_humanoid.xml
pip install --target /tmp/mujoco mujoco
python3 -I tools/protomotions/check_mjcf.py /tmp/mujoco tools/protomotions/nebenan_humanoid.xml \
  tools/mannequin/bones.json
```

Die Pfade der beiden Bibliotheken hängen vom Build ab. `./export_mjcf 1.7 65` schreibt eine andere Größe und Masse.

## Wie die Figur übersetzt ist

- **Achsen.** Die Bibliothek hat y oben und z vorn, MuJoCo z oben, und ProtoMotions führt seine Körper mit x vorn. Ein
  Punkt (x, y, z) der Bibliothek ist in der Datei (z, x, y).
- **Körper.** Jeder der 19 Knochen ist ein Körper mit demselben Namen, Leerzeichen als Unterstriche (`upper_arm_left`),
  mit seiner Form (Kapsel oder Quader, der abgerundete Quader mit seinen Außenflächen), seiner Masse und seiner Reibung.
- **Gelenke.** Die Wurzel hat ein freies Gelenk. Ein Scharnier der Bibliothek (Ellbogen, Knie) ist ein Scharnier mit
  seinem Bereich. Ein Kugelgelenk ist drei Scharniere hintereinander, `_x`, `_y` und `_z` am Namen des Knochens: um die
  x- und die y-Achse seines Gelenkrahmens, das Schwenken, dann um die z-Achse, das Drehen um sich selbst. Zusammen 46
  Scharniere.
- **Grenzen.** Die drei Bereiche eines Kugelgelenks sind die der Bibliothek in diesen Richtungen. Dazwischen begrenzt
  die Bibliothek das Schwenken mit einer Viertelellipse, drei Bereiche sind ein Kasten darum: Schräg lässt die Datei
  mehr zu als die Bibliothek. Das ist eine Näherung, kein Fehler der Umrechnung, und sie ist beim Zurückholen eines
  gelernten Reglers in die Bibliothek zu beachten.
- **Motoren.** Jedes Scharnier hat einen Motor mit dem größten Drehmoment, das seine Motoren in der Bibliothek haben,
  `nbFigureMotors::maxTorque` mal `nbBoneDef::strength`. Steifigkeit und Dämpfung setzt ProtoMotions in seiner eigenen
  Konfiguration.
- **Höhe.** Die Wurzel steht 0,98 m über dem Boden, so hoch, dass die Sohlen mit gestreckten Beinen aufstehen. Die
  Standhöhe der Bibliothek ist 0,96 m, ihre Figur steht mit leicht gebeugten Knien.

## Geprüft

`check_mjcf.py` meldet für die Datei hier: 19 Körper, 46 Scharniere, 46 Motoren, 52 Freiheitsgrade, 74,000 kg. Jeder
Körper liegt in Ruhe höchstens 9,2e-9 m neben dem Knochen der Bibliothek. Die Sohlen reichen bis 0,0000 m. Knie von
-139,8 bis 5,0 Grad, Ellbogen von -5,0 bis 145,0. Losgelassen fällt das Modell eine Sekunde frei, ohne auseinander zu
fliegen. Das prüft die Datei als Körper. Dass ProtoMotions sie annimmt, ist damit nicht geprüft: Das geht nur mit
ProtoMotions selbst.

Die Bewegungen: `python3 -I tools/protomotions/export_motion.py --from=8.45 --to=11.45 --check=/tmp/mujoco
Neutral_FW.bvh tools/protomotions/nebenan_humanoid.xml walk.npz` schreibt drei Sekunden Gehen aus 100STYLE, 91 Bilder.
Mit `--check` stellt MuJoCo das Modell Bild für Bild nach den Winkeln ein: Seine Körper liegen höchstens 1,1e-15 m
neben den Knochen, wie `make_clip.py` sie hat. Achsen, Körperrahmen und die Reihenfolge der drei Scharniere eines
Kugelgelenks stimmen damit. Das Werkzeug meldet auch, wo die Aufnahme über die Bereiche der Gelenke geht: hier an zwei
Scharnieren, am weitesten `foot_right_y` mit 5,2 Grad. Was in der Datei steht, sagt der Kopf des Skripts.

## Was ProtoMotions noch braucht

Aus seiner Dokumentation (<https://nvlabs.github.io/ProtoMotions/>, Stand 7. Dezember 2026), hier noch nicht gebaut und
nicht getestet:

1. **Die Datei an ihren Platz:** `protomotions/data/assets/mjcf/nebenan_humanoid.xml`.
2. **Eine Konfiguration** `protomotions/robot_configs/nebenan.py`, der Dateiname ist der Name des Körpers
   (`--robot-name nebenan`), mit genau einer Klasse, die von `RobotConfig` erbt. Die Dokumentation rät, `g1.py` zu
   kopieren. Was für unsere Figur einzutragen ist:

   | Feld | Wert |
   |---|---|
   | `asset` | `RobotAssetConfig(asset_file_name="mjcf/nebenan_humanoid.xml", self_collisions=False)` |
   | `semantic_forward_axis_xy` | `(1.0, 0.0)` |
   | `default_root_height` | `0.98` |
   | `common_naming_to_robot_body_names` | Füße `foot_left`, `foot_right`; Hände `hand_left`, `hand_right`; Kopf `head`; Rumpf `chest` |
   | `contact_bodies` | `foot_left`, `foot_right` |
   | `trackable_bodies_subset` | `pelvis`, `head`, `foot_left`, `foot_right`, `hand_left`, `hand_right` |
   | `imu_body_name` | `pelvis` |
   | `control` | `ControlType.BUILT_IN_PD`, je Gelenk `ControlInfo(stiffness, damping, effort_limit, velocity_limit)`; `effort_limit` ist das `gear` des Motors in der Datei |
   | `control_hz` | 30, jeder zweite Schritt der Bibliothek mit 60 Hz |

3. **Die Bewegungen** als Dateien für genau diesen Körper. ProtoMotions rechnet sie aus der Lage der Wurzel und den
   Drehungen jedes Körpers gegen seinen Elternkörper (`extract_qpos_from_transforms`) und packt einen Ordner davon zu
   einer Datei (`python protomotions/components/motion_lib.py --motion-path <Ordner> --output-file <Datei>.pt`). Unser
   Teil, die Aufnahmen von 100STYLE auf die 19 Knochen umzurechnen, ist `export_motion.py`. Es fehlt das kleine Skript,
   das in der Umgebung von ProtoMotions aus diesen Dateien dessen eigene Bewegungsdateien macht, mit dessen Funktionen.
4. **Training**, auf einem Rechner mit NVIDIA-Karte:
   `python protomotions/train_agent.py --robot-name nebenan --simulator isaaclab --experiment-path
   examples/experiments/mimic/mlp.py --experiment-name nebenan_mimic --motion-file <Datei>.pt --num-envs 4096
   --batch-size 16384 --ngpu 1`; bei zu wenig Speicher rät die Dokumentation zu `--num-envs 1024`.
5. **Zurück in die Bibliothek:** ProtoMotions schreibt das trainierte Netz als ONNX-Datei
   (`deployment/export_to_onnx.py`). Die Bibliothek braucht dafür einen eigenen kleinen Rechenschritt, deterministisch
   wie alles in ihr, hinter einem Schalter und gemessen gegen den Regler von heute.
