# Coral37 in the browser

The page **Play** runs the whole program of the keyboard on your computer. The computer makes the sound. If your SMK-37 has Coral37 0.15.0 or newer, the keyboard can also make the sound itself. The page is one file. It loads nothing else from the internet and sends nothing to it.

You need Chrome or Edge on a computer.

## Learn

1. Open the page and click **Start with the first steps**. Later, click **Learn** at the top.
2. Do what the line at the top says. The page marks the control in the drawing.

There are three parts:

- **First steps** shows the controls. It takes a few minutes.
- **Your first song** leads you from four chords to a song that you can save as a sound file.
- **Chords by feel** has eight short lessons about chords.

**Note:** You can skip each step, close the course and go on later. The browser remembers the place.

## Play without a keyboard

1. Open the page and click **Start**.
2. Click the keys and the pads with the mouse, or use the letters on the computer keyboard.

**Note:** The digits 1 to 8 are the chord pads. V, B, N and M are the first four drum pads.

## Play with an SMK-37 that has its original firmware

This also works with other MIDI keyboards.

1. Connect the headphones or the speaker to the computer.
2. Connect the keyboard with the USB cable, and switch it on.
3. Open the page and click **Start**.
4. Allow MIDI when the browser asks.
5. Play the keys. Make sure that you hear the grand piano.
6. Click **Set up the pads and knobs**.
7. Press the pads, turn the knobs and move the faders as the page tells you. You can skip each part.

**Note:** You do this only once. The browser remembers it.

**Note:** The buttons of the keyboard, for example GLOBE or SEQ, do not reach the page. Click them in the page.

**Note:** Switch off the arpeggio and the chord functions on the keyboard itself. If you do not, the page plays their notes too.

**Note:** This was tested only with a simulated keyboard. If something does not work with yours, please open an issue.

## Play with an SMK-37 that has Coral37

Every key, pad, knob and button works in the page, without a set-up. The keyboard shows the same screen as the page, and its pads and buttons have the same lights. The computer makes the sound, and the keyboard itself is silent.

1. Connect the headphones to the computer.
2. Connect the keyboard with the USB cable, and switch it on.
3. Open the page and click **Start**.
4. Allow the page to control MIDI devices when the browser asks.
5. Make sure that the keyboard shows the same screen as the page.

**Note:** The page and the keyboard keep their own patterns and settings. When you close the page, the keyboard plays by itself again, with its own.

## Sound from: Computer or SMK-37

With Coral37 0.15.0 on the keyboard and the USB cable connected, the page shows a switch **Sound from** at the top.

- **Computer:** the computer makes the sound, as before. The keyboard is silent and shows the screen and the lights of the page. Connect the headphones to the computer.
- **SMK-37:** the keyboard makes the sound itself. Connect the headphones or a speaker to the keyboard. The page reads the music and the settings of the keyboard. It runs beside the keyboard without sound and shows the same on the big screen.

The keyboard does not send its picture to the page. Instead, the page does the same calculation with the same actions of your hands. If the two do not show the same, the page says so and shows a button **Match again**.

Under the switch, the page shows how busy the processor of the keyboard is:

- the average load and the highest load, in percent
- how many voices sound
- gaps in the sound
- voices that the keyboard stopped to save time

Above 85 % load, the keyboard stops the oldest voices so that the sound does not break.

**Note:** The mouse and the letter keys do not play while **SMK-37** is chosen.

**Note:** Recording the sound in the page needs **Computer**.

**Note:** Your own music in the page stays separate. It is back when you choose **Computer**.

## Find the limits of the keyboard

1. Connect the headphones or a speaker to the keyboard.
2. Select **SMK-37** at **Sound from**.
3. Choose a sound with K4.
4. Play a full chord and hold it.
5. Turn on the effects, one after the other.
6. Press SEQ PLAY to start a rhythm.
7. Look at the highest load under the switch.
8. Compare FM, VA and REC sounds in the same way.
9. Write down the sounds that go over 85 %.

## Measure the delay

Bluetooth headphones play the sound late. The page can measure this, and then it corrects the round and the sequencer.

1. Put on the headphones.
2. Click **Measure the delay**.
3. Click **Start the clicks**.
4. Press any key with every click that you hear.
5. Wait for the result. The test takes about 15 seconds.

| Result | What it means |
|---|---|
| Up to 40 ms | It feels immediate. |
| 40 to 90 ms | You can feel it a little. |
| More than 90 ms | You hear each note clearly after you press it. |

**Note:** The correction puts recorded notes on the step that you heard. It cannot make a live note sound earlier.

**Note:** The page corrects 240 ms at most.

**Note:** Measure again when you change the headphones.

## Save your music as a file

A music file holds the patterns A to H, the song and your own sounds. The page can read them from the keyboard or from itself.

1. Click **Your music**.
2. Select **on the keyboard** or **in this page**.
3. Click **Save to a file**.
4. Allow MIDI if the browser asks again. Reading the patterns needs its own permission.
5. Make sure that the page shows **Saved**. The file is in your downloads.

## Put a music file back

**Caution:** This replaces the patterns, the song and the sounds that are there now. The page first saves them to another file.

1. Click **Your music**.
2. Select **on the keyboard** or **in this page**.
3. Click **Open a file** and select the file.
4. Read the question and confirm it.
5. Do not disconnect the cable until the page shows **Done**. The keyboard then starts again by itself.
6. Press SEQ, then SEQ PLAY. Make sure that you hear your pattern.

**Note:** The settings do not change, for example the volume and the colours.

**Note:** You can take a pattern from the keyboard into the page this way, and also from the page into the keyboard.

## Record the sound

1. Click **Your music**.
2. Click **Record the sound**.
3. Click **Close** and play.
4. Click **Your music**. The red point shows that the page still records.
5. Click **Stop and save**. The sound file is in your downloads.

**Note:** The page records its own sound, and needs **Computer** at **Sound from**. To record a pattern of the keyboard, first take the pattern into the page with a music file.

**Note:** One minute needs about 10 MB.

## What the page keeps

The page keeps its own sounds, patterns, settings, volume and fader positions in the browser. They are separate from those in the keyboard. While **Computer** is chosen, everything that you change on the keyboard changes the page only. While **SMK-37** is chosen, changes stay on the keyboard, and your own music in the page stays separate until you choose **Computer** again.

## If something is wrong

- **The page says that the keyboard sends nothing** (Coral37)**:** press GLOBE on the keyboard, then press the right arrow. Make sure that **MIDI OUT** is on.
- **The keyboard shows its own screen, and not the one of the page** (Coral37)**:** click the symbol to the left of the address and allow MIDI control. Then load the page again.
- **The sound of the headphones is dull and thin:** another program uses their microphone. Close that program.
- **The page and the keyboard do not show the same while SMK-37 is chosen:** click **Match again**.
- **There is no sound:** look at **Sound from** at the top. With **SMK-37**, the sound comes from the keyboard. With **Computer**, check which output Windows uses. Then turn K1.
