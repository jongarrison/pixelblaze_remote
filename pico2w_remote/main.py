import json
import network
from machine import Pin
from time import sleep_ms, ticks_diff, ticks_ms

from pixelblaze import change_pattern


PIXELBLAZE_IP = "10.0.0.209"
WIFI_RETRY_MS = 15_000
LONG_PRESS_MS = 1000
PRESS_FLASH_MS = 300


def run_command(wlan, led_15, led_16, restart):
    """Send the selected command and show whether Pixelblaze confirmed it."""
    command = "Restart" if restart else "Next"
    success = False
    if wlan.isconnected():
        try:
            change_pattern(PIXELBLAZE_IP, restart)
            success = True
        except OSError as error:
            print("Pixelblaze", command, "failed or was not confirmed:", error)
    else:
        print("Pixelblaze", command, "not sent: Wi-Fi is not connected")

    led_15.off()
    if success:
        led_16.on()
        sleep_ms(1000)
    else:
        for _ in range(10):  # Ten half-second flashes take five seconds.
            led_16.on()
            sleep_ms(250)
            led_16.off()
            sleep_ms(250)
    led_16.off()
    led_15.on()


def main():
    # The internal pull-up reads 1 with the switch open. Pressing the button
    # connects GP11 to ground, so a press reads 0.
    button = Pin(11, Pin.IN, Pin.PULL_UP)
    led_15 = Pin(15, Pin.OUT, value=1)
    led_16 = Pin(16, Pin.OUT, value=0)

    # Keep the latest raw reading separate from the last accepted reading.
    # A mechanical switch can bounce between 0 and 1 during a press.
    stable_state = last_reading = button.value()
    changed_at = ticks_ms()
    press_started_at = None
    flash_started_at = None

    with open("settings.json") as settings_file:
        settings = json.load(settings_file)
    wlan = network.WLAN(network.STA_IF)  # Join a Wi-Fi network as a client.
    wlan.active(True)
    last_wifi_attempt = None

    while True:
        reading = button.value()
        now = ticks_ms()
        connected = wlan.isconnected()
        # Give Wi-Fi time to connect instead of restarting it on every poll.
        if connected:
            last_wifi_attempt = None
        elif last_wifi_attempt is None or ticks_diff(now, last_wifi_attempt) >= WIFI_RETRY_MS:
            last_wifi_attempt = now
            try:
                wlan.disconnect()
                wlan.connect(settings["wifi_ssid"], settings["wifi_password"])
            except OSError as error:
                print("Wi-Fi connection attempt failed:", error)

        if reading != last_reading:
            last_reading = reading
            changed_at = now

        if flash_started_at is not None and ticks_diff(now, flash_started_at) >= PRESS_FLASH_MS:
            led_15.on()
            flash_started_at = None

        # A press or release only counts after 30 ms without a change.
        # ticks_diff still works when the Pico's millisecond counter wraps.
        if reading != stable_state and ticks_diff(now, changed_at) >= 30:
            stable_state = reading
            if stable_state == 0:
                press_started_at = changed_at
                flash_started_at = now
                led_15.off()
            elif press_started_at is not None:
                # Choose the command on release. Use the start of each stable
                # transition so the release debounce doesn't add to the hold.
                restart = ticks_diff(changed_at, press_started_at) > LONG_PRESS_MS
                press_started_at = None
                if flash_started_at is not None:
                    sleep_ms(PRESS_FLASH_MS - ticks_diff(now, flash_started_at))
                    led_15.on()
                    flash_started_at = None
                run_command(wlan, led_15, led_16, restart)
                # Take a fresh reading after feedback. A button already held
                # down then is ignored until it is released and pressed again.
                stable_state = last_reading = button.value()
                changed_at = ticks_ms()

        sleep_ms(5)


if __name__ == "__main__":
    main()
