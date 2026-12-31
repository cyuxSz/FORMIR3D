#!/usr/bin/env python3
"""Habla MCP por stdio, una línea JSON por mensaje, como el resto de FORMIR."""
import json
import subprocess
import sys
import time


def pedir(proc, id_, metodo, params):
    proc.stdin.write(json.dumps({"jsonrpc": "2.0", "id": id_, "method": metodo, "params": params}) + "\n")
    proc.stdin.flush()
    linea = proc.stdout.readline()
    if not linea:
        raise RuntimeError("MCP cerró sin respuesta")
    return json.loads(linea)


def abrir(exe, args):
    proc = subprocess.Popen(
        [exe] + args,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
    )
    ini = pedir(proc, 1, "initialize", {
        "protocolVersion": "2025-11-25",
        "capabilities": {},
        "clientInfo": {"name": "pruebas-reales", "version": "1"},
    })
    if "error" in ini:
        raise RuntimeError("MCP no inició")
    proc.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
    proc.stdin.flush()
    return proc


def cerrar(proc):
    try:
        proc.stdin.close()
    except Exception:
        pass
    try:
        proc.wait(15)
    except Exception:
        proc.kill()


def texto_de(resultado):
    if "error" in resultado:
        return "", True, resultado
    r = resultado.get("result") or {}
    partes = r.get("content") or []
    textos = []
    imagen = False
    for p in partes:
        if p.get("type") == "text":
            textos.append(p.get("text") or "")
        if p.get("type") == "image" and p.get("data"):
            imagen = True
    return "\n".join(textos), bool(r.get("isError")), imagen


def caso_mcp(formir, proyecto):
    proc = abrir(formir, ["--mcp", proyecto])
    try:
        lista = pedir(proc, 2, "tools/list", {})
        nombres = [t["name"] for t in lista["result"]["tools"]]
        for n in ("buscar", "hacer", "ver"):
            if n not in nombres:
                raise RuntimeError("faltan herramientas MCP")
        b = pedir(proc, 3, "tools/call", {"name": "buscar", "arguments": {"que": ""}})
        t, mal, _ = texto_de(b)
        if mal:
            raise RuntimeError("buscar: " + t)
        h = pedir(proc, 4, "tools/call", {"name": "hacer", "arguments": {"ordenes": [
            "pieza Caja",
            "poner Caja caja nombre=base ancho=40 fondo=30 alto=10",
            "medir Caja/base ancho=55",
            "mover Caja 5,0,0",
        ]}})
        t, mal, _ = texto_de(h)
        if mal:
            raise RuntimeError("hacer: " + t)
        v = pedir(proc, 5, "tools/call", {"name": "ver", "arguments": {"que": "Caja", "imagen": False}})
        t, mal, img = texto_de(v)
        if mal or img or "55" not in t:
            raise RuntimeError("ver sin imagen: " + t)
        v = pedir(proc, 6, "tools/call", {"name": "ver", "arguments": {"que": "Caja", "imagen": True}})
        t, mal, img = texto_de(v)
        if mal or not img:
            raise RuntimeError("ver con imagen: " + t)
        d = pedir(proc, 7, "tools/call", {"name": "hacer", "arguments": {"ordenes": ["deshacer"]}})
        t, mal, _ = texto_de(d)
        if mal:
            raise RuntimeError("deshacer: " + t)
    finally:
        cerrar(proc)


def caso_abierto(pantalla, extra, proyecto, uno, dos, muestras):
    proc = abrir(pantalla, extra + [proyecto, "--mcp"])
    tiempos = []
    try:
        for i, nombre in enumerate((uno, dos), start=2):
            t0 = time.time()
            r = pedir(proc, i, "tools/call", {"name": "toma", "arguments": {"orden": [
                "--toma", "va", nombre, "--cuadro", "0", "--tamano", "64x36", "--muestras", str(muestras),
            ]}})
            tiempos.append(time.time() - t0)
            t, mal, _ = texto_de(r)
            if mal:
                raise RuntimeError(t or "MCP no filmó")
    finally:
        cerrar(proc)
    print("%.3f %.3f" % (tiempos[0], tiempos[1]))


def main():
    if len(sys.argv) < 2:
        sys.stderr.write("uso: mcp.py mcp|abierto ...\n")
        return 2
    try:
        if sys.argv[1] == "mcp":
            caso_mcp(sys.argv[2], sys.argv[3])
        elif sys.argv[1] == "abierto":
            caso_abierto(sys.argv[2], [], sys.argv[3], sys.argv[4], sys.argv[5], int(sys.argv[6]))
        elif sys.argv[1] == "abierto-modulo":
            caso_abierto(sys.argv[2], ["pantalla"], sys.argv[3], sys.argv[4], sys.argv[5], int(sys.argv[6]))
        else:
            return 2
    except Exception as e:
        sys.stderr.write(str(e) + "\n")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
