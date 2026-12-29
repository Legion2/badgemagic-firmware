#!/usr/bin/env python3
"""Flash the badge over Bluetooth from a paired computer, without touching it.

    pip install bleak
    ./ble-update.py [image.bin] [--check] [--address ADDRESS]

The firmware collects the image in spare flash, verifies it and swaps it in.
"""
import argparse
import asyncio
import struct
import sys
import time
import zlib

from bleak import BleakClient, BleakScanner
from bleak.exc import BleakError

SERVICE = "0000fee0-0000-1000-8000-00805f9b34fb"
CHARACTERISTIC = "0000fee1-0000-1000-8000-00805f9b34fb"
DEFAULT_IMAGE = "build/badgemagic-ch582.bin"

PAGE, CHUNK, BLOCK, SLICE = 256, 16, 48 * 16, 4096
BEGIN, CHECK, COMMIT, RUNNING = 0xC0, 0xC1, 0xC2, 0xC3
RATE = 250  # chunks per second


def padded(image: bytes) -> bytes:
    return image + b"\xff" * (-len(image) % PAGE)


def control(op: int, size: int, crc: int = 0, offset: int = 0) -> bytes:
    return struct.pack("<BIII", op, size, crc, offset).ljust(17, b"\0")


def data(image: bytes, offset: int) -> bytes:
    return bytes([0x80 | (offset // CHUNK & 0x3F)]) + image[offset:offset + CHUNK]


address = None  # set from the command line; the first advertising badge otherwise


async def find_badge():
    if address:
        return await BleakScanner.find_device_by_address(address, timeout=20)
    return await BleakScanner.find_device_by_filter(
        lambda device, adv: SERVICE in adv.service_uuids, timeout=20)


async def connect() -> BleakClient:
    device = await find_badge()
    if device is None:
        raise BleakError("badge not found")
    client = BleakClient(device)
    await client.connect()
    await asyncio.sleep(1.5)  # let the link encrypt before the first write
    return client


async def accepted(client: BleakClient, packet: bytes) -> bool:
    """True if the badge acknowledges the packet, False if it rejects it."""
    try:
        await client.write_gatt_char(CHARACTERISTIC, packet, response=True)
        return True
    except BleakError as error:
        if client.is_connected:
            return False
        raise error


async def send_block(client: BleakClient, image: bytes, start: int) -> bool:
    end = min(start + BLOCK, len(image))
    for offset in range(start, end, CHUNK):
        await client.write_gatt_char(CHARACTERISTIC, data(image, offset), response=False)
        await asyncio.sleep(1 / RATE)
    return await accepted(client, control(CHECK, end))


async def transfer(image: bytes) -> BleakClient:
    """Sends the image, reconnecting and resuming from the last confirmed block."""
    client = await connect()
    if not await accepted(client, control(BEGIN, len(image))):
        raise SystemExit("badge refused the image size")
    offset, started, retries = 0, time.time(), 0
    while offset < len(image):
        try:
            if not client.is_connected:
                client = await connect()
            if await send_block(client, image, offset):
                offset = min(offset + BLOCK, len(image))
            else:
                retries += 1
        except (BleakError, asyncio.TimeoutError, OSError):
            retries += 1
            await asyncio.sleep(2)
        if offset % (24 * BLOCK) == 0 or offset == len(image):
            print(f"  {offset}/{len(image)} bytes, {time.time() - started:.0f}s, {retries} retries", flush=True)
        if retries > 200:
            raise SystemExit("giving up: too many retries")
    return client


async def is_running(image: bytes) -> bool:
    client = await connect()
    try:
        # The badge checksums one slice per packet and judges the image on the last
        for offset in range(0, len(image), SLICE):
            if not await accepted(client, control(RUNNING, len(image), zlib.crc32(image), offset)):
                return False
        return True
    finally:
        await client.disconnect()


async def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", nargs="?", default=DEFAULT_IMAGE)
    parser.add_argument("--check", action="store_true", help="only report whether the badge runs this image")
    parser.add_argument("--force", action="store_true", help="send the image without asking what the badge runs")
    parser.add_argument("--address", help="Bluetooth address of the badge (on macOS its CoreBluetooth UUID)")
    args = parser.parse_args()
    global address
    address = args.address
    image = padded(open(args.image, "rb").read())

    if not args.force and await is_running(image):
        print("badge already runs this image")
        return 0
    if args.check:
        print("badge runs a different image")
        return 1

    client = await transfer(image)
    try:
        if not await accepted(client, control(COMMIT, len(image), zlib.crc32(image))):
            print("badge rejected the image: checksum mismatch")
            return 1
    except (BleakError, asyncio.TimeoutError, OSError):
        pass  # the badge restarts instead of answering
    print("committed, waiting for the badge to restart")
    await asyncio.sleep(8)
    running = await is_running(image)
    print("badge runs the new image" if running else "badge does NOT run the new image")
    return 0 if running else 1


if __name__ == "__main__":
    sys.exit(asyncio.run(main()))
