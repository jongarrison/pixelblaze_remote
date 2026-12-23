# T-Watch 2020: Pixelblaze playlist remote

The screen has one round button with two right-pointing triangles. Tap and release within one second
to advance to the next pattern. Hold longer than one second and release to
restart the playlist at its first entry. The button lights red for one second
on confirmation and flashes red for five seconds if the command couldn't be
sent or confirmed. Touches during a command or its feedback are ignored.

## Set up the watch

Open this folder directly in VS Code and install the PlatformIO IDE extension.
The [build configuration](platformio.ini) targets the LilyGO T-Watch 2020 V1,
matching the Orb Talker setup. Check your watch revision before flashing
and close any serial monitor that already has the watch open.

## Wi-Fi settings

From this folder, if you don't already have `data/settings.json`, copy the
[`example_settings.json`](example_settings.json) template:

```sh
mkdir -p data
cp example_settings.json data/settings.json
```

Edit `data/settings.json` with the credentials for a 2.4 GHz Wi-Fi network
that can reach Pixelblaze. Set `pixelblaze_ip` to your controller's IPv4 address
(see [Pixelblaze Discovery](http://discover.electromage.com/)) and select
**Playlist** mode in the Pixelblaze web interface. Use at least two playlist
entries to try **Next** and **Restart**. Your settings file is ignored by Git
and is separate from the Pico's settings.

## Deploy and test

Connect the watch over USB and run these commands from this folder:

```sh
./deploy.sh --settings    # First-time setup or after changing settings.
./deploy.sh               # Build and upload the firmware.
```

After editing the code, rerun only `./deploy.sh`. It leaves the watch's
settings in place. The settings upload replaces the watch's LittleFS
filesystem with the contents of `data/`, so keep only intended files there.
If auto-detection selects the wrong port, add the watch's port as the last
argument (use `pio device list` to find it). The PlatformIO **Upload** and
**Upload Filesystem Image** tasks do the same work from VS Code.

Wait for **Ready**, then try a tap and a long hold. If you see **Upload Wi-Fi
settings** or the button flashes red, use the PlatformIO serial monitor at
115200 baud for details. Confirmation is based on the reported playlist
state, not a command-specific acknowledgement. The remote never resends a
playlist command for the same press. The serial monitor reports WebSocket
close confirmation separately from the command result.

## Read the code

- [`src/main.cpp`](src/main.cpp) handles touch, display feedback, and Wi-Fi.
- [`src/pixelblaze.cpp`](src/pixelblaze.cpp) sends playlist commands over
  WebSocket and checks the reported state.
