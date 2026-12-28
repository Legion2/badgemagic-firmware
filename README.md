# badgemagic-firmware

Hardware details and information to build an open firmware for Bluetooth LED badges, compatible with [Badge Magic app](https://github.com/fossasia/badgemagic-android)

## Prerequisites

First you need to set the `MRS_TOOLCHAIN_URL` in the `.env` file.

```sh
cp .env.template .env
```

- Visit https://file.mounriver.com/download
- Select "Linux"
- Click on "Toolchain&Debugger" > "MRS_Toolchain_Linux_x64_V230.tar.xz"
- In your browser download, click "Copy download URL" and paste it into your .env file as `MRS_TOOLCHAIN_URL`

## Modifications of this fork

- Add a Docker-based workflow and `flash.sh` script to ease building and flashing the firmware

    ```sh
    bash flash.sh
    ```

- Default to `DEBUG=1` and `USBC_VERSION=1`

- Simplify the bluetooth protocol and allow sending streaming full framebuffers over BLE while the device is on

- Run animations on the badge itself as WebAssembly programs, see [WebAssembly animations](#webassembly-animations)
- Require Bluetooth pairing before frames are accepted, see [Pairing](#pairing)
- Install firmware over Bluetooth, see [Updating over Bluetooth](#updating-over-bluetooth)

## Pairing

The badge only accepts frames over an encrypted link from a device that has paired with it.

To pair a new device, hold KEY2 until the display shows `PAIR`, then release it. For the next minute the badge shows a six-digit code when the device connects; type it into the pairing dialog of the phone or computer. The pairing is stored on both sides, so later connections need neither the button nor a code.

Outside that minute new devices cannot pair. A device that connects without pairing is disconnected after 30 seconds. The stock Badge Magic app does not pair and no longer works with this firmware.

To forget all paired devices, hold KEY2 until the display shows `PAIR`, release it, and hold it again until the display shows `UNPAIR`. Also remove the badge from the Bluetooth settings of the phone or computer before pairing again.

## Installation

Install [wchisp](https://github.com/ch32-rs/wchisp?tab=readme-ov-file#installing).

Download prebuilt binaries from [release](https://github.com/fossasia/badgemagic-firmware/releases) or [the latest development builds](https://github.com/fossasia/badgemagic-firmware/tree/bin).

Make sure the battery is disconnected. Press and hold KEY2 (the button near the
USB port) while plugging in the USB to enter the bootloader. Then run:

```sh
wchisp flash badgemagic-ch582.bin
```

Where badgemagic-ch582.bin is the binary downloaded above, the .elf file also
works.


### Updating over Bluetooth

Once this firmware is on the badge, later versions can be installed from a paired computer without opening the bootloader:

```
pip install bleak
./ble-update.py build/badgemagic-ch582.bin
```

The badge collects the image in the unused upper half of its flash, and only replaces the running firmware when the checksum matches. A transfer takes about two minutes and resumes after a dropped connection. Paired devices are kept.

Every paired device can install firmware this way. The update goes through the firmware itself: an image without it, or one whose Bluetooth does not work, has to be replaced through the bootloader as described above. The same applies if power is lost in the few seconds in which the new image is copied into place. Images are limited to 224 KiB.

## Usage

For usual usages, please refer to [badgemagic-android](https://github.com/fossasia/badgemagic-android) and [led-name-badge-ls32](https://github.com/fossasia/led-name-badge-ls32).

### Transferring Bitmap

#### over BLE

See [BadgeBLE.md](BadgeBLE.md).

#### over USB HID

From the device perspective, the data format is just the same as [the BLE Data
Format](BadgeBLE.md#data-format). The only difference is the data width. It's 64 bytes, while BLE, is only 16.

Located at Interface 0x00 and Endpoint 0x01. Interface Number and Enpoint Address might not be always fixed, any app using this should check them before using. 

For more detail about USB HID, please refer to [USB HID Device Class
Definition](https://www.usb.org/hid).

#### over USB CDC ACM

Similar to USB HID, but more convenient. From the host's perspective, it appears as a serial device, which can be interacted directly without the additional library. e.g. A `bitmap.bin` file with a format just like [the BLE Data Format](BadgeBLE.md#data-format) can be transferred to the badge by:

```sh
stty -F /dev/ttyACM0 raw && cat bitmap.bin > /dev/ttyACM0
```

For more detail about USB CDC ACM, see [Class definitions for Communication Devices 1.2](https://www.usb.org/document-library/class-definitions-communication-devices-12).

### Read firmware version from the badge

#### over BLE

This firmware was implemented following [the BLE Device
Information](https://www.bluetooth.com/specifications/specs/device-information-service-1-1/)
standard. Any device with BLE-capable can easily get the version by reading the
value of the Firmware Revision String Characteristic (0x2A26) in the Device
Information Profile (0x18A).

#### over USB

The version can be read from USB by reading the [USB Serial Number
String](https://www.usb.org/document-library/usb-20-specification).

#### from the screen

While the badge is in charging state, it display a animation followed by a
version repeatedly.

![Badge Magic LED charging animation](assets/charging-animation.gif)

## Development

### Tools

- [GNU make](https://www.gnu.org/software/make/)
- [MounRiver Toolchain](http://file-oss.mounriver.com/tools/MRS_Toolchain_Linux_x64_V1.91.tar.xz)
- [wchisp](https://github.com/ch32-rs/wchisp)

### Build

Set the toolchain location, e.g.:

```sh
export PREFIX=../MRS_Toolchain_Linux_x64_V1.91/RISC-V_Embedded_GCC/bin/riscv-none-embed-
```

Simply run `make` to build the firmware for the Micro USB version, with the output directed to the `build/` directory. To build for the USB-C version of the badge and specify a custom output directory:

```sh
BUILD_DIR=custom-dir USBC_VERSION=1 make
```

> [!NOTE]
>
> Switching `USBC_VERSION` will require a clean build to make sure the new build
> does not contain the previous build blob. To rebuild:
>
> ```sh
> make clean all
> ```

To flash the firmware, enter the bootloader, then run:

```sh
BUILD_DIR=custom-dir-if-needed make isp
```

### Debugging

#### Logging over UART

Currently, only the UART1 with baudrate=921600 is used for debuging. To
enable the log from UART, set the DEUBG=1 when build the project.

Any USB to UART dongle will work. Use your favorite terminal emulator to see the
log, e.g.:

```sh
picocom -b921600 /dev/ttyUSB0 --imap lfcrlf
```

The [badgemagic-hardware](https://github.com/fossasia/badgemagic-hardware) have
this UART wired over USB-C. So it can be used without opening the case, but
required an [aditional hardware](https://oshwhub.com/mangogeek/typec) to split
the serial lines from USB-C.

#### Logging over USB CDC-ACM

This is convenient as it doesn't require additional hardware, but it may not be
useful for early logging when the USB is not yet initialized, and the user cannot open
the serial port quickly enough.

Use `cdc_tx_poll()` to log to this serial channel.

#### On-chip Debugging

This is a mystery.

### Add a new BLE Profile

To create a new custom data exchange channel, add a new BLE profile to the firmware
by duplicating `/src/ble/profile/legacy.c` and reconfig it. Rename
`xxx_registerService()` function. Call this function after `peripheral_init()` to
register your new profile.

For more detail of how to config a gatt service, see [BLE GATT](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Core-54/out/en/host/generic-attribute-profile--gatt-.html).

### Add a new USB Composite Device

To add a new custom USB Composite Device (e.g., keyboard, mouse, speaker, etc.), duplicate `src/usb/composite/hiddev.c`. Rename and configure the file according to the Device Class you intend to implement, then call your device's `xxx_init()` function in `usb_start()` to initialize it. Each device class has specific specifications, so be sure to refer to them when implementing your new device.

## Hardware Information

BadgeMagic target hardware features a custom 11x44 LED matrix display, 
Bluetooth LE and low power consumption.

### Chipset

The design relies on a single MCU. 
MCU type has changed depending on manufacturer batches.

* ARM M0 variant based on [MM32L062PF](http://www.mindmotion.com.cn/en/download.aspx?cid=2564)
* ARM M0 variant based on [MM32W062](http://www.mindmotion.com.cn/en/download.aspx?cid=2564)
* RISC-V variant based on [CH582M](https://www.wch.cn/products/CH583.html)

See specific pages regarding each version of the hardware below

### Display

The custom 11x44 LED dot matrix displays using persistence of vision.

Bitmaps are drawn using 24 pins in [charlieplexing](https://en.wikipedia.org/wiki/Charlieplexing) technique.

<img src="/assets/CharlieplexedArray4.png" alt="charlieplexing Original at https://en.wikipedia.org/wiki/Charlieplexing#/media/File:CharlieplexedArray4.png" style="height: width:700px;"/>

## Firmware

Manufacturer firmware is closed source. Creating an open source compatible firmware is the goal of this project.

### Functionalities

The badge stores bitmaps with preconfigured animation sequences.
It uses 8 memory banks that can be used alternatively.

The 2 buttons configuration:

* Top button
    * Switches device on or off (long press)
    * Changes to Bluetooth upload mode (short press when on)
* Bottom button
    * Switches to badge display instead of charging screen when plugged with USB
    * Switches memory bank when displayed
    * Changes brightness level (long press)

### Upload Protocol

Here is some documentation on the [BLE package format](BadgeBLE.md). There still are some unclear parts, but it seems to work.

See original [led-name-badge-ls32](https://github.com/fossasia/led-name-badge-ls32) for USB update protocol reverse engineering

See [Badge Magic app](https://github.com/fossasia/badgemagic-android) for Bluetooth update protocol

#### Bluetooth Stack

```
Address 38:3B:26:CC:03:C1
Name LSLED
Class 0x0
Appearance 0x0
Device UUID 0000fee0-0000-1000-8000-00805f9b34fb
or 0000fee1-0000-1000-8000-00805f9b34fb
```

## WebAssembly animations

The badge runs an animation as a small WebAssembly module, up to 20 times a second, without a Bluetooth connection. A program whose frame takes longer than 25 ms runs slower: the badge pauses after each frame for as long as the frame took, so Bluetooth keeps working. The interpreter is [wasm3](https://github.com/wasm3/wasm3), a git submodule in `lib/wasm3`: run `git submodule update --init` after cloning. For now the programs are compiled into the firmware image (`src/wasm/programs/`); KEY2 switches to the next one. While frames are streamed over Bluetooth the stream has the display, and the program continues two seconds after the last streamed frame.

With wasm3 the default `DEBUG=1` image is larger than the 224 KiB that [updating over Bluetooth](#updating-over-bluetooth) accepts. Build with `make DEBUG=0` to install it that way.

### What a program looks like

A module exports `frame` and may import three functions from the module `badge`:

| | Signature | Meaning |
|---|---|---|
| export | `frame(t: i32)` | Draw one frame. `t` is the time in milliseconds since the program started. The frame starts with all LEDs off. |
| import | `badge.set(x: i32, y: i32, on: i32)` | Switch the LED in column `x` (0 to 43, left to right) and row `y` (0 to 10, top to bottom) on or off. Positions outside the display are ignored. |
| import | `badge.get(x: i32, y: i32) -> i32` | 1 if that LED was on in the previous frame, else 0. Outside the display: 0. |
| import | `badge.rand() -> i32` | 32 random bits. |

State lives in globals, in the previous frame (`badge.get`), or in a small linear memory. `ripple.wat`, `life.wat` and `rain.wat` show one of each.

What the firmware accepts:

- Integer-only core WebAssembly 1.0. No floating point and none of the later proposals, except a memory with a custom page size.
- At most 1 KB of linear memory. A normal 64 KB page is twice the RAM of the chip, so a memory has to be declared with a page size of 1 byte: `(memory 44 44 (pagesize 1))`.
- The module, compiled by the interpreter, has to fit into its 3 KB of RAM (`ARENA_BYTES`). That is enough for 0.3 KB (mostly calls) to 0.6 KB (mostly arithmetic) of WebAssembly.
- Blocks nest at most 11 deep, and a function has at most 64 stack slots for its parameters, locals and operands.

### When a program misbehaves

Programs are treated as untrusted. A module is validated when it is loaded, every frame has a fuel budget, and calls can only nest until a fixed amount of stack is used. The display scan runs from a timer interrupt and never depends on the program. A program that fails is unloaded and the display shows a status and the duration of the slowest frame in milliseconds, for example `3 97.5`:

| Status | Meaning |
|---|---|
| 1 | Rejected: malformed, invalid, too big, or not using the interface above |
| 2 | Trapped: division by zero, `unreachable`, access outside its memory, calls nested too deep |
| 3 | Out of fuel: a frame did not finish within its budget |

### Working on it

`src/wasm/programs/generate.sh` assembles the `.wat` files into `src/wasm/programs.c`; it needs `wat2wasm` from [wabt](https://github.com/WebAssembly/wabt).

`make WASM_DEMO=1` builds a firmware that walks through all built-in programs, the misbehaving ones included. After each one it shows the status line above, then `F` and the bytes of RAM that were never used so far.

The tests in `test/wasm` run the same code on the host and, to measure instructions, memory and stack, as RV32 code under QEMU:

```
make -C test/wasm
make -C test/wasm rv32 PREFIX=<path to riscv gcc>/riscv-none-elf- QEMU=<path to>/qemu-system-riscv32
```

## Variant Specific Instructions

Currently, only the RISC-V version is targeted as it seems the only one produced at the moment.

### RISC-V CH582 Instructions 

Please go to [CH582 Badge Instructions and Reverse Engineering](CH582.md)


