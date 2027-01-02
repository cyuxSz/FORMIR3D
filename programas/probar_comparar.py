"""El margen de comparar.py crece solo lo que redondean los 32 bits. Uso: python3 programas/probar_comparar.py"""
import struct

from comparar import mismo_lugar


def en_32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


debia = [57.581392765045166, -4.595482540130615, -9.5, 70.41860723495483, 8.195482540130616, 4.484609127044678]
# Una pieza a 70 m, redondeada como la guardan Blender y Godot.
assert mismo_lugar(debia, [en_32(x) for x in debia])
# Ahí mismo, dos centésimas de milímetro sí son un error.
assert not mismo_lugar(debia, [debia[0] + 2e-5] + debia[1:])
# Cerca del origen se sigue pidiendo una milésima de milímetro.
assert mismo_lugar([0.1], [0.1 + 0.9e-6])
assert not mismo_lugar([0.1], [0.1 + 1.1e-6])
assert not mismo_lugar([0.1], [0.1, 0.2])
print("El margen de comparar.py es correcto")
