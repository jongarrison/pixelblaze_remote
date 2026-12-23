#include "pixelblaze.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebSocketsClient.h>

namespace {
constexpr uint32_t replyTimeoutMs = 2000;
constexpr uint32_t closeTimeoutMs = 350;

class GracefulWebSocket : public WebSocketsClient {
public:
    void close()
    {
        if (!isConnected()) {
            disconnect();
            return;
        }

        uint8_t normalClose[] = {0x03, 0xe8};  // WebSocket status 1000.
        const uint32_t started = millis();
        const bool acknowledged = sendFrame(&_client, WSop_close, normalClose, sizeof(normalClose)) &&
                                  waitForCloseReply(started);
        Serial.println(acknowledged ? "Pixelblaze WebSocket close confirmed."
                                    : "Pixelblaze WebSocket close not confirmed.");
        // Release TCP without sending a second Close frame.
        clientDisconnect(&_client);
    }

private:
    bool waitForCloseReply(uint32_t started)
    {
        while (_client.tcp && millis() - started < closeTimeoutMs) {
            const int next = _client.tcp->peek();
            if (next == 0x88) {
                // A server Close frame is unmasked and has at most 125 bytes.
                // Consume it here: the library would otherwise send another Close.
                _client.tcp->read();
                const int size = readCloseByte(started);
                if (size < 0 || size == 1 || size > 125) {
                    return false;
                }
                for (int i = 0; i < size; ++i) {
                    if (readCloseByte(started) < 0) {
                        return false;
                    }
                }
                return true;
            }
            if (next >= 0) {
                handleWebsocket(&_client);
            } else if (!_client.tcp->connected()) {
                return false;
            } else {
                delay(5);
            }
        }
        return false;
    }

    int readCloseByte(uint32_t started)
    {
        while (millis() - started < closeTimeoutMs) {
            const int byte = _client.tcp->read();
            if (byte >= 0 || !_client.tcp->connected()) {
                return byte;
            }
            delay(5);
        }
        return -1;
    }
};

struct PatternState {
    String program;
    int position = -1;  // The controller may omit the playlist position.
};

class PixelblazeConnection {
public:
    PixelblazeConnection()
    {
        socket.onEvent([this](WStype_t type, uint8_t *payload, size_t length) {
            if (type == WStype_DISCONNECTED || type == WStype_ERROR) {
                connectionLost = true;
            } else if (type == WStype_TEXT && waitingForState) {
                readMessage(payload, length);
            }
        });
    }

    ~PixelblazeConnection()
    {
        socket.close();
    }

    bool connect(const IPAddress &host)
    {
        socket.close();
        connectionLost = false;
        socket.begin(host, 81, "/", "");
        socket.setReconnectInterval(0);

        const uint32_t started = millis();
        socket.loop();  // Try immediately, even just after the watch boots.
        socket.setReconnectInterval(replyTimeoutMs);
        while (!connectionLost && millis() - started < replyTimeoutMs) {
            socket.loop();
            if (socket.isConnected()) {
                return true;
            }
            delay(5);
        }
        return false;
    }

    bool readState(PatternState &state)
    {
        waitingForState = true;
        stateReceived = false;
        const uint32_t started = millis();
        if (socket.sendTXT("{\"getConfig\":true}")) {
            while (!connectionLost && !stateReceived && millis() - started < replyTimeoutMs) {
                socket.loop();
                delay(5);
            }
        }
        waitingForState = false;
        if (stateReceived) {
            state = latest;
        }
        return stateReceived;
    }

    bool sendCommand(bool restart)
    {
        return socket.sendTXT(restart ? "{\"playlist\":{\"position\":0}}" : "{\"nextProgram\":true}");
    }

private:
    void readMessage(const uint8_t *payload, size_t length)
    {
        // Pixelblaze sends other updates on this socket. Keep only the fields we use.
        JsonDocument fields;
        fields["activeProgram"]["activeProgramId"] = true;
        fields["playlist"]["position"] = true;
        JsonDocument message;
        if (deserializeJson(message, payload, length, DeserializationOption::Filter(fields))) {
            Serial.println("Could not parse a Pixelblaze update.");
            return;
        }

        const char *program = message["activeProgram"]["activeProgramId"];
        if (program != nullptr && program[0] != '\0') {
            latest.program = program;
            latest.position = message["playlist"]["position"] | -1;
            stateReceived = true;
        }
    }

    GracefulWebSocket socket;
    PatternState latest;
    bool connectionLost = false;
    bool waitingForState = false;
    bool stateReceived = false;
};

bool confirmed(const PatternState &before, const PatternState &after, bool restart)
{
    if (restart) {
        return after.position == 0;  // Already at the first entry also counts.
    }
    return before.program != after.program ||
           (before.position >= 0 && after.position >= 0 && before.position != after.position);
}
}  // namespace

bool changePattern(const IPAddress &host, bool restart)
{
    PixelblazeConnection connection;
    PatternState before;
    if (!(connection.connect(host) && connection.readState(before))) {
        Serial.println("Retrying the initial Pixelblaze state request.");
        if (!(connection.connect(host) && connection.readState(before))) {
            Serial.println("Command not sent: no initial Pixelblaze state.");
            return false;
        }
    }

    PatternState after;
    if (connection.sendCommand(restart)) {
        delay(250);
        if (connection.readState(after) && confirmed(before, after, restart)) {
            return true;
        }
    }

    // A lost reply does not mean the command failed. Only retry reading state.
    if (connection.connect(host) && connection.readState(after) && confirmed(before, after, restart)) {
        return true;
    }
    Serial.println("Command attempted once, but Pixelblaze did not confirm it.");
    return false;
}
