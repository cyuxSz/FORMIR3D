"""Prueba o mide un ejecutable ya construido. Cada vuelta usa una carpeta nueva."""

import argparse
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import tempfile
import time


def exigir(condicion, motivo):
    if not condicion:
        raise RuntimeError(motivo)


def nombre(k):
    return f"cuadro-{k:04d}.png"


def comparar(base, destino, n):
    archivos = sorted(p.name for p in destino.iterdir())
    exigir(archivos == [nombre(k) for k in range(n)], f"{destino}: {archivos}")
    for archivo in archivos:
        exigir((base / archivo).read_bytes() == (destino / archivo).read_bytes(),
               f"Difiere {destino / archivo}")


def notas(texto, desde, fin):
    filas = [{k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", linea)}
             for linea in texto.splitlines() if "solape: cuadro=" in linea]
    exigir([f["cuadro"] for f in filas] == list(range(desde, fin)), texto)
    for f in filas:
        exigir(0 <= f["simultaneos"] <= f["envios"] and f["envios"] > 0, f)
        exigir(f["espera_tarjeta_us"] <= f["ciclo_us"] and
               f["espera_procesador_us"] <= f["ciclo_us"], f)
        exigir(f["trazar_us"] <= f["ciclo_us"] + f["envios"], f)
    return filas


def filmar(a, destino, modo="auto", desde=0):
    entorno = os.environ.copy()
    for clave in ("FORMIR_SOLAPE", "FORMIR_SOLAPE_RAM_MIB"):
        entorno.pop(clave, None)
    if modo == "apagado":
        entorno["FORMIR_SOLAPE"] = "0"
    if modo == "uno":
        entorno["FORMIR_SOLAPE_RAM_MIB"] = "0"
    # Con limpieza, la tarjeta traza los cuadros de al lado y no se enciman.
    orden = [a.exe, a.proyecto, "--toma", a.toma, destino, "--tarjeta",
             "--cps", str(a.cps), "--cuadro", f"{desde}-{a.cuadros - 1}",
             "--tamano", a.tamano, "--muestras", str(a.muestras), "--sin", "limpiar"]
    ventana = os.name == "nt" and modo == "corte"
    inicio = time.perf_counter()
    with (destino.parent / f"{destino.name}-{desde}.log").open("w+b") as log:
        with subprocess.Popen(orden, env=entorno, stdout=log, stderr=log,
                              creationflags=subprocess.CREATE_NEW_PROCESS_GROUP if ventana else 0) as p:
            try:
                if modo == "corte":
                    # Esperar trabajo publicado, no un tiempo estimado de render.
                    mitad = a.cuadros // 2
                    while p.poll() is None and not (destino / nombre(mitad - 1)).exists():
                        exigir(time.perf_counter() - inicio < 600, "No se alcanzó la mitad")
                        time.sleep(0.005)
                    exigir(p.poll() is None, "La toma terminó antes de interrumpirla")
                    p.send_signal(signal.CTRL_BREAK_EVENT if ventana else signal.SIGINT)
                codigo = p.wait(timeout=120 if modo == "corte" else None)
            finally:
                if p.poll() is None:
                    p.kill()
        total = time.perf_counter() - inicio
        log.seek(0)
        texto = log.read().decode("utf-8", "replace")
    print(f"{destino.name} desde {desde}, {total:.2f} s con arranque")
    if modo == "corte":
        exigir(codigo != 0 and "canceló la toma" in texto, texto)
        return
    if modo == "error":
        exigir(codigo != 0 and nombre(2) in texto, texto)
        return
    exigir(codigo == 0, texto)
    if modo == "apagado":
        exigir("solape:" not in texto and texto.count("tarjeta: rayos=") == a.cuadros, texto)
        return
    filas = notas(texto, desde, a.cuadros)
    for linea in texto.splitlines():
        if "solape: cuadro=" in linea:
            print(linea)
    ciclos = sum(f["ciclo_us"] for f in filas[1:])
    if ciclos:
        espera = sum(f["espera_tarjeta_us"] for f in filas[1:])
        print(f"Espera de tarjeta entre descargas: {100 * espera / ciclos:.2f}%")
    return filas


def probar(a, raiz):
    # Movimiento durante la exposición y grano distinto en cada cuadro.
    datos = json.loads(Path("tarjeta/medir.formir").read_text(encoding="utf-8"))
    datos["modulos"][0]["datos"]["imagen"]["medir"].update(obturador=0.05, grano=0.1)
    a.proyecto = raiz / "prueba.formir"
    a.proyecto.write_text(json.dumps(datos), encoding="utf-8")
    a.toma, a.cps, a.cuadros, a.tamano, a.muestras = "medir", 10, 6, "640x360", 16
    base = raiz / "apagado"
    filmar(a, base, "apagado")
    for modo in ("auto", "uno"):
        filas = filmar(a, raiz / modo, modo)
        comparar(base, raiz / modo, a.cuadros)
        if modo == "auto":
            exigir(any(f["plazas"] == 2 for f in filas), "Se necesitan RAM y dos hilos")
            exigir(sum(f["simultaneos"] for f in filas) > 0, "Ningún envío solapado")
        else:
            exigir(all(f["plazas"] == 1 and f["simultaneos"] == 0 for f in filas), filas)

    # Un error al publicar el tercero solo puede dejar los dos primeros.
    error = raiz / "error"
    (error / nombre(2)).mkdir(parents=True)
    filmar(a, error, "error")
    (error / nombre(2)).rmdir()
    comparar(base, error, 2)

    corte = raiz / "corte"
    filmar(a, corte, "corte")
    n = len(list(corte.iterdir()))
    exigir(a.cuadros // 2 <= n < a.cuadros, f"Corte tras {n} cuadros")
    comparar(base, corte, n)
    filmar(a, corte, desde=n)
    comparar(base, corte, a.cuadros)
    print("Solape, memoria, orden, error, corte y continuación correctos")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("accion", choices=["probar", "medir"])
    parser.add_argument("--exe", default="salida/formir-pantalla" + (".exe" if os.name == "nt" else ""))
    parser.add_argument("--proyecto", default="tarjeta/medir.formir")
    parser.add_argument("--toma", default="medir")
    parser.add_argument("--cps", type=int, default=10)
    parser.add_argument("--cuadros", type=int, default=4)
    parser.add_argument("--tamano", default="1920x1080")
    parser.add_argument("--muestras", type=int, default=176)
    a = parser.parse_args()
    Path("salida").mkdir(exist_ok=True)
    raiz = Path(tempfile.mkdtemp(prefix="solape-", dir="salida"))
    print(f"Imágenes y registros en {raiz}", flush=True)
    if a.accion == "probar":
        probar(a, raiz)
    else:
        filmar(a, raiz / "apagado", "apagado")
        filmar(a, raiz / "auto")
        comparar(raiz / "apagado", raiz / "auto", a.cuadros)
        print("PNG idénticos byte por byte")


if __name__ == "__main__":
    main()
