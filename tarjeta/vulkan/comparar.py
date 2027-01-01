"""Compara una foto de Vulkan con la tarjeta habitual y dos semillas del procesador."""
import argparse
import csv
import json
import math
import os
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

try:
    from PIL import Image, ImageChops
except ImportError:
    # La luz lineal se puede comparar sin Pillow.
    Image = ImageChops = None

AQUI = Path(__file__).resolve().parent
BASE = AQUI.parent / "medir.formir"
TARJETA = "Direct3D 12" if os.name == "nt" else "wgpu"
PARES = ("tarjeta_cpu", "vulkan_cpu", "vulkan_tarjeta", "cpu_referencia")
# Error relativo máximo de la luz lineal entre Vulkan y la otra tarjeta: la suma de las
# diferencias absolutas entre la luz total. Sobre el suelo no depende de la exposición ni
# del revelado. Con la misma semilla solo se esperan redondeos y algún camino desviado; un
# 2 % es del orden de los dos niveles de PNG admitidos en tonos medios. Provisional, como los demás.
TOPE_LUZ = 0.02
# Suelo absoluto: diferencia media por canal, en luz lineal, que se admite siempre, en todo
# el cuadro y en cada zona. Evita rechazar diferencias despreciables en lo casi negro.
# Provisional, pendiente de medición.
SUELO_LUZ = 0.002
# Lado en puntos de las zonas. Las del borde pueden quedar más pequeñas.
LADO_ZONA = 16
# El mismo error relativo, medido dentro de cada zona de 16×16. Caza errores pequeños y muy
# brillantes que se diluyen en la luz de todo el cuadro. Más holgado que el global porque un
# camino desviado pesa más en pocos puntos. Provisional, pendiente de medición.
TOPE_ZONA = 0.1


def comprobar_luz(ruta, tamano, modo):
    # El revelado puede convertir un valor no finito en un negro válido del PNG.
    ancho, alto = tamano
    if not ruta.is_file() or ruta.stat().st_size != 8 + ancho * alto * 12:
        raise SystemExit(f"Falta luz cruda o está incompleta en {modo} ({ruta.name})")
    invalidos = 0
    with ruta.open("rb") as f:
        if struct.unpack("<II", f.read(8)) != tamano:
            raise SystemExit(f"Tamaño de luz inesperado en {modo}")
        for y in range(alto):
            for x, rgb in enumerate(struct.iter_unpack("<fff", f.read(ancho * 12))):
                if not all(map(math.isfinite, rgb)):
                    if not invalidos:
                        primero = (x, y)
                    invalidos += 1
    if invalidos:
        raise SystemExit(f"{modo} tiene {invalidos} puntos no válidos. Primero en {primero}")


def error_luz(diferencia, luz, luz_vulkan):
    # Si la otra tarjeta dio negro, cualquier luz de Vulkan cuenta como error completo.
    escala = luz or luz_vulkan
    return diferencia / escala if escala else 0.0


def comparar_luz(op, tarjeta, vulkan, tamano):
    # Ve lo que el PNG recorta o aplana, como las luces saturadas.
    ancho, alto = tamano
    if ancho < 1 or alto < 1:
        raise SystemExit("No hay luz cruda que comparar")
    comprobar_luz(tarjeta, tamano, "tarjeta")
    comprobar_luz(vulkan, tamano, "vulkan")
    base, otra = tarjeta.read_bytes(), vulkan.read_bytes()
    diferencia = luz = luz_vulkan = maximo = 0.0
    columnas = (ancho + LADO_ZONA - 1) // LADO_ZONA
    filas = (alto + LADO_ZONA - 1) // LADO_ZONA
    zonas = [[0.0, 0.0, 0.0] for _ in range(columnas * filas)]
    for y in range(alto):
        for i, x in enumerate(range(0, ancho, LADO_ZONA)):
            zona = zonas[y // LADO_ZONA * columnas + i]
            tramo = f"<{3 * min(LADO_ZONA, ancho - x)}f"
            desde = 8 + 12 * (y * ancho + x)
            for a, b in zip(struct.unpack_from(tramo, base, desde), struct.unpack_from(tramo, otra, desde)):
                d = abs(b - a)
                diferencia += d
                luz += abs(a)
                luz_vulkan += abs(b)
                maximo = max(maximo, d)
                zona[0] += d
                zona[1] += abs(a)
                zona[2] += abs(b)
    error = error_luz(diferencia, luz, luz_vulkan)
    print(f"luz_vulkan_tarjeta  error relativo {error:.6f}  tope {op.tope_luz:g}  máximo {maximo:.6f}"
          f"  suelo {op.suelo_luz:g}")
    fallos = []
    if error > op.tope_luz and diferencia > op.suelo_luz * ancho * alto * 3:
        fallos.append("luz_vulkan_tarjeta supera el tope del error relativo")
    peor, donde, malas = 0.0, (0, 0), 0
    for i, (d, a, b) in enumerate(zonas):
        x, y = i % columnas * LADO_ZONA, i // columnas * LADO_ZONA
        canales = 3 * min(LADO_ZONA, ancho - x) * min(LADO_ZONA, alto - y)
        # Las zonas bajo el suelo no cuentan, tampoco al informar la peor.
        if d <= op.suelo_luz * canales:
            continue
        e = error_luz(d, a, b)
        if e > peor:
            peor, donde = e, (x, y)
        malas += e > op.tope_zona
    print(f"luz_vulkan_tarjeta  peor zona {peor:.6f} en {donde}  tope {op.tope_zona:g}"
          f"  zonas sobre el tope {malas}")
    if malas:
        fallos.append("luz_vulkan_tarjeta supera el tope del error por zona")
    return fallos


def foto(op, modo, carpeta, programa):
    if Image is None:
        raise SystemExit("Falta Pillow para comparar los PNG.")
    destino = carpeta / modo
    orden = [op.ejecutable, op.proyecto, "--toma", op.toma, destino, "--cuadro", "0",
             "--cps", "10", "--tamano", op.tamano, "--muestras", str(op.muestras), "--sin", "limpiar"]
    entorno = {k: v for k, v in os.environ.items() if not k.startswith("FORMIR_")}
    entorno["FORMIR_CRUDO"] = "1"
    if programa == "rapida":
        entorno["FORMIR_MATERIA_DERIVADA"] = "1"
    tarjeta = modo in ("tarjeta", "vulkan")
    if tarjeta:
        orden.append("--tarjeta")
    if modo == "vulkan":
        entorno.update(FORMIR_VULKAN="1", FORMIR_VULKAN_DIR=str(AQUI), FORMIR_MEDIR="1")
    if modo == "referencia":
        entorno["FORMIR_REFERENCIA"] = "1"
    r = subprocess.run(orden, env=entorno, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       encoding="utf-8", errors="replace")
    gpu = bool(re.search(r"tarjeta: us .*envios=[1-9]", r.stdout))
    vk = "Vulkan: imagen trazada con ray_query" in r.stdout
    if (r.returncode or "se usa el procesador" in r.stdout or gpu != tarjeta
            or vk != (modo == "vulkan")):
        raise SystemExit(f"No se pudo confirmar el trazado con {modo}.\n{r.stdout}")
    if vk and programa:
        datos = re.search(r"Vulkan: programa=(\w+) tandas=(\d+) franjas=(\d+)", r.stdout)
        if not datos or datos[1] != programa:
            raise SystemExit(f"No se confirmó el programa {programa}.\n{r.stdout}")
        print(datos[0])
        if programa == "sencillo" and (int(datos[2]) < 2 or int(datos[3]) < 2):
            raise SystemExit("Faltaron tandas o franjas en el programa sencillo.")
    tamano = tuple(map(int, op.tamano.split("x")))
    comprobar_luz(destino / "cuadro-0000.luz", tamano, modo)
    with Image.open(destino / "cuadro-0000.png") as imagen:
        if imagen.size != tamano:
            raise SystemExit(f"Tamaño inesperado en {modo}")
        return imagen.convert("RGB")


def comparar(op, cpu, referencia, tarjeta, vulkan):
    pares = [(tarjeta, cpu), (vulkan, cpu), (vulkan, tarjeta), (cpu, referencia)]
    totales = [0] * len(pares)
    maximos = [0] * len(pares)
    encima = [0] * len(pares)
    with op.csv.open("w", encoding="utf-8", newline="") as f:
        tabla = csv.writer(f)
        tabla.writerow(["x", "y", *PARES])
        for y in range(cpu.height):
            fila = (0, y, cpu.width, y + 1)
            diferencias = [ImageChops.difference(a.crop(fila), b.crop(fila)).tobytes()
                           for a, b in pares]
            for x in range(cpu.width):
                valores = [sum(d[3*x:3*x+3]) for d in diferencias]
                for i, valor in enumerate(valores):
                    totales[i] += valor
                    maximos[i] = max(maximos[i], valor)
                    encima[i] += valor > 3 * op.umbral
                tabla.writerow([x, y, *(v / 3 for v in valores)])
    medias = [v / (cpu.width * cpu.height * 3) for v in totales]
    fallos = []
    for i, nombre in enumerate(PARES):
        tope = getattr(op, "tope_" + nombre)
        print(f"{nombre}  media {medias[i]:.6f}  tope {tope:g}  máximo {maximos[i]/3:.6f}"
              f"  puntos sobre {op.umbral:g}  {encima[i]}")
        if medias[i] > tope:
            fallos.append(f"{nombre} supera el tope de la media")
        # Las dos semillas miden ruido y no tienen por qué coincidir punto a punto.
        if nombre != "cpu_referencia":
            if encima[i] > op.max_puntos:
                fallos.append(f"{nombre} supera los {op.max_puntos} puntos admitidos")
            if maximos[i] > 3 * op.max_error:
                fallos.append(f"{nombre} supera el error por punto de {op.max_error:g}")
    if medias[1] > max(medias[0], medias[3]) + op.holgura:
        fallos.append("Vulkan supera la referencia de tarjeta y ruido con la holgura indicada")
    return fallos


def revisar(op, carpeta, programa):
    # El PNG y la luz lineal se juzgan por separado.
    fotos = (foto(op, m, carpeta, programa) for m in ("cpu", "referencia", "tarjeta", "vulkan"))
    fallos = comparar(op, *fotos)
    tamano = tuple(map(int, op.tamano.split("x")))
    return fallos + comparar_luz(op, carpeta / "tarjeta" / "cuadro-0000.luz",
                                 carpeta / "vulkan" / "cuadro-0000.luz", tamano)


def caso(op, programa, carpeta):
    # Variantes temporales del mismo proyecto. Cada motor recibe la misma escena.
    proyecto = json.loads(BASE.read_text(encoding="utf-8"))
    datos = {m["nombre"]: m["datos"] for m in proyecto["modulos"]}
    imagen = datos["pantalla"]["imagen"]["medir"]
    toma = datos["escena"]["tomas"][0]
    if programa == "sencillo":
        imagen["obturador"] = 0.05
        toma["piezas"]["Pieza"][1]["mueve"][0] = 12
        if math.prod(map(int, op.tamano.split("x"))) <= 65536:
            op.tamano = "320x224"
    elif programa == "completo":
        imagen["entorno"] = {"estrellas": 0.25}
    elif programa == "amplio":
        toma["luces"] = [dict(toma["luces"][0], lugar=[x, y, 96], fuerza=1/3)
                         for x in (-48, 0, 48) for y in (-60, -20, 20)]
    op.proyecto = carpeta / f"{programa}.formir"
    op.proyecto.write_text(json.dumps(proyecto, ensure_ascii=False), encoding="utf-8")
    op.csv = op.csv.with_name(f"{op.csv.stem}-{programa}{op.csv.suffix}")
    print(f"{programa}  {op.tamano}  {op.muestras} muestras  {op.csv}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    p.add_argument("ejecutable", type=Path)
    p.add_argument("csv", type=Path, nargs="?", default=Path("puntos.csv"))
    p.add_argument("--tamano", default="64x64", metavar="ANCHOxALTO")
    p.add_argument("--muestras", type=int, default=64)
    p.add_argument("--proyecto", type=Path, default=BASE)
    p.add_argument("--toma", default="medir")
    p.add_argument("--casos", action="store_true", help="probar los cuatro programas desde medir.formir")
    limites = p.add_argument_group("Topes provisionales en niveles de PNG (0 a 255)")
    for nombre, tope in zip(PARES, (2.0, 2.0, 2.0, 24.0)):
        limites.add_argument("--tope-" + nombre.replace("_", "-"), type=float, default=tope,
                             help=f"media máxima de {nombre}")
    limites.add_argument("--holgura", type=float, default=0.1, help="margen sobre la referencia mayor")
    limites.add_argument("--umbral", type=float, default=8, help="error a partir del cual contar puntos")
    limites.add_argument("--max-puntos", type=int, default=4, help="puntos admitidos sobre el umbral por pareja")
    limites.add_argument("--max-error", type=float, default=64, help="error máximo de un punto")
    lineal = p.add_argument_group("Topes provisionales de la luz lineal de los .luz")
    lineal.add_argument("--tope-luz", type=float, default=TOPE_LUZ,
                        help="error relativo máximo entre Vulkan y la tarjeta (0.02 es un 2 %% de la luz total)")
    lineal.add_argument("--tope-zona", type=float, default=TOPE_ZONA,
                        help=f"error relativo máximo en cada zona de {LADO_ZONA}x{LADO_ZONA}")
    lineal.add_argument("--suelo-luz", type=float, default=SUELO_LUZ,
                        help="diferencia media por canal, en luz lineal, admitida siempre")
    op = p.parse_args()
    if not re.fullmatch(r"[1-9][0-9]*x[1-9][0-9]*", op.tamano) or op.muestras < 1:
        p.error("Se necesitan dimensiones y muestras positivas.")
    if any(not math.isfinite(v) or v < 0 for v in (op.tope_luz, op.tope_zona, op.suelo_luz)):
        p.error("Los topes y el suelo de la luz deben ser números finitos y no negativos.")
    niveles = [op.umbral, op.max_error, op.holgura, *(getattr(op, "tope_" + n) for n in PARES)]
    if op.max_puntos < 0 or any(not 0 <= v <= 255 for v in niveles):
        p.error("Los niveles deben estar entre 0 y 255 y el número de puntos debe ser no negativo.")
    if op.casos and (op.proyecto.resolve() != BASE or op.toma != "medir" or op.muestras < 2):
        p.error("--casos usa medir.formir, la toma medir y al menos dos muestras.")
    if os.name == "nt" and not op.ejecutable.suffix:
        op.ejecutable = op.ejecutable.with_suffix(".exe")
    op.ejecutable = op.ejecutable.resolve()
    if not op.ejecutable.is_file():
        p.error(f"No se encuentra {op.ejecutable}")
    if not op.proyecto.is_file():
        p.error(f"No se encuentra {op.proyecto}")
    print(f"tarjeta = {TARJETA}. Topes provisionales, pendientes de medición.")
    fallos = []
    for programa in ("sencillo", "completo", "amplio", "rapida") if op.casos else (None,):
        with tempfile.TemporaryDirectory() as tmp:
            prueba = argparse.Namespace(**vars(op))
            if programa:
                caso(prueba, programa, Path(tmp))
            for fallo in revisar(prueba, Path(tmp), programa):
                fallos.append(f"{programa or op.toma} — {fallo}")
    if fallos:
        raise SystemExit("\n".join(fallos))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    main()
