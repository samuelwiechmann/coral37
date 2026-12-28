# CoralFlower Expressive USB hybrid · experimental build 1

The FM-1 boots into CoralFlower Expressive v9. Opening a USB-MIDI remote session gives a compatible RemoteFM1 host control of the panel and display. The host runs the selected .rfm1 module and produces its sound. Use the phone's audio output for the hosted instrument and the FM-1's output for standalone CoralFlower.

## Try the round trip

1. Save your current work and make a backup using the CoralFlower installer. Install the hybrid .fwsc on one FM-1 using the same local-file procedure as v9. Keep the other unit on a known working build for comparison. See [installation and rollback](EXPRESSION.md#install-and-restore).
2. Boot the unit and play a chord before connecting a host. Connect the FM-1 to a USB-host-capable phone with a data cable. A charger, ordinary MIDI use or remote discovery alone should leave CoralFlower playable.
3. Open RemoteFM1, select the FM-1's USB-MIDI port if prompted, and load a familiar .rfm1 module on the phone. Confirm the FM-1 displays the hosted module. Turn an encoder, tap a button, play softly and firmly, and compare the phone and panel displays. Record the app version if the device is missing or if the display stops updating.
4. End the session in the app. Play another local chord and check the voicing, chord highlights and AT mix. Repeat with a key held across the return. Release it, then strike it again. Repeat by unplugging while the FM-1 has its own power. A bus-powered FM-1 powers down on unplug.
5. To return to standalone v9 firmware, select the v9 .fwsc in the installer and restore your previous backup if needed.

The physical hybrid is the .fwsc. Existing .rfm1 modules stay on the phone and can be switched there without reflashing. The hybrid uses the USB-MIDI SysEx route of RemoteFM1 protocol 2. Its advertised capabilities describe the supported display encodings and controls. Rendering tiles directly avoids allocating another 115,200-byte full-colour framebuffer. A large screen change may appear progressively. USB audio playback, Bluetooth, Wi-Fi and vendor-bulk remote sessions are outside this build.

## Optional desktop hardware probe

Close the RemoteFM1 app, connect the physical unit to a computer, and install Python packages `mido` and `python-rtmidi` in a virtual environment. Run `python tools/cf_remote_probe.py` to list MIDI ports. Use the input and output names exactly as listed.

```sh
python tools/cf_remote_probe.py --input "input port name" --output "output port name"
```

The probe discovers the device, requests a session, checks the panel snapshot, waits for a physical encoder turn and ends the session. Add `--seconds 0` for discovery alone. Automated checks cannot confirm USB enumeration on a particular phone, display throughput under load or physical input feel.

[RemoteFM1 wire protocol](https://github.com/Quixotic7/RemoteFM1/blob/main/docs/PROTOCOL.md) · [Android host](https://github.com/Quixotic7/RemoteFM1Android)

## Build and bench results

The hybrid executable occupies 378,392 bytes of the 573,440-byte flash application region, 4,272 bytes more than Expressive v9. The linker reports 93,632 of 98,304 bytes in static RAM and 328,588 of 344,064 bytes in the buffer pool. These are link-time sizes. Busy-screen frame rate, real USB latency, CPU load and sustained audio performance still need measurements on the FM-1.

The protocol test drives the device implementation with independently encoded USB-MIDI SysEx messages and simulated panel, sensor and LCD hooks. The separate endpoint test exercises the actual USB packet parser, including maximum-size frames, oversize rejection, burst backpressure, and routing of backup and updater messages. The standalone expression, chord-voicing and backup regression suites run on the native emulator. The physical session handover, the modified Android APK and a full install/rollback on hardware remain unverified.
