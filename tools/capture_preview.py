#!/usr/bin/env python3
"""Record assets/preview.mp4: 60 s of real QEMU video and PCM audio.

The cartridge is uploaded into a temporary copy of PRG32's QEMU flash image,
QEMU runs the ESP32-C3 host firmware with an SDL window, macOS screencapture
records that window, and the firmware's PCM stream (serial port 2, 16-bit mono
22050 Hz) is read in parallel. Nothing is synthesized offline: every frame and
every sample comes from the emulated console running the cartridge.

The attract loop needs no input: logo, prologue, the autopilot demo through
all five stages and a boss, then the help page. Use --press to add key pulses
(seconds:key, keys as understood by the PRG32 QEMU console).

Requires macOS (screencapture and the Screen Recording permission for the
terminal), PRG32 built with `python3 -m prg32 qemu build`, and ffmpeg.
"""
from __future__ import annotations

import argparse
import array
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import wave

ROOT = Path(__file__).resolve().parents[1]
FRAMEWORK = Path(os.environ.get('PRG32_ROOT', ROOT.parent / 'PRG32')).resolve()


def upstream():
    """Load PRG32's capture helpers (TCP audio credit protocol, key pulses)."""
    spec = importlib.util.spec_from_file_location(
        'prg32_capture', FRAMEWORK / 'tools/capture_cartridge_previews.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def qemu_command(flash: Path, efuse: Path, up) -> list[str]:
    """The same machine options PRG32 uses for its own cartridge previews."""
    return [
        os.environ.get('PRG32_QEMU') or 'qemu-system-riscv32', '-M', 'esp32c3', '-m', '4M',
        '-drive', f'file={flash},if=mtd,format=raw',
        '-drive', f'file={efuse},if=none,format=raw,id=efuse',
        '-global', 'driver=nvram.esp32c3.efuse,property=drive,value=efuse',
        '-global', 'driver=timer.esp32c3.timg,property=wdt_disable,value=true',
        '-nic', 'user,model=open_eth', '-display', 'sdl', '-monitor', 'none',
        '-serial', f'tcp::{up.CONSOLE_PORT},server=on,wait=off,nodelay=on',
        '-serial', f'tcp::{up.AUDIO_PORT},server=on,wait=on,nodelay=on',
    ]


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--cartridge', default=str(ROOT / 'build/grendizer-vega-assault-86-qemu.prg32'))
    parser.add_argument('--out', default=str(ROOT / 'assets/preview.mp4'))
    parser.add_argument('--duration', type=float, default=60)
    parser.add_argument('--warmup', type=float, default=6)
    parser.add_argument('--boot-key', default='x',
                        help='key sent during warmup; B (x) leaves PRG32 setup and autoloads cart0')
    parser.add_argument('--boot-key-at', type=float, default=3)
    parser.add_argument('--fps', type=int, default=30)
    parser.add_argument('--press', action='append', default=[], help='SECONDS:KEY pulse')
    parser.add_argument('--ffmpeg', default=shutil.which('ffmpeg'))
    parser.add_argument('--keep-wav', action='store_true', help='also write build/preview-audio.wav')
    args = parser.parse_args()
    if not args.ffmpeg:
        parser.error('ffmpeg not found; pass --ffmpeg')
    up = upstream()
    keys = tuple(sorted((float(item.split(':', 1)[0]), item.split(':', 1)[1]) for item in args.press))
    cartridge, out = Path(args.cartridge).resolve(), Path(args.out).resolve()
    if not cartridge.exists():
        parser.error(f'missing {cartridge}; run PRG32_ARCHITECTURE=qemu ./build.sh')
    for required in (FRAMEWORK / 'build-qemu/qemu_flash.bin', FRAMEWORK / 'build-qemu/qemu_efuse.bin'):
        if not required.exists():
            parser.error(f'missing {required}; run `python3 -m prg32 qemu build` in PRG32')

    with tempfile.TemporaryDirectory(prefix='vega-preview-') as temp_name:
        temp = Path(temp_name)
        flash, efuse, raw_video = temp / 'flash.bin', temp / 'efuse.bin', temp / 'window.mov'
        shutil.copy2(FRAMEWORK / 'build-qemu/qemu_flash.bin', flash)
        shutil.copy2(FRAMEWORK / 'build-qemu/qemu_efuse.bin', efuse)
        subprocess.run(['python3', '-m', 'prg32', 'qemu', 'upload', str(cartridge), '--flash', str(flash)],
                       cwd=FRAMEWORK, check=True)
        command = qemu_command(flash, efuse, up)
        samples, transcript = bytearray(), bytearray()
        recording, complete, stopping = threading.Event(), threading.Event(), threading.Event()
        with (temp / 'qemu.log').open('wb') as log:
            process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT)
            audio = threading.Thread(target=up.audio_worker,
                                     args=(process, recording, complete, samples, args.duration), daemon=True)
            audio.start()
            console = up.connect_tcp(up.CONSOLE_PORT, process)
            reader = threading.Thread(target=up.console_worker, args=(console, transcript, stopping), daemon=True)
            reader.start()
            window = up.find_qemu_window(process)
            try:
                # PRG32_BOOT_SETUP_MODE=1 firmware opens setup; cancelling it autoloads cart0.
                time.sleep(args.boot_key_at)
                if args.boot_key:
                    console.sendall(args.boot_key.encode())
                time.sleep(max(0.0, args.warmup - args.boot_key_at))
                recording.set()
                start = time.monotonic()
                video = subprocess.Popen(['/usr/sbin/screencapture', '-v', f'-V{args.duration:g}', '-x', '-o',
                                          f'-l{window}', str(raw_video)])
                event = 0
                while video.poll() is None:
                    while event < len(keys) and keys[event][0] <= time.monotonic() - start:
                        up.send_key(console, keys[event][1])
                        event += 1
                    time.sleep(0.02)
                if video.returncode != 0 or not raw_video.exists():
                    raise SystemExit('screencapture failed: grant Screen Recording permission to the terminal')
                complete.wait(5)
            finally:
                stopping.set()
                reader.join(timeout=1)
                console.close()
                process.terminate()
                process.wait(timeout=10)
                audio.join(timeout=2)
        seconds = len(samples) / 2 / up.RATE
        if abs(seconds - args.duration) > 0.25:
            # Video and audio must come from the same run; a short stream means the host was
            # too slow, so fail instead of pairing the video with a different replay.
            raise SystemExit(f'only {seconds:.2f}s of PCM arrived during the video pass; rerun on an idle host')
        # One fixed gain brings the console's peak to -1 dBFS. It is linear: no compression,
        # limiting or equalization, so the mix and dynamics are exactly the console's.
        pcm = array.array('h', bytes(samples))
        if sys.byteorder != 'little':
            pcm.byteswap()
        peak = max((abs(value) for value in pcm), default=0)
        gain = min(8.0, 29204 / peak) if peak else 1.0
        pcm = array.array('h', (max(-32768, min(32767, round(value * gain))) for value in pcm))
        print(f'captured PCM peak {peak}/32767, applied linear gain {gain:.2f}')
        if sys.byteorder != 'little':
            pcm.byteswap()
        wav = temp / 'audio.wav'
        with wave.open(str(wav), 'wb') as handle:
            handle.setparams((1, 2, up.RATE, len(pcm), 'NONE', 'not compressed'))
            handle.writeframes(pcm.tobytes())
        if args.keep_wav:
            (ROOT / 'build').mkdir(exist_ok=True)
            shutil.copy2(wav, ROOT / 'build/preview-audio.wav')
        out.parent.mkdir(parents=True, exist_ok=True)
        # The SDL window is 320x240 times the display scale, under its title bar. Crop the
        # 200-line game viewport (20 scaled lines below the panel top), scale to 3x with nearest neighbour so pixels stay square
        # and sharp, and resample the 22050 Hz PCM to 48 kHz with a long windowed-sinc filter
        # before a high-bitrate AAC encode (no loudness processing: levels are the console's own).
        subprocess.run([
            args.ffmpeg, '-y', '-loglevel', 'error', '-i', str(raw_video), '-i', str(wav),
            '-t', str(args.duration),
            '-vf', 'crop=iw:iw*5/8:0:ih-iw*3/4+iw/16,scale=960:600:flags=neighbor',
            '-r', str(args.fps),
            '-af', 'aresample=48000:filter_size=128:cutoff=0.97,apad',
            '-c:v', 'libx264', '-preset', 'slow', '-crf', '16', '-pix_fmt', 'yuv420p',
            '-c:a', 'aac', '-b:a', '192k', '-ar', '48000', '-movflags', '+faststart', str(out),
        ], check=True)
    print(out)


if __name__ == '__main__':
    main()
