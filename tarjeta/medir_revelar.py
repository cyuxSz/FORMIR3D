"""Guion de medida listo para correr tras compilar en GitHub/Windows o Linux.

Aísla el revelado y su escritor con FORMIR_SOLAPE=0.
  - FORMIR_REVELAR_TARJETA=0|1 (revelado en tarjeta y bajada de ~8 MB)
  - FORMIR_GUARDAR_HILO=0|1    (guardado en hilo aparte con dos lugares)

Criterio de conservación:
  - Con (0, 0) y (0, 1) se exige el guardado de la unión y PNG idénticos byte por byte.
  - Revelado en tarjeta (1, *): diferencia máxima por canal <= 1/255 frente a (0, 0).
  - Ganancia >= 3 % y ninguna escena empeora más de 1 %.
  - RAM nueva <= 1 GB (meta: 0).

Uso (no correr en esta PC; ejecutar cuando el binario esté compilado):
    python tarjeta/medir_revelar.py salida/formir-pantalla.exe tarjeta/medir.formir medir --cuadro 0-3 --tamano 1920x1080 --muestras 32
"""
import argparse
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile
import threading
import time

try:
    import psutil
except ImportError:
    psutil = None

try:
    import numpy as np
    from PIL import Image
except ImportError:
    np = None
    Image = None


def memoria_gpu(pid):
    if os.name == "nt":
        clase = "Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory"
        orden = (
            f"Get-CimInstance {clase} -Filter \"Name LIKE 'pid_{pid}_%'\" | "
            "ForEach-Object { if ($_.Name -like 'pid_" + str(pid) + "_*') "
            "{ Write-Output ($_.DedicatedUsage + $_.SharedUsage) } }"
        )
        r = subprocess.run(
            ["powershell.exe", "-NoProfile", "-Command", orden],
            capture_output=True, text=True, timeout=5,
            creationflags=subprocess.CREATE_NO_WINDOW,
        )
        valores = [int(n) for n in r.stdout.split() if n.isdigit()]
        return sum(valores) if valores else None
    clientes = {}
    for fd in Path(f"/proc/{pid}/fdinfo").glob("*"):
        try:
            datos = fd.read_text()
        except OSError:
            continue
        cliente = re.search(r"drm-client-id:\s*(\d+)", datos)
        pci = re.search(r"drm-pdev:\s*(\S+)", datos)
        if not cliente:
            continue
        regiones = re.findall(r"drm-memory-[^:]+:\s*(\d+)\s+KiB", datos)
        if regiones:
            clientes[(pci[1] if pci else "", cliente[1])] = sum(map(int, regiones)) * 1024
    return sum(clientes.values()) if clientes else None


def comparar_carpetas(base, destino, exacto):
    archivos_base = sorted(p.name for p in base.glob("cuadro-*.png"))
    archivos_dest = sorted(p.name for p in destino.glob("cuadro-*.png"))
    if not archivos_base or archivos_base != archivos_dest:
        raise RuntimeError(f"Archivos distintos: {archivos_base} vs {archivos_dest}")
    pico_max = 0
    for nombre in archivos_base:
        b0 = (base / nombre).read_bytes()
        b1 = (destino / nombre).read_bytes()
        if exacto:
            if b0 != b1:
                raise RuntimeError(f"Difiere byte por byte con interruptor apagado: {nombre}")
            continue
        if b0 == b1:
            continue
        if Image is None or np is None:
            raise RuntimeError("Instala Pillow y NumPy para comprobar tope de 1/255 en " + nombre)
        a = np.asarray(Image.open(base / nombre).convert("RGBA"), dtype=np.int16)
        b = np.asarray(Image.open(destino / nombre).convert("RGBA"), dtype=np.int16)
        if a.shape != b.shape:
            raise RuntimeError(f"Tamaño diferente en {nombre}")
        diff = int(np.abs(a - b).max())
        pico_max = max(pico_max, diff)
        if diff > 1:
            raise RuntimeError(f"Diferencia {diff}/255 > 1/255 en {nombre}")
    return pico_max


def comprobar_serie(salida, carpeta, cuadro, tamano, revelar_gpu, guardar_hilo):
    limites = list(map(int, cuadro.split("-")))
    esperados = {f"cuadro-{i:04}.png" for i in range(limites[0], limites[-1] + 1)}
    hechos = {p.name for p in carpeta.glob("cuadro-*.png") if re.fullmatch(r"cuadro-\d+\.png", p.name)}
    if not esperados or hechos != esperados:
        raise RuntimeError(f"Serie incompleta o fuera de orden de numeración: {hechos ^ esperados}")
    guardado = re.search(r"guardado: escritos=(\d+) solapados=(\d+)", salida)
    solapados = len(esperados) - 1 if revelar_gpu and guardar_hilo else 0
    if not guardado or int(guardado[1]) != len(esperados) or int(guardado[2]) != solapados:
        raise RuntimeError("El guardado no usó el modo solicitado en toda la serie")
    modo = "tarjeta" if revelar_gpu else "procesador"
    if re.findall(r"revelado=(\w+)", salida) != [modo] * len(esperados):
        raise RuntimeError(f"No se midió el revelado solicitado en cada cuadro ({modo})")
    w, h = map(int, tamano.split("x"))
    bajadas = [int(x) for x in re.findall(r"bajada_bytes=(\d+)", salida)]
    permitidas = {12*w*h, 52*w*h}
    if revelar_gpu:
        permitidas = {4*w*h}
        if any(carpeta.glob("cuadro-*-resplandor.png")):
            permitidas.add(4*w*h + 12*(w//2)*(h//2))
    if len(bajadas) != len(esperados) or not set(bajadas) <= permitidas:
        raise RuntimeError(f"Lecturas inesperadas para {modo}: {bajadas}")
    return bajadas


def correr_una(args, carpeta, revelar_gpu, guardar_hilo, extra):
    env = os.environ.copy()
    env["FORMIR_REVELAR_TARJETA"] = "1" if revelar_gpu else "0"
    # Aislar el revelado. Con solape manda el laboratorio del procesador.
    env["FORMIR_SOLAPE"] = "0"
    env["FORMIR_GUARDAR_HILO"] = "1" if guardar_hilo else "0"
    cmd = [
        str(args.ejecutable.resolve()), str(args.proyecto.resolve()),
        "--toma", args.toma, str(carpeta), "--tarjeta",
        "--cps", str(args.cps), "--cuadro", args.cuadro,
        "--tamano", args.tamano, "--muestras", str(args.muestras),
        *extra,
    ]
    lecturas_gpu = []
    fin = threading.Event()
    pico_ram = 0
    with tempfile.TemporaryFile() as log:
        inicio = time.perf_counter()
        if psutil is not None:
            proc = psutil.Popen(cmd, env=env, stdout=log, stderr=subprocess.STDOUT)
        else:
            proc = subprocess.Popen(cmd, env=env, stdout=log, stderr=subprocess.STDOUT)

        def muestrear():
            while not fin.is_set():
                try:
                    n = memoria_gpu(proc.pid)
                    if n is not None:
                        lecturas_gpu.append(n)
                except (OSError, subprocess.TimeoutExpired):
                    break
                fin.wait(0.2)

        hilo = threading.Thread(target=muestrear, daemon=True)
        hilo.start()
        while proc.poll() is None:
            if psutil is not None:
                try:
                    m = proc.memory_info()
                    pico_ram = max(pico_ram, m.rss, getattr(m, "peak_wset", 0))
                except psutil.NoSuchProcess:
                    break
            time.sleep(0.02)
        codigo = proc.wait()
        segundos = time.perf_counter() - inicio
        fin.set()
        hilo.join()
        log.seek(0)
        salida = log.read().decode("utf-8", errors="replace")
    if codigo != 0:
        raise RuntimeError(f"Fallo al medir ({revelar_gpu}, {guardar_hilo}):\n{salida}")
    bajadas = comprobar_serie(salida, carpeta, args.cuadro, args.tamano, revelar_gpu, guardar_hilo)
    revelares = [int(x) for x in re.findall(r"\brevelar_us=(\d+)", salida)]
    modos = re.findall(r"revelado=(\w+)", salida)
    return dict(
        segundos=segundos,
        ram_pico_bytes=pico_ram or None,
        gpu_pico_bytes=max(lecturas_gpu, default=None),
        bajada_bytes_max=max(bajadas, default=None),
        revelar_us_total=sum(revelares) if revelares else None,
        revelado=modos,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ejecutable", type=Path)
    parser.add_argument("proyecto", type=Path)
    parser.add_argument("toma")
    parser.add_argument("--cps", type=int, default=10)
    parser.add_argument("--cuadro", default="0-3")
    parser.add_argument("--tamano", default="1920x1080")
    parser.add_argument("--muestras", type=int, default=32)
    parser.add_argument("--veces", type=int, default=3)
    parser.add_argument("--extra", nargs=argparse.REMAINDER, default=[], help="Argumentos extra para formir-pantalla (p. ej. --sin limpiar)")
    args = parser.parse_args()
    rango = args.cuadro.split("-")
    if len(rango) != 2 or not all(x.isdigit() for x in rango) or int(rango[0]) >= int(rango[1]):
        parser.error("Se necesitan al menos dos cuadros para medir el guardado en hilo")
    if args.veces < 1:
        parser.error("--veces debe ser positivo")
    if psutil is None:
        parser.error("Se necesita psutil para comprobar el límite de RAM")

    configs = [
        ("base", False, False),
        ("solo_revelar", True, False),
        ("solo_hilo", False, True),
        ("ambas", True, True),
    ]
    resumen = {nombre: [] for nombre, _, _ in configs}
    with tempfile.TemporaryDirectory(prefix="medir-revelar-", dir=".") as tmp:
        raiz = Path(tmp)
        for vuelta in range(args.veces):
            orden = configs if vuelta % 2 == 0 else list(reversed(configs))
            carpetas = {}
            for nombre, rev, hilo in orden:
                carpeta = raiz / f"{vuelta}-{nombre}"
                datos = correr_una(args, carpeta, rev, hilo, args.extra)
                resumen[nombre].append(datos)
                carpetas[nombre] = carpeta
                print(json.dumps(dict(vuelta=vuelta + 1, config=nombre, **datos)), flush=True)
            comparar_carpetas(carpetas["base"], carpetas["solo_hilo"], exacto=True)
            comparar_carpetas(carpetas["solo_revelar"], carpetas["ambas"], exacto=True)
            p1 = comparar_carpetas(carpetas["base"], carpetas["solo_revelar"], exacto=False)
            p2 = comparar_carpetas(carpetas["base"], carpetas["ambas"], exacto=False)
            print(json.dumps(dict(vuelta=vuelta + 1, diff_revelar=p1, diff_ambas=p2)), flush=True)

    if any(r["ram_pico_bytes"] is None for serie in resumen.values() for r in serie):
        raise RuntimeError("Faltan mediciones de RAM")
    base_s = statistics.median(r["segundos"] for r in resumen["base"])
    base_ram = max((r["ram_pico_bytes"] or 0) for r in resumen["base"])
    for nombre in ("solo_revelar", "solo_hilo", "ambas"):
        med_s = statistics.median(r["segundos"] for r in resumen[nombre])
        ganancia_pct = (base_s - med_s) / base_s * 100.0
        pico_ram = max((r["ram_pico_bytes"] or 0) for r in resumen[nombre])
        ram_nueva = pico_ram - base_ram
        conservar = ganancia_pct >= 3.0 and ram_nueva <= 1_000_000_000
        empeora = ganancia_pct < -1.0
        print(json.dumps(dict(
            resumen=nombre,
            base_s=round(base_s, 4),
            mediana_s=round(med_s, 4),
            ganancia_pct=round(ganancia_pct, 2),
            ram_nueva_mib=round(ram_nueva / (1024 * 1024), 2),
            cumple_en_esta_escena=conservar,
            rechazar_por_regresion=empeora,
        )), flush=True)


if __name__ == "__main__":
    main()
