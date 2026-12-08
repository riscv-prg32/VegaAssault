# Hardware Laboratory Guide (ESP32-C6 and ESP32-P4)

The cartridge built with `PRG32_ARCHITECTURE=esp32c6` (the default) is a portable ABI-table package. PRG32 documents that these packages run unchanged on the ESP32-C6 boards and on the ESP32-P4 DEV-KIT (`p4devkit1` profile).

## Procedure
1. Flash the resident PRG32 firmware to the board following the PRG32 guide (`python3 -m prg32 esp32c6 flash` or `python3 -m prg32 esp32p4 flash`). The cartridge is not the firmware.
2. Build: `./build.sh`, which produces `build/grendizer-vega-assault-86.prg32`.
3. Upload and start:
   - ESP32-C6 over USB: `python3 -m prg32 esp32c6 upload <cart> --command run`.
   - ESP32-P4 over its USB-UART bridge: `python3 -m prg32 esp32p4 upload <cart> --port /dev/cu.usbmodemXXXX --command run`.
   - Either board over Wi-Fi: `--url http://<board-ip>`. Add `--slot cartN` to keep other cartridges.
4. To play network co-op, join each console to the same Wi-Fi (`python3 -m prg32 esp32c6 wifi-set ...`). On each one choose NET CO-OP on the title screen; once the squadron is listed, press START in the lobby.
5. Check the following:
   - Display framing.
   - Every button, including transformation with UP or DOWN plus A.
   - Music on the left/right speakers and the mono-safe pan of effects.
   - Pause silence.
   - Each stage and boss.
   - That the high score survives a power cycle (`esp32c6 save-list` / `esp32p4 save-list` shows `name:Vega Assault`).

Do not open the board's serial port with a terminal program that toggles DTR/RTS. On the ESP32-P4 DEV-KIT this resets the chip; PRG32's own tools leave both lines asserted (observed on 2026-12-08).

## Hardware run 2026-12-08 (ESP32-P4 DEV-KIT)

The only board connected during the 2.0 work was identified with `esptool chip_id` as an **ESP32-P4 rev v1.3**, connected through a CH343 USB-UART bridge (`/dev/cu.usbmodem5B610972351`).

**Observed:**
- `prg32 esp32p4 upload … --command run` uploaded the 98,360-byte cartridge to `cart0`.
- The device reported protocol `prg32-io-1.0`, firmware **v1.9.0**, target `esp32p4`.
- The upload finished with "Vega Assault, running".
- The firmware log showed `loaded cartridge 'Vega Assault' (70260 bytes code, 75404 bytes memory, 28000 bytes audio)`, then the save store mounting for cartridge init. No fault, abort or panic was logged.
- `HELLO` 200 s later reported uptime 232 s and reset reason `POWERON`: no crash or reboot while the cartridge ran with key input.

**Not established:**
- A scripted session sent START, START and then A every 0.5 s for 60 s through the device protocol. The board returned no save record and logged no save write. The same script in QEMU, and the same input pattern in the host model (game over at 18 s), do produce the save.
- The cause on the P4 is unknown. Nobody looked at the screen during the run. Possible causes include input routing, the analog joystick, frame pacing, and the save path.
- Someone needs to watch the display and play once to confirm gameplay, sound and the save on this board.
- The final 2.0.0 build (SHA-256 `ddf2a2c4bef6c09ea08dc39bc90cc18a67137a466bf34b4a91e16a8f24377ebb`) was re-uploaded to `cart0` afterwards and reported running, ready for that check.

**Physical ESP32-C6:** not tested in this revision.
