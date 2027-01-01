"""Una pieza que se dobla lleva el mismo dibujo en la tarjeta que en el procesador.
Con Pillow y formir-pantalla ya construido: python tarjeta/probar-piel.py salida/formir-pantalla [carpeta para guardar las fotos]"""
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops, ImageStat

CASOS = {
    "liso": {},
    "madera": dict(materiales=dict(Brazo=dict(tipo="madera", escala=5))),
    "madera de antes": dict(dibujo="antes", materiales=dict(Brazo=dict(tipo="madera", escala=5))),
    "ladrillo": dict(materiales=dict(Brazo=dict(tipo="ladrillo", escala=8))),
    "roca": dict(materiales=dict(Brazo=dict(tipo="roca", escala=8))),
    "concreto": dict(materiales=dict(Brazo=dict(tipo="concreto", escala=8))),
    "torneado": dict(materiales=dict(Brazo=dict(tipo="acero_torneado"))),
    "descascarada": dict(materiales=dict(Brazo=dict(tipo="pintura_descascarada"))),
    "planeta": dict(materiales=dict(Brazo=dict(tipo="planeta", escala=20))),
    "cepillado": dict(acabados=dict(Brazo=dict(metal=1, aspereza=0.4)), brillos=dict(Brazo=dict(tipo="cepillado"))),
    "tela": dict(brillos=dict(Brazo=dict(tipo="tela"))),
    "vidrio sucio": dict(acabados=dict(Brazo=dict(transparencia=0.7, suciedad=1))),
}


def proyecto(datos, imagen):
    caja = lambda nombre, z, a, f, h: dict(nombre=nombre, z=z, pasos=[dict(tipo="caja", medidas=dict(ancho=a, fondo=f, alto=h))])
    codo = [dict(segundo=0, giro=[0, 0, 0]), dict(segundo=2, giro=[80, 0, 0])]
    toma = dict(nombre="a", segundos=2, camara=[dict(segundo=0, desde=[90, -60, 60], hacia=[0, -10, 34], abertura=38)],
                luces=[dict(tipo="punto", lugar=[80, -90, 110], tamano=12, fuerza=2)],
                esqueletos=[dict(nombre="b", piel=[dict(pieza="Brazo")], juntas=[
                    dict(id=1, lugar=[0, 0, 0]), dict(id=2, padre=1, lugar=[0, 0, 40], claves=codo), dict(id=3, padre=2, lugar=[0, 0, 80])])])
    fina = dict(muestras=32, rebotes=2, limpiar=0, entorno=dict(fuerza=0.4), **imagen)
    # La base va antes que el brazo: el reposo no empieza en el primer triángulo.
    return dict(formato=1, piezas=[caja("Base", -6, 60, 60, 6), caja("Brazo", 0, 16, 16, 80)],
                modulos=[dict(nombre="pantalla", datos=dict(colores=dict(Brazo="#b98a5a"), imagen=dict(a=fina), **datos)),
                         dict(nombre="escena", datos=dict(tomas=[toma]))])


def foto(programa, archivo, destino, extra):
    orden = [programa, archivo, "--toma", "a", destino, "--cuadro", "19", "--cps", "10", "--tamano", "192x128", *extra]
    r = subprocess.run(orden, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    texto = r.stdout.decode("utf8", errors="replace")
    if r.returncode or (extra and ("se usa el procesador" in texto or "irá al procesador" in texto)):
        raise AssertionError(texto)
    return Image.open(destino / "cuadro-0019.png").convert("RGB")


def main():
    raiz = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(tempfile.mkdtemp())
    mal = []
    for lejano in (False, True):
        for nombre, datos in CASOS.items():
            if lejano and (nombre == "planeta" or not datos.get("materiales")):
                continue
            caso = nombre + (" con relieve lejano" if lejano else "")
            aqui = raiz / caso.replace(" ", "-")
            aqui.mkdir(parents=True, exist_ok=True)
            archivo = aqui / "a.formir"
            archivo.write_text(json.dumps(proyecto(datos, dict(relieve_lejos=dict(fuerza=1)) if lejano else {})), encoding="utf8")
            try:
                a, b = foto(sys.argv[1], archivo, aqui / "cpu", []), foto(sys.argv[1], archivo, aqui / "gpu", ["--tarjeta"])
            except AssertionError as error:
                mal.append(caso)
                print(caso, "FALLA", str(error)[-600:], flush=True)
                continue
            x = ImageChops.difference(a, b)
            media, pico = max(ImageStat.Stat(x).mean), max(v[1] for v in x.getextrema())
            print(f"{caso}: media por canal {media:.4f}, máximo {pico}", flush=True)
            if media > 0.5:
                mal.append(caso)
    assert not mal, "no coinciden: " + ", ".join(mal)


if __name__ == "__main__":
    main()
