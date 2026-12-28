# Coral37 0.15.1 installieren

Diese Anleitung ist für ein **M-VAVE SMK-37 Pro** mit der ursprünglichen Firmware. Wenn du schon m-bootloader oder eine andere offene Firmware nutzt, lies die Hinweise in Teil 1 und Teil 2.

**Achtung:** Coral37 ist ein Hobbyprojekt. Du installierst es auf eigenes Risiko. Installiere es nicht auf einem SMK-37 Elite oder einem MKE-P37.

**Hinweis:** Frühere Versionen von Coral37 wurden auf einem echten SMK-37 Pro gespielt. Als dieser Text geschrieben wurde, war Version 0.15.1 nur auf einem Computer getestet.

Du brauchst:

- einen Computer mit Windows, macOS oder Linux
- ein USB-Datenkabel, das direkt am Computer angeschlossen ist und nicht über einen Hub
- [M-Flasher](https://jvitkauskas.github.io/m-apps/flasher/), ein kostenloses Programm, das den Speicher des Keyboards liest und schreibt
- die Datei `coral37-0.15.1.fwsc` von der [Projektseite](https://coral37.pages.dev/#get)
- Kopfhörer oder einen Lautsprecher, weil das Keyboard keinen eigenen Lautsprecher hat

**Hinweis:** M-Flasher stammt aus einem anderen Projekt. Seine [eigene Anleitung](https://jvitkauskas.github.io/m-apps/flasher/guide/) hat Bilder zu jedem Schritt. Wenn die Wörter auf deinem Bildschirm anders sind als die Wörter hier, folge jener Anleitung.

```
 Teil 1              Teil 2                Teil 3            Teil 4
 Vollsicherung ----> m-bootloader -------> Coral37 --------> erste Prüfung
 (dein Weg zurück)   (der Rettungsknopf)   (das Instrument)
```

## Teil 1: Eine vollständige Sicherung erstellen

Die Sicherung enthält die ursprüngliche Firmware, deine Klänge und die Kalibrierung, die das Werk für dein Keyboard gemessen hat. Niemand kann dir diese Daten noch einmal geben.

**Hinweis:** Die Schaltfläche DOWNLOAD MODE (Download-Modus) braucht Version 016 der ursprünglichen Firmware. Wenn M-Flasher das Keyboard nicht findet, aktualisiere zuerst die ursprüngliche Firmware mit dem Programm M-UPGRADE von M-VAVE.

1. Schließe alle Musikprogramme und alle Browserseiten, die das Keyboard nutzen.
2. Schalte das Keyboard ein.
3. Verbinde das USB-Kabel mit dem Keyboard und mit dem Computer.
4. Starte M-Flasher.
5. Klicke auf **DOWNLOAD MODE**. Das Keyboard startet neu, und sein Bildschirm kann dunkel bleiben.
6. Erlaube die Änderungen, wenn Windows nach Administratorrechten fragt. M-Flasher braucht sie für die USB-Verbindung.
7. Prüfe, ob M-Flasher ein SMK-37 zeigt.
8. Klicke auf **BACKUP FULL FLASH** (vollständigen Speicher sichern).
9. Klicke auf **SAVE FULL BACKUP** (vollständige Sicherung speichern) und wähle einen Ordner aus.
10. Prüfe, ob der Ordner eine `.bin`-Datei und eine `.json`-Datei mit demselben Namen enthält.
11. Kopiere beide Dateien an einen zweiten Ort, zum Beispiel auf einen USB-Stick.

**Achtung:** Mache nicht ohne diese beiden Dateien weiter. Sie sind dein Weg zurück zur ursprünglichen Firmware.

**Hinweis:** Wenn m-bootloader schon auf dem Keyboard ist, brauchst du die Schaltfläche nicht. Halte SEQ REC gedrückt und schalte das Keyboard ein.

**Hinweis:** Behalte die Sicherung für dich. Sie enthält auch die gespeicherten Bluetooth-Verbindungen deines Keyboards.

## Teil 2: m-bootloader installieren

Das ursprüngliche Startprogramm hat keinen Rettungsknopf. Wenn eine Firmware nicht startet, kannst du das Keyboard von außen nicht erreichen. m-bootloader fügt diesen Knopf hinzu: SEQ REC beim Einschalten.

**Achtung:** Lade das Keyboard zuerst auf. Schalte es während der Schritte 5 und 6 nicht aus und ziehe das USB-Kabel nicht ab.

1. Klicke auf **YES** (Ja), wenn M-Flasher **Install m-bootloader?** (m-bootloader installieren?) fragt. Wenn es nicht fragt, klicke auf **FLASH BOOTLOADER** (Bootloader schreiben) und wähle **M-BOOTLOADER** aus.
2. Lies die Liste der Änderungen.
3. Prüfe, ob die Liste nur den Boot-Bereich enthält.
4. Wenn die Liste noch etwas anderes enthält, brich ab und mache nicht weiter.
5. Bestätige die Änderung.
6. Warte, bis M-Flasher meldet, dass es fertig ist.

**Hinweis:** Wenn m-bootloader schon auf dem Keyboard ist, mache mit Teil 3 weiter.

## Teil 3: Coral37 installieren

**Achtung:** Wenn eine andere Firmware auf dem Keyboard ist, löscht der erste Start von Coral37 ihre Klänge und Einstellungen. Die Sicherung aus Teil 1 bewahrt sie auf. Ein Update von einem früheren Coral37 behält alles.

**Achtung:** Schalte das Keyboard während der Schritte 7, 8, 12 und 13 nicht aus. Ziehe das USB-Kabel nicht vor Schritt 9 ab.

1. Klicke auf **FLASH FIRMWARE** (Firmware schreiben).
2. Klicke auf **CHOOSE FILE** (Datei wählen) und wähle die Datei `coral37-0.15.1.fwsc` aus.
3. Klicke auf **REVIEW & FLASH** (Prüfen und schreiben).
4. Lies die Liste der Änderungen.
5. Prüfe, ob die Liste weder den Bootloader noch die Kalibrierung enthält.
6. Wenn die Liste eines davon enthält, brich ab und prüfe, ob du die richtige Datei gewählt hast.
7. Bestätige die Installation.
8. Warte, bis M-Flasher meldet, dass die Installation abgeschlossen ist.
9. Ziehe das USB-Kabel ab.
10. Schalte das Keyboard aus.
11. Berühre die beiden Räder nicht und schalte das Keyboard ein.
12. Prüfe, ob die sechzehn Pads nacheinander aufleuchten.
13. Warte, bis der Bildschirm die Namen der Akkord-Pads und der Schlagzeug-Pads zeigt.

**Hinweis:** M-Flasher kann warnen, dass die Einstellungen der beiden Firmwares unterschiedlich sind. Das ist richtig. Du hast die Sicherung.

## Teil 4: Die erste Prüfung

**Hinweis:** Schließe Kopfhörer oder einen Lautsprecher an. Das Keyboard startet leise, bei 12 % oder weniger. Drehe K1 langsam auf, bis du die Tasten gut hörst.

1. Prüfe, ob der Bildschirm **053 GRAND PIANO** zeigt.
2. Spiele die Tasten C, E und G zusammen. Prüfe, ob der Bildschirm ein großes **C** zeigt.
3. Halte das Pad MIN (Moll) gedrückt und spiele eine Taste. Prüfe, ob du einen ganzen Akkord hörst.
4. Lass das Pad los. Spiele eine Taste. Prüfe, ob du einen einzelnen Ton hörst.
5. Schlage die acht Pads auf der rechten Seite an. Prüfe, ob du Schlagzeug hörst.
6. Drücke SEQ REC. Prüfe, ob der Bildschirm **Round** (Runde) zeigt.
7. Drücke einige Tasten. Prüfe, ob die Töne im Takt zurückkommen.
8. Drücke SEQ REC. Prüfe, ob es still ist.

Wenn alle Schritte stimmen, öffne [die Spielanleitung](PLAY.md) und spiele.

Wenn ein Bedienelement nicht reagiert, nutze die Hardware-Prüfung am Ende dieser Seite.

## Zur ursprünglichen Firmware zurückkehren

**Achtung:** Schalte das Keyboard während der Schritte 11 und 12 nicht aus und ziehe das USB-Kabel nicht ab.

1. Schalte das Keyboard aus.
2. Verbinde das USB-Kabel.
3. Halte SEQ REC gedrückt und schalte das Keyboard ein.
4. Lass SEQ REC nach zwei Sekunden los. Der Bildschirm kann dunkel bleiben.
5. Starte M-Flasher.
6. Prüfe, ob M-Flasher ein SMK-37 zeigt.
7. Klicke auf **RESTORE FULL FLASH** (vollständigen Speicher wiederherstellen).
8. Wähle die `.bin`-Datei aus Teil 1 aus.
9. Schalte **Keep this unit's bootloader** (Bootloader dieses Geräts behalten) ein. Der Rettungsknopf bleibt dann erhalten.
10. Klicke auf **REVIEW & RESTORE** (Prüfen und wiederherstellen).
11. Bestätige die Änderung.
12. Warte, bis M-Flasher meldet, dass es fertig ist.
13. Ziehe das USB-Kabel ab.
14. Schalte das Keyboard aus und dann wieder ein. Die ursprüngliche Firmware braucht etwa eine halbe Minute zum Starten.

**Hinweis:** Die Sicherung bringt auch deine alten Klänge und Einstellungen zurück.

**Hinweis:** Wenn nach der Rückkehr jede Taste denselben Ton spielt, ist die Kalibrierung beschädigt. Stelle die vollständige Sicherung noch einmal wieder her. Wenn das nicht hilft, öffne die [Hilfeseite von genkigenki](https://genkigenki.github.io/smk37/help.html). Dort gibt es ein Reparaturprogramm dafür.

## Wenn das Keyboard nicht startet

1. Probiere die Schritte unter **Zur ursprünglichen Firmware zurückkehren** aus. SEQ REC funktioniert auch, wenn Coral37 beschädigt ist, weil m-bootloader es zuerst liest.
2. Wenn das Keyboard nicht auf SEQ REC reagiert, schalte es aus.
3. Halte OCTAVE - gedrückt und schalte das Keyboard ein.
4. Wenn das Licht von OCTAVE - einmal lang blinkt, lass den Knopf los und mache mit M-Flasher weiter.

**Hinweis:** Coral37 überwacht sich selbst. Nach zwei Abstürzen kurz nach dem Start öffnet es einen Bildschirm mit dem Titel SAFE MODE (Sicherer Modus) und nutzt die gespeicherten Daten nicht. Nach vier Abstürzen wechselt es von selbst in den Download-Modus.

**Wenn der Bildschirm SAFE MODE zeigt:**

1. Schreibe den Text auf dem Bildschirm auf.
2. Lass das Keyboard eine Minute lang eingeschaltet.
3. Schalte das Keyboard aus und dann wieder ein.
4. Prüfe, ob der Bildschirm die Namen der Pads zeigt.
5. Wenn SAFE MODE zurückkommt, stelle die Sicherung wieder her.

## Später eine neuere Version von Coral37 installieren

1. Schalte das Keyboard aus.
2. Verbinde das USB-Kabel.
3. Halte SEQ REC gedrückt und schalte das Keyboard ein.
4. Starte M-Flasher.
5. Erstelle eine neue vollständige Sicherung wie in Teil 1. Sie behält deine Muster und Klänge.
6. Installiere die neue Datei wie in Teil 3.

**Hinweis:** Coral37 behält deine Klänge, Muster und Einstellungen aus der früheren Version.

## Die Hardware-Prüfung

1. Drücke PATCH.
2. Drücke GLOBE.
3. Drücke den linken Pfeil. Der Bildschirm zeigt **Hardware check** (Hardware-Prüfung).
4. Drücke PARA. Die Prüfung öffnet sich.
5. Spiele jede Taste leise, dann kräftig. Prüfe, ob die Zahl nach **Key** (Taste) ohne Lücken von 1 bis 37 geht.
6. Drücke jedes Pad. Prüfe, ob sich das richtige Feld auf dem Bildschirm füllt.
7. Drücke jeden Knopf außer PATCH. Prüfe, ob der Bildschirm den Namen zeigt, der auf dem Knopf steht.
8. Drehe K1 bis K8. Prüfe, ob sich die Zahl des richtigen Reglers ändert.
9. Bewege jeden Fader von unten nach oben. Prüfe, ob F1 bis F4 von 0 bis 127 gehen.
10. Bewege das Pitchrad ganz nach oben und dann ganz nach unten. Prüfe, ob **Pitch** (Tonhöhe) auf 0 zurückgeht.
11. Bewege das Modulationsrad nach oben. Prüfe, ob **Mod** steigt.
12. Drücke PATCH, um die Prüfung zu verlassen.

![Die Hardware-Prüfung mit einer Taste, einem Pad, einem Fader, einem Regler, einem Knopf und dem Modulationsrad im Einsatz](../images/hardware-check-0.3.png)

Wenn ein Schritt fehlschlägt, [melde es](https://github.com/samuelwiechmann/coral37/issues) bitte. Schreibe den Schritt und die Zahlen auf dem Bildschirm auf.
