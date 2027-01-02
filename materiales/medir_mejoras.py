"""Medir en tarjeta. El binario de referencia es la versión a1ac11e."""
import csv
import json
import os
from pathlib import Path
import re
from statistics import mean, median
import subprocess
import sys
from tempfile import mkdtemp

MODOS = ("antes", "antes_derivada", "hoy", "nuevo_derivada", "dibujo", "punto", "lados")
RAIZ = Path(__file__).resolve().parents[1]
BITS = ("DERIVADA", "AZAR32", "DIBUJO")


def entorno(modo):
    bits = (0, 1, 2, 3, 6, 2, 2)[modo]
    valores = {"FORMIR_MATERIA_" + nombre: str((bits >> i) & 1)
               for i, nombre in enumerate(BITS)}
    return dict(os.environ, FORMIR_MATERIA_LADOS=str(int(modo == 6)),
                FORMIR_MATERIA_PUNTO=str(int(modo == 5)), **valores)


def escenas(out):
    # La escena de recorridos original solo lleva colores lisos.
    for nombre, a, b, lejos in (("taller", "madera", "ladrillo", 0),
                                 ("saltada", "pintura_descascarada", "pintura_descascarada", 0),
                                 ("fundido", "hierro_fundido", "acero_torneado", 1),
                                 ("banco", "madera_de_banco", "madera_de_banco", 0),
                                 ("pared", "pared", "pared", 0),
                                 ("fibras", "tela", "papel", 0),
                                 ("lejos", "carton", "metal", 1),
                                 ("roca", "paneles", "roca", 1),
                                 ("concreto", "concreto", "concreto", 0),
                                 ("tierra", "tierra", "tierra", 0),
                                 ("suelos_lejos", "tierra", "concreto", 1)):
        proyecto = json.loads((RAIZ / "tarjeta/medir.formir").read_text(encoding="utf8"))
        pantalla = next(m["datos"] for m in proyecto["modulos"] if m["nombre"] == "pantalla")
        pantalla["materiales"] = {
            "Base": dict(tipo=a, escala=43, desgaste=.8, polvo=.16, semilla=3),
            "Pieza": dict(tipo=b, escala=21, desgaste=.6, semilla=2)}
        if nombre in ("concreto", "tierra", "suelos_lejos"):
            camara = proyecto["modulos"][1]["datos"]["tomas"][0]["camara"][0]
            camara.update(desde=[0, -2, 83 if not lejos else 710], hacia=[0, 0, 36])
            for m in pantalla["materiales"].values():
                m.update(escala=50, humedad=.7)
            if nombre == "concreto":
                pantalla["materiales"]["Pieza"]["cimbra"] = .8
        if lejos:
            pantalla["imagen"]["medir"]["relieve_lejos"] = dict(fuerza=1, puntos=4)
        ruta = out / (nombre + ".formir")
        ruta.write_text(json.dumps(proyecto, ensure_ascii=False), encoding="utf8")
        yield str(ruta), "medir"


def tiempos(texto):
    t = re.findall(r"tarjeta: us .*? trazar=(\d+) .*? total=(\d+)", texto)
    r = re.findall(r"tarjeta: rayos=(\w+)", texto)
    if (len(t) != 1 or len(r) != 1 or min(map(int, t[0])) <= 0
            or "se usa el procesador" in texto or "se conservaron las muestras" in texto):
        raise ValueError("Se necesita un cuadro completo en tarjeta con tiempos válidos\n" + texto)
    return int(t[0][0]), int(t[0][1]), r[0]


def paridad(png):
    if -1 in png and png[-1].read_bytes() != png[0].read_bytes():
        raise ValueError(f"El dibujo de antes difiere de la referencia en {png[0]}")


def diferencia(a, b):
    """Niveles de 255 que cambia cada canal: el promedio y el peor."""
    try:
        import numpy as np
        from PIL import Image
    except ImportError:
        return "sin Pillow no se compara", ""
    x, y = (np.asarray(Image.open(p).convert("RGB"), dtype=int) for p in (a, b))
    return f"{np.abs(x - y).mean():.3f}", int(np.abs(x - y).max())


def referencia(trazado, anterior):
    """Contra a1ac11e si se tiene: el programa nuevo es más grande y podría tardar más aun apagado."""
    return median(trazado[-1 if anterior else 0])


def criterio(cambios):
    return mean(cambios) >= 3 and min(cambios) >= -1


def principal(args):
    env = os.environ.get
    pantalla = env("PANTALLA", "./salida/formir-pantalla")
    anterior = env("PANTALLA_BASE")
    hoy = env("PANTALLA_HOY")  # fd21b24
    vueltas = int(env("VUELTAS", "3"))
    if vueltas < 1:
        raise ValueError("Se necesita al menos una vuelta")
    raiz = Path(env("OUT", "./salida/medir-materia"))
    raiz.mkdir(parents=True, exist_ok=True)
    out = Path(mkdtemp(dir=raiz))
    print(out, flush=True)
    lista = [x.rsplit(":", 1) for x in args] or list(escenas(out))
    cambios = [[] for _ in MODOS]
    with (out / "resultados.tsv").open("w", newline="", encoding="utf8") as f:
        registro = csv.writer(f, delimiter="\t")
        registro.writerow(["escena", "modo", "vuelta", "trazar_us", "total_us", "rayos", "ruta_png"])
        for k, (escena, toma) in enumerate(lista):
            # Las versiones de referencia desconocen los dos materiales nuevos.
            datos = json.loads(Path(escena).read_text(encoding="utf8"))
            materiales = next(d["datos"].get("materiales", {}) for d in datos["modulos"]
                                if d["nombre"] == "pantalla")
            nueva = any(m.get("tipo") in ("tierra", "concreto") for m in materiales.values())
            trazado = {m: [] for m in range(-1, len(MODOS))}
            ruta = None
            for v in range(vueltas):
                png = {}
                orden = list(range(len(MODOS)))
                if v % 2:
                    orden.reverse()
                if anterior and not nueva:
                    orden.insert(0, -1)
                for m in orden:
                    nombre = "anterior" if m == -1 else MODOS[m]
                    carpeta = out / f"{k}_{nombre}_{v}"
                    cmd = [anterior if m == -1 else pantalla, escena, "--toma", toma, str(carpeta),
                           "--tarjeta", "--cps", env("CPS", "10"), "--cuadro", env("CUADRO", "0"),
                           "--tamano", env("TAMANO", "640x360"), "--muestras", env("MUESTRAS", "32")]
                    salida = subprocess.check_output(cmd, env=entorno(max(m, 0))).decode("utf8")
                    trazar, total, rayos = tiempos(salida)
                    if ruta and ruta != rayos:
                        raise ValueError("Cambió el recorrido de rayos durante la comparación")
                    ruta = rayos
                    png[m], = carpeta.glob("cuadro-*.png")
                    if not png[m].stat().st_size:
                        raise ValueError(f"Imagen vacía {png[m]}")
                    registro.writerow([f"{escena}:{toma}", nombre, v, trazar, total, rayos, png[m]])
                    trazado[m].append(trazar)
                paridad(png)
                if hoy and not nueva:
                    destino = out / f"{k}_fd21b24_{v}"
                    ref = [hoy, *cmd[1:4], str(destino), *cmd[5:]]
                    salida = subprocess.check_output(ref, env=entorno(2)).decode("utf8")
                    us, _, rayos = tiempos(salida)
                    archivo, = destino.glob("cuadro-*.png")
                    if rayos != ruta or archivo.read_bytes() != png[2].read_bytes():
                        raise ValueError(f"Apagado difiere de fd21b24 en {png[2]}")
                    trazado.setdefault("hoy", []).append(us)
                if v == 0:
                    for m in range(1, len(MODOS)):
                        contra = 2 if m >= 4 else 0
                        media, peor = diferencia(png[contra], png[m])
                        print(f"{escena}:{toma} {MODOS[m]}: imagen contra {MODOS[contra]}, media {media} peor {peor}", flush=True)
            if nueva:
                continue
            costo = median(trazado[4]) / median(trazado["hoy" if hoy else 2]) - 1
            print(f"{escena}:{toma} dibujo contra hoy, trazado {costo:+.2%}")
            if Path(escena).stem == "taller" and costo > 0.10:
                raise ValueError("El trazado del taller subió más del 10 %")
            for m in (2, 5, 6):
                costo = median(trazado[m]) / median(trazado["hoy" if hoy else 2]) - 1
                print(f"{escena}:{toma} {MODOS[m]} contra hoy, trazado {costo:+.2%}")
                if costo > 0.10:
                    raise ValueError(f"El trazado de {escena} en {MODOS[m]} subió más del 10 %")
            base = referencia(trazado, anterior)
            for m in range(len(MODOS)):
                cambios[m].append(100 * (base - median(trazado[m])) / base)
    banco = env("MATERIALES", "./salida/materiales" + (".exe" if os.name == "nt" else ""))
    if Path(banco).is_file():
        for m, nombre in enumerate(MODOS):
            with (out / f"banco_{nombre}.txt").open("wb") as f:
                subprocess.run([banco], env=entorno(m), stdout=f, check=True)
    if not anterior:
        print("Sin PANTALLA_BASE queda pendiente comparar bytes y tiempo contra a1ac11e")
    print("Modo                  media   peor    criterio de tiempo")
    for m in range(len(MODOS)):
        c = cambios[m]
        if not c:
            continue
        # Apagado no tiene que ganar, solo no empeorar.
        bien = min(c) >= -1 if m == 0 else criterio(c)
        print(f"{MODOS[m]:20} {mean(c):+6.2f}% {min(c):+6.2f}% {'cumple' if bien else 'descartar'}")


if __name__ == "__main__":
    principal(sys.argv[1:])
