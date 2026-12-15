# Gliederpuppe der Bibliothek

Die Demo zeichnet ihre Figuren seit `active-ragdoll-125` als Gliederpuppe nach einem Modell von Quaternius, exportiert
aus ActionForge, gemeinfrei unter CC0 1.0, siehe [LICENSE.txt](LICENSE.txt). Dieses Verzeichnis macht aus dem Modell die
Haut, die seit `active-ragdoll-127` in der Bibliothek liegt, `src/humanoid_skin.c`: Ein Spiel zeichnet seine Figuren mit
ihr, ohne eigenes Mesh, mit `nbGetHumanoidSkin` und `nbFigure_PoseSkin`, und die Demo tut dasselbe.

| Datei | |
| --- | --- |
| `actionforge_mannequin_rest_pose.glb` | das Modell in seiner Ruhepose: zwei Meshes, Körper und Gelenke, 13 744 Dreiecke, 71 Knochen, 1,83 m hoch |
| `glb.py` | liest die Datei, ohne etwas aus ihr auszuführen |
| `dump_bones.c` | schreibt die Knochen des Menschen der Bibliothek bei 1,8 m als `bones.json`: Ruhepose und Formen |
| `bones.json` | diese Knochen, Stand `active-ragdoll-126` |
| `make_skin.py` | passt das Modell an die Figur an, bindet jeden Punkt an ihre Knochen und schreibt `src/humanoid_skin.c`, die Haut von `nbGetHumanoidSkin` |
| `make_clip.py` | rechnet die erste Animation einer glTF-Datei desselben Skeletts in einen Clip für die Figur um, als C-Tabellen für `nbFigureDef::clips` oder `nbFigure_PlayClip`, seit `active-ragdoll-202` |
| `asf_amc.py` | liest das Skelett einer ASF-Datei und die Bewegung einer AMC-Datei der CMU-Datenbank, so dass `make_clip.py` sie wie eine BVH-Datei auf die Figur bringt (E16, 15. Dezember 2026) |
| `markers.py` | macht aus den Markern einer C3D-Datei von CrowdDNA die Gelenke des Skeletts von 100STYLE, so dass `make_clip.py` sie wie eine BVH-Datei auf die Figur bringt; erkennt vertauschte Namen und falsche Bilder (E16) |
| `c3dfile.py` | liest C3D-Dateien, das Format der Marker, ohne fremden Code |

Das Modell besteht aus getrennten Schalen: Oberarm, Unterarm, Hand, Fingerglieder, Oberschenkel, Wade, Fuß, Becken und
Bauch sind je eine, Kopf und Brust hängen zusammen, dazwischen liegen die violetten Schalen der Gelenke. Jede Schale
wird mit dem Knochen angepasst, an dem sie am meisten hängt: Arme und Beine so, dass ihre beiden Gelenke auf den
Gelenken der Figur liegen, Rumpf und Kopf behalten ihre Form und werden auf 1,8 m verkleinert, der Fuß wird so lang und
so hoch wie der Fuß der Physik, damit die Sohle stimmt. Die Finger sind zur Faust gekrümmt, die kleinen Gelenke der
Finger, die Hälfte aller Dreiecke, sind weggelassen. Es bleiben 3 870 Punkte und 6 352 Dreiecke je Figur, mit den beiden
Stücken auf den Schultern 4 038 und 6 592.

Die Brust der Figur liegt über denselben Hüften 3 cm weiter vorn als die des Modells. Deshalb liegt die Brust der Puppe
3 cm weiter vorn, mittig auf der Brust der Physik, und der Hals führt von ihr zum Kopf. Das Schlüsselbein dreht und
streckt sich um sein Gelenk, bis das Schultergelenk des Modells auf dem der Figur liegt. Bis Runde 125 lagen die
Schultergelenke der Figur damit noch 3,4 cm weiter vorn, 1,6 cm weiter außen und 1,6 cm tiefer als die des Modells, 41
mm daneben. Seit Runde 126 liegen die Schultergelenke der Physik an der Stelle des Modells: Das Werkzeug meldet 0,6 mm,
und das Schlüsselbein bleibt, wie das Modell es hat. Was an diesen Knochen hängt, folgt ihnen mit seinem Gewicht: die
Pfanne der Brust und der obere Rand des Oberarms. Der Rand des Oberarms liegt eine Vierteldrehung von dort, wo das
Modell ihn hat: Für ihn mischt das Werkzeug Drehung und Dehnung getrennt, er dreht um das Schultergelenk mit und sinkt
nicht in die Schulter ein. Zwischen Brust und Oberarm hat das Modell keine Schale. Ein rundes Stück in der Farbe der
Gelenke auf jeder Schulter, an der Brust, schließt die Kerbe zwischen Nacken und Schulter, `SHOULDER_PAD`.

Das Ergebnis ist ein Mesh in der Ruhepose der Figur. Jeder Punkt hat eine Bindung aus seinen Gewichten im Modell: einen
Knochen der Figur, oder eine Lage zwischen zwei Knochen, von denen einer über dem anderen liegt, in Vierteln, mit dem
Gelenk dazwischen als Drehpunkt. Die Bibliothek gibt je Bindung in jedem Bild eine Lage aus den Lagen der Knochen,
`nbFigure_PoseSkin`, die Rechnung steht in `src/skin.c`: So biegen sich die Schalen an den Gelenken wie die Haut des
Modells, ohne einen Shader, der mischt. Punkte verschiedener Schalen, die aufeinanderliegen, haben dieselbe Bindung, das
Werkzeug zählt die Ausnahmen und meldet null.

Neu erzeugen, aus dem Wurzelverzeichnis, mit einer gebauten Bibliothek:

```
cc -o dump_bones tools/mannequin/dump_bones.c -Iinclude -Iextern/box3d/include <libnebenan.a> <libbox3d.a> -lm -lpthread
./dump_bones > tools/mannequin/bones.json
python3 -I tools/mannequin/make_skin.py
```

Ändern sich die Maße des Menschen der Bibliothek, sind beide Schritte nötig, sonst passt das Mesh nicht mehr zu den
Gelenken. Der Test `FigureSkinTest` fällt, solange die Haut nicht zu den Knochen passt.

## Eine Animation als Clip

`python3 -I tools/mannequin/make_clip.py <Datei.glb> <Name> <Ausgabe.h> [Verstärkung [Dehnung]]` liest die erste
Animation einer glTF-Datei, deren Skelett die Gelenke des Modells hat (Quaternius, in T-Pose gebunden, Blick nach +z),
und schreibt sie mit 30 Bildern je Sekunde als `nbKeyframe`-Tabelle für die 19 Knochen der Figur, `<Name>Keyframes` mit
`<NAME>_KEYFRAMES` Einträgen. Ein Spiel gibt sie als `nbClipDef` an `nbFigureDef::clips`, etwa als Stand-Clip, oder an
`nbFigure_PlayClip`.

Jeder Knochen dreht, wie sein Gelenk sich aus der Bindepose dreht. Rumpf, Kopf und Füße nehmen die Bindepose als
Ruhepose der Figur; Arme und Beine zeigen wie die der Datei, und weil Ellbogen und Knie der Figur nur um eine Achse
beugen, drehen Ober- und Unterarm, Ober- und Unterschenkel um sich selbst, bis diese Achse quer zur Ebene liegt, in der
sie beugen. Die Brust der Figur hat einen Knochen mehr als das Modell, er liegt halb zwischen seinen Nachbarn. Das
Becken bewegt sich wie das der Datei, seitlich und nach vorn mit dem Verhältnis der Beinlängen, und steht so hoch, dass
die Sohlen im Mittel am Boden stehen; das Werkzeug meldet, wie weit sie darum schwanken. Finger, Zehen und
Schlüsselbeine der Datei bleiben weg.

Das letzte Schlüsselbild wird das erste, damit die Schleife nicht springt. Mit einer Verstärkung bewegt sich der Clip um
seine mittlere Pose so viel mal so weit: Becken, Rumpf, Kopf und Arme; die Füße stehen, wo sie im Mittel stehen, und die
Beine greifen neu zu ihnen. Das ist für Stand-Animationen, deren Bewegung aus der Entfernung einer Spielkamera kaum zu
sehen ist; 1 stellt nur die Füße fest. Die Tabelle der Demo ist seit Runde 204 mit 2,5, seit Runde 205 mit 4 und seit
Runde 206 mit 2,25 und halb so schnell geschrieben (`make_clip.py idle_loop.glb fightIdle fight_idle.h 2.25 2`, die
zweite Zahl lässt den Clip so viel mal so lange dauern): Aus der Kamera der Demo ist die Figur rund 200 Bildpunkte hoch,
und 9 cm Weg des Kopfes in 2,5 s waren kaum zu sehen. Geprüft in Runde 202 mit einer Stand-Animation, einem versetzten
Kampfstand: Eine stehende Figur spielt den Clip auf 0,5 Grad genau ab, die Sohlen bleiben zwischen -0,7 und 2,5 mm am
Boden. Eine gesteuerte Figur geht seit dieser Runde auch aus einem solchen Stand los, siehe „Der Gang geht von seinem
eigenen Stand aus“ in [Optimierungen.md](../../docs/Optimierungen.md). Die Tabelle dieser Animation liegt als
`demo/fight_idle.h` im Repo, die Demo gibt sie ihrer Spielfigur mit dem Haken „Kampfstand“; das Werkzeug schreibt in den
Kopf der Tabelle, was die Datei über Herkunft und Lizenz sagt. Eine fremde Animation gehört nur ins Repo, wenn ihre
Lizenz es erlaubt und ihre Quelle genannt ist, siehe `LICENSE.txt`; eigenes Material des Projekts, wie der Tritt in
`demo/kick.h`, braucht die Zustimmung des Nutzers.

Seit Runde 210 liest das Werkzeug auch BVH-Dateien, mit `bvh.py`, das nichts aus der Datei ausführt: `python3 -I
tools/mannequin/make_clip.py [--once] [--ground] <Datei.bvh> <Name> <Ausgabe.h>`. Das Skelett muss die Gelenke von SMPL
oder SMPL-X haben (`MAP_SMPL`: `pelvis`, `left_hip`, `spine1` und so weiter), in T-Pose gebunden, Blick nach +z, wie
Werkzeuge sie schreiben, die eine Bewegung aus einem Video abnehmen; die Einheit der Datei spielt keine Rolle, das
Becken bewegt sich mit dem Verhältnis der Beinlängen. `--once` schreibt einen Clip, der endet: Das letzte Schlüsselbild
bleibt, wie es ist, für `nbClipDef::loop` false. `--ground` führt die Höhe des Beckens nach der tiefsten Ecke der beiden
Sohlen, geglättet über 0,2 s, für Bewegungen, deren Höhe driftet: Beim Tritt der Demo lag die Sohle des Standbeins ohne
den Schalter zwischen 65 mm unter und 100 mm über dem Boden, mit ihm zwischen 9,5 mm darunter und 11,6 mm darüber.
Geprüft in Runde 210: Der Leser rechnet die Gelenke der Datei auf 0,0 mm so, wie die Datei daneben sie selbst nennt, und
die Tabelle der Stand-Animation entsteht Bit für Bit wie vorher. Die Tabelle des Tritts liegt als `demo/kick.h` im Repo
(`make_clip.py --once --ground motion.bvh kick kick.h`), die Demo spielt sie mit der linken Maustaste ab und lässt den
rechten Fuß treffen, siehe `nbFigure_Strike`. Seit Runde 215 schneidet `--from=<s>` und `--to=<s>` einen Teil der
Bewegung heraus und stellt ihn so, dass die Mitte zwischen den Knöcheln im Mittel über dem Ursprung steht,
`--turn=<Grad>` dreht ihn vorher um die Hochachse nach links, für eine Bewegung, die nicht nach +z geht, und `--gait`
schreibt einen Zyklus eines Gangs, von einem Aufsetzen eines Fußes bis zum nächsten desselben Fußes, mit einem
`nbGaitClipDef` für `nbFigureDef::gaitClips`: die Geschwindigkeit über den Boden aus dem Weg des Beckens und die Zeiten,
zu denen jeder Fuß aufsetzt und abhebt (er steht, solange die tiefste Ecke seiner Sohle weniger als 2 cm über ihrem
tiefsten Punkt im Zyklus ist); das Becken steht danach im Mittel über dem Ursprung. So entstanden `demo/aggro_idle.h`
(`--ground --from=4.4 --to=5.17 --turn=-30`, Verstärkung 1,5, halb so schnell) und `demo/normal_walk.h` (`--ground
--gait --from=0.55 --to=1.35`), aus eigenem Material des Projekts. Seit Runde 216 stellt `--feet` mit einer Verstärkung
jeden Fuß auf den Boden: Sein Knöchel geht so weit hinunter, wie die tiefste Ecke seiner Sohle im Mittel über dem Boden
ist. Ohne das schwebte der vordere Fuß des Aggro-Stands 33,7 mm, und das Becken der Figur sprang am Ende des Gangs so
weit; `demo/aggro_idle.h` ist seitdem mit `--feet` geschrieben. Seit Runde 217 senkt `--feet` auch das Becken so weit,
wie der Fuß schwebte, der am meisten schwebte: Ohne das stand das vordere Bein des Aggro-Stands bei 97,2 bis 99,5 %
seiner Länge statt 93,6 bis 97,1 % in der Datei, und das Knie schnellte beim Abheben nach vorn. Seit Runde 228 glättet
`--ground` einen Loop über seine Naht hinweg: Bis dahin erdete es nach dem Schließen der Schleife mit einem an den Enden
abgeschnittenen Fenster, das erste und das letzte Schlüsselbild sanken verschieden tief, beim Aggro-Stand 5,7 mm, und
die Figur sackte bei jedem Neubeginn des Clips so weit ab. Tritt und Gang entstehen Bit für Bit wie vorher. Seit Runde
240 misst `--still` mit `--gait` die Fußmarken an der Ecke der Sohle, die still steht: Ein Fuß steht, solange eine Ecke
seiner Sohle langsamer über den Boden geht als das halbe Tempo des Clips und seine tiefste Ecke höchstens 3 cm über dem
Boden liegt. Nach der Höhe der Sohle stand in einem aufgenommenen Gang ein Fuß 53 % und der andere 75 % des Zyklus, weil
eine schwingende Sohle 2 bis 4 cm über den Boden streift; so stehen beide 60 %, und ein Lauf mit Flug bekommt überhaupt
Marken. So entstanden `demo/recorded_walk.h` (`--ground --gait --still --from=0.667 --to=1.833`, 1,21 m/s) und
`demo/recorded_run.h` (`--gait --still --turn=13 --from=0.933 --to=1.600`, 3,03 m/s), aus eigenem Material des Projekts;
ohne `--still` schreibt das Werkzeug Bit für Bit, was es schrieb.
`demo/aggro_idle.h` ist nicht neu geschrieben, die Bibliothek schließt seine Schleife selbst; neu geschrieben stünde
sein erstes Schlüsselbild 3,0 mm höher.

## Clips, die nicht ins Repo dürfen

Manche Animationen darf ein Spiel verwenden und mit ausliefern, aber nicht weitergeben: gekaufte oder kostenlose Pakete,
deren Lizenz das Teilen nur im fertigen Programm oder in einem privaten Repository erlaubt. Dieses Repo ist öffentlich,
also bleiben solche Dateien und die Clips daraus draußen. Dafür gibt es seit Runde 242 den Ordner `demo/private/`, den
`.gitignore` aus dem Repo hält. Liegen dort `private_walk.h` und `private_run.h`, geht und rennt die Spielfigur der Demo
nach ihnen statt nach den aufgenommenen Clips des Projekts (Haken **Aufnahmen**); liegt dort `private_idle.h`, ist das
von Anfang an ihre Idle-Animation, **Privat** unter **Stand**. CMake meldet beim Konfigurieren „gait clips of
demo/private“ und „idle clip of demo/private“. Die CI kennt den Ordner nicht, ihre Zip enthält immer die Clips des
Projekts; die eigene Fassung baut `build.bat` auf dem eigenen Rechner.

`make_clip.py` liest dafür auch das Skelett des Mannequins von Unreal Engine 5: die Gelenke `pelvis`, `spine_01` bis
`spine_05`, `neck_01`, `neck_02`, `head`, `upperarm_l`, `lowerarm_l`, `hand_l`, `thigh_l`, `calf_l`, `foot_l`, `ball_l`
und dieselben rechts, als glTF-Binärdatei (`.glb`) mit einer Animation, wie der glTF-Exporter von Unreal eine Animation
Sequence mit ihrem Skelett schreibt. Die Arme dürfen in der Grundhaltung am Körper hängen, die Einheit ist gleich, und
steht die Grundhaltung nicht nach +z, dreht das Werkzeug sie dorthin und sagt es. `--cycle` findet in einer längeren
Bewegung einen Zyklus des Gangs selbst, vom Aufsetzen des linken Fußes bis zu seinem nächsten, das Paar am nächsten zur
Mitte; ist die Bewegung schon genau ein Zyklus, bleibt sie ganz. Findet es keinen, sagt es das, und `--from` und `--to`
schneiden ihn von Hand.

Mit `--cycle` zählt ein Fuß, der höchstens zwei Schlüsselbilder am Stück steht oder in der Luft ist, nicht als Schritt.
Bis `active-ragdoll-243-clip-zyklus` zählte das Werkzeug dabei eine Reihe, die über die Naht des Zyklus weitergeht, in
zwei Teilen. In einem Lauf mit 5,5 m/s galten so die zwei letzten Bilder eines Flugs von elf als Aussetzer: Der zweite
Fuß stand 10 statt 8 von 19 Bildern und hob bei 0,000 s ab, im Moment, in dem der erste aufsetzt. Die Bibliothek nimmt
den Standanteil aus dem Clip, und mit dem längeren Stand rannte die Spielfigur auf ebenem Boden mit 4,8 m/s mit dem
Becken 169 statt 133 mm unter dem Stand, gemessen mit der Demo auf dem Stand von Runde 242. In der Probe unten stand der
zweite Fuß 0,500 statt 0,567 s wie der erste. Seitdem zählt eine solche Reihe ganz, gleich, wo der Zyklus beginnt. Ohne
`--cycle` schreibt das Werkzeug Bit für Bit, was es schrieb; ein Gang oder Lauf, der mit `private_clips.py` gemacht
wurde, wird neu gemacht.

`private_clips.py` macht alle drei Clips in einem Schritt: eine Idle-Animation, einen Gang und einen Lauf, jede Datei
bleibt auf dem eigenen Rechner. Erst die Probe ohne fremde Daten, von der Wurzel des Repos aus, mit Python 3 und numpy;
`ue5_sample.py` schreibt dafür ein kleines Skelett mit den Namen des Mannequins, das steht oder geht:

```
python -I tools\mannequin\ue5_sample.py --idle probe_idle.glb
python -I tools\mannequin\ue5_sample.py probe_walk.glb
python -I tools\mannequin\private_clips.py probe_idle.glb probe_walk.glb -
```

Es muss für den Gang melden: einen Zyklus von 1,033 bis 2,033 s, 1,035 m/s, die Füße setzen bei 0,000 und 0,500 s auf
und heben bei 0,567 und 0,067 s ab.
Ein Strich lässt einen Clip, wie er ist, hier den Lauf. Dann mit den eigenen Dateien und bauen:

```
python -I tools\mannequin\private_clips.py Idle.glb Gang.glb Lauf.glb
build.bat
```

Das Skript ruft `make_clip.py` dreimal: für die Idle-Animation mit `--ground` und dem Faktor 1, der die Füße dort hält,
wo sie im Mittel stehen, für den Gang mit `--ground --gait --still --cycle`, für den Lauf ohne `--ground`, weil er eine
Flugphase hat. Es zeigt, was `make_clip.py` meldet, und bricht ab, wenn der Gang nicht langsamer ist als der Lauf. Die
Bibliothek passt die Clips des Gangs beim Laden in die Grenzen der Gelenke ein und spielt sie im Takt ihrer eigenen
Schritte, siehe „Der Stand als Idle-Animation“ im README des Repos. In der ersten Zeile jeder erzeugten Datei steht der
Name der Quelldatei; auch darum bleibt der Ordner privat.

## 100STYLE

Seit Runde 246 liest `make_clip.py` auch das Skelett des Datensatzes 100STYLE (`MAP_100STYLE`: `Hips`, `Chest` bis
`Chest4`, `Neck`, `Head`, `LeftShoulder`, `LeftElbow`, `LeftWrist`, `LeftHip`, `LeftKnee`, `LeftAnkle`, `LeftToe` und
rechts dasselbe), BVH mit 60 Bildern je Sekunde in Zentimetern. Der Datensatz von Ian Mason, Sebastian Starke und Taku
Komura steht unter CC BY 4.0, <https://zenodo.org/records/8127870>, und darf mit Namensnennung ins Repo, siehe
`LICENSE.txt`. Die Dateien selbst liegen nicht hier, `100STYLE.zip` hat 1,5 GB. Die beiden Clips der Demo entstehen aus
`Neutral_FW.bvh` und `Neutral_FR.bvh`:

```
python3 -I tools/mannequin/make_clip.py --gait --cycle --still --ground --from=8.45 --to=11.45 --turn=-6 \
  "--terms=<Herkunft, Lizenz, was geändert ist>" Neutral_FW.bvh styleWalk demo/style_walk.h
python3 -I tools/mannequin/make_clip.py --gait --cycle --still --ground --from=7.6 --to=9.4 --turn=-9 \
  "--terms=<Herkunft, Lizenz, was geändert ist>" Neutral_FR.bvh styleRun demo/style_run.h
```

`--terms` schreibt Herkunft, Lizenz und was geändert ist in den Kopf der Datei, für Dateien, die das nicht selbst sagen;
der Text der beiden Clips steht in ihrem Kopf. Die Aufnahmen gehen in einem kleinen Raum hin und her: `--from` und
`--to` wählen ein gerades Stück, `--turn` dreht es nach vorn, `--cycle` sucht darin einen Zyklus. Das Werkzeug meldet
für das Gehen einen Zyklus mit 0,941 m/s, 41 Schlüsselbilder, 1,333 s, die Füße setzen bei 0,000 und 0,633 s auf, und
für das Rennen 1,918 m/s, 24 Schlüsselbilder, 0,767 s. Das „Rennen“ des neutralen Stils ist ein Trab in einem Raum, in
dem niemand schnell rennt: Als Clip für ein Rennen mit 4,8 m/s taugt er nicht, siehe „Gehen nach 100STYLE“ im README des
Repos.
