"""Marca un ejecutable de Windows como app de ventana, para que no abra una consola. Uso: python sin_consola.py app.exe"""
import struct, sys

with open(sys.argv[1], "r+b") as f:
    f.seek(0x3C)
    pe = struct.unpack("<I", f.read(4))[0]
    f.seek(pe)
    if f.read(4) != b"PE\0\0":
        sys.exit("No es un ejecutable de Windows.")
    f.seek(pe + 24 + 68)
    f.write(struct.pack("<H", 2))
