# Pico 2 W: Pixelblaze playlist remote

- **Short press (1 second or less):** Release to advance to the next pattern.
- **Long press (more than 1 second):** Release to restart the playlist at its
  first entry, just like **Restart** in the Pixelblaze web interface.

The GP15 LED is steady while the Pico is ready. Pressing the button turns GP15
off for 300 ms, then back on while the Pico waits for the release or for a reply
from Pixelblaze. GP15 turns off during the result:

- **Success:** GP16 lights for 1 second. **Next** is confirmed by a changed
  pattern or playlist position. **Restart** is confirmed when the playlist is
  at its first entry, even if it was already there.
- **Failure or no confirmation:** GP16 flashes for 5 seconds.

After either result, GP16 turns off and GP15 returns to steady on. The Pico
ignores extra presses while sending a command or showing its result. Holding
the button never repeats a command.

| Part | Connection |
| --- | --- |
| Normally open button | GP11 (physical pin 15) to GND |
| First LED | GP15 (physical pin 20) to GND through a series resistor |
| Second LED | GP16 (physical pin 21) to GND through a series resistor |

Both LEDs are active-high: connect the anode toward the GPIO and the cathode
toward GND. Use a current-limiting resistor for each LED, such as 330 ohms.

## Load the demo

For the full VS Code, Copilot, Git, and hardware setup, see the
[developer setup guide](DEV_SETUP.md).

The Pico must already have MicroPython installed. From this folder, install
`mpremote` once if you don't have it:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
```

If you don't already have a `settings.json` in this folder, copy the
[`example_settings.json`](example_settings.json) template:

```sh
cp example_settings.json settings.json
```

Edit `settings.json` with the `wifi_ssid` and `wifi_password` for a 2.4 GHz
network that can reach Pixelblaze. This is the Pico's Wi-Fi password, not a
Pixelblaze password. `settings.json` is ignored by Git.

Plug in the Pico over USB, close any open serial console, and run:

```sh
./deploy.sh
```

The script copies this folder's settings as `/settings.json` on the Pico, copies
`pixelblaze.py` and `main.py`, and restarts the Pico. This replaces its startup
program. If multiple boards are connected, use
`.venv/bin/mpremote connect list` to find the Pico's port and pass it to the script,
for example `./deploy.sh /dev/cu.usbmodem1101` on macOS. If you already installed
`mpremote` outside this project's `.venv`, the script can find it on your PATH
or use the absolute path you supply in `MPREMOTE`.

Edit `PIXELBLAZE_IP` in `main.py` if the controller's address changes. Find its
current address at [Pixelblaze Discovery](http://discover.electromage.com/).
The Pico connects directly to that address on WebSocket port 81. If Wi-Fi is
down or the controller does not confirm the change, the Pico logs the error
over USB. The Pico can retry reading controller state, but it never sends
a command twice for one press. Pixelblaze reports state updates rather than a
command-specific acknowledgement, so an automatic or concurrent pattern change
can also count as confirmation. Use `.venv/bin/mpremote repl` (or `mpremote repl`
if it's on your PATH) to see errors.

## What to look for in the code

- `Pin.PULL_UP` keeps the input at `1` when the switch is open. Pressing the
  button connects it to ground, so it reads `0`.
- A mechanical switch can flicker between `0` and `1` as it moves. The program
  normally checks the input every 5 ms and waits until it has stayed unchanged
  for 30 ms before accepting a press or release. The press starts the LED
  sequence. The hold time decides which command is sent on release.
