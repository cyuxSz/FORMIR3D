"""Tiempo de pared, RAM y memoria de tarjeta por proceso. Requiere psutil.

python tarjeta/medir_video.py salida/formir-pantalla escena.formir va --cuadro 2
Usa una toma con limpiar positivo y cinco o más cuadros. No sustituye una
medida de memoria de dispositivo ausente por el presupuesto de búferes.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import threading
import time

import psutil


def memoria_gpu(pid):
    if os.name == "nt":
        clase = "Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory"
        orden = (f"Get-CimInstance {clase} -Filter \"Name LIKE 'pid_{pid}_%'\" | "
                 "ForEach-Object { if ($_.Name -like 'pid_" + str(pid) +
                 "_*') { Write-Output ($_.DedicatedUsage + $_.SharedUsage) } }")
        r = subprocess.run(["powershell.exe", "-NoProfile", "-Command", orden],
                           capture_output=True, text=True, timeout=5,
                           creationflags=subprocess.CREATE_NO_WINDOW)
        valores = [int(n) for n in r.stdout.split() if n.isdigit()]
        return sum(valores) if valores else None

    # Linux, una sola vez por cliente del controlador, aunque tenga varios fd.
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
            clave = (pci[1] if pci else "", cliente[1])
            clientes[clave] = sum(map(int, regiones)) * 1024
    return sum(clientes.values()) if clientes else None


def medir(args, gpu, carpeta):
    cmd = [str(args.ejecutable.resolve()), str(args.proyecto.resolve()), "--toma",
           args.toma, str(carpeta), "--tamano", args.tamano, "--cps", str(args.cps),
           "--cuadro", str(args.cuadro), "--muestras", str(args.muestras)]
    if gpu:
        cmd.append("--tarjeta")
    fin = threading.Event()
    lecturas = []

    def muestrear():
        while not fin.is_set():
            try:
                n = memoria_gpu(p.pid)
                if n is not None:
                    lecturas.append(n)
            except (OSError, subprocess.TimeoutExpired):
                break
            fin.wait(0.25)

    with tempfile.TemporaryFile() as log:
        inicio = time.perf_counter()
        p = psutil.Popen(cmd, stdout=log, stderr=subprocess.STDOUT)
        hilo = threading.Thread(target=muestrear, daemon=True)
        hilo.start()
        pico = 0
        while p.poll() is None:
            try:
                m = p.memory_info()
                pico = max(pico, m.rss, getattr(m, "peak_wset", 0))
            except psutil.NoSuchProcess:
                break
            time.sleep(0.02)
        codigo = p.wait()
        segundos = time.perf_counter() - inicio
        fin.set()
        hilo.join()
        log.seek(0)
        mensaje = log.read().decode("utf8", errors="replace")
    reserva = re.search(r"limpiador de v.deo bytes=(\d+) gu.as=tarjeta rayos=(\w+) motivo=(\d+) trazar_us=(\d+)", mensaje)
    if codigo or (gpu and not reserva):
        raise SystemExit("No se pudo medir el camino solicitado\n" + mensaje)
    if gpu and int(reserva[1]) > 1_000_000_000:
        raise SystemExit("Se excedió el presupuesto de vídeo")
    return dict(rayos=reserva[2] if reserva else None, motivo=int(reserva[3]) if reserva else None,
                trazar_us=int(reserva[4]) if reserva else None, modo="tarjeta" if gpu else "procesador", segundos=segundos,
                ram_pico_bytes=pico or None, gpu_pico_muestreado_bytes=max(lecturas, default=None),
                lecturas_gpu=len(lecturas), buffers_previstos_bytes=int(reserva[1]) if reserva else 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ejecutable", type=Path)
    parser.add_argument("proyecto", type=Path)
    parser.add_argument("toma")
    parser.add_argument("--tamano", default="1920x1080")
    parser.add_argument("--cps", type=int, default=24)
    parser.add_argument("--cuadro", type=int, default=2)
    parser.add_argument("--muestras", type=int, default=8)
    parser.add_argument("--veces", type=int, default=3)
    args = parser.parse_args()
    if args.veces < 1 or args.muestras < 2:
        parser.error("Se necesita al menos una repetición y dos muestras")
    with tempfile.TemporaryDirectory(prefix="video-", dir=".") as tmp:
        for i in range(args.veces):
            for gpu in (False, True) if i % 2 == 0 else (True, False):
                datos = medir(args, gpu, Path(tmp) / f"{i}-{int(gpu)}")
                print(json.dumps(dict(vuelta=i + 1, **datos)), flush=True)


if __name__ == "__main__":
    main()
