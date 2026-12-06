# Karte der gesteuerten Figur

Wo in `src/figure.c` was entschieden wird, so weit die Runden 118 bis 124 es verfolgt haben. Namen statt Zeilen, die
Zeilen wandern. Vor einer Änderung die Kommentare an den Konstanten lesen: Dort steht mit Zahlen, warum sie so sind und
was schon verworfen wurde.

## Der Gang: `nbSteerFeet`

- **Kadenz.** `nbCadenceModel`, `nbGaitCadence`: Schritte je Sekunde aus dem Tempo in Einheiten von sqrt(g l). Gehen
  bis `NB_GAIT_RUN_FROM`, Rennen ab `NB_GAIT_RUN_TO`. `tools/measure/speeds.py` rechnet daraus die Dauer eines Zyklus.
- **Abheben und Landen.** Ein Fuß hebt nach dem Takt ab, oder früher, wenn sein Bein ihn nicht mehr erreicht
  (`NB_GAIT_LOSE`, `nbTimeToLose`). Beim Abheben werden die Größen des Schwungs gesetzt: `swingHurry`, `swingCalm`,
  `swingHeight`, `swingRun`, `swingSoft`, `swingLift`. Von zwei Füßen am Boden hebt der zuerst ab, den sein Bein zuerst
  verliert, aber nicht einer, der eben gelandet ist (`NB_GAIT_FRESH`, nach der Phase oder nach der Zeit seit der
  Landung, `stanceTime`): Er bleibt stehen, wenn der andere hinter der Hüfte bald verloren geht, oder wenn der andere
  abheben darf und sein eigenes Bein ihn noch `NB_GAIT_FRESH_KEEP` des schnellsten Schwungs hält (Runde 131). Hält es
  ihn kürzer, hebt er sofort wieder ab: Stehen kostete dort das Becken. Seit Runde 140 merkt sich ein Fuß, der verloren
  steht, während der andere schwingt, dass er wartet (`footWaited`); landet der andere dann eben und gehen beide bald
  verloren, bleibt der eben gelandete stehen, auch wenn sein Bein ihn kürzer hält, und der wartende hebt zuerst ab.
  `tools/measure/hops140.py` zählt die Füße, die sofort wieder abheben, an 96 Punkten je Satz.
- **Takt.** Rennend hält der Gang seinen Takt (`gaitPhase`), und die Füße halten sich daran: Wer vor seiner Phase
  abhebt, schwingt langsamer, bis `NB_GAIT_KEEP_MOST` eines Zyklus, wer danach abhebt, schneller (`late` beim Abheben).
  Früh oder spät heißt der nähere Weg: Mehr als ein halber Zyklus nach der Phase ist früh für den nächsten Schwung
  (Runde 123). Den Takt rennend den Füßen nachzuholen, ist zweimal verworfen.
- **Fersenlandung.** Der Schwung rollt den Fuß ab `NB_GAIT_HEEL_FROM` auf die Ferse (`heel`), die Landung setzt
  `landRoll`, und der Fuß kommt mit `stanceTime` über `NB_GAIT_HEEL_LOAD` eines Zyklus flach. So lange gilt er nicht als
  hinter der Hüfte. Seit Runde 124 dreht er die Zehen nur so weit nach oben, wie er vor der Hüfte landet
  (`NB_GAIT_HEEL_AHEAD`, `heelPart`), und landet flach, wo er hinter ihr landet, solange die Beine vorwärts gehen
  (`stepBack` des Schwungs und `legBack` der Beine): Gehen die Beine rückwärts, ist derselbe Fuß vor der Hüfte.
  Rückwärts schwingend dreht er die Zehen nach unten und landet auf ihnen. Wie weit, folgt dem Rennanteil des Gangs ohne
  Verzögerung (`heel` ist `1 - run` mal `NB_GAIT_HEEL`); seit Runde 152 wird die Drehung eines rückwärts schwingenden
  Fußes in der Luft nicht kleiner (`swingHeel`), auch wenn der Gang währenddessen ins Rennen wechselt. Vorwärts
  schwingend folgt sie dem Gang: Dort festgehalten, landet der Fuß rennend auf der Ferse, und die Kehrtwenden mit Blick
  in Laufrichtung werden hart. Der Fuß dreht um seine Zehen, eine Drehung in der Luft hebt und senkt also den Knöchel.
- **Neigung im Schwung.** Gehend neigt der Schwung den Fuß früh um `NB_GAIT_SWING_PITCH` mal den Anteil des Gehens,
  vorwärts über die Zehen, rückwärts über die Ferse. Seit Runde 136 folgt sie dem größeren von dem Rennanteil jetzt und
  dem beim Abheben (`swingRun`): Fällt der Gang beim Bremsen durch den Stand mitten im Schwung ins Gehen, wächst sie
  nicht mit, kommt er ins Rennen, schrumpft sie. `tools/measure/pitch136.py` zählt solche Schwünge und wie schnell ihr
  Fuß zur Ferse dreht. Seit Runde 137 folgt sie, solange die Figur langsamer ist als ihr Gang (`slower`), dem größeren
  von diesem Anteil und dem der Feder, und die Höhe des Schwungs (`swingHeight`, sonst nach der Feder) dem kleineren von
  Gang und Feder: Beim Bremsen durch den Stand geht der Gang schon, während die Feder noch rennt.
  `tools/measure/lifts137.py` zählt diese Abheber.
- **Eile.** `swingHurry` bis `NB_GAIT_HURRY`: Der Schwung läuft schneller, wenn der andere Fuß verloren geht. Sie darf
  nur so groß sein, wie der Fuß für den Weg, den er noch hat, mit `NB_GAIT_SWING_ACCEL` bremsen kann (Runde 119). Ein
  Schwung beginnt aus dem Stand (`swingVelocity` null), außer seit Runde 138 bei rückwärts gehenden Beinen, wenn die
  Figur gegen ihre Richtung gesteuert wird: Dann nimmt der Fuß die Hälfte dessen mit, was die Hüfte sich schneller von
  ihm entfernt, als sein Bein vor seiner Reichweite mit `NB_LEG_BRAKE` abbremsen kann (`NB_SWING_PULL`).
  `tools/measure/lifts138.py` zählt diese Abheber.
- **Hub.** `nbSwingLift`: gehend ein früher Buckel (`nbSwingEarly`, Scheitel bei einem Viertel des Schwungs) plus ein
  gleichmäßiger Teil, rennend ein Bogen. `swingCalm` ist der Anteil, mit dem ein eiliger Schwung hebt und kippt, 1
  durch das Quadrat der Eile. Er folgt der Eile nach unten, solange der Buckel steigt, bis `NB_SWING_EARLY_TOP`, und
  der Buckel steigt dabei so schnell weiter wie im letzten Update (`swingBump`, `swingBumpWas`, Runde 121).
- **Sanfter Anlauf.** `swingSoft`: Ein Bein, das zwischen `NB_SWING_SOFT_FROM` und `NB_SWING_SOFT_TO` gestreckt über die
  Zehen abhebt, hebt mit einer Rampe. Rennend ist das Bein nie so gestreckt, dort greift er nicht. Seit Runde 133 auch
  beim Bremsen im Rennen: Das Tempo des Gangs (`gaitSpeed`) folgt dem der Kapsel mit `NB_GAIT_FOLLOW` und hinkt beim
  Bremsen bis 1,7 m/s hinterher, der Gang rennt also noch, wenn die Figur fast steht. Ist sie um mehr als
  `NB_SWING_SLOW_FROM` langsamer als ihr Gang, hebt ein Fuß über die Zehen mit `NB_SWING_SLOW` des sanften Anlaufs.
  Nicht mehr: Mit der ganzen Stärke bleibt das Bein fast gestreckt. Nicht für Füße, die über die Ferse abheben: Die
  brauchen das schnelle Heben. Seit Runde 134 geht ein Fuß, der beim Bremsen nicht über die Zehen abhebt, ab
  `NB_SWING_SLOW_ARC` dieses Rückstands über die erste Hälfte seines Bogens so sanft hoch wie einer, der im
  Rückwärtsrennen abhebt (`swingBack`, `nbSwingLift`): Ein Fuß vor der Hüfte hob sonst mit gestrecktem Bein auf dem
  Bogen des Vorwärtsrennens ab. Mehr als dieser Bogen, der halbe Hub oder der sanfte Anlauf schaden dort.
- **Weg.** `nbSwingPath`: eine Kubik von dort, wo der Fuß ist, zur Ruhe am Ziel, in jedem Update neu geplant.
  `nbSwingTime` begrenzt, wie lange ein Schwung dauern darf, wenn der Gang ins Rennen wechselt (Runde 118). Ein Schwung,
  der gehend abhob, fliegt dabei an der Grenze von `NB_GAIT_SWING_ACCEL`, und seine Form folgt der Feder von
  `NB_RUN_TURN_LAG`; landet er rennend, hängt sein Bein an seiner Reichweite (Runde 139, `tools/measure/land139.py`).
  Ein Schwung, der rennend abhob und auf den die Beine warten (`legWaits`), dehnt sich nicht mit dem langsamer werdenden
  Gang, seit Runde 145. Rennt die Figur gerade, landet ein Fuß um `NB_GAIT_NARROW_STRAIGHT` enger und mindestens
  `NB_GAIT_SIDE_GAP_STRAIGHT` neben dem anderen, seit Runde 147; wie gerade sie rennt, rechnet `nbSteerFeet` aus der
  Änderung der Geschwindigkeit, den Beinen und der Drehrate des Blicks, rückwärts nie.
- **Drehen der Beine.** Ohne Blick in Laufrichtung drehen die Beine zur Laufrichtung (`legTurn`, `legAim`,
  `nbLegTurnFor`), höchstens so schnell, wie der Blick darf (`nbTurnToward` mit der Drehrate der Steuerung), und warten
  auf die Füße (`nbHoldLegs`, `NB_LEG_KEEP`); `nbLegCap` lässt die Kapsel quer und rückwärts zu den Beinen nur langsam
  gehen, bis sie gedreht sind. Seit Runde 141 drehen sie, wo sie mehr als `NB_LEG_FAR` von ihrem Ziel weg zeigen, mit
  der doppelten Drehrate (`NB_LEG_FAR_RATE`) und derselben Winkelbeschleunigung. Seit Runde 145 behält eine Kehrtwende
  diese Rate, bis die Beine dem Ziel näher als `NB_LEG_FAR_END` kommen, gemessen von dort, wohin sie zu Beginn der
  Drehung zeigten (`legFar`, `legFarFrom`); ein Ziel, das nur ein oder zwei Updates weit wegzeigt, macht aus einer
  Vierteldrehung keine Kehrtwende. Mit Blick in Laufrichtung dreht die Blickrichtung selbst (`nbMoveSteered`). Ein
  Standfuß dreht sich mit, sobald sie 35 Grad von ihm abweicht (`NB_FOOT_TWIST`), seit Runde 156 in einem Stand
  höchstens 45 Grad (`NB_FOOT_PIVOT`, `footPivot`); dann wartet die Blickrichtung (`footHolds`), der aufhaltende Fuß
  hebt ab, sobald der andere steht, und der schwingende landet vorgedreht (`headingWant`), aber an seinem Platz: Mit dem
  Landeplatz vorgedreht verliert das Standbein rennend den Boden. Gemessen wird das mit `gait155.py` (`twist`), nicht
  mit den Sprüngen der Schienbeine. Seit Runde 157 behält die aufgehaltene Blickrichtung ihre Drehrate (`headingRate`
  wird beim Warten nicht mehr gesetzt), und ein Fuß, der abhebt, während sie noch mehr als 35 Grad zu drehen hat,
  schwingt von Anfang an 1,6-mal so schnell (`NB_FOOT_TURN_HURRY`); unterwegs eilen lassen macht die Füße ruppig.
- **Kapsel und Füße.** Die Kapsel führt, die Füße folgen (`nbMoveSteered`, dann `nbSteerFeet`), und die Kapsel ändert
  ihr Tempo mit 10 und 14 m/s², schneller als ein Schritt dauert. Verliert ein Standbein seinen Fuß, bevor der andere
  landet (`footOut` kleiner als `swingRest` des anderen), senkt `nbLowerSteered` die Wurzel, das Becken sackt. Seit
  Runde 158 wartet die Kapsel bei Gehtempo an zwei Stellen: in Wenden auf ebenem Boden wird sie dann nicht schneller,
  und beim Anhalten bremst sie sanft, bis ein spät schwingender Fuß steht (`NB_WALK_STEERED`, `NB_TURN_HOLD_FROM`,
  `NB_STOP_GENTLE`, `walkTime`). Überall im Gehen schadet es über Trümmern und mit festem Blick. Gemessen mit
  `gait155.py` (`low`).
- **Bogen im Gehen.** Mit Blick in Laufrichtung kappt `nbMoveSteered` den Wunsch quer zur Blickrichtung auf 0,3 m/s;
  allein damit bleibt die Figur in jeder Wende fast stehen. Seit Runde 161 geht sie bei Gehtempo einen Bogen: in
  Blickrichtung weiter mit `nbFigureSteering::walkBend` (0,7) des gesteuerten Tempos, die Blickrichtung dreht zur
  gesteuerten Richtung. Entschieden wird einmal am Beginn der Wende (`turnCapped`, `turnBends`, `NB_WALK_BEND_FROM`):
  aus dem Stand dreht sie auf der Stelle. Im Rennen bremst und dreht sie. `walkBend` 0 ist der Stand davor, bytegleich.
  Gemessen mit `gait155.py` (`under`, `short`, `onward`, `sideways`).
- **Umkehr im Gehen.** Zeigt der Stick mehr als 150 Grad von der Blickrichtung weg (`NB_WALK_ABOUT`), geht die Figur
  seit Runde 163 keinen Bogen: Sie bremst mit 4 m/s², solange ein Fuß landet, wo er hinzielte, wird nicht schneller,
  solange das Standbein seinen Fuß verliert, auch 0,5 s nach der Wende (`NB_TURN_HOLD_AFTER`, `turnSince`), und dreht
  auf der Stelle. Über eine Wende wird neu entschieden, wenn der Stick um mehr als 30 Grad springt (`turnAsked`,
  `NB_WALK_TURN_NEW`). Ohne das Warten ging die Kapsel rückwärts von dem Fuß weg, der voraus gelandet war. Bis 135 Grad
  ist der Bogen besser. Gemessen mit `steer162.py` (`along`, `under`) und `gait155.py`. Seit Runde 185 dreht ein Fuß,
  hinter dessen Knöchel die Hüfte steht, auf der Ferse und hebt die Zehen (`NB_FOOT_BALL_TOES`, `ballToe`: obenauf in
  `nbLowerSteered`, kein Teil von `footRoll`), und die Blickrichtung bleibt nach abgelaufener Wartezeit frei, bis sie
  angekommen ist (`faceHeld` in `nbMoveSteered`).
- **Wurzel und Landeziel.** Vor einer Landung geht die Wurzel so tief, wie das Bein braucht, um das Landeziel zu
  erreichen (`gaitCrouch` in `nbSteerFeet`), ohne Dämpfung. Springt das Landeziel, weil der Stick springt und der Gang
  mit dem neuen Tempo plant, sprang die Wurzel mit. Seit Runde 164 geht sie 0,1 s nach einem Sprung der gesteuerten
  Geschwindigkeit um mehr als 1 m/s höchstens mit 0,6 m/s tiefer (`NB_STEER_JUMP`, `NB_CROUCH_EASE`,
  `NB_CROUCH_EASE_RATE`, `crouchEase`). Immer begrenzt, bricht es Trümmer und den Abstieg im Rennen; das Landeziel
  selbst zu bremsen, macht alles schlimmer.
- **Zwei gesteuerte Figuren.** Seit Runde 166 begegnen sie sich als Kapseln (`nbFindMeetings` einmal je Update,
  `nbMeetCapsule`, `nbHasCapsule`): Die Knochen der anderen sind für Kapsel und Bodensonde nicht da, eine Wand steht
  zwischen den Achsen, und näher als `NB_MEET_NEAR` nähert sich die eine höchstens mit `NB_MEET_SOFT` je Meter Abstand.
  Vorher hielt die Bodensonde den schwingenden Fuß der anderen für zu schnellen Boden, und beide fielen. Gemessen mit
  `meet154.c` und `check166.sh`; eine einzelne Figur bleibt bytegleich.
- **Formen der Beine.** Seit Runde 167 schwingt ein Fuß, der nah neben dem anderen abhebt, zur Seite aus
  (`NB_SWING_CLEAR`, `swingAside`, einmal beim Abheben festgelegt), und mit Blick in Laufrichtung wartet der Blick beim
  Drehen auf die Füße (`NB_FACE_KEEP`, `NB_FACE_HOLD`, `faceHeld` in `nbMoveSteered`), höchstens 0,5 s. Gemessen mit
  `legs167.py` und `check167.sh`. Wer die Drehrate oder das Wenden anfasst, prüft die Formen mit.
- **Anfahren.** Seit Runde 169 gibt es `nbFigureSteering::startAcceleration` (Standard seit Runde 178 4, vorher 0; die
  Tests setzen in `AddSteeredFigure` weiter 0, und `nbMakeHumanoidGaitClip` nimmt Clips mit 0 auf): aus dem Stand,
  solange der Gang nicht läuft und die Kapsel langsamer als `NB_START_FROM` ist, bis sie ihr Tempo hat (`starting` in
  `nbMoveSteered`). `lab101` nimmt dafür `START`. Die Summen aus `gait155.py` und `steer162.py` hängen an der
  Schrittphase der Wende und vergleichen keine Stände, die verschieden starten.
- **Anhalten.** Seit Runde 177 gibt es `nbFigureSteering::stopBraking` (Standard 4, null stellt es ab): Aus dem Gehen
  rollt die Kapsel über den letzten Schritt aus und bremst für den Fuß voraus (`haltRate`), der schwingende Fuß landet
  breit an seinem Standplatz, kurze Schritte im Anhalten sind schnell (`NB_HALT_SWING`). Es gilt nur, wenn die Figur
  beim Loslassen 1 s gegangen war (`walkedTo`), nicht am Ende eines Halts aus dem Rennen. Gemessen mit `walk176.py`
  (rest, steps, body, way) und angesehen mit `strip176.py`. Seit Runde 179 rollt die Kapsel mit demselben Wert auch in
  die Kehrtwende im Gehen aus (`aboutRolls` in `nbMoveSteered`), solange die Wende dauert und sie gegen den Stick geht;
  `walk176.py` misst es als halt. Seit Runde 182 wird auch ein später Fuß noch breit (`NB_HALT_WIDE_LATE`, am behaltenen
  Ziel seitlich nachgeführt), und ein Fuß, der unter der stehenden Kapsel an seinem Platz steht, hebt nicht mehr ab
  (`rests` in `nbSteerFeet`). Seit Runde 186 bleibt ein Fuß stehen, der bis `NB_HALT_NEAR` neben seinem Platz steht:
  `footRests` nimmt ihm den Abdruck, der Gang endet mit flachen Füßen, und `standsOff` hält `footWeight` bei 1, bis der
  Gang wieder startet (der Start setzt das Abrollen zurück).
- **Kehrtwende im Gehen.** Mit Blick in Laufrichtung setzt `nbSteerFeet` seit Runde 189 `legBack`, solange die Kapsel in
  einer Kehrtwende (`turnAbout`) gegen den Blick läuft (`NB_FACE_BACK`); beim Umschalten mit beiden Füßen am Boden geht
  `gaitPhase` einen halben Takt weiter, wenn sonst der äußere Fuß zuerst ginge, und `poseShift` hält Rumpf und Arme in
  ihrer Phase (`nbPosePhase`). `figure_steer.c` setzt `faceWaits`, wenn die Blickrichtung auf die Füße wartet; dann
  setzt der nächste Fuß um. `setsOff` (`NB_GAIT_SET_OFF`) lässt nach der Wende den Fuß abheben, der darf. Der Drehpunkt
  eines mitdrehenden Fußes rückt mit `footPivot` ans Sohlenende (`NB_FOOT_BALL_EDGE`), `ballHeelRate` hebt die Ferse
  weich.
- **Drehrichtung der Kehrtwende.** Seit Runde 191 wählt `nbMoveSteered` einmal je Kehrtwende, wie herum die
  Blickrichtung dreht (`aboutWay`, `aboutChosen`, `aboutFor`, `NB_ABOUT_WAY`): so, dass der Fuß vorn bleibt, der
  schwingt, mit beiden am Boden der hintere. `nbSteerFeet` begrenzt, wie schnell der Drehpunkt längs der Sohle
  wandert (`ballAt`, `ballWas`, `NB_FOOT_BALL_SLEW`), und `swingCalm` sinkt beim Abheben mit `ballToe`.
- **Schritt für die Blickrichtung.** Wartet die Blickrichtung in der Kehrtwende (`faceWaits`), setzt in `nbSteerFeet`
  der Fuß um, dessen Stand nach der Uhr zuerst endet (`waitedFor`), seit Runde 192 nur, solange `out` des anderen Fußes
  nicht unter `quickest` liegt. `tools/measure/twice192.py` zählt Doppelschritte: `twice` nach kurzem Stand, `touch`
  nach einer bloßen Berührung (die Uhr des Gangs hat den Fuß beim Landen schon wieder dran, offen).
- **Spät gelandeter Fuß.** Landet ein Fuß im Gehen, wenn nach der Uhr weniger als `NB_GAIT_LAND_LATE` Takt seines Stands
  übrig ist, setzt `nbSteerFeet` `landedLate` und `canLift` bleibt aus, bis die Phase einmal herum ist; die Regeln für
  verlorene Füße (`lost`, `first`) heben ihn trotzdem. `twice192.py` zählt kurze Berührungen als `brief`.
- **Kniebeuge.** `gaitBend` beugt die Beine beim Drehen und Bremsen bis `NB_LEG_REACH_BENT` (kommt in `NB_GAIT_BEND_IN`,
  geht in `NB_GAIT_BEND_OUT`, beim Loslaufen seit Runde 194 in `NB_GAIT_BEND_OFF`); `legReach` mal Beinlänge ist
  `reach`, danach richten sich die Höhe der Wurzel und das Senken vor dem Landen (`gaitCrouch`). In den Regeln für
  verlorene Füße sagt `fresh[k]`, ob ein Fuß eben gelandet ist, nach Phase oder Zeit.
- **Abstand der Füße beim Landen.** `nbSteerFeet` hält die Sohlenmitten quer zum landenden Fuß `NB_GAIT_SIDE_GAP`
  auseinander; in der Kehrtwende (`turnAbout`) kommt seit Runde 195 `NB_GAIT_SIDE_GAP_TURN` mal der Sinus der Drehung
  zwischen den Füßen dazu, im Schwung mit `NB_GAIT_SIDE_GAP_RATE` begrenzt (`sideGapWide`, `sideGapSet`).
  `tools/measure/feet195.py` zählt Füße und Schienbeine ineinander auf allen Kursen, nach Art getrennt.
- **Sanftes Abheben.** `swingSoft` lässt die Höhe eines Schwungs über sein erstes Viertel ohne Geschwindigkeit,
  Beschleunigung oder Ruck beginnen (`NB_SWING_SOFT_RAMP`): für ein Bein, das gestreckt über die Zehen abhebt
  (`NB_SWING_SOFT_FROM`), beim Bremsen im Rennen (`NB_SWING_SLOW`), und seit Runde 197 immer für einen Fuß, der im Gehen
  umsetzt (`steps`, mit `wantsRun == false` und `sinceRun >= NB_FOOT_BALL_WALKED`). Ein Fuß, der über die Ferse abhebt,
  braucht das schnelle Heben. Der sanfte Anfang zählt in Anteilen des Schwungs: Wird der Schwung schneller, ist er in
  wenigen Updates vorbei, und der Fuß ruckt.
- **Kurven.** `steerTurnRate` (`nbMoveSteered`) ist die geglättete Drehrate der gesteuerten Richtung, null bei Sprüngen
  über `NB_STEER_TURN_STEP`: Sie unterscheidet einen Kreis von Zickzack, Wende und Kehrtwende, die Drehrate der
  Blickrichtung (`headingRate`) tut das nicht. Seit Runde 199 landet ein Fuß im Gehen um `NB_GAIT_LAND_AHEAD` mal Rate
  mal Standdauer vorgedreht (`landLegs`), und `NB_SWING_CLEAR` misst den Platz neben dem anderen Fuß auch in der
  Richtung der Beine einen halben Schwung später (`NB_SWING_CLEAR_AHEAD`). Ein Standfuß dreht am Boden um einen Punkt
  der Sohle, sein Knöchel wandert dabei; wer das Drehen wegnimmt, ändert, wo der Fuß abhebt.
- **Messen mit Rauschband.** Seit Runde 170 kommen Änderungen in den Werkzeugen an fester Schrittphase (`SYNC`), und
  Stände werden in vier Proben mit `NUDGE` gemessen (`check170.sh`) und mit `compare170.py` verglichen. Eine Regel setzt
  ihre Toleranzen aus den Spannen und nennt eine Bedingung verfehlt, wo die Spannen sich nicht überdecken.
- **Abheben gegen die Bewegung.** Gegen die Richtung gesteuert, in die sie sich bewegt, mit den Beinen rückwärts, hebt
  ein nachlaufender Fuß ab, sobald die Hüfte schneller von ihm weggeht, als sein Bein vor seiner Reichweite bremsen kann
  (`nbHipAway`, wie `NB_SWING_PULL` es misst), seit Runde 143. Ein schwingender Fuß rollt mit den Beinen rückwärts in
  `nbLowerSteered` nicht weiter über die Ferse, als er beim Abheben gerollt war; die Bremse des Beins hält ihn dort, wo
  das Bein reicht. Ein Fuß hebt so weit gerollt ab, wie er im letzten Update stand (`footRolled`), seit Runde 144, nicht
  so weit, wie seine Landung über Ferse oder Zehen das Rollen bis dahin zurückgenommen hat.

## Wurzel und Rollen: `nbLowerSteered`

- **Die Wurzel sinkt** für Füße, die nicht hinter der Hüfte sind, so weit ihr Bein sie sonst nicht erreicht (`drop`).
  Danach bringt eine Feder sie hoch, `NB_ROOT_SETTLE`, und behält dabei die Hälfte des Tempos, mit dem sie sank,
  `NB_ROOT_SETTLE_KEEP` (Runde 120). Für Füße hinter der Hüfte kommt dazu, was nach dem Rollen noch fehlt (`more`).
- **Hinter der Hüfte** (`behind`) ist ein Fuß, wenn die Hüfte vor seinen Zehen liegt (`along > 0`). Dreht der Körper,
  wechselt das von einem Update zum nächsten.
- **Länge des Beins im Schwung.** Ein schwingender Fuß geht, wohin sein Bein reicht (`NB_LEG_SWING_SLACK`), und sein
  Bein kommt bremsend auf die Länge, mit der es landet, höchstens auf seine Reichweite (`NB_LEG_BRAKE`, `nbBrakeStep`,
  `legLong`, Runde 129); ein Fuß, der früher landet, kommt in ein bis zwei Updates an seinen Platz (`legGap`). Nicht auf
  Treppen (`stairWeight`). Ein fast gestrecktes Knie bewegt sich mehrfach so weit, wie das Bein länger wird: Wo ein
  Schienbein springt, zuerst nachsehen, wie schnell die Länge des Beins sich ändert und wo sie anhält. Der Fuß landet
  mit dem Fersenrollen, auf das sein Schwung gekommen ist (`swingHeel`). Ein Bein, das in seinem Schwung gehalten wurde,
  lässt seine Länge sanft los, es wird je Update nur begrenzt schneller kürzer (`NB_LEG_LET_GO`, `legRate`, `legKept`,
  Runde 130). Beide Stärken liegen knapp über dem, was das stetige Rennen selbst tut, gesucht mit `steady130.py`: Wer
  sie ändert, sucht neu.
- **Rollen.** Hinter der Hüfte rollt ein Fuß so weit über die Zehen, wie sein Bein braucht (`nbRollToReach`), mit einem
  Blick voraus (`NB_FOOT_ROLL_AHEAD`), dazu der Abstoß des Gangs (`footPush`, `NB_GAIT_PUSH_IN`, `NB_GAIT_PUSH_SPEED`).
  Über die Ferse und von den Zehen herunter höchstens `NB_FOOT_HEEL_RATE`. Über die Zehen hinauf wird das Rollen je
  Update höchstens um `NB_FOOT_ROLL_GAIN` schneller, nur für Beine, die vorwärts gehen (`footRollGain`, Runde 122). Seit
  Runde 128 wird es dabei auch höchstens um so viel langsamer, über `NB_FOOT_ROLL_MOST` hinaus, wenn es sein muss, und
  das Tempo, mit dem ein Fuß von der Ferse flach kam, zählt nicht mit (`footRollGain`, `footRolled`). Gehend schaut das
  Rollen eines vorwärts gehenden Fußes nicht voraus (`rollAhead`): Wird die Figur schneller, als ihr Gang folgt, wird
  das stehende hintere Bein je Update 18 bis 20 mm länger und hält in einem Update an seiner Reichweite an (Runden 148
  bis 150, offen, mit dem Vorausblick im Versuchsbaum gemessen). Seit Runde 151 schaut es auch gehend voraus, so weit
  die Figur schneller ist als ihr Gang, mit dem Zweifachen des Vorsprungs als Gewicht (`gaitFaster`,
  `NB_FOOT_ROLL_FAST`): Das 1,5- bis 3-Fache gibt dasselbe, darunter bleiben die Abheber der Szene. Der Vorausblick
  kostet, wo er läuft, bis zu 44 Lagen des Fußes je Fuß und Update (`nbRollToReach` an vier Zeitpunkten, je eine Suche
  in zehn Schritten); `nbRollFoot` ist 6 bis 8 % der Befehle im Update der Figuren. Seit Runde 183 dreht ein stehender
  Fuß im Gehen um den Punkt unter der Hüfte zwischen Sohlenmitte und Zehenkante (`NB_FOOT_BALL_ROLL` in `nbSteerFeet`),
  und `ballHeel` hebt dabei seine Ferse in `nbLowerSteered`; `foot->plant` ist der Knöchel des flachen Fußes, das Rollen
  kommt erst danach dazu.
- **`footRoll` und `footRolled`.** `footRoll` setzt auch der Gang, etwa wenn ein Fuß von einer Landung herunterkommt.
  `footRolled` ist das Rollen, das der Fuß am Boden zuletzt bekam.
- **Rückwärts** (`side < 0`) landen Füße auf den Zehen und bleiben darauf (`tips`, `leads`, `landed`). Einer, der auf
  den Zehen bleibt, obwohl die Hüfte ihn noch nicht passiert hat, sondern ihn verlässt (`leaving`), rollt seit Runde 135
  mit demselben Blick voraus wie ein nachlaufender: Wechseln die Beine von vorwärts auf rückwärts, fiel ein
  nachlaufender Fuß sonst in diesen Zweig und rollte zurück.

## Das Bein

- Ein Bein streckt sich höchstens auf `NB_LEG_REACH` seiner Länge, gehend auf `NB_LEG_REACH_WALK`, gehend in einer
  Wendung auf `NB_LEG_REACH_BENT`. `legReach` ist der Wert für jetzt. Beim Bremsen im Rennen, wo die Figur langsamer
  ist, als ihr Gang rennt, um `NB_LEG_REACH_SLOW` weniger (Runde 134): 0,005 bis 0,015 weniger halten, ab 0,02 wird es
  von seitwärts auf rückwärts schlechter. Solange die Figur schneller ist als ihr Gang, um bis `NB_LEG_REACH_FAST`
  weniger, mit der Zeitkonstante `NB_LEG_REACH_FAST_LAG` und bei einem Start aus dem Stand erst nach der ersten Landung
  (`legReachFast`, Runde 150): 0,02 mit 0,1 bis 0,2 s hält, 0,025 oder 0,05 s nicht, und ohne die Schranke kippen die
  Starts.
- **Das Knie verstärkt.** An einem fast gestreckten Bein wandert das Knie mehrfach so weit, wie sich der Abstand von
  Hüfte zu Knöchel ändert, bei 0,98 gut doppelt so weit. Fast jeder harte Sprung eines Schienbeins ist ein Knöchel,
  der an einem gestreckten Bein schnell näher kommt: durch den Hub, das Rollen oder die sinkende Wurzel.
- **Gehend steht die Wurzel höher.** `nbSteerFeet` hebt sie um (`legReach` − `NB_LEG_REACH`) mal die Länge des Beins,
  ohne Feder: Wer `legReach` kürzt, senkt die gehende Wurzel im selben Update, auch bei den ersten Schritten aus dem
  Stand (Runde 149).
- **Eigener Stand-Clip.** `nbSteerFeet` zielt jeden Schritt vom Fußplatz der Pose aus (`aim = clips[k]`), und
  `clips[k].rotation` geht ungebremst in den stehenden Fuß. Seit Runde 202 stellt `nbWalkFromStance` Becken und Beine
  der Pose im Gehen auf den Stand-Clip der Bibliothek (`stanceShare`, Feder über `NB_GAIT_STANCE_TIME`), nur wenn ein
  anderer Clip spielt als dieser; die Drehung eines Fußes folgt je Fuß und nur im Schwung (`footStance`), und der Gang
  endet erst, wenn sie stimmt. `nbKneeSide` gibt `nbReachAnkle` die Seite des Knies aus der Pose, mit dem Stand-Clip der
  Bibliothek genau `b3Vec3_axisZ`: Dort ändert sich kein Bit. `nbComeDownForGait` löst die Beine neu, sobald die Wurzel
  über der Standhöhe liegt; was die Pose über das Knie sagt, muss auch dort ankommen.
- **Die Wurzel nach dem Aufsetzen.** `nbLowerSteered` lässt die Wurzel als kritisch gedämpfte Feder hochkommen, mit
  `NB_ROOT_SETTLE`, und seit Runde 203 im stetigen Gehen auf ebenem Boden mit `NB_ROOT_SETTLE_STEADY`, gemischt über
  `steadyShare` aus `nbSteerFeet` (`evenTime` zählt, wie lange `probeRate`, `stairWeight` und `slope` Ruhe geben). Jede
  Landung auf Treppen, Trümmern, im Rennen und mit aufgezeichneten Gängen ist auf die alte Zeit eingestellt; die
  Schrittzahl bei 1,8 m/s springt zwischen 0,025 und 0,0225 s von 128,6 auf 131,0 je Minute. Der stetige Gang liegt mit
  der schnelleren Feder rund 3 mm höher: Alles, was vom stetigen Gang aus misst (`low` in `gait155.py`, `under` in
  `twice192.py`), verschiebt sich um so viel.
- **Das Knie unter Last ist, was die Wurzel nachhängt.** In `nbLowerSteered` ist die Wurzel um `drop` plus `held`
  gesenkt: `drop` ist, was die Beine brauchen, `held` der Rest, den die Feder noch nicht hochgelassen hat. Im stetigen
  Gehen bei 1,4 m/s sind das nach dem Aufsetzen bis 11,6 mm, und jeder Millimeter ist rund ein Grad Knie über den 11,5
  Grad der Reichweite. Runde 209: Beim Menschen wächst diese Beugung mit dem Tempo (Sätze `k075` bis `k175` für
  `knee200.py`), und eine höhere Hüfte im frühen Stand verschiebt die Schrittzahl bei 1,8 m/s, das Hin und Her und die
  aufgezeichneten Gänge über ihre Testgrenzen.
- **Der erste Fuß und der Anhalteschritt aus einem eigenen Stand.** Beginnt der Gang, wählt `nbSteerFeet` den Fuß, der
  steht (`first`), nach der Seitwärtsrichtung, und seit Runde 205 aus dem Stand eines eigenen Clips (`stanceOwn`) nach
  dem Abstand jedes Fußes von seinem Platz im Stand des Gangs entlang des Wegs (`NB_START_BEHIND`). Hält die Figur an,
  während ein Fuß schwingt, führt der Block unter `f->halts` den Rest des Wegs seit Runde 207 in `haltWay` mit und misst
  ihn nur im ersten Update, im Rahmen des Ziels (`legQ`, `swingNarrow`). Bis dahin maß er ihn jedes Update als
  `foot->target` minus `nbClipAnkle` im ungedrehten Rahmen, und was das Ziel verschob, kam wieder in die Messung: Aus
  einem Stand mit einem Fuß weit hinten hockte die Figur ab. Messen mit `check202.sh <Variante> dev207`, Feld
  `pelvisJolt`, und mit `eval207.py`.
- **Der Oberkörper eines eigenen Stand-Clips.** `nbWalkFromStance` blendet im Gehen Becken und Beine mit `stanceShare`
  (`NB_GAIT_STANCE_TIME`) und seit Runde 206 Rumpf, Kopf und Arme mit `poseShare` (`NB_GAIT_POSE_TIME`) in den Stand der
  Bibliothek, den Oberkörper nur, wenn der Stand-Clip spielt (`playing == false`). Messen mit `UPPER=1` in `stance202.c`
  (Gruppen `dev206`, `fresh206` in `check202.sh`), immer gegen die Figur im selben Stand mit dem Oberkörper der
  Bibliothek (`plain`): Die Figur mit dem Stand-Clip der Bibliothek hebt oft den anderen Fuß zuerst, und ihre Arme
  schwingen im Gegentakt. Mit aufgezeichneten Gängen (`nbGaitClipped`) läuft nichts davon.
- **Die Zehen eines schwingenden Fußes.** `nbReachAnkle` begrenzt, wie weit die Zehen dem Schienbein näher kommen
  (`NB_SWING_ANKLE_SOFT`, `NB_SWING_ANKLE_MOST`, weich hinein über `NB_SWING_ANKLE_IN` und hinaus über
  `NB_SWING_ANKLE_OUT`), und dreht den Fuß dafür um den Knöchel. Seit Runde 208 bleibt dabei die Zehenkante über
  `floor`, dem Boden des Landeplatzes im Rahmen: Der Knöchel kommt um das hoch, was fehlt, und das Bein wird neu gelöst.
  Messen mit den Feldern `under` und `underRef` von `stance202.c` (tiefste Ecke einer Sohle unter dem Boden, eigener
  Stand und Stand der Bibliothek) und mit `eval208.py`. Jede Änderung am Schwung verschiebt, wie stark ein Knie springt,
  wenn Gang-Clips mitten im Schritt kommen: `GaitClipSwitchTest` misst an einem abgestimmten Punkt, seine beiden Grenzen
  vorher an Nachbarpunkten prüfen.
- **Schlag und Tritt eines Clips.** `nbFigure_Strike` setzt `f->strike` und `f->striking` für den Clip, der spielt;
  `nbFigure_PlayClip` nimmt beides weg. `nbLandStrikes` läuft in `nbUpdateFigures` gleich nach `nbCollectDebrisHits`,
  seriell: im Zeitfenster sucht die Form des Knochens mit `reach` nach Knochen anderer Figuren (`nbStrikeOverlapFcn`,
  kleinste Nummer zuerst) und ruft `nbTakeHit` mit dem Impuls entlang des Wegs des Knochens. Solange `f->striking &&
  f->playing`, überspringen `nbCollectDebrisHits` (Kontakte mit Knochen anderer Figuren, bei folgenden Figuren), das
  Loslassen wegen überdrückter Antriebe und das Loslassen in `nbUpdateFollowing` diese Figur. Messen mit
  `tools/measure/kick210.c` über das Raster, nie an einem Platz; ohne `engageRadius` schiebt ein kinematischer Knochen
  durch die Getroffene.
- **Ein Clip aus dem Gang.** `nbFigure_PlayClip` beendet den Gang einer gesteuerten Figur: `gaitOn`, `footWeight`,
  `standsOff`, `footSwings` und `legTurn` gehen auf den Stand, `playFromGait` merkt, dass der Clip in den Gang kam,
  `playBrake` lässt die Kapsel in `nbMoveSteered` über `NB_CLIP_FADE` anhalten, und `gaitBlend` bleibt null, bis der
  Clip endet (`fadeFromClips` erst beim Zurück in den Stand-Clip). Solange `f->playing`, ist die gesteuerte
  Geschwindigkeit für das Update null (in `nbUpdateFigures` um `nbUpdateAnimated`), `nbSteerFeet` beginnt keinen Gang,
  und `nbPlaceFeet` lässt die Bodenanpassung der Füße mit der Einblendung herein. Alles, was `nbGaitPose` über die Pose
  legt, hängt an `gaitBlend`. Messen mit `tools/measure/play210.c` in allen Richtungen, auswerten mit `eval210.py`.
- **Wann ein gespielter Clip vorbei ist.** `nbFigure_GetClipLeft` (Runde 232) rechnet aus `clipTime`, `clipSpeed` und
  `playClip`, mit `nbClipTime`, das auch `nbClipSegment` die Zeit gibt. `nbStand` nimmt `playing` weg, danach ist nichts
  übrig. Die Demo fragt dort, wann ihr Tritt endet; eine eigene Uhr in Demo oder Spiel läuft in Pause und Zeitlupe
  falsch.
- **Die Naht einer Schleife.** `nbCopyClip` ruft `nbCloseLoop`, das zuerst `nbRefineSeam`: Eine offene Schleife bekommt
  in den letzten `NB_CLIP_SEAM_TIME` Schlüsselbilder dazwischen, wo ihre mehr als `NB_CLIP_SEAM_COARSE` auseinander
  liegen (`nbSeamPieces`, `nbSeamTime`), dann verschiebt `nbCloseLoop` die Schlüsselbilder. `nbSampleClip` rechnet
  beides für den Clip des Spiels nach, ohne Speicher (`nbClipDefOpen`, `mixA`, `mixB`): Wer das eine ändert, ändert das
  andere, `ClipSparseLoopTest` vergleicht die Figur mit `nbSampleClip`. Geschlossene und dichte Clips dürfen sich nicht
  ändern, sonst ändern sich alle Tabellen des Aggro-Stands.
- **Zurücksetzen.** `nbResetSteering` in `src/figure_steer.c` läuft beim Erzeugen, in `nbStand`, `nbStandWhereItIs` und
  `nbFigure_Move`. Jedes Feld von `nbFigure`, das die Steuerung über ein Update hinweg behält, steht dort; `gaitPhase`
  und `gaitLag` setzt nur `nbInitSteering`, sie bleiben beim Versetzen erhalten. `SteerStanceMoveTest` prüft die Felder
  des Stands und seines Verlassens.
- **Ob eine Haltung möglich ist.** `src/figure_check.c`, seit Runde 234, misst nur: `nbCheckJointRotation` gibt für die
  Drehung eines Gelenks, wie Box3D sie sieht, Drehung und Schwung über den Grenzen (`nbCheckBone`, aus einem `nbBoneDef`
  oder aus dem Gelenk von Box3D), `nbCheckBones` dazu die Knochen ineinander (`nbBonesDepth`: Kapseln über den Abstand
  der Achsen, Hüllen über `b3CollideHulls` und `b3CollideHullAndCapsule`, vorher die Quader um die Knochen). Öffentlich
  `nbCheckJoint`, `nbCheckPose`, `nbCheckClip`, `nbFigure_CheckPose`. Der Gang ruft nichts davon; wer ihn eine mögliche
  Haltung wählen lässt, findet hier das Maß. Über alle Gruppen: `HUMAN=1 check202.sh`, `human234.py`, `humancmp234.py`
  als Schutz einer Regel.
- **Das Knie dreht mit seinem Fuß.** Seit Runde 235 dreht `nbPlaceFeet` die Seite aus `nbKneeSide` für eine gesteuerte
  Figur mit `nbKneeWithFoot`: um die Senkrechte so weit, wie die Achse quer über die Sohle des gesetzten Fußes gegen die
  des Fußes der Pose gedreht liegt, weniger was das Fußgelenk nimmt (`NB_KNEE_ANKLE_TWIST`, 10 Grad dessen, was der Fuß
  neben der Richtung der Beine steht, `footTwists`). Wer den Fuß anders setzt oder dreht, bewegt damit das Knie: Der
  Fuß, der am Boden mit festem Tempo in den Stand dreht (`footStance`), ist seitdem die größte Quelle harter Rucke bei
  Figuren im eigenen Stand. `SteerKneeOverFootTest` hält das Knie über den Zehen, `SteerLegsApartTest` die Beine
  auseinander.
- **Arme, Rumpf und Kopf im Raum ihrer Gelenke.** Seit Runde 237 dreht `nbGaitPose` nicht mehr mit festen Anteilen.
  `nbSwingRoom` gibt den Raum, den die Grenzen eines Gelenks der Pose in einer Richtung lassen, `nbSwingRoomy` sagt
  billig vorab, dass sicher Raum ist. Die Arme schwingen höchstens so weit, wie die Schulter nach hinten lässt
  (`NB_GAIT_ARM_KEEP`). `nbLeanShared` verteilt eine Vorlage zu gleichen Teilen auf die Gelenke der Wirbelsäule, den
  Überlauf an die mit Raum, und der Kopf dreht um das zurück, was die Wirbelsäule am Ende lehnt, mit dem Hals für den
  Rest. Hat jedes Gelenk Raum, ist die Haltung die von vorher. Wer eine neue Bewegung über die Pose legt, nimmt diese
  Funktionen. `SteerRunLimitsTest`.
- **Die Hüfte eines schwingenden Beins.** `nbReachAnkle` hält den Oberschenkel seit Runde 237 weich an der Grenze der
  Hüfte nach hinten (`NB_HIP_SOFT`, `NB_HIP_KEEP`): das Knie an der Grenze, der Knöchel auf der Kugel um dieses Knie.
  `hipHeld` trägt, was das Bein beim Abheben darüber liegt, und gibt es über `NB_HIP_IN` des Schwungs ab; über
  `NB_HIP_OUT` vor dem Landen geht der Knöchel zurück an seinen Ort. Nur, so weit die Beine geradeaus gehen
  (`NB_HIP_STRAIGHT` gegen `legTurn`), und nicht für `stepBack`. Am stehenden Fuß: der nächste Punkt. Offen: das
  Fußgelenk in der Mitte des Stands (`NB_X_ANKLE` in `docs/Regeln/trial237.patch`).
- **Die Hüfte am stehenden Fuß.** Seit Runde 238 rollt ein Fuß am Boden hinter der Hüfte in `nbLowerSteered` auch für
  die Hüfte (`nbRollForHip`, nach dem Vorausrollen): das Knie an der weichen Grenze, die Rolle in geschlossener Form,
  bis das Schienbein den Knöchel von dort erreicht. Gewichtet mit `legTurn` (`NB_HIP_STRAIGHT`), mit der Richtung der
  Zehen (`NB_HIP_TOES`), nur vorwärts, nicht für `stanceOwn`. `hipHeld` ist für einen Fuß am Boden negativ, wenn er so
  rollte (minus eins weniger dem Sinus, wie weit der Oberschenkel zurück liegt), und `nbReachAnkle` nimmt daraus, was
  das Bein beim Abheben behält. Rennend setzt `footOut` auch die Zeit, bis die Hüfte den Fuß verliert
  (`NB_HIP_LOSE_RUN`, `nbTimeToLose` gegen das Knie an der Grenze). `SteerHipOnGroundTest`. Das Fußgelenk: der nächste
  Punkt.
- **Das Fußgelenk am stehenden Fuß.** Seit Runde 239 rollt ein Fuß am Boden hinter der Hüfte in `nbLowerSteered` auch
  für sein Fußgelenk (`nbRollForAnkle`, gleich nach `nbRollForHip` und unter denselben Bedingungen): `nbToesUp` gibt den
  Sinus, wie weit die Zehen gegen das Schienbein hoch stehen, und die Länge des Beins von Hüfte zu Knöchel bei einer
  Rolle; die Sekante in zwei Schritten sucht die Rolle, bei der die Zehen an der weichen Grenze stehen (`NB_ANKLE_SOFT`,
  `NB_ANKLE_KEEP`), und das Knie beugt davon nicht über 100 Grad (`NB_ANKLE_KNEE`). Was der Fuß so mehr rollt als für
  Bein und Hüfte, steht in `ankleRolled` und klingt über `NB_ANKLE_ROLL_FADE` aus. Der Abdruck (`footPush`) kommt danach
  noch oben drauf, und die Grenzen der Rollbeschleunigung (`NB_FOOT_ROLL_GAIN`) gelten für alles zusammen. Wirkt auch
  treppab und über Trümmer. `SteerAnkleOnGroundTest`. Offen: rennend treppab.
- **Der Stand als Idle-Animation.** Seit Runde 240 läuft `nbWalkFromStance` auch mit Clips des Gangs, `nbGaitClipPose`
  blendet Rumpf, Arme und Kopf mit `poseShare` und das Becken der Clips mit `stanceShare` ein, und `nbFitGaitPose` (in
  `nbCopyGaitClips`, `NB_COLD`) bringt jedes Schlüsselbild in die Grenzen von Rumpf, Kopf und Armen. Seit Runde 241 gilt
  für `nbStanceIdleOnly` (eigener Idle-Clip und `stanceWalkSpeed` 0): das Abrollen für Hüfte und Fußgelenk in
  `nbLowerSteered` wie bei der Figur der Bibliothek, und in `nbReachAnkle` zuerst `nbKneeForHip` (das Knie um die Linie
  Hüfte–Fußgelenk, bis der Oberschenkel in den Grenzen der Hüfte liegt), am Ende `nbFootForAnkle` (der Fuß zur nächsten
  erlaubten Stellung; schwingend bleibt die Sohle über dem Boden, stehend bleibt ihre tiefste Ecke, wo sie war). Beide
  geben Werte zurück, keine Adressen von Variablen von `nbReachAnkle`. Das Messwerkzeug `stance202.c` gibt seiner Figur
  immer einen eigenen Clip, auch für den Stand der Bibliothek. `GaitClipLimitsTest`, `GaitClipStanceTest`,
  `SteerIdleStanceLegsTest`. Offen: Figuren, die in ihrem Stand gehen, der Aggro-Stand, das Becken nach den Aufnahmen.
- **Um den anderen Fuß herum.** `NB_SWING_CLEAR` in `nbSteerFeet`: beim Abheben einmal festgelegt, wie weit der Fuß
  ausschwenkt. Seit Runde 237 gemessen gegen das Ziel des anderen Fußes, wenn der in der Luft ist; rennend hebt ein Fuß
  immer ab, während der andere fliegt.
- **Wohin das Knie beugt.** `nbKneeSide` gibt die Seite des Knies für `nbReachAnkle`: nach vorn im Rahmen, in
  Blickrichtung, beim Idle-Clip der Bibliothek, sonst dorthin, wo die Pose des Stands es hat. Becken und Füße drehen mit
  `legTurn` dorthin, wohin die Figur geht (`NB_LEG_TURN_WALK`, `footHeading` in `nbPlaceFeet`), das Knie nicht: Runde
  234 hat gemessen, dass darum mit festem Blick Hüfte und Fußgelenk 60 bis 109 Grad über ihren Grenzen liegen und die
  Oberschenkel ineinander. Versuch `NB_X_KNEETURN` in `docs/Regeln/trial234.patch`. Messen mit `HUMAN=1`. Seit Runde
  235 dreht `nbKneeWithFoot` diese Seite mit dem Fuß, siehe oben.
- **Das Fußgelenk im Schwung und der Boden.** `nbReachAnkle` dreht die Zehen gegen das Schienbein herunter, wo das
  Fußgelenk nicht weiter beugt (`down`, über das letzte Fünftel des Schwungs zurück), und hebt den Knöchel um das, was
  die Zehen unter `floor` kämen. Beim Landen gibt die Regel ganz nach: Dort steht das Fußgelenk, wie der Gang den Fuß
  landet. Rückwärts aus dem Stand landet ein Fuß in der Luft auf der Ferse hinter der Hüfte (`heelPart` 1, weil
  `legBack` wahr und `stepBack` falsch ist), das Fußgelenk 37 bis 55 Grad gebeugt, und ein Bein darf bis `reaches`
  strecken, die Streckung der Pose, 889,8 von 890 mm. Beides sind Haltungen, die kein Mensch einnimmt; Runde 233 hat sie
  gemessen und nicht gebaut, RULE233 und `clean233.patch`. Messen mit `PEAK=1`, auszählen mit `leave233.py`.
- **Das Ausweichen eines schwingenden Fußes.** `swingAside[k]` steht fest, wenn der Fuß abhebt (`NB_SWING_CLEAR`). Seit
  Runde 211 kommt im Schwung dazu, was auf dem Rest des Wegs fehlt: `nbSwingApart` misst den Weg von `swingBase[k]` zum
  Landeplatz gegen den anderen Fuß, `swingGrowWant[k]` hält das Größte fest, die Feder `NB_SWING_GROW_TIME` führt
  `swingGrow[k]` hin, gewichtet mit `1 - gaitRun`. `swingGrown[k]` ist, was das den Fuß im letzten Update verschoben
  hat; `nbFeetOffset` in `figure.h` zieht es ab, wo `nbHoldLegs` und `NB_FACE_KEEP` in `figure_steer.c` die Drehung nach
  den Füßen halten. Wer `feet[k].plant` eines schwingenden Fußes liest, bekommt den Ort mit dem Ausweichen. Messen mit
  `check195.sh` und `eval211.py`.
- **Länge und Knie eines schwingenden Beins.** In `nbPlaceFeet` wird ein schwingendes Bein an `legLong[k]` gehalten,
  gebremst auf die Länge, bei der es anhält (`NB_LEG_BRAKE`, `nbBrakeStep`), und sanft losgelassen (`NB_LEG_LET_GO`,
  `legRate[k]`, `legKept[k]`). Seit Runde 212 gelten dieselben Grenzen auch für den Abstand des Knies von der Linie
  Hüfte–Knöchel (`nbKneeOff`, `NB_KNEE_BRAKE`, `NB_KNEE_LET_GO`), weil sich das Knie nahe der Streckung viel weiter
  bewegt als die Länge. Messen mit `check202.sh` (`shinJolt`, `shinAt`) und `eval212.py`; `TRACE=von:bis` in
  `stance202.c` schreibt Becken, Knie und Knöchel Update für Update. Seit Runde 231 folgt das Knie eines Schwungs, der
  nach dem Verlassen des eigenen Stands beginnt (`swingLeft[k]`), bis zur Hälfte des Schwungs dem Abstand, den sein Weg
  verlangt, mit begrenzter Beschleunigung und gebremstem Ankommen (`NB_KNEE_FOLLOW_UNTIL`, `kneeFollows[k]`,
  `kneeLate[k]`, `legStood[k]`); `PEAK=1 check202.sh` sagt, was das Bein tut, dessen Schienbein am härtesten ruckt.
- **Anhalten in einen eigenen Stand.** Beim Anhalten (`f->halts`) zielt der letzte Schritt über `haltWay` und die Füße
  des Clips (`clips[k]`, mit `stanceShare` im Übergang vom Stand des Gangs zum eigenen); die Kapsel bremst in `haltRate`
  für den Fuß, der am weitesten vorn ist, auch den, der steht. Ein Fuß, der danach nahe genug steht, bleibt
  (`nbHaltNear`: mit eigenem Stand `NB_GAIT_SLACK`, sonst `NB_HALT_NEAR`), sonst tritt er nach. Messen mit `check202.sh`
  (`rest`, `knee`, `restTime`) und `eval213.py`; `TRACE` in `stance202.c` zeigt Füße und Becken je Update.
- **Knie beim Bremsen und Wenden.** `gaitBend` in `src/figure.c` folgt der Größe des Wechsels (`turnOrBrake` durch
  `NB_GAIT_BEND_SPEED`) als gedämpfte Feder: hinein mit `NB_GAIT_BEND_IN_SMALL` bis `NB_GAIT_BEND_IN`, je nach Größe,
  heraus mit `NB_GAIT_BEND_OUT` oder `NB_GAIT_BEND_OFF`; die Wurzel geht mit `legReach` hoch und runter. Messen mit
  `check192.sh` (`under` von `twice192.py`) und `SteerKneeTest`, `SteerAboutBackTest`, `SteerStopGoTest`.

## Messen an einer Stelle

- `lab101 "t:vx:vz[:grad],…" out.csv ende` fährt ein Skript von Geschwindigkeiten und schreibt jedes Update: Ursprung
  und Drehung jedes Knochens (`b<n>x…`), ob ein Fuß schwingt, `along`, `hurry`, `roll`, `behind`, Zehen und Fersen,
  `rootY`, `rdrop`. Mit drei Werten je Schlüssel schaut die Figur, wohin sie geht, mit vier hält sie den Blick.
- `leg150.py lauf.csv von bis L|R` zeigt ein Bein eines solchen Laufs Update für Update: Beugung des Knies, Länge des
  Beins von Hüfte zu Knöchel, wie viel länger als im Update davor, und die Sprünge von Knöchel, Knie und Hüfte. Die
  Ursprünge von Oberschenkel, Schienbein und Fuß liegen an Hüfte, Knie und Knöchel.
- Knochen: Becken 0, Hände 9 und 12, Oberschenkel 13 und 16, Schienbeine 14 und 17, Füße 15 und 18.
- Die Stelle `i` einer Szene liegt bei `a = a0 + i · Spreizung / 24`, die Szenen stehen in `sweepf112.py` und
  `sweeph111.py`.
- `tests.sh` baut die Tests gegen einen gebauten Stand. Für die Zahl eines neuen Tests auf dem alten Stand die
  Testdatei in den sauberen alten Arbeitsbaum kopieren, bauen, messen, zurücksetzen.

## Tests

`test/test_figure.c`: `SteerRunFlightTest` (Runde 118), `SteerTurnLandTest` (119), `SteerTurnSettleTest` (120),
`SteerTurnLiftTest` (121), `SteerTurnRollTest` (122), `SteerTurnRhythmTest` (123), `SteerTurnHeelTest` (124),
`SteerTurnPushTest` (128), `SteerSideToBackTest` (129), `SteerSwitchSidesTest` (130), `SteerFreshFootTest` (131),
`SteerStopLiftTest` (133), `SteerBrakeBackTest` (134), `SteerSideToBackRollTest` (135), `SteerSideToBackPitchTest`
(136), `SteerSideToBackLiftTest` (137), `SteerBackToForwardLiftTest` (138), `SteerWaitedFootTest` (140),
`SteerSwitchAnswerTest` (141), `SteerBackToForwardEarlyTest` (143), `SteerSideToBackWalkTest` (144), `SteerRunTrackTest`
(147), `SteerSpeedUpTest` (150), `SteerFasterRollTest` (151), `SteerLandToesTest` (152), `SteerTurnStepTest` (156),
`SteerWalkStopTest` (158), `SteerWalkBendTest` (161), `SteerWalkAboutTest` (163), `SteerLetGoTest` (164),
`SteerMeetTest` (166), `SteerLegsApartTest` (167), `SteerStartTest` (169), `SteerLeadLiftTest` (172), `SteerHaltTest`
(177), und für den Körper `FigureShoulderTest` (126) und `FigureSkinTest` (127): Ändert eine Runde die Knochen, fällt
er, bis `tools/mannequin/make_skin.py` die Haut neu geschrieben hat, erst `dump_bones`, dann das Werkzeug. Die Hashes
`NB_EXPECTED_…_HASH` ändern sich nur, wenn sich ein Lauf ändert, der dort festgehalten ist: Das ist erlaubt, wird aber
in der Roadmap genannt.
