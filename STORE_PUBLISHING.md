# PRG32 Cartridge Store publication

This repository contains everything the `riscv-prg32/CartridgeStore` bundle API needs for version **2.0.0**.

## Store bundle layout

```text
manifest.json                              prg32-metadata-1.0, version 2.0.0
icon.png                                   128×128, generated
splash.png                                 320×200, generated
preview.mp4                                60 s QEMU recording (assets.preview)
grendizer-vega-assault-86-esp32c6.prg32    portable package for ESP32-C6 (also runs on ESP32-P4)
grendizer-vega-assault-86-qemu.prg32       portable package for the ESP32-C3 QEMU host
```

The manifest's `assets` object names the icon, the splash and the preview. Its tags include `multiplayer` and `co-op`.

## Build and package

```sh
./build.sh
PRG32_ARCHITECTURE=qemu SKIP_GENERATE=1 ./build.sh
python3 tools/capture_preview.py      # only when gameplay or audio changed; needs macOS and QEMU
./publish-store.sh
```

`publish-store.sh` includes the QEMU cartridge when `build/grendizer-vega-assault-86-qemu.prg32` exists, or when `QEMU_PRG32` points at one. `VERSION=...` overrides the manifest version. Pass `--preview ''` to `tools/make_store_bundle.py` to omit the video.

The bundler:
- validates each cartridge with PRG32's parser and runtime-contract checker;
- rejects packages larger than 131072 bytes;
- writes a repeatable ZIP and a SHA-256 sidecar.

## Upload

```sh
curl -X POST https://STORE/api/publish/bundle \
  -H "Authorization: Bearer prg32_..." \
  -F bundle=@dist/grendizer-vega-assault-86-store-2.0.0.zip
```

The upload enters the editor review queue.

## Editorial and IP note

This is an unofficial, non-commercial fan tribute. Code, pixel art, synthesized instruments, music and sound effects are original project material. Grendizer names, characters and setting remain with their rights holders; the MIT license covers only original project material. A Store operator should apply its own content policy before public distribution.
