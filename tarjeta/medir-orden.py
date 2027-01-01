"""Desde la raíz con pantalla ya construida. Una carpeta nueva por comparación."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess


def medir(args, salida, nombre, **opciones):
    destino = salida / nombre
    destino.mkdir()
    env = os.environ.copy()
    for clave in ("BREVE", "ESCENA", "SER", "SOMBRAS", "ENVIO", "CONTAR", "MEDIR", "RELOJ", "RAYOS",
                  "CONTINUA", "RITMO", "DIRECTA", "COPIA"):
        env.pop("FORMIR_" + clave, None)
    env.update({"FORMIR_" + k: str(v) for k, v in opciones.items()})
    env.update(FORMIR_MEDIR="1", FORMIR_RAYOS=args.rayos)
    cmd = [args.exe, args.archivo, "--toma", args.toma, destino, "--tarjeta", "--cps", args.cps,
           "--cuadro", args.cuadro, "--tamano", args.tamano, "--muestras", args.muestras]
    proc = subprocess.run(cmd, env=env, stderr=subprocess.STDOUT, stdout=subprocess.PIPE)
    (destino / "registro.txt").write_bytes(proc.stdout)
    proc.check_returncode()
    texto = proc.stdout.decode("utf8", "replace")
    d = {k: int(v) for k, v in re.findall(r"\b([a-z_]+)=(\d+)", texto)}
    if texto.count("tarjeta: us abrir=") != 1 or "caminos" not in d or f"rayos={args.rayos}" not in texto:
        raise RuntimeError(f"Revisar recorrido o caída al procesador en {destino}")
    for k, campo in [("BREVE", "breve"), ("CONTAR", "segmentos"), ("SOMBRAS", "sombras_gpu")]:
        if k in opciones and not d.get(campo):
            raise RuntimeError(f"Falta {campo} en {destino}. Revisar la generación de programas")
    if d["objetivo_us"] != int(opciones.get("ENVIO", 80)) * 1000:
        raise RuntimeError("Duración de envío incorrecta")
    d["hueco_neto_us"] = d["hueco_us"] - d["pausa_us"]
    d["suma_bytes"] = 104 * d["puntos"]
    d["activo_us"] = d["trazar"] - d["descanso"]
    foto, = destino.glob("*.png")
    d["png"] = hashlib.sha256(foto.read_bytes()).hexdigest()
    print(nombre, json.dumps(d), flush=True)
    (destino / "datos.json").write_text(json.dumps(d, indent=2), encoding="utf8")
    return d


def cuentas(a, carpeta):
    for nombre, envio in (("reloj_base", 80), ("reloj_D", a.envio)):
        d = medir(a, carpeta, nombre, RELOJ=1, ENVIO=envio)
        if d.get("medidos_gpu") != d["envios"]:
            print("Marcas de GPU incompletas. Usar sólo la cota de CPU.")
    original = medir(a, carpeta, "cuenta_base", CONTAR=1)
    breve = medir(a, carpeta, "cuenta_B", CONTAR=1, BREVE=1)
    ruleta = medir(a, carpeta, "cuenta_sombras", CONTAR=1, BREVE=1, SOMBRAS=1)
    if original["png"] != breve["png"] or breve["cruces"] > original["cruces"]:
        raise AssertionError("B cambió la imagen o aumentó las pruebas de cruce")
    for k in ("segmentos", "choques", "caminos", "cortados"):
        if original[k] != breve[k] or breve[k] != ruleta[k]:
            raise AssertionError(f"Cambió el recorrido en {k}")
    if ruleta["sombras"] + ruleta["omitidas"] != breve["sombras"]:
        raise AssertionError("Las sombras omitidas no cuadran")
    if a.prueba and not 0 < ruleta["sombras"] < breve["sombras"]:
        raise AssertionError("La luz tenue debe conservar una parte de las sombras y evitar otras")


def comparar(a):
    carpeta = Path(a.salida)
    carpeta.mkdir(parents=True, exist_ok=False)
    if a.prueba:
        escena = json.loads(Path("tarjeta/medir.formir").read_text(encoding="utf8"))
        escena["modulos"][1]["datos"]["tomas"][0]["luces"][0]["fuerza"] = 0.0006
        a.archivo = carpeta / "tenue.formir"
        a.archivo.write_text(json.dumps(escena, ensure_ascii=False), encoding="utf8")
        a.toma, a.cuadro = "medir", "0"
        cuentas(a, carpeta)
        return

    casos = {"base": {}, "B": dict(BREVE=1), "C": dict(ESCENA=1), "D": dict(ENVIO=a.envio),
             "BC": dict(BREVE=1, ESCENA=1), "BC_SER": dict(BREVE=1, ESCENA=1, SER=1),
             "B_sombras": dict(BREVE=1, SOMBRAS=1)}
    series = {k: [] for k in casos}
    base = None
    diferencias = []
    for i in range(a.repeticiones):
        for k in list(casos)[::(-1 if i % 2 else 1)]:
            d = medir(a, carpeta, f"{i}-{k}", **casos[k])
            if base is None:
                base = d
            if d["caminos"] != base["caminos"]:
                raise AssertionError("Cambió el número de caminos")
            if k != "B_sombras" and d["png"] != base["png"]:
                diferencias.append(f"{i}-{k}")
            if k == "BC_SER" and d.get("envios_ser", 0) != d["envios"]:
                print("SER no cubrió todos los envíos. No atribuirle la diferencia.")
            if k == "C" and not d.get("escena_gpu"):
                print("Se usó el programa general por niebla o por falta de variante.")
            series[k].append(d)
    for k, serie in series.items():
        ref = {"BC_SER": "BC", "B_sombras": "B"}.get(k, "base")
        def mediana(nombre):
            return statistics.median(r["activo_us"] for r in series[nombre])
        print(k, "mediana sin descanso", mediana(k), "us, ahorro contra", ref, mediana(ref)-mediana(k), "us")
    cuentas(a, carpeta)
    if diferencias:
        raise AssertionError(f"PNG distinto en {diferencias}")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("salida")
    p.add_argument("--archivo", default="tarjeta/medir.formir")
    p.add_argument("--toma", default="medir")
    p.add_argument("--exe", default="salida/formir-pantalla" + (".exe" if os.name == "nt" else ""))
    p.add_argument("--rayos", choices=["tarjeta", "mano"], default="mano")
    p.add_argument("--envio", choices=["100", "400"], default="100")
    p.add_argument("--tamano", default="1920x1080")
    p.add_argument("--muestras", default="176")
    p.add_argument("--cuadro", default="0")
    p.add_argument("--cps", default="10")
    p.add_argument("--repeticiones", type=int, default=3)
    p.add_argument("--prueba", action="store_true", help="Sólo regresión de trabajo con una luz tenue")
    comparar(p.parse_args())
