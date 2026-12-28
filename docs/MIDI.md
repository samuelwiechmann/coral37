# Every MIDI message

This page lists what Coral37 sends over USB, and what it accepts. The teaching web page can be built from it.

All numbers are decimal. Channels count from 1 to 16. Note 60 is the middle C, and the lowest key of the keyboard is note 48.

These messages were tested on the computer, in an emulator that runs the real program.

## The idea

Coral37 separates **what you do** from **what sounds**.

```
 You press one key  -------------------------->  channel 14   the key itself
 You hold a chord pad  ----------------------->  channel 13   the pad itself
                     |
                     v
            Coral37 makes the music
                     |
                     +----------------------->  channel 1    the notes of the chord
                     +----------------------->  channel 2    the bass
                     +----------------------->  channel 10   the drums
```

A teaching page reads channel 14 to know which key was pressed. It reads channel 1 to show the notes that this key made.

There are four modes. Coral37 is always in exactly one of them.

| Mode | How it starts | What the cable carries |
|---|---|---|
| Playing | Switch on, or press PATCH | The music and the controls, on separate channels |
| Controller | Press BT | Only the controls. The keyboard itself is silent. |
| Remote mode | A program asks for the keyboard | The messages of RemoteFM1 |
| Twin | Coral37 in the browser asks for the keyboard | The controls, and in the other direction the screen and the lights |

## Playing: the music

These are the channels of a new keyboard. The page **Channels** in GLOBE changes them.

| Channel | Message | Number | Value | Meaning |
|---|---|---|---|---|
| 1 | Note on, note off | the note | velocity | A note of the chord, of the arpeggio or of a single key |
| 1 | Control change | 74 | 64 to 127 | Mod wheel, while its job is Brighter (the first setting). At rest, and with another job, it is 64. |
| 1 | Pitch bend | none | 0 to 16383 | Pitch wheel. At rest it is 8192. |
| 2 | Note on, note off | the note | velocity | The bass |
| 2 | Pitch bend | none | 0 to 16383 | Pitch wheel |
| 3 | Note on, note off | the note | velocity | The layer sound. The buttons do not use it. |
| 10 | Note on, note off | see the next table | velocity | The rhythm, and the drums that are played by hand |

The drum notes on channel 10:

| Drum | Kick | Snare | Clap | Closed hat | Open hat | Tom | Rim | Bell |
|---|---|---|---|---|---|---|---|---|
| Note | 36 | 38 | 39 | 42 | 46 | 47 | 37 | 56 |

**Note:** A drum by hand has a pad message on channel 13 at the same moment. A drum of the rhythm has none. This is how a page tells them apart.

**Note:** The pedal lengthens the notes on channel 1 and 2 by itself. The note off comes when the note really ends. No control change 64 is sent on these channels.

## Playing: what the hands do

| Channel | Message | Number | Value | Meaning |
|---|---|---|---|---|
| 14 | Note on, note off | 48 to 84 | velocity | The key that is pressed. OCTAVE does not change this number. |
| 14 | Pitch bend | none | 0 to 16383 | Pitch wheel. At rest it is 8192. |
| 14 | Control change | 1 | 0 to 127 | Mod wheel |
| 14 | Control change | 3 | 0 or 1 | The mode: 0 is playing, 1 is controller |
| 14 | Control change | 20 to 27 | 64 plus or minus clicks | Knobs K1 to K8. 65 is one click to the right, 62 is two clicks to the left. |
| 14 | Control change | 28 to 31 | 0 to 127 | Faders 1 to 4 |
| 14 | Control change | 64 | 0 or 127 | Pedal |
| 14 | Control change | 102 to 119 | 127 pressed, 0 released | Buttons, see below |
| 13 | Note on, note off | 36 to 51 | velocity | Pads, see below |
| 13 | Polyphonic pressure | 36 to 51 | 0 to 127 | How hard a pad is held. At most 50 messages each second for one pad. |

## Controller: the same controls on two usual channels

The numbers are the same as above. Only the channels change, and the knobs send positions.

| Channel | Message | Number | Value | Meaning |
|---|---|---|---|---|
| 1 | Note on, note off | the note | velocity | Keys. Without OCTAVE they are 48 to 84. |
| 1 | Pitch bend | none | 0 to 16383 | Pitch wheel |
| 1 | Control change | 1 | 0 to 127 | Mod wheel |
| 1 | Control change | 20 to 27 | 0 to 127 | Knobs K1 to K8. Each one starts at 64. A fast turn makes larger steps. |
| 1 | Control change | 28 to 31 | 0 to 127 | Faders 1 to 4 |
| 1 | Control change | 64 | 0 or 127 | Pedal |
| 1 | Control change | 102 to 119 | 127 pressed, 0 released | Buttons, except BT and PATCH |
| 10 | Note on, note off | 36 to 51 | velocity | Pads |
| 10 | Polyphonic pressure | 36 to 51 | 0 to 127 | How hard a pad is held |

OCTAVE - and OCTAVE + move the keys by whole octaves, up to three in each direction. They also send their own control change.

BT and PATCH leave the controller mode. They send nothing.

The mode message (control change 3 on channel 14) is sent here too.

## Pad numbers

```
 top row      44   45   46   47   |   48     49      50     51
             DIM  MIN  MAJ  SUS   |  kick   snare   clap   hat

 bottom row   36   37   38   39   |   40     41      42     43
              6    m7   M7   9    |  open   tom     rim    bell
```

## Button numbers

| Button | Control change | Button | Control change |
|---|---|---|---|
| KNOB BANK | 102 | SCALE | 110 |
| FADER BANK | 103 | CHORD | 111 |
| Left arrow | 104 | GLOBE | 112 |
| Right arrow | 105 | BT | 113 |
| OCTAVE - | 106 | PATCH | 114 |
| OCTAVE + | 107 | PARA | 115 |
| ARP | 108 | FX | 116 |
| NOTE REPEAT | 109 | SEQ | 117 |
| | | SEQ PLAY | 118 |
| | | SEQ REC | 119 |

## What Coral37 accepts while it plays

| Channel | Message | Effect |
|---|---|---|
| 14 | Control change 3 with the value 127 | Coral37 sends the mode, the wheels and the pedal again. |
| 1 to 12, 15, 16 | Note on, note off | Plays the note as if a key was pressed. A held chord pad turns it into a chord. |
| 1, 2 | Pitch bend | Bends the chord sound or the bass sound. |
| 1, 2 | Control change 120 | Stops the sound of the chords or of the bass at once. |
| 13, 14 | Everything else | Ignored, so that the own messages cannot come back as notes. |

Coral37 ignores a message that comes back within 120 milliseconds after it was sent. Music software that returns everything therefore causes no double notes.

In the controller mode, Coral37 ignores all notes from the computer.

The setting **NOTES IN** on the page **MIDI** in GLOBE and the setting **IN CH** on the page **Play** change what incoming notes do. This table describes the settings of a new keyboard. The setting **CLOCK** can send or follow the MIDI clock over USB. It is off on a new keyboard.

## The 3.5 mm socket

From version 0.11.0, the 3.5 mm MIDI socket sends MIDI. It cannot receive. It works without USB, and the USB settings do not change it. The setting is **CABLE** on the page **MIDI** in GLOBE.

| CABLE | What the socket sends |
|---|---|
| Off | Nothing |
| Clock | The MIDI clock, 24 pulses for each beat, all the time. A start when a rhythm, a pattern or the round starts, and a stop when it ends. This is the first setting. |
| Clock + notes | The clock and the notes of the chords, the bass, the layer and the drums, on the channels of the page **Channels** |

The messages of the panel on the channels 13 to 16 never go to the socket.

## Advice for the web page

1. Open the input and the output whose name contains `CoralFlower FM-1`.
2. Send control change 3 with the value 127 on channel 14. The answer tells the mode and the position of the wheels and the pedal.
3. Read the mode again whenever control change 3 arrives on channel 14.
4. Clear all shown keys and notes when the mode changes or when the cable is disconnected.
5. Do not return messages to the keyboard.
6. Treat a note on with the velocity 0 as a note off.

**Note:** The position of a fader is known only after it moves for the first time.

**Note:** The page does not get old notes when it opens. When no program reads for half a second, Coral37 throws away what waits. It sends only the missing note offs and the present state later.

## Advice for music software

- To record what sounds, select channel 1 for the chords, channel 2 for the bass and channel 10 for the drums. A track that listens to all channels also records the keys and pads of channels 13 and 14.
- **MIDI OUT** on the page **MIDI** in GLOBE switches all messages of the playing mode off. There is no separate switch for channels 13 and 14. The controller mode always sends.

## Remote mode

Remote mode uses protocol 2 of RemoteFM1. Its complete description is `docs/PROTOCOL.md` in the project `Quixotic7/RemoteFM1`. To every program, the SMK-37 looks like an FM-1 with 27 keys, 14 buttons and 7 knobs.

| SMK-37 | What the program gets |
|---|---|
| Keys F3 to G5 | The 27 keys: notes 53 to 79 on channel 16, with real velocity when the program asks for it, else 100 |
| Pads 1 to 16 | The 16 white keys F3 to G5 in reading order, with the velocity of the pad |
| ARP, NOTE REPEAT, SCALE, CHORD, GLOBE, BT | FX, SEL, ENV, LFO, EDIT, GLO: notes 2 to 7 on channel 15 |
| PATCH, PARA, FX, SEQ, SEQ PLAY, SEQ REC | HOME, SAVE, ARP, SEQ, PLAY, REC: notes 8 to 13 on channel 15 |
| OCTAVE - and OCTAVE + | OCT- and OCT+: notes 0 and 1 on channel 15 |
| K1 | MASTER: control changes 7 and 39 on channel 15 |
| K2, K3, K4 | SELECT, ALGORITHM, PRESETS: control changes 16, 17 and 22 on channel 15 |
| K5 to K8, and faders 1 to 4 | KNOB 1 to 4: control changes 18 to 21 on channel 15 |
| Left and right arrow | One click of SELECT |
| The ten outer keys | MIDI input of the program: notes 48 to 52 and 80 to 84 on channel 1 |
| Wheels and pedal | MIDI input of the program: pitch bend, control changes 1 and 64 on channel 1 |
| KNOB BANK, FADER BANK | MIDI input of the program: control changes 110 and 111 on channel 1 |

The program draws the screen. It also controls the lights of the buttons and the pads.

The remote mode ends when the program ends it or the cable is disconnected. It also ends when no message arrives for the time that the program asked for. This time is usually 3 seconds and never more than 5 seconds. Then the keyboard plays again by itself, with the same sound and volume as before.

## The twin

From version 0.12.1, Coral37 in the browser can use the keyboard as its own panel. The computer draws the screen, sets the lights and makes the sound. The keyboard is silent and sends what the hands do, on the channels 14 and 13 as while it plays. It sends this also when **MIDI OUT** is off.

The messages have the form of RemoteFM1: `F0 7D 52 46`, a number, the content in groups of 7 bits, `F7`. Three numbers are Coral37's own:

| Number (hexadecimal) | Direction | Content |
|---|---|---|
| 70 | To the keyboard | 1 and a time in milliseconds (2 bytes, the low one first): begin. 0: end. |
| 71 | From the keyboard | The answer to "begin": the version of this function (1), and where the four faders stand |
| 72 | To the keyboard | The lights: 3 bytes with one bit for each button, then red, green and blue for each of the 16 pads |

The pictures use the message TILES (12) of RemoteFM1, and the keyboard answers each picture with FRAME_ACK (52). A program sends the next picture only after this answer.

The twin ends when the program ends it, when the cable is disconnected, or when no message arrives for the time that the program asked for. This time is never more than 5 seconds. An older version of Coral37 does not answer the number 70.

## Sound from the keyboard, the page beside it

From version 0.15.0, the page can also run beside the keyboard. The keyboard makes the sound and draws its own screen. It sends what the hands do, on the channels 14 and 13, also when **MIDI OUT** is off. The page does the same calculation without sound. The form of the messages is the same as in the twin.

| Number (hexadecimal) | Direction | Content |
|---|---|---|
| 73 | To the keyboard | 1 and a time in milliseconds (2 bytes, the low one first): begin. 2: a sign of life. 0: end. |
| 74 | From the keyboard | The answer to "begin": 1, and where the four faders stand |
| 75 | From the keyboard, four times a second | 18 bytes, see below |

The 18 bytes of number 75, with the low byte first where there are two:

1. The version of this message (1)
2. The average load of the processor, in percent
3. The highest load in the last second, in percent
4. The number of blocks of sound that came too late (2 bytes)
5. The number of voices
6. The number of voices that were cut (2 bytes)
7. The screen
8. The place of the sound (2 bytes)
9. The place of the bass sound (2 bytes)
10. The tempo (2 bytes)
11. Bits: 1 sequencer, 2 rhythm, 4 round, 8 controller
12. The number of voices that were stopped because of the load (2 bytes)

It ends when the page ends it, when the cable is disconnected, or when no message arrives for the time that the page asked for. An older version of Coral37 does not answer the number 73.
