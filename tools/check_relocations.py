#!/usr/bin/env python3
"""Fail if the RV32 cartridge object contains absolute R_RISCV_32 relocations.

The portable PRG32 package is loaded at a host-dependent address and carries no
relocation records, so an absolute pointer or jump table compiled into the
object would point at the link-time address on QEMU or hardware. Native host
tests cannot see this. The object is compiled with the same code-generation
flags as `python3 -m prg32 cartridge build --portable`.
"""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
FRAMEWORK = Path(os.environ.get('PRG32_ROOT', ROOT.parent / 'PRG32')).resolve()
FLAGS = ['-mcmodel=medany', '-msmall-data-limit=0', '-fno-jump-tables', '-fno-tree-switch-conversion',
         '-std=c99', '-ffreestanding', '-fno-builtin', '-Os', '-march=rv32imc_zicsr_zifencei', '-mabi=ilp32']


def main():
    with tempfile.TemporaryDirectory(prefix='vega-reloc-') as temporary:
        obj = Path(temporary) / 'game.o'
        subprocess.run(['riscv32-esp-elf-gcc', *FLAGS,
                        '-I', str(FRAMEWORK / 'components/prg32/include'),
                        '-I', str(FRAMEWORK / 'components/prg32_audio/include'),
                        '-c', str(ROOT / 'src/game.c'), '-o', str(obj)], check=True)
        table = subprocess.run(['riscv32-esp-elf-objdump', '-r', str(obj)],
                               check=True, capture_output=True, text=True).stdout
    absolute = [line for line in table.splitlines() if line.split()[1:2] == ['R_RISCV_32']]
    if absolute:
        print('absolute R_RISCV_32 relocations found:', *absolute[:10], sep='\n  ')
        sys.exit(1)
    print('Portable relocation check: PASS (no R_RISCV_32)')


if __name__ == '__main__':
    main()
