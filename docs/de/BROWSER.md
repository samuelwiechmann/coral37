# Coral37 im Browser

Die Seite **Play** (Spielen) führt das gesamte Programm des Keyboards auf deinem Computer aus. Der Computer erzeugt den Ton. Wenn dein SMK-37 Coral37 0.15.0 oder neuer hat, kann das Keyboard den Ton auch selbst erzeugen. Die Seite ist eine einzige Datei. Sie lädt nichts weiter aus dem Internet und sendet nichts dorthin.

Du brauchst Chrome oder Edge auf einem Computer.

## Lernen

1. Öffne die Seite und klicke auf **Start with the first steps** (Mit den ersten Schritten beginnen). Klicke später oben auf **Learn** (Lernen).
2. Folge der Anweisung in der Zeile oben. Die Seite markiert das Bedienelement in der Zeichnung.

Es gibt drei Teile:

- **First steps** (Erste Schritte) zeigt die Bedienelemente. Das dauert ein paar Minuten.
- **Your first song** (Dein erster Song) führt dich von vier Akkorden zu einem Song, den du als Audiodatei speichern kannst.
- **Chords by feel** (Akkorde nach Gefühl) hat acht kurze Lektionen über Akkorde.

**Hinweis:** Du kannst jeden Schritt überspringen, den Kurs schließen und später weitermachen. Der Browser merkt sich die Stelle.

## Ohne Keyboard spielen

1. Öffne die Seite und klicke auf **Start**.
2. Klicke mit der Maus auf die Tasten und Pads oder nutze die Buchstaben auf der Computertastatur.

**Hinweis:** Die Ziffern 1 bis 8 sind die Akkord-Pads. V, B, N und M sind die ersten vier Schlagzeug-Pads.

## Mit einem SMK-37 mit der ursprünglichen Firmware spielen

Das funktioniert auch mit anderen MIDI-Keyboards.

1. Schließe die Kopfhörer oder den Lautsprecher an den Computer an.
2. Verbinde das Keyboard mit dem USB-Kabel und schalte es ein.
3. Öffne die Seite und klicke auf **Start**.
4. Erlaube MIDI, wenn der Browser danach fragt.
5. Spiele die Tasten. Prüfe, ob du den Flügel hörst.
6. Klicke auf **Set up the pads and knobs** (Pads und Regler einrichten).
7. Drücke die Pads, drehe die Regler und bewege die Fader, wie die Seite es dir sagt. Du kannst jeden Teil überspringen.

**Hinweis:** Du machst das nur einmal. Der Browser merkt es sich.

**Hinweis:** Die Knöpfe des Keyboards, zum Beispiel GLOBE oder SEQ, erreichen die Seite nicht. Klicke auf der Seite darauf.

**Hinweis:** Schalte die Arpeggio- und Akkordfunktionen am Keyboard selbst aus. Sonst spielt die Seite ihre Töne ebenfalls.

**Hinweis:** Das wurde nur mit einem simulierten Keyboard getestet. Wenn etwas bei deinem nicht funktioniert, öffne bitte ein Issue (eine Fehlermeldung).

## Mit einem SMK-37 mit Coral37 spielen

Jede Taste, jedes Pad, jeder Regler und jeder Knopf funktioniert auf der Seite, ohne Einrichtung. Das Keyboard zeigt denselben Bildschirm wie die Seite, und seine Pads und Knöpfe haben dieselben Lichter. Der Computer erzeugt den Ton, und das Keyboard selbst ist stumm.

1. Schließe die Kopfhörer an den Computer an.
2. Verbinde das Keyboard mit dem USB-Kabel und schalte es ein.
3. Öffne die Seite und klicke auf **Start**.
4. Erlaube der Seite, MIDI-Geräte zu steuern, wenn der Browser danach fragt.
5. Prüfe, ob das Keyboard denselben Bildschirm zeigt wie die Seite.

**Hinweis:** Die Seite und das Keyboard behalten ihre eigenen Muster und Einstellungen. Wenn du die Seite schließt, spielt das Keyboard wieder selbst, mit seinen eigenen.

## Sound from: Computer oder SMK-37

Mit Coral37 0.15.0 auf dem Keyboard und angeschlossenem USB-Kabel zeigt die Seite oben einen Schalter **Sound from** (Ton von).

- **Computer:** Der Computer erzeugt den Ton, wie zuvor. Das Keyboard ist stumm und zeigt den Bildschirm und die Lichter der Seite. Schließe die Kopfhörer an den Computer an.
- **SMK-37:** Das Keyboard erzeugt den Ton selbst. Schließe die Kopfhörer oder einen Lautsprecher an das Keyboard an. Die Seite liest die Musik und die Einstellungen des Keyboards. Sie läuft ohne Ton neben dem Keyboard mit und zeigt dasselbe auf dem großen Bildschirm.

Das Keyboard sendet sein Bild nicht an die Seite. Stattdessen berechnet die Seite dasselbe aus denselben Bewegungen deiner Hände. Wenn beide nicht dasselbe zeigen, meldet die Seite das und zeigt eine Schaltfläche **Match again** (Erneut abgleichen).

Unter dem Schalter zeigt die Seite, wie stark der Prozessor des Keyboards ausgelastet ist:

- die durchschnittliche Auslastung und die höchste Auslastung, in Prozent
- wie viele Stimmen erklingen
- Aussetzer im Ton
- Stimmen, die das Keyboard gestoppt hat, um Zeit zu sparen

Über 85 % Auslastung stoppt das Keyboard die ältesten Stimmen, damit der Ton nicht abreißt.

**Hinweis:** Die Maus und die Buchstabentasten spielen nicht, solange **SMK-37** gewählt ist.

**Hinweis:** Das Aufnehmen des Tons auf der Seite braucht **Computer**.

**Hinweis:** Deine eigene Musik auf der Seite bleibt getrennt. Sie ist zurück, wenn du **Computer** wählst.

## Die Grenzen des Keyboards finden

1. Schließe die Kopfhörer oder einen Lautsprecher an das Keyboard an.
2. Wähle **SMK-37** bei **Sound from** aus.
3. Wähle einen Klang mit K4.
4. Spiele einen vollen Akkord und halte ihn.
5. Schalte die Effekte nacheinander ein.
6. Drücke SEQ PLAY, um einen Rhythmus zu starten.
7. Schau auf die höchste Auslastung unter dem Schalter.
8. Vergleiche FM-, VA- und REC-Klänge auf dieselbe Weise.
9. Schreibe die Klänge auf, die über 85 % gehen.

## Die Verzögerung messen

Bluetooth-Kopfhörer spielen den Ton verspätet ab. Die Seite kann das messen, und dann korrigiert sie die Runde und den Sequenzer.

1. Setze die Kopfhörer auf.
2. Klicke auf **Measure the delay** (Verzögerung messen).
3. Klicke auf **Start the clicks** (Klicks starten).
4. Drücke bei jedem Klick, den du hörst, eine beliebige Taste.
5. Warte auf das Ergebnis. Der Test dauert etwa 15 Sekunden.

| Ergebnis | Was es bedeutet |
|---|---|
| Bis zu 40 ms | Es fühlt sich unmittelbar an. |
| 40 bis 90 ms | Du spürst es ein wenig. |
| Mehr als 90 ms | Du hörst jeden Ton deutlich, nachdem du die Taste gedrückt hast. |

**Hinweis:** Die Korrektur setzt aufgenommene Töne auf den Schritt, den du gehört hast. Sie kann einen live gespielten Ton nicht früher erklingen lassen.

**Hinweis:** Die Seite korrigiert höchstens 240 ms.

**Hinweis:** Miss noch einmal, wenn du die Kopfhörer wechselst.

## Deine Musik als Datei speichern

Eine Musikdatei enthält die Muster A bis H, den Song und deine eigenen Klänge. Die Seite kann sie vom Keyboard oder aus sich selbst lesen.

1. Klicke auf **Your music** (Deine Musik).
2. Wähle **on the keyboard** (auf dem Keyboard) oder **in this page** (auf dieser Seite) aus.
3. Klicke auf **Save to a file** (In Datei speichern).
4. Erlaube MIDI, wenn der Browser noch einmal fragt. Das Lesen der Muster braucht eine eigene Erlaubnis.
5. Prüfe, ob die Seite **Saved** (Gespeichert) zeigt. Die Datei ist in deinen Downloads.

## Eine Musikdatei zurückspielen

**Achtung:** Das ersetzt die Muster, den Song und die Klänge, die jetzt da sind. Die Seite speichert sie zuerst in einer anderen Datei.

1. Klicke auf **Your music**.
2. Wähle **on the keyboard** oder **in this page** aus.
3. Klicke auf **Open a file** (Datei öffnen) und wähle die Datei aus.
4. Lies die Frage und bestätige sie.
5. Ziehe das Kabel nicht ab, bis die Seite **Done** (Fertig) zeigt. Das Keyboard startet danach von selbst neu.
6. Drücke SEQ und dann SEQ PLAY. Prüfe, ob du dein Muster hörst.

**Hinweis:** Die Einstellungen ändern sich nicht, zum Beispiel die Lautstärke und die Farben.

**Hinweis:** Auf diesem Weg kannst du ein Muster vom Keyboard auf die Seite übernehmen und auch von der Seite auf das Keyboard.

## Den Ton aufnehmen

1. Klicke auf **Your music**.
2. Klicke auf **Record the sound** (Ton aufnehmen).
3. Klicke auf **Close** (Schließen) und spiele.
4. Klicke auf **Your music**. Der rote Punkt zeigt, dass die Seite noch aufnimmt.
5. Klicke auf **Stop and save** (Stoppen und speichern). Die Audiodatei ist in deinen Downloads.

**Hinweis:** Die Seite nimmt ihren eigenen Ton auf und braucht dafür **Computer** bei **Sound from**. Um ein Muster des Keyboards aufzunehmen, übernimm das Muster zuerst mit einer Musikdatei auf die Seite.

**Hinweis:** Eine Minute braucht etwa 10 MB.

## Was die Seite behält

Die Seite behält ihre eigenen Klänge, Muster, Einstellungen, Lautstärke und Fader-Stellungen im Browser. Sie sind von denen im Keyboard getrennt. Solange **Computer** gewählt ist, ändert alles, was du am Keyboard änderst, nur die Seite. Solange **SMK-37** gewählt ist, bleiben Änderungen auf dem Keyboard, und deine eigene Musik auf der Seite bleibt getrennt, bis du wieder **Computer** wählst.

## Wenn etwas nicht stimmt

- **Die Seite meldet, dass das Keyboard nichts sendet** (Coral37)**:** Drücke GLOBE am Keyboard und dann den rechten Pfeil. Prüfe, ob **MIDI OUT** (MIDI-Ausgang) eingeschaltet ist.
- **Das Keyboard zeigt seinen eigenen Bildschirm und nicht den der Seite** (Coral37)**:** Klicke auf das Symbol links neben der Adresse und erlaube die MIDI-Steuerung. Lade die Seite dann neu.
- **Der Ton der Kopfhörer ist dumpf und dünn:** Ein anderes Programm nutzt ihr Mikrofon. Schließe dieses Programm.
- **Die Seite und das Keyboard zeigen nicht dasselbe, solange SMK-37 gewählt ist:** Klicke auf **Match again**.
- **Es gibt keinen Ton:** Schau oben auf **Sound from**. Bei **SMK-37** kommt der Ton aus dem Keyboard. Prüfe bei **Computer**, welchen Ausgang Windows verwendet. Drehe dann K1 auf.
