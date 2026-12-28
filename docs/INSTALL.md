# Install Coral37 0.16.0

This guide is for an **M-VAVE SMK-37 Pro** with the firmware that came with it. If you already use m-bootloader or another open firmware, read the notes in part 1 and part 2.

**Caution:** Coral37 is a hobby project. You install it at your own risk. Do not install it on an SMK-37 Elite or an MKE-P37.

**Note:** Earlier versions of Coral37 were played on one real SMK-37 Pro. When this text was written, version 0.16.0 was tested only on a computer.

You need:

- a computer with Windows, macOS or Linux
- a USB data cable, connected directly to the computer and not through a hub
- [M-Flasher](https://jvitkauskas.github.io/m-apps/flasher/), a free program that reads and writes the memory of the keyboard
- the file `coral37-0.16.0.fwsc` from the [project page](https://coral37.pages.dev/#get)
- headphones or a speaker, because the keyboard has no speaker of its own

**Note:** M-Flasher comes from another project. Its [own guide](https://jvitkauskas.github.io/m-apps/flasher/guide/) has pictures of each step. If the words on your screen are different from the words here, follow that guide.

```
 part 1           part 2                part 3             part 4
 full backup ---> m-bootloader -------> Coral37 ---------> first check
 (your way back)  (the rescue button)   (the instrument)
```

## Part 1: Make a full backup

The backup holds the original firmware, your sounds, and the calibration that the factory measured for your keyboard. Nobody can give you this data again.

**Note:** The button DOWNLOAD MODE needs version 016 of the original firmware. If M-Flasher does not find the keyboard, update the original firmware first with the program M-UPGRADE from M-VAVE.

1. Close all music software and all browser pages that use the keyboard.
2. Switch on the keyboard.
3. Connect the USB cable to the keyboard and to the computer.
4. Start M-Flasher.
5. Click **DOWNLOAD MODE**. The keyboard starts again, and its screen can stay dark.
6. Permit the changes if Windows asks for administrator rights. M-Flasher needs them for the USB connection.
7. Make sure that M-Flasher shows an SMK-37.
8. Click **BACKUP FULL FLASH**.
9. Click **SAVE FULL BACKUP** and choose a folder.
10. Make sure that the folder contains one `.bin` file and one `.json` file with the same name.
11. Copy both files to a second place, for example a USB stick.

**Caution:** Do not continue without these two files. They are your way back to the original firmware.

**Note:** If m-bootloader is already on the keyboard, you do not need the button. Hold SEQ REC and switch on the keyboard.

**Note:** Keep the backup private. It also holds the saved Bluetooth connections of your keyboard.

## Part 2: Install m-bootloader

The original start program has no rescue button. If a firmware does not start, you cannot reach the keyboard from outside. m-bootloader adds this button: SEQ REC while you switch on.

**Caution:** Charge the keyboard first. Do not switch it off and do not disconnect the USB cable during steps 5 and 6.

1. Click **YES** when M-Flasher asks **Install m-bootloader?**. If it does not ask, click **FLASH BOOTLOADER** and select **M-BOOTLOADER**.
2. Read the list of changes.
3. Make sure that the list contains only the boot area.
4. If the list contains anything else, cancel and do not continue.
5. Confirm the change.
6. Wait until M-Flasher reports that it is complete.

**Note:** If m-bootloader is already on the keyboard, continue with part 3.

## Part 3: Install Coral37

**Caution:** If another firmware is on the keyboard, the first start of Coral37 clears its sounds and settings. The backup from part 1 keeps them. An update from an earlier Coral37 keeps everything.

**Caution:** Do not switch off the keyboard during steps 7, 8, 12 and 13. Do not disconnect the USB cable before step 9.

1. Click **FLASH FIRMWARE**.
2. Click **CHOOSE FILE** and select the file `coral37-0.16.0.fwsc`.
3. Click **REVIEW & FLASH**.
4. Read the list of changes.
5. Make sure that the list does not contain the bootloader or the calibration.
6. If the list contains one of them, cancel and make sure that you chose the correct file.
7. Confirm the installation.
8. Wait until M-Flasher reports that the installation is complete.
9. Disconnect the USB cable.
10. Switch the keyboard off.
11. Do not touch the two wheels, and switch the keyboard on.
12. Make sure that the sixteen pads light up one after the other.
13. Wait until the screen shows the names of the chord pads and the drum pads.

**Note:** M-Flasher can warn that the settings of the two firmwares are different. This is correct. You have the backup.

## Part 4: The first check

**Note:** Connect headphones or a speaker. The keyboard starts quietly, at 12 % or less. Turn K1 up slowly until you hear the keys well.

1. Make sure that the screen shows **053 GRAND PIANO**.
2. Play the keys C, E and G together. Make sure that the screen shows a large **C**.
3. Hold the pad MIN and play one key. Make sure that you hear a whole chord.
4. Let go of the pad. Play one key. Make sure that you hear a single note.
5. Hit the eight pads on the right side. Make sure that you hear drums.
6. Press SEQ REC. Make sure that the screen shows **Round**.
7. Press some keys. Make sure that the notes come back in time.
8. Press SEQ REC. Make sure that it is quiet.

If all steps are correct, open [the playing guide](PLAY.md) and play.

If a control does not react, use the hardware check at the end of this page.

## Go back to the original firmware

**Caution:** Do not switch off the keyboard and do not disconnect the USB cable during steps 11 and 12.

1. Switch off the keyboard.
2. Connect the USB cable.
3. Hold SEQ REC and switch on the keyboard.
4. Release SEQ REC after two seconds. The screen can stay dark.
5. Start M-Flasher.
6. Make sure that M-Flasher shows an SMK-37.
7. Click **RESTORE FULL FLASH**.
8. Select the `.bin` file from part 1.
9. Turn on **Keep this unit's bootloader**. The rescue button then stays.
10. Click **REVIEW & RESTORE**.
11. Confirm the change.
12. Wait until M-Flasher reports that it is complete.
13. Disconnect the USB cable.
14. Switch the keyboard off, then on. The original firmware needs about half a minute to start.

**Note:** The backup also brings back your old sounds and settings.

**Note:** If every key plays the same note after you go back, the calibration is damaged. Restore the full backup again. If this does not help, open the [help page of genkigenki](https://genkigenki.github.io/smk37/help.html). It has a repair program for this.

## If the keyboard does not start

1. Try the steps of **Go back to the original firmware**. SEQ REC works also when Coral37 is broken, because m-bootloader reads it first.
2. If the keyboard does not react to SEQ REC, switch it off.
3. Hold OCTAVE - and switch on the keyboard.
4. If the light of OCTAVE - gives one long blink, release the button and continue with M-Flasher.

**Note:** Coral37 watches itself. After two crashes shortly after the start, it opens a screen with the title SAFE MODE and does not use the saved data. After four crashes, it goes to the download mode by itself.

**If the screen shows SAFE MODE:**

1. Write down the text on the screen.
2. Leave the keyboard on for one minute.
3. Switch the keyboard off, then on.
4. Make sure that the screen shows the names of the pads.
5. If SAFE MODE comes back, restore the backup.

## Install a newer version of Coral37 later

1. Switch off the keyboard.
2. Connect the USB cable.
3. Hold SEQ REC and switch on the keyboard.
4. Start M-Flasher.
5. Make a new full backup, as in part 1. It keeps your patterns and sounds.
6. Install the new file, as in part 3.

**Note:** Coral37 keeps your sounds, patterns and settings from the earlier version.

## The hardware check

1. Press PATCH.
2. Press GLOBE.
3. Press the left arrow. The screen shows **Hardware check**.
4. Press PARA. The check opens.
5. Play every key softly, then hard. Make sure that the number after **Key** goes from 1 to 37 without gaps.
6. Press every pad. Make sure that the correct field on the screen fills.
7. Press every button except PATCH. Make sure that the screen shows the name that is printed on the button.
8. Turn K1 to K8. Make sure that the number of the correct knob changes.
9. Move each fader from the bottom to the top. Make sure that F1 to F4 go from 0 to 127.
10. Move the pitch wheel fully up, then fully down. Make sure that **Pitch** returns to 0.
11. Move the mod wheel up. Make sure that **Mod** rises.
12. Press PATCH to leave the check.

![The hardware check with a key, a pad, a fader, a knob, a button and the mod wheel in use](images/hardware-check-0.3.png)

If a step fails, please [report it](https://github.com/samuelwiechmann/coral37/issues). Write down the step and the numbers on the screen.
