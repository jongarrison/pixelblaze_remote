# Developer setup: Pico 2 W playlist remote

This guide follows the macOS workflow used to develop the project. Python on
your computer runs the USB deployment tool. **MicroPython on the Pico** runs
the button program. You don't run `main.py` with desktop Python.

## 1. Install the desktop tools

1. Install [VS Code](https://code.visualstudio.com/download) and
   [Python 3](https://www.python.org/downloads/).
2. Open VS Code's **Terminal > New Terminal** and run `python3 --version` and
   `git --version`. If Git is missing on macOS, run `xcode-select --install`
   to install Apple's Command Line Tools, then reopen the terminal.
3. In VS Code, open **Extensions** and install **GitHub Copilot** from the
   GitHub publisher. Open Copilot Chat and sign in to a GitHub account with
   Copilot access. Copilot is useful for learning and editing; it isn't
   required to deploy the code.

## 2. Clone and open the project

Get the GitHub repository URL from the project maintainer. In VS Code, open the
Command Palette (`Cmd+Shift+P` on macOS), choose **Git: Clone**, paste the URL,
and choose where to save it. Once cloned, open `pico2w_remote` in VS Code
using **File > Open Folder**. If the repository is private, you'll need access
to it and may be asked to sign in.

You can also ask Copilot Chat: “Help me clone this GitHub repository and open it
in VS Code: `<repository URL>`.” Review any commands before approving them.

## 3. Create the project's Python environment

Open a VS Code terminal in `pico2w_remote` (the folder containing
[`deploy.sh`](deploy.sh) and [`requirements.txt`](requirements.txt)). Run:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
.venv/bin/mpremote --version
```

`.venv` keeps this project's tools separate from the rest of your computer.
`requirements.txt` pins the tested version of `mpremote`, which copies files
and talks to the Pico over USB. No activation step is needed: the deploy
script finds `.venv/bin/mpremote` automatically.

If you install Microsoft's **Python** extension for editor support, use
**Python: Select Interpreter** and choose `.venv`. Keep using the deploy script
instead of VS Code's **Run Python File** button for the firmware.

## 4. Prepare the Pico and Pixelblaze

- Use a **USB data cable**. A charge-only cable can power the Pico without
  making it appear in `mpremote`.
- The Pico 2 W needs MicroPython already installed. For a blank board, download
  the [Pico 2 W MicroPython UF2](https://micropython.org/download/RPI_PICO2_W/).
  Hold **BOOTSEL** while plugging the board in, then copy the UF2 to the USB
  drive that appears. The Pico restarts automatically. This is separate from
  deploying the program; you don't need BOOTSEL for normal updates.
- Follow the [wiring table](README.md) for the button and LEDs. In the Pixelblaze
  web UI, choose **Playlist** mode and add at least two different patterns so
  you can see both **Next** and **Restart** work.
- If your controller's address is different, update `PIXELBLAZE_IP` in
  [`main.py`](main.py). [Pixelblaze Discovery](http://discover.electromage.com/)
  can help you find it.

If you don't already have a `settings.json` in this folder, copy the
[`example_settings.json`](example_settings.json) template:

```sh
cp example_settings.json settings.json
```

Edit `settings.json` next to [`main.py`](main.py). Set `wifi_ssid` and
`wifi_password` to the name and password of a 2.4 GHz Wi-Fi network that can
reach Pixelblaze. `settings.json` is ignored by Git. Keep real credentials out
of the example file and Copilot Chat.

## 5. Deploy and test

```sh
.venv/bin/mpremote connect list
./deploy.sh
```

The script replaces the Pico's startup program and restarts it. Expect GP15 to
stay on when ready. A short press followed by release advances the playlist;
a hold longer than a second followed by release returns to its first entry.
GP16 lights for one second on success and flashes for five seconds if the Pico
cannot confirm the result.

For each edit, save and run `./deploy.sh` again. To see the Pico's messages, run
`.venv/bin/mpremote repl`. Press `Ctrl+]` to exit before redeploying, because
only one program can use the USB serial port at a time. If the Pico isn't
listed, check the USB cable and close other serial consoles. If it is listed
but GP16 flashes an error, check the Wi-Fi settings and confirm that the
Pixelblaze web page is reachable at the address in [`main.py`](main.py).

For an example of developing and testing the firmware in small steps with
Copilot, see the [development log](dev-notes/261222_DEV_LOG.md).
