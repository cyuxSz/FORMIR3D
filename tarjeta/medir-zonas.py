"""Desde la raíz, con el ejecutable de GitHub. No compila ni altera el proyecto."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile
import time


def medir():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--binario", default="salida/formir-pantalla.exe")
    p.add_argument("--anterior", help="ejecutable previo para comprobar identidad con zonas apagadas")
    p.add_argument("--proyecto", type=Path, default=Path("tarjeta/medir.formir"))
    p.add_argument("--toma", default="medir")
    p.add_argument("--cuadro", default="0-3")
    p.add_argument("--cps", default="10")
    p.add_argument("--tamano", default="1920x1080")
    p.add_argument("--muestras", nargs="+", default=["176", "512"])
    p.add_argument("--minimo", type=int, default=32)
    p.add_argument("--ruido", type=float, default=0.015)
    p.add_argument("--exigir-ahorro", action="store_true", help="para escenas con zonas lisas")
    a = p.parse_args()
    if not 0 < a.ruido <= 1:
        p.error("Se necesita ruido positivo")
    Path("salida").mkdir(exist_ok=True)
    raiz = Path(tempfile.mkdtemp(prefix="zonas-", dir="salida"))
    print("Resultados en", raiz)
    datos = json.loads(a.proyecto.read_text(encoding="utf-8-sig"))
    imagen = next(m["datos"]["imagen"][a.toma] for m in datos["modulos"] if m["nombre"] == "pantalla")
    proyecto = raiz / "prueba.formir"
    imagen.update(ruido=a.ruido, minimo=a.minimo)
    proyecto.write_text(json.dumps(datos, ensure_ascii=False), encoding="utf8")
    costes = []

    def tomar(nombre, binario, *extra):
        carpeta = raiz / (n + "-" + nombre)
        orden = [binario, str(proyecto), "--toma", a.toma, str(carpeta), "--tarjeta",
                 "--cuadro", a.cuadro, "--cps", a.cps, "--tamano", a.tamano, "--muestras", n, *extra]
        inicio = time.perf_counter()
        salida = subprocess.check_output(orden, encoding="utf8", errors="replace")
        segundos = time.perf_counter() - inicio
        carpeta.with_suffix(".txt").write_text(salida, encoding="utf8")
        print(n, nombre, round(segundos, 3), "s con escritura", salida, sep=" ")
        if "se usa el procesador" in salida or "tarjeta: rayos=" not in salida:
            raise RuntimeError("La comparación requiere tarjeta en todos los cuadros")
        png = {f.name: hashlib.sha256(f.read_bytes()).hexdigest() for f in carpeta.glob("*.png")}
        if not png:
            raise RuntimeError("Sin cuadros")
        return png, salida

    for n in a.muestras:
        base, _ = tomar("parejo", a.binario, "--sin", "zonas")
        if a.anterior and base != tomar("anterior", a.anterior, "--sin", "zonas")[0]:
            raise AssertionError("Cambió el PNG con zonas apagadas")
        zonas, texto = tomar("zonas", a.binario)
        trabajo = re.findall(r"caminos=(\d+) parejo=(\d+)", texto)
        if len(trabajo) != len(base):
            raise RuntimeError("Sin decisiones, comprueba el mínimo, el tope y los programas")
        usado, parejo = map(sum, zip(*[(int(x), int(y)) for x, y in trabajo]))
        print(f"Caminos {usado}/{parejo}, ahorro {1 - usado / parejo:.2%}")
        if usado > parejo or (a.exigir_ahorro and usado == parejo):
            raise AssertionError("Regresión de trabajo")
        for us, rondas in re.findall(r"elegir_us=(\d+).*?decisiones=(\d+)", texto):
            costes.append(int(us) / int(rondas))
        capa, _ = tomar("mapa", a.binario, "--capas", "calculo")
        if len(capa) != 2 * len(base) or any(capa.get(f) != digest for f, digest in zonas.items()):
            raise AssertionError("El cuadro cambió al pedir la capa")
        if capa != tomar("repetir", a.binario, "--capas", "calculo")[0]:
            raise AssertionError("La luz o el reparto cambió al repetir la secuencia")
    print("Coste fijo actual", os.getenv("FORMIR_ELEGIR_US", "estimado"))
    print("Mediana por decisión para la siguiente corrida, en us", round(statistics.median(costes)))


if __name__ == "__main__":
    medir()
