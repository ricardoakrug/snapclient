#!/usr/bin/env python3
"""Upload an app image to the snapclient OTA port (which accepts one connection)."""

import argparse
import socket
import time
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("address")
parser.add_argument("image", type=Path)
args = parser.parse_args()
image = args.image.read_bytes()
if not image or image[0] != 0xE9 or len(image) > 1728 * 1024:
    raise SystemExit("Not an ESP32 app image fitting the existing OTA partition")
header = (
    f"POST / HTTP/1.1\r\nHost: {args.address}\r\n"
    f"Content-Length: {len(image)}\r\nConnection: close\r\n\r\n"
).encode()
# The legacy OTA parser expects the complete short header in its first read.
with socket.create_connection((args.address, 8032), timeout=10) as connection:
    connection.settimeout(90)
    connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    connection.sendall(header + image[:512])
    time.sleep(0.1)
    connection.sendall(image[512:])
    response = connection.recv(1024)
if not response.startswith(b"200 OK"):
    raise SystemExit(f"OTA transfer failed: {response!r}")
print(f"Transferred {len(image)} bytes; verify /health after the board reboots.")
