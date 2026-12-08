# Publishing to a PRG32 CartridgeStore Instance

CartridgeStore groups artifacts by cartridge metadata `id` and `version` and can retain architecture-specific artifacts for `esp32c6` and `qemu`. Uploads are reviewed by Store editors before public catalog exposure.

## Build the release
1. Build and test the cartridge.
2. Run `./publish-store.sh`; the helper validates the 131072-byte limit and assembles the Store ZIP from `store/manifest.template.json`, `store/icon.png`, `store/splash.png`, `assets/preview.mp4`, and available `.prg32` artifacts.
3. Inspect the generated manifest and SHA-256 file in `dist/`.
4. Test the bundle against a staging Store when possible.

## Upload
Authenticate to the target instance and submit the multipart bundle to either supported publication endpoint, for example:

```sh
curl -X POST https://STORE.example/api/publish/bundle \
  -H "Authorization: Bearer $PRG32_STORE_TOKEN" \
  -F bundle=@dist/grendizer-vega-assault-86-store-2.0.0.zip
```

The upload enters editor review. Verify title, version, author, icon, splash, architecture labels, legal notice, download, and launch behavior before approval. Never mark one binary as a different architecture merely to fill a manifest slot.

## Local validation and version selection

The bundler imports the current PRG32 parser and runtime-contract validator from `PRG32_ROOT`, defaulting to the sibling PRG32 checkout. It rejects malformed/truncated cartridges, packages above 131072 bytes, and incompatible ABI or executable-memory requirements before replacing an existing ZIP. Passing structural validation does not certify runtime behavior on either target.

The default version and ZIP filename follow `store/manifest.template.json`; `VERSION=2.0.0-rc.1 ./publish-store.sh` selects an explicit version. ZIP timestamps and permissions are fixed for repeatability. The archive is assembled in a temporary file and then renamed; invalid input leaves a previous archive intact. Output and checksum paths cannot overwrite input cartridges. `--esp32c6` and `--qemu` remain distinct manifest entries, even when both refer to a portable binary. Only include target labels after the corresponding host validation.

## Display name

The public title and cartridge header name are **Vega Assault**. The Store id `org.riscv-prg32.grendizer-vega-assault-86`, the artifact filenames and the `grendizer_c` entry prefix are unchanged so existing listings keep identifying the same cartridge. Saves are keyed by the firmware as `name:Vega Assault`.

## Version 2.0.0 bundle

The bundle was built on 2026-12-08 as `dist/grendizer-vega-assault-86-store-2.0.0.zip`, with a `.sha256` sidecar. It contains:

| Entry | Bytes |
| --- | ---: |
| `manifest.json` | 1,681 |
| `icon.png` | 1,498 |
| `splash.png` | 6,730 |
| `preview.mp4` | 5,795,491 |
| `grendizer-vega-assault-86-esp32c6.prg32` | 98,360 |
| `grendizer-vega-assault-86-qemu.prg32` | 98,360 |

The manifest:
- Version 2.0.0, with a new summary and description that mention co-op.
- Tags `multiplayer`, `co-op` and `mod-music`.
- `assets.preview` set to `preview.mp4`.

The ZIP's SHA-256 is `1dfac695539b67d2cae6fb8bf6ad591256129ddbaca82cacd8379c7b57ccb10a`. Both cartridges are the same portable bytes, SHA-256 `ddf2a2c4bef6c09ea08dc39bc90cc18a67137a466bf34b4a91e16a8f24377ebb`. A clean regenerate-and-rebuild reproduced the ZIP byte for byte.

`tools/make_store_bundle.py` adds the preview by default (`--preview ''` omits it) and checks that it is an MP4. PRG32's `validate_metadata` accepts the extra asset key.

Validation status of the labels:
- **`qemu`**: validated on QEMU (see [qemu.md](qemu.md#version-20-validation-2026-12-08)).
- **`esp32c6`**: the portable package was loaded and run on an ESP32-P4 board. Physical ESP32-C6 and complete hardware gameplay checks are still outstanding (see [esp32c6.md](esp32c6.md)).

Editors should play the cartridge on hardware before approving the listing. Building the bundle locally does not upload it anywhere.
