"""Comprueba las fuentes y los cinco programas de luz sin abrir la tarjeta."""
import argparse
from hashlib import sha256
from pathlib import Path
import sys
from zlib import crc32

AQUI = Path(__file__).resolve().parent
GPU = AQUI.parent / "gpu"
PROGRAMAS = ("sencillo", "completo", "amplio", "rapida", "imagen")
FUENTES = ("a_hlsl.py", "consulta.hlsl", "rayos.inc", "modo.inc", "vuelta.inc", "materia.inc",
           "materia_rapida.inc", "brillos.inc", "procesos.inc", "cine.inc",
           "planeta.inc", "cielo.inc", "camino.inc", "imagen.inc", "receta.inc", "capas.inc")
AVISO = "Ejecuta sh tarjeta/vulkan/compilar.sh en Linux."


def fuentes():
    h = sha256()
    for ruta in [AQUI / "compilar.sh", *(GPU / nombre for nombre in FUENTES)]:
        h.update(ruta.name.encode() + b"\0")
        h.update(sha256(ruta.read_bytes().replace(b"\r\n", b"\n")).digest())
    return h.hexdigest()


def huellas(carpeta, origen):
    lineas = [f'// Fuentes SHA-256 {origen}']
    sumas = []
    for nombre in PROGRAMAS:
        ruta = carpeta / (nombre + ".spv")
        datos = ruta.read_bytes()
        lineas.append(f"// {ruta.name} SHA-256 {sha256(datos).hexdigest()}")
        sumas.append(f"0x{crc32(datos):08x}u")
    lineas.append("#define FORMIR_VULKAN_CRC { " + ", ".join(sumas) + " }")
    return "\n".join(lineas) + "\n"


def comprobar():
    ruta = AQUI / "huellas.inc"
    if not ruta.exists():
        raise ValueError("faltan las huellas de los .spv de luz")
    if ruta.read_text(encoding="ascii") != huellas(AQUI, fuentes()):
        raise ValueError("los .spv de luz o sus fuentes cambiaron desde la compilación")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    opciones = parser.add_mutually_exclusive_group()
    opciones.add_argument("--fuentes", action="store_true")
    opciones.add_argument("--guardar", nargs=2, metavar=("OBRA", "ORIGEN"))
    args = parser.parse_args()
    if args.fuentes:
        print(fuentes())
    elif args.guardar:
        obra, origen = args.guardar
        if origen != fuentes():
            raise ValueError("las fuentes cambiaron durante la compilación")
        ruta = Path(obra) / "huellas.inc"
        ruta.write_bytes(huellas(ruta.parent, origen).encode("ascii"))
    else:
        comprobar()


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as error:
        sys.exit(f"Vulkan: {error}. {AVISO}")
