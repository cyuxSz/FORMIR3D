"""Marca un ejecutable de Windows como app de ventana, para que no abra una consola, y le pone su icono.
Uso: python sin_consola.py app.exe [icono.ico]"""
import ctypes, struct, sys


def sin_consola(ruta):
    with open(ruta, "r+b") as f:
        f.seek(0x3C)
        pe = struct.unpack("<I", f.read(4))[0]
        f.seek(pe)
        if f.read(4) != b"PE\0\0":
            sys.exit("No es un ejecutable de Windows.")
        f.seek(pe + 24 + 68)
        f.write(struct.pack("<H", 2))


def poner_icono(ruta, ico):
    with open(ico, "rb") as f:
        datos = f.read()
    cero, tipo, cuantas = struct.unpack_from("<HHH", datos)
    if (cero, tipo) != (0, 1) or not cuantas:
        sys.exit("No es un archivo .ico.")
    # En el .ico cada imagen dice dónde empieza; dentro del ejecutable, qué número de recurso tiene.
    grupo, imagenes = struct.pack("<HHH", 0, 1, cuantas), []
    for i in range(cuantas):
        ficha, largo, inicio = struct.unpack_from("<8sII", datos, 6 + 16 * i)
        grupo += ficha + struct.pack("<IH", largo, i + 1)
        imagenes.append(datos[inicio:inicio + largo])
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.BeginUpdateResourceW.argtypes = [ctypes.c_wchar_p, ctypes.c_int]
    k.BeginUpdateResourceW.restype = ctypes.c_void_p
    k.UpdateResourceW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_ushort, ctypes.c_char_p, ctypes.c_uint]
    k.EndUpdateResourceW.argtypes = [ctypes.c_void_p, ctypes.c_int]

    def revisa(bien):
        if not bien:
            sys.exit(f"No se pudo poner el icono: {ctypes.WinError(ctypes.get_last_error())}")

    RT_ICON, RT_GROUP_ICON = 3, 14
    h = k.BeginUpdateResourceW(ruta, 0)
    revisa(h)
    for i, img in enumerate(imagenes):
        revisa(k.UpdateResourceW(h, RT_ICON, i + 1, 0, img, len(img)))
    revisa(k.UpdateResourceW(h, RT_GROUP_ICON, 1, 0, grupo, len(grupo)))
    revisa(k.EndUpdateResourceW(h, 0))


if __name__ == "__main__":
    sin_consola(sys.argv[1])
    if len(sys.argv) > 2:
        poner_icono(sys.argv[1], sys.argv[2])
