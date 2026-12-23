"""Talk to Pixelblaze using the same WebSocket commands as its web page."""

import binascii
import hashlib
import json
import os
import socket
from time import sleep_ms, ticks_add, ticks_diff, ticks_ms


_WEBSOCKET_GUID = b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11"


def _client_frame(opcode, payload):
    # A frame is one WebSocket message with a header. Client frames must mask
    # the payload; our small commands fit in the short (up to 125 bytes) format.
    mask = os.urandom(4)
    masked = bytes(value ^ mask[i % 4] for i, value in enumerate(payload))
    return bytes((0x80 | opcode, 0x80 | len(payload))) + mask + masked


def _read_exact(sock, size, deadline):
    # TCP can deliver a message in pieces. Read only the bytes we need for
    # this part of the frame, and use one deadline even if it takes many reads.
    data = bytearray()
    while len(data) < size:
        remaining = ticks_diff(deadline, ticks_ms())
        if remaining <= 0:
            raise OSError("Timed out waiting for Pixelblaze pattern state")
        sock.settimeout(remaining / 1000)
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise OSError("Pixelblaze closed the connection")
        data.extend(chunk)
    return bytes(data)


def _read_frame(sock, deadline):
    first, second = _read_exact(sock, 2, deadline)
    if not first & 0x80 or second & 0x80:
        raise OSError("Unexpected Pixelblaze WebSocket frame")
    size = second & 0x7F
    if size == 127:
        raise OSError("Pixelblaze WebSocket frame is too large")
    if size == 126:
        size = int.from_bytes(_read_exact(sock, 2, deadline), "big")
    if size > 16_384:
        raise OSError("Pixelblaze WebSocket frame is too large")
    return first & 0x0F, _read_exact(sock, size, deadline)


def _read_pattern_state(sock):
    deadline = ticks_add(ticks_ms(), 2000)
    while True:
        opcode, payload = _read_frame(sock, deadline)
        if opcode == 8:
            raise OSError("Pixelblaze closed the WebSocket")
        if opcode == 9:
            sock.sendall(_client_frame(10, payload))  # Reply to Ping with Pong.
        if opcode != 1:
            continue

        try:
            message = json.loads(payload.decode())
        except ValueError as error:
            raise OSError("Invalid Pixelblaze WebSocket message") from error
        active = message.get("activeProgram")
        if not active or not active.get("activeProgramId"):
            continue
        program_id = active["activeProgramId"]
        position = (message.get("playlist") or {}).get("position")
        return program_id, position


def _connect(host):
    # WebSockets start with an HTTP request to upgrade the connection. The
    # controller's response must include the expected reply to this random key.
    key = binascii.b2a_base64(os.urandom(16)).strip()
    expected_accept = binascii.b2a_base64(
        hashlib.sha1(key + _WEBSOCKET_GUID).digest()
    ).strip()
    request = (
        b"GET / HTTP/1.1\r\nHost: " + host.encode() + b":81\r\n"
        b"Upgrade: websocket\r\nConnection: Upgrade\r\n"
        b"Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: " + key + b"\r\n\r\n"
    )

    sock = socket.socket()
    try:
        sock.settimeout(2)
        sock.connect((host, 81))
        sock.sendall(request)
        response = b""
        deadline = ticks_add(ticks_ms(), 2000)
        while not response.endswith(b"\r\n\r\n"):
            if len(response) >= 2048:
                raise OSError("Incomplete Pixelblaze WebSocket handshake")
            response += _read_exact(sock, 1, deadline)

        status, *headers = response[:-4].split(b"\r\n")
        if status.split()[1:2] != [b"101"] or not any(
            name.lower() == b"sec-websocket-accept" and value.strip() == expected_accept
            for name, _, value in (header.partition(b":") for header in headers)
        ):
            raise OSError("Pixelblaze rejected the WebSocket handshake")

        return sock
    except OSError:
        sock.close()
        raise


def _send(sock, payload):
    sock.settimeout(2)
    sock.sendall(_client_frame(1, payload))


def _close(sock):
    try:
        sock.settimeout(0.35)
        sock.sendall(_client_frame(8, b"\x03\xe8"))  # 1000 means normal closure.
        deadline = ticks_add(ticks_ms(), 350)
        while _read_frame(sock, deadline)[0] != 8:
            pass
    except OSError as error:
        print("Pixelblaze WebSocket close not confirmed:", error)
    finally:
        sock.close()


def _get_state(sock):
    _send(sock, b'{"getConfig":true}')
    return _read_pattern_state(sock)


def _confirmed(before, after, restart):
    if restart:
        # Restart targets position zero, even if the playlist was already there.
        return after[1] == 0
    return before[0] != after[0] or (
        before[1] is not None and after[1] is not None and before[1] != after[1]
    )


def _connect_and_get_state(host):
    sock = _connect(host)
    try:
        return sock, _get_state(sock)
    except OSError:
        _close(sock)
        raise


def change_pattern(host, restart):
    """Send the chosen command once, then verify it with read-only requests."""
    command = "Restart" if restart else "Next"
    payload = b'{"playlist":{"position":0}}' if restart else b'{"nextProgram":true}'
    # It is safe to retry the first state read: no command has been sent.
    for attempt in range(2):
        try:
            sock, before = _connect_and_get_state(host)
            break
        except OSError as error:
            if attempt == 1:
                raise OSError(command + " not sent; could not read initial Pixelblaze state", error)
            print("Retrying Pixelblaze connection before sending", command + ":", error)

    try:
        _send(sock, payload)
        sleep_ms(250)
        if _confirmed(before, _get_state(sock), restart):
            return
    except OSError as error:
        print("Checking Pixelblaze state on a new connection after:", error)
    finally:
        _close(sock)

    # A missing reply does not prove the command failed. Reconnect only to
    # read state, never to send the same command again for this press.
    try:
        sock, after = _connect_and_get_state(host)
    except OSError as error:
        raise OSError(command + " attempted once; could not verify Pixelblaze state", error)
    _close(sock)
    if not _confirmed(before, after, restart):
        reason = "playlist is not at the first entry" if restart else "Pixelblaze state did not change"
        raise OSError(command + " attempted once; " + reason)
