"""Cuánto ocupa la base, cuánto tarda en responder y cuánta memoria usa.
Uso: python medir.py carpeta programa"""
import os, subprocess, sys, time

carpeta, programa = sys.argv[1:]
programa = os.path.abspath(programa + (".exe" if os.name == "nt" else ""))
partes = {}
for raiz, _, archivos in os.walk(carpeta):
    parte = os.path.relpath(raiz, carpeta).replace("\\", "/").split("/")[0]
    if parte in ("paquetes",):
        continue
    for a in archivos:
        if parte != "." or a.startswith("formir"):
            partes[parte] = partes.get(parte, 0) + os.path.getsize(os.path.join(raiz, a))


def una():
    antes = time.perf_counter()
    p = subprocess.Popen([programa, "funciones"], stdout=subprocess.DEVNULL)
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes

        class Memoria(ctypes.Structure):
            _fields_ = [("cb", wintypes.DWORD), ("fallos", wintypes.DWORD)] + [(n, ctypes.c_size_t) for n in ("pico", "actual", "a", "b", "c", "d", "paginado", "pico_paginado")]

        codigo = p.wait()
        tardo = time.perf_counter() - antes
        if codigo != 0:
            sys.exit(f"el programa terminó con código {codigo}")
        m = Memoria(cb=ctypes.sizeof(Memoria))
        if not ctypes.WinDLL("psapi").GetProcessMemoryInfo(wintypes.HANDLE(int(p._handle)), ctypes.byref(m), m.cb):
            sys.exit("Windows no dijo cuánta memoria usó")
        return tardo, m.pico
    _, estado, uso = os.wait4(p.pid, 0)
    if estado != 0:
        sys.exit(f"el programa terminó con estado {estado}")
    return time.perf_counter() - antes, uso.ru_maxrss * (1 if sys.platform == "darwin" else 1024)


veces = [una() for _ in range(21)]
tiempo = sorted(t for t, _ in veces)[10] * 1000
memoria = sorted(m for _, m in veces)[10]
detalle = ", ".join(f"{'programa' if k == '.' else k} {v / 1048576:.2f}" for k, v in sorted(partes.items()))
print(f"{sum(partes.values()) / 1048576:.2f} MB en disco ({detalle}); responde en {tiempo:.1f} ms con {memoria / 1048576:.1f} MB de memoria")
