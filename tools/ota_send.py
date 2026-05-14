#!/usr/bin/env python3
"""XMODEM-1K firmware sender for lock_control_board_v2 OTA bootloader.

Usage:
    python ota_send.py <serial_port> <firmware.bin> [--baud 2000000]
    python ota_send.py COM3 build/lock_control_board_v2.bin
"""

import argparse
import os
import sys
import time

try:
    import serial
except ImportError:
    print("Error: pyserial required. Install with: pip install pyserial")
    sys.exit(1)

SOH  = 0x01   # 128-byte packet
STX  = 0x02   # 1024-byte packet
EOT  = 0x04   # end of transmission
ACK  = 0x06   # acknowledge
NAK  = 0x15   # not acknowledge
CAN  = 0x18   # cancel
CRC  = 0x43   # 'C' - CRC mode request

PACKET_1K  = 1024
PACKET_128 = 128
MAX_RETRIES = 10
MAX_ERRORS  = 5
TIMEOUT_S   = 5.0
APP_MAX_SIZE = 0x3700  # 13.75 KB


def crc16_ccitt(data: bytes) -> int:
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = (crc << 1) ^ 0x1021
            else:
                crc <<= 1
    return crc & 0xFFFF


def send_firmware(port: str, fw_path: str, baud: int = 2000000,
                  packet_size: int = PACKET_1K) -> bool:
    """Send firmware via XMODEM-CRC protocol."""

    # read firmware binary
    with open(fw_path, 'rb') as f:
        fw_data = f.read()

    if len(fw_data) == 0:
        print("Error: firmware file is empty")
        return False

    if len(fw_data) > APP_MAX_SIZE:
        print(f"Warning: firmware ({len(fw_data)} bytes) exceeds "
              f"max {APP_MAX_SIZE} bytes, truncating")
        fw_data = fw_data[:APP_MAX_SIZE]

    print(f"Firmware: {len(fw_data)} bytes from {fw_path}")
    print(f"Opening {port} at {baud} baud...")

    try:
        ser = serial.Serial(port, baudrate=baud, timeout=TIMEOUT_S,
                            bytesize=serial.EIGHTBITS,
                            parity=serial.PARITY_NONE,
                            stopbits=serial.STOPBITS_ONE)
    except serial.SerialException as e:
        print(f"Error opening serial port: {e}")
        return False

    # send multiple rounds of "+++" to ensure the device sees it
    # even if it briefly enters low-power mode between rounds
    print("Sending OTA trigger '+++' (3 rounds)...")
    for n in range(3):
        ser.write(b'+++')
        time.sleep(0.25)
    time.sleep(0.5)

    # flush input buffer
    ser.reset_input_buffer()

    # wait for bootloader's CRC request
    print("Waiting for CRC request from bootloader...")
    retry = 0
    while retry < MAX_RETRIES:
        c = ser.read(1)
        if c == b'C':
            print("Bootloader ready (CRC mode)")
            break
        if c:
            retry += 1
            print(f"  Unexpected byte: {c.hex()}, retry {retry}")
            time.sleep(0.5)
        else:
            retry += 1
            print(f"  Timeout, retry {retry}")
    else:
        print("Error: bootloader did not respond")
        ser.close()
        return False

    # send firmware in XMODEM packets
    total_packets = (len(fw_data) + packet_size - 1) // packet_size
    errors = 0
    seq = 1
    offset = 0

    print(f"Sending {total_packets} packets...")

    while offset < len(fw_data):
        chunk = fw_data[offset:offset + packet_size]

        # pad to full packet size
        if len(chunk) < packet_size:
            chunk = chunk + b'\x1A' * (packet_size - len(chunk))

        # build packet: STX/SOH, block#, ~block#, data, CRC
        pkt_type = STX if packet_size == PACKET_1K else SOH
        blk = seq & 0xFF

        packet = bytes([pkt_type, blk, 0xFF ^ blk])
        packet += chunk
        crc = crc16_ccitt(chunk)
        packet += bytes([(crc >> 8) & 0xFF, crc & 0xFF])

        # send and wait for ACK
        for retry in range(MAX_RETRIES):
            ser.write(packet)
            resp = ser.read(1)

            if resp == bytes([ACK]):
                break
            elif resp == bytes([NAK]):
                print(f"  NAK for block {seq}, retry {retry + 1}")
            elif resp == bytes([CAN]):
                print("Error: transfer cancelled by receiver")
                ser.close()
                return False
            else:
                print(f"  No response for block {seq}, retry {retry + 1}")
        else:
            errors += 1
            print(f"  Block {seq} failed after {MAX_RETRIES} retries")
            if errors >= MAX_ERRORS:
                print("Too many errors, aborting")
                ser.write(bytes([CAN]))
                ser.close()
                return False
            continue

        offset += packet_size
        progress = min(100, (offset * 100) // len(fw_data))
        print(f"  Block {seq} OK  ({progress}%)")
        seq += 1

    # end of transmission
    print("Sending EOT...")
    for retry in range(MAX_RETRIES):
        ser.write(bytes([EOT]))
        resp = ser.read(1)
        if resp == bytes([ACK]):
            print("OTA transfer complete!")
            break
        print(f"  EOT NAK/timeout, retry {retry + 1}")
    else:
        print("Warning: EOT not acknowledged, but transfer may have succeeded")

    ser.close()

    # now the bootloader will copy from App_B to App_A and reboot.
    # wait a bit for the copy to complete, then the device should reboot
    # into the new firmware.
    print("Waiting for bootloader to copy and reboot (about 2 seconds)...")
    time.sleep(2.0)

    return True


def main():
    parser = argparse.ArgumentParser(
        description='XMODEM-1K OTA firmware sender')
    parser.add_argument('port', help='Serial port (e.g. COM3, /dev/ttyUSB0)')
    parser.add_argument('firmware', help='Firmware binary file (.bin)')
    parser.add_argument('--baud', type=int, default=2000000,
                        help='Baud rate (default: 2000000)')
    parser.add_argument('--xmodem', action='store_true',
                        help='Use classic XMODEM (128B packets)')

    args = parser.parse_args()

    if not os.path.exists(args.firmware):
        print(f"Error: firmware file not found: {args.firmware}")
        sys.exit(1)

    pkt_size = PACKET_128 if args.xmodem else PACKET_1K
    success = send_firmware(args.port, args.firmware,
                           baud=args.baud, packet_size=pkt_size)
    if success:
        print("OTA successful!")
        sys.exit(0)
    else:
        print("OTA failed!")
        sys.exit(1)


if __name__ == '__main__':
    main()
