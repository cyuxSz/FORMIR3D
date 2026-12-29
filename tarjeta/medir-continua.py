"""Comparación de cuadros completos desde la raíz. Requiere ambos ejecutables Windows."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

from continua import caminos, evaluar


def medir(a, exe, escena, muestras, opciones, destino):
    archivo, toma, tamano, cuadro = escena
    destino.mkdir()
    entorno = os.environ.copy()
    for nombre in "BREVE ESCENA SER SOMBRAS ENVIO CONTAR RELOJ CONTINUA RITMO DIRECTA COPIA".split():
        entorno.pop("FORMIR_" + nombre, None)
    entorno.update(FORMIR_RAYOS=a.rayos, FORMIR_MEDIR="1")
    entorno.update({"FORMIR_" + k: "1" for k in opciones})
    cmd = [exe, archivo, "--toma", toma, destino, "--tarjeta", "--cps", a.cps,
           "--cuadro", cuadro, "--tamano", tamano, "--muestras", str(muestras)]
    proc = subprocess.run(cmd, env=entorno, stderr=subprocess.STDOUT, stdout=subprocess.PIPE)
    (destino / "registro.txt").write_bytes(proc.stdout)
    proc.check_returncode()
    notas = proc.stdout.decode("utf8", "replace")
    d = {k: int(v) for k, v in re.findall(r"\b([a-z_]+)=(\d+)", notas)}
    if notas.count("tarjeta: us abrir=") != 1 or f"rayos={a.rayos}" not in notas:
        raise RuntimeError(f"Revisar recorrido en {destino}")
    ancho, alto = map(int, tamano.split("x"))
    tandas = d["envios"] - d["huecos"]
    if d["caminos"] != caminos(ancho, alto, muestras, tandas):
        raise ValueError(f"Trabajo incompleto en {destino}")
    if d["objetivo_us"] != (140000 if "RITMO" in opciones else 80000):
        raise ValueError(f"Objetivo incorrecto en {destino}")
    if {"RITMO", "CONTINUA"} & set(opciones) and d.get("medidos_gpu") != d["envios"]:
        raise ValueError(f"Reloj incompleto en {destino}")
    if "CONTINUA" in opciones and not 2 <= d.get("en_vuelo", 0) <= 3:
        raise ValueError(f"Sin varios envíos en vuelo, revisar temperatura en {destino}")
    if "CONTINUA" in opciones and d["grados"] <= 70 and d["cierres"] != tandas:
        raise ValueError(f"Cierres inesperados en {destino}")
    if "DIRECTA" in opciones and (not d.get("directa") or d["ramas_bytes"]):
        raise ValueError(f"Se usó el árbol en {destino}")
    if "COPIA" in opciones and (not d.get("subidas_copy") or d["bajadas_copy"] != 1):
        raise ValueError(f"Cola de copia incompleta en {destino}")
    png, = destino.glob("*.png")
    d["png"] = hashlib.sha256(png.read_bytes()).hexdigest()
    (destino / "datos.json").write_text(json.dumps(d, indent=2), encoding="utf8")
    print(destino, d["total"], "us", flush=True)
    return d


def comparar(a):
    if a.repeticiones < 3:
        raise ValueError("Usar al menos tres repeticiones")
    a.salida.mkdir(parents=True, exist_ok=False)
    opciones = ["CONTINUA", "RITMO", "COPIA"]
    if a.rayos == "tarjeta":
        opciones.append("DIRECTA")
    casos = {"apagado": [], **{k: [k] for k in opciones}, "juntas": opciones}
    resultados = []
    for i, escena in enumerate(a.escena or [["tarjeta/medir.formir", "medir", "1920x1080", "0"]]):
        for muestras in a.muestras:
            carpeta = a.salida / f"{i}-{muestras}"
            carpeta.mkdir()
            original = medir(a, a.base, escena, muestras, [], carpeta / "orden")
            series = {k: [] for k in casos}
            for vuelta in range(a.repeticiones):
                for k in list(casos)[::(-1 if vuelta % 2 else 1)]:
                    d = medir(a, a.exe, escena, muestras, casos[k], carpeta / f"{vuelta}-{k}")
                    if d["png"] != original["png"] or d["caminos"] != original["caminos"]:
                        raise ValueError(f"Cambió la foto o el trabajo en {carpeta}, {vuelta}-{k}")
                    series[k].append(d["total"])
            resultados.append(dict(escena=escena, muestras=muestras, tiempos_us=series))
    veredicto = {}
    for k in casos:
        if k == "apagado":
            continue
        pares = [(d["tiempos_us"]["apagado"], d["tiempos_us"][k]) for d in resultados]
        veredicto[k] = evaluar(pares)
    informe = dict(rayos=a.rayos, casos=resultados, veredicto=veredicto)
    (a.salida / "resumen.json").write_text(json.dumps(informe, indent=2), encoding="utf8")
    print(json.dumps(veredicto, indent=2))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("salida", type=Path)
    p.add_argument("--base", required=True, help="Ejecutable de tarjeta-orden 2fd7883")
    p.add_argument("--exe", default="salida/formir-pantalla.exe")
    p.add_argument("--escena", nargs=4, action="append", metavar=("ARCHIVO", "TOMA", "TAMANO", "CUADRO"))
    p.add_argument("--cps", default="10")
    p.add_argument("--rayos", choices=("mano", "tarjeta"), default="tarjeta")
    p.add_argument("--muestras", nargs="+", type=int, default=[176, 512])
    p.add_argument("--repeticiones", type=int, default=6)
    comparar(p.parse_args())
