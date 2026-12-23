#include <Arduino.h>
#include <ArduinoJson.h>
#include <LilyGoWatch.h>
#include <LittleFS.h>
#include <WiFi.h>

#include "pixelblaze.h"

namespace {
constexpr int buttonX = 120;
constexpr int buttonY = 112;
constexpr int buttonRadius = 62;
constexpr uint32_t longPressMs = 1000;
constexpr uint32_t debounceMs = 30;

TTGOClass *watch;
TFT_eSPI *screen;
IPAddress pixelblazeIp;
bool configured = false;

enum class Feedback { None, Success, Failure };
Feedback feedback = Feedback::None;
uint32_t feedbackStarted = 0;
bool buttonRed = false;

bool rawDown = false;
bool stableDown = false;
bool pressStartedOnButton = false;
bool waitForRelease = false;
uint32_t touchChanged = 0;
uint32_t pressStarted = 0;

void drawButton(bool lit, bool pressed = false)
{
    const uint16_t face = lit ? TFT_RED : pressed ? TFT_BLUE : TFT_DARKGREY;
    screen->fillCircle(buttonX, buttonY, buttonRadius, face);
    screen->drawCircle(buttonX, buttonY, buttonRadius, TFT_WHITE);
    screen->fillTriangle(buttonX - 26, buttonY - 19, buttonX - 26, buttonY + 19,
                         buttonX - 3, buttonY, TFT_WHITE);
    screen->fillTriangle(buttonX + 3, buttonY - 19, buttonX + 3, buttonY + 19,
                         buttonX + 26, buttonY, TFT_WHITE);
    buttonRed = lit;
}

void showStatus(const char *text)
{
    screen->fillRect(0, 181, screen->width(), 24, TFT_BLACK);
    screen->setTextColor(TFT_WHITE, TFT_BLACK);
    screen->drawCentreString(text, buttonX, 183, 2);
}

bool connectWifi()
{
    // Do not format the filesystem on a failed mount: it holds the settings.
    if (!LittleFS.begin()) {
        Serial.println("LittleFS unavailable. Upload data/settings.json with ./deploy.sh --settings.");
        return false;
    }
    fs::File file = LittleFS.open("/settings.json", "r");
    if (!file) {
        Serial.println("Missing /settings.json. See the Wi-Fi setup in README.md.");
        return false;
    }

    JsonDocument settings;
    const DeserializationError error = deserializeJson(settings, file);
    file.close();
    if (error) {
        Serial.printf("Invalid /settings.json: %s\n", error.c_str());
        return false;
    }
    const char *ssid = settings["wifi_ssid"];
    const char *password = settings["wifi_password"];
    const char *host = settings["pixelblaze_ip"];
    if (ssid == nullptr || ssid[0] == '\0' || password == nullptr ||
        host == nullptr || !pixelblazeIp.fromString(host)) {
        Serial.println("Set wifi_ssid, wifi_password, and a valid pixelblaze_ip in /settings.json.");
        return false;
    }

    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid, password);
    Serial.println("Joining Wi-Fi.");
    return true;
}

const char *idleStatus()
{
    if (!configured) {
        return "Upload Wi-Fi settings";
    }
    return WiFi.status() == WL_CONNECTED ? "Ready" : "Waiting for Wi-Fi";
}

void runCommand(bool restart)
{
    showStatus(restart ? "Restarting..." : "Advancing...");
    const bool online = configured && WiFi.status() == WL_CONNECTED;
    if (!online) {
        Serial.println("Command not sent: Wi-Fi is not connected.");
    }
    const bool success = online && changePattern(pixelblazeIp, restart);
    Serial.printf("%s: %s\n", restart ? "Restart" : "Next", success ? "confirmed" : "not confirmed");
    showStatus(success ? (restart ? "Restarted" : "Advanced") : (online ? "Not confirmed" : "Wi-Fi not ready"));
    feedback = success ? Feedback::Success : Feedback::Failure;
    feedbackStarted = millis();
    drawButton(true);
    waitForRelease = true;
}

void updateFeedback(uint32_t now)
{
    const uint32_t elapsed = now - feedbackStarted;
    const bool success = feedback == Feedback::Success;
    if (elapsed >= (success ? 1000U : 5000U)) {
        feedback = Feedback::None;
        drawButton(false);
        showStatus(idleStatus());
    } else {
        const bool lit = success || (elapsed / 250U) % 2 == 0;
        if (lit != buttonRed) {
            drawButton(lit);
        }
    }
}

void handleTouch(uint32_t now)
{
    int16_t x = 0;
    int16_t y = 0;
    const bool down = watch->getTouch(x, y);
    if (down != rawDown) {
        rawDown = down;
        touchChanged = now;
    }
    if (now - touchChanged < debounceMs) {
        return;
    }

    // A finger held during command feedback must lift before the next press.
    if (waitForRelease) {
        if (!down) {
            waitForRelease = false;
            stableDown = false;
        }
        return;
    }
    if (down == stableDown) {
        return;
    }
    stableDown = down;
    if (down) {
        const int dx = x - buttonX;
        const int dy = y - buttonY;
        pressStartedOnButton = dx * dx + dy * dy <= buttonRadius * buttonRadius;
        if (pressStartedOnButton) {
            pressStarted = touchChanged;
            drawButton(false, true);
        }
    } else if (pressStartedOnButton) {
        pressStartedOnButton = false;
        runCommand(touchChanged - pressStarted > longPressMs);
    }
}
}  // namespace

void setup()
{
    Serial.begin(115200);
    watch = TTGOClass::getWatch();
    watch->begin();
    watch->openBL();
    watch->setBrightness(180);
    screen = watch->tft;
    screen->fillScreen(TFT_BLACK);
    screen->setTextColor(TFT_WHITE, TFT_BLACK);
    screen->drawCentreString("Pixelblaze", buttonX, 16, 2);
    screen->drawCentreString("Tap: Next   Hold: Restart", buttonX, 215, 2);
    drawButton(false);
    configured = connectWifi();
    showStatus(idleStatus());
    Serial.println("Pixelblaze remote ready for touch.");
}

void loop()
{
    const uint32_t now = millis();
    if (feedback != Feedback::None) {
        updateFeedback(now);
    } else {
        static bool wasOnline = false;
        const bool online = configured && WiFi.status() == WL_CONNECTED;
        if (online != wasOnline) {
            Serial.println(online ? "Wi-Fi connected." : "Wi-Fi disconnected.");
            showStatus(idleStatus());
            wasOnline = online;
        }
        handleTouch(now);
    }
    delay(5);
}
