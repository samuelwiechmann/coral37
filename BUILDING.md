# Building Coral37

The build was tested on Ubuntu 24.04, 64-bit x86. The compiler of the chip's maker runs only there.

## What you need

- Python 3 with Pillow 11.1.0 (with Raqm) and fontTools 4.66.1. Other versions can change the letters on the screen by a few points.
- A C compiler, `cc`, for the tests
- The JieLi compiler for the chip. `sh tools/get_toolchain.sh` downloads it from the maker into `~/.jieli`.

The three files that the build needs from the maker's SDK are in `tools/sdk`.

## The firmware

```sh
export TZ=UTC
sh build.sh smk37 --release 0.15.1
```

The package is `build/coral37-0.15.1.fwsc`. The build repeats byte by byte, so you can compare its checksum with the file `SHA256SUMS` of the release.

`build.sh` can also make packages for the Elite and the MKE-P37 (`sh build.sh smk37 elite`). **Nobody has tried them on a real keyboard.** `sh build.sh` without a name builds CoralFlower for the FM-1.

## The tests

```sh
sh build.sh smk37
sh tests/smk_run.sh
```

The tests need this build without `--release`. They run on the computer and take a few minutes. They do not replace a test on a real keyboard.

## The browser version

`desk/src/coral37.wasm` is the same firmware for the browser.

```sh
sh tools/emu/web/build_desk.sh "Coral37 0.15.1" desk/src/coral37.wasm
node desk/src/build.mjs
node desk/tests/desk_test.mjs
node desk/tests/twin_test.mjs
node desk/tests/level_test.mjs
```

The head of `tools/emu/web/build_desk.sh` lists the packages that it needs. `desk/tests/plain_test.mjs` opens the page in Chrome with a simulated keyboard. The variable `CHROME` holds the path of Chrome.

## The web page

```sh
python3 site/build.py OUTPUT_FOLDER coral37-0.15.1.fwsc
```

## The memory of the SMK-37

Coral37 never writes to the areas that are marked "never".

| Addresses | Use |
| --- | --- |
| `0x000000` to `0x003FFF` | Bootloader: **never** |
| `0x004000` to `0x09CFFF` | Coral37 |
| `0x09D000` to `0x0BAFFF` | Sounds, settings and patterns |
| `0x0BB000` to `0x0BFFFF` | Loader for updates over USB |
| `0x0C0000` to `0x0C1FFF` | Factory calibration: **never** |
| `0x0C2000` to `0x0DDFFF` | Sounds, settings and patterns |
| `0x0F4000` to `0x0FDFFF` | Data of the original firmware: **never** |
| `0x0FF000` to `0x0FFFFF` | Keys of the chip: **never** |

At the first start after another firmware, Coral37 clears the areas for sounds, settings and patterns.
