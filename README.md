# Coral37

Coral37 is free firmware for the **M-VAVE SMK-37 Pro**. It turns the keyboard into an instrument that you can play at once: one finger plays a whole chord, the pads show chords and drums in colours, and the menu stays out of the way.

![The start screen with the names of the pads](docs/images/start-0.12.0.png) ![A chord with its name on its colour, and the last notes on a staff](docs/images/staff-0.14.5.png)

- **[Play it in the browser](https://coral37.pages.dev/play/)** before you install anything. You need Chrome or Edge on a computer. Use the mouse, the computer keyboard, or an SMK-37 on the USB cable. An SMK-37 with Coral37 then shows the same screen and the same colours as the page. You can choose whether the computer or the keyboard makes the sound.
- **[Install it](docs/INSTALL.md)**, with a backup and a way back.
- **[How to play](docs/PLAY.md)**, with pictures.

## What it does

- **Chords with one finger.** Hold a pad, for example MIN or M7, and play a key. The screen names the chord, also when you play it with your whole hand.
- **Drums on the other eight pads**, played by hand or as a rhythm.
- **First steps on the screen.** A new keyboard shows what to press, and the light of this control blinks. The browser version has two courses.
- **The round.** A loop of eight steps in which every note fits. It is made for everybody, also for small children. The drums can have sixteen steps.
- **A sequencer** with eight patterns and a song. It records keys and drum pads together. It can copy a pattern and change it into a second part.
- **56 sounds**, for example a grand piano from recordings, a Rhodes, brass, a vibraphone on the pads, a cat and a dog.
- **The bass alone.** Hold OCTAVE -, and the keys play only the bass sound.
- **Effects on the faders.** All four down is a clean sound.
- **Five sets of colours** for the screen and the pads.
- **A controller for music software**, with one press of BT.

## Please read this first

- Coral37 is a hobby project. You install it at your own risk. It comes without any warranty.
- It is made and packaged for the **SMK-37 Pro**. There is no package for the Elite or the MKE-P37, because nobody has tried Coral37 on them.
- Make a full backup before you install it. You cannot download your own calibration data again. The [guide](docs/INSTALL.md) begins with the backup.
- Coral37 is not made, checked or supported by M-VAVE.

## Install, and go back

You need [M-Flasher](https://jvitkauskas.github.io/m-apps/flasher/), a free program for Windows, macOS and Linux. The complete steps are in [docs/INSTALL.md](docs/INSTALL.md). In short: make a full backup, install m-bootloader (it adds a rescue button), then install the file `coral37-0.17.0.fwsc`.

To return to the firmware that came with the keyboard, restore the backup with M-Flasher. The steps are in the section [Go back](docs/INSTALL.md#go-back-to-the-original-firmware).

The file and its checksum are on the [release page](https://github.com/samuelwiechmann/coral37/releases) and on the [page of the project](https://coral37.pages.dev/).

## In this repository

| Folder | What is in it |
|---|---|
| `firmware`, `tools`, `tests` | The firmware, its build tools and its tests |
| `desk` | The browser version. It runs the real firmware as WebAssembly. |
| `teach` | A page that shows the chords that you play, with eight short lessons |
| `docs` | The guides |
| `sounds` | The animal recordings, and where all recordings come from |
| `site` | The program that puts the web page together |
| `web` | The installer page of CoralFlower for the FM-1, unchanged. The build needs its icon font. |

[BUILDING.md](BUILDING.md) explains how to build everything.

## Where it comes from

Coral37 stands on the work of many people:

- **[Felucca](https://github.com/hugelton/Felucca)** by Leo Kuroshita (Hügelton Instruments): the open firmware platform
- **[ChoralRoot FM-1](https://github.com/Quixotic7/ChoralRootFM1)** by Quixotic7: chords, sensors, the SMK-37 update package
- **[CoralFlower](https://github.com/FicusFicusov/CoralFlower)** by Danil Tokarev: the chord instrument, the sequencer and the effects
- **Andrew Rasta** (andrii.tsyhanok): the port of CoralFlower to the SMK-37
- **[Melodee](https://github.com/keremimo/melodee)** by Kerem Kilic: the FM engine

[LICENSING.md](LICENSING.md) lists all parts, all recordings and their licences.

## Licence

Coral37 is free software under the GNU General Public License, version 3 only. You can use, study, share and change it. If you share a changed version, you must also share its source code under the same licence.

"M-VAVE", "SMK-37" and "FM-1" are trademarks of their owners.
