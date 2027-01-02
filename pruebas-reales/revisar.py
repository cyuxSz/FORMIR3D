#!/usr/bin/env python3
"""Comprueba WAV, EXR, PNG, STL, GLB y el JSON del proyecto. Solo biblioteca estándar."""
import json
import os
import struct
import sys
import zlib


def fallo(msg):
    sys.stderr.write(msg + "\n")
    sys.exit(1)


def leer(ruta):
    with open(ruta, "rb") as f:
        return f.read()


def u32(b, i):
    return struct.unpack_from("<I", b, i)[0]


def png_rgba(ruta):
    b = leer(ruta)
    if b[:8] != b"\x89PNG\r\n\x1a\n":
        fallo(ruta + ": no es PNG")
    i = 8
    w = h = tipo = 0
    paleta = b""
    datos = b""
    while i + 8 <= len(b):
        n = struct.unpack_from(">I", b, i)[0]
        tag = b[i + 4:i + 8]
        trozo = b[i + 8:i + 8 + n]
        if tag == b"IHDR":
            w, h, profundidad, tipo = struct.unpack(">IIBB", trozo[:10])
            if profundidad != 8:
                fallo(ruta + ": PNG no es de 8 bits")
        elif tag == b"PLTE":
            paleta = trozo
        elif tag == b"IDAT":
            datos += trozo
        elif tag == b"IEND":
            break
        i += 12 + n
    raw = zlib.decompress(datos)
    canales = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(tipo)
    if not canales:
        fallo(ruta + ": tipo PNG " + str(tipo))
    stride = w * canales
    filas = []
    prev = bytearray(stride)
    p = 0
    for _ in range(h):
        filtro = raw[p]
        p += 1
        fila = bytearray(raw[p:p + stride])
        p += stride
        if filtro == 1:
            for x in range(stride):
                fila[x] = (fila[x] + (fila[x - canales] if x >= canales else 0)) & 255
        elif filtro == 2:
            for x in range(stride):
                fila[x] = (fila[x] + prev[x]) & 255
        elif filtro == 3:
            for x in range(stride):
                a = fila[x - canales] if x >= canales else 0
                fila[x] = (fila[x] + ((a + prev[x]) // 2)) & 255
        elif filtro == 4:
            for x in range(stride):
                a = fila[x - canales] if x >= canales else 0
                b0 = prev[x]
                c = prev[x - canales] if x >= canales else 0
                p0 = a + b0 - c
                pa, pb, pc = abs(p0 - a), abs(p0 - b0), abs(p0 - c)
                pr = a if pa <= pb and pa <= pc else (b0 if pb <= pc else c)
                fila[x] = (fila[x] + pr) & 255
        elif filtro != 0:
            fallo(ruta + ": filtro PNG")
        filas.append(bytes(fila))
        prev = fila
    pix = []
    for fila in filas:
        for x in range(w):
            if tipo == 6:
                pix.append(tuple(fila[x * 4:x * 4 + 4]))
            elif tipo == 2:
                pix.append(tuple(fila[x * 3:x * 3 + 3]) + (255,))
            elif tipo == 0:
                v = fila[x]
                pix.append((v, v, v, 255))
            elif tipo == 4:
                v, a = fila[x * 2], fila[x * 2 + 1]
                pix.append((v, v, v, a))
            else:
                idx = fila[x]
                r, g, b0 = paleta[idx * 3:idx * 3 + 3]
                pix.append((r, g, b0, 255))
    return w, h, pix, tipo, paleta


def wav(ruta, dura):
    b = leer(ruta)
    if b[:4] != b"RIFF" or b[8:12] != b"WAVE":
        fallo(ruta + ": no es WAV")
    i = 12
    fmt = None
    data = b""
    while i + 8 <= len(b):
        tag = b[i:i + 4]
        n = u32(b, i + 4)
        trozo = b[i + 8:i + 8 + n]
        if tag == b"fmt ":
            fmt = trozo
        elif tag == b"data":
            data = trozo
        i += 8 + n + (n & 1)
    if not fmt or len(fmt) < 16:
        fallo(ruta + ": sin fmt")
    canales, hz, bits = struct.unpack_from("<H", fmt, 2)[0], u32(fmt, 4), struct.unpack_from("<H", fmt, 14)[0]
    if hz != 48000 or bits != 16 or canales < 1:
        fallo(ruta + ": se esperaba 48 kHz y 16 bits")
    n = len(data) // (2 * canales)
    if n == 0:
        fallo(ruta + ": vacío")
    pico = 0
    energia = 0
    for k in range(n * canales):
        s = struct.unpack_from("<h", data, k * 2)[0]
        a = abs(s)
        if a > pico:
            pico = a
        energia += a
    if energia == 0:
        fallo(ruta + ": silencio")
    if pico > 32767:
        fallo(ruta + ": pasa de 1.0")
    segundos = n / float(hz)
    if dura:
        pedido = float(dura)
        if abs(segundos - pedido) > 0.08 and segundos + 0.02 < pedido:
            fallo(ruta + ": dura %.3f s, se pidió %.3f" % (segundos, pedido))
        if segundos > pedido + 2.5:
            fallo(ruta + ": dura %.3f s, se pidió %.3f" % (segundos, pedido))
    print("%.3f" % segundos)


def exr(ruta, ancho, alto):
    b = leer(ruta)
    if len(b) < 8 or u32(b, 0) != 20000630 or u32(b, 4) != 2:
        fallo(ruta + ": cabecera EXR")
    i = 8
    w = h = 0
    canales = []
    zip_ok = False
    while i < len(b) and b[i] != 0:
        z = b.find(b"\x00", i)
        nombre = b[i:z].decode("ascii", "replace")
        z2 = b.find(b"\x00", z + 1)
        tipo = b[z + 1:z2].decode("ascii", "replace")
        tam = u32(b, z2 + 1)
        desde = z2 + 5
        if nombre == "channels" and tipo == "chlist":
            k = desde
            while k < desde + tam and b[k] != 0:
                zc = b.find(b"\x00", k)
                canales.append(b[k:zc].decode("ascii", "replace"))
                k = zc + 1 + 16
        elif nombre == "compression":
            zip_ok = tam == 1 and b[desde] == 3
        elif nombre == "dataWindow" and tipo == "box2i" and tam == 16:
            w = u32(b, desde + 8) + 1
            h = u32(b, desde + 12) + 1
        i = desde + tam
    if not zip_ok or w != int(ancho) or h != int(alto):
        fallo(ruta + ": ventana o compresión EXR")
    for c in ("R", "G", "B"):
        if c not in canales:
            fallo(ruta + ": faltan canales")


def stl_tris(ruta):
    b = leer(ruta)
    if len(b) >= 84 and b[:5] != b"solid":
        n = u32(b, 80)
        if len(b) < 84 + 50 * n:
            fallo(ruta + ": STL truncado")
        print(n)
        return
    n = b.count(b"facet ")
    if n == 0:
        fallo(ruta + ": STL sin triángulos")
    print(n)


def glb_tris(ruta):
    b = leer(ruta)
    if b[:4] != b"glTF":
        fallo(ruta + ": no es GLB")
    largo = u32(b, 12)
    js = json.loads(b[20:20 + largo].decode("utf-8").rstrip(" \x00"))
    acc = js.get("accessors") or []
    n = 0
    for m in js.get("meshes") or []:
        for p in m.get("primitives") or []:
            if "indices" in p:
                n += acc[p["indices"]]["count"] // 3
            else:
                pos = (p.get("attributes") or {}).get("POSITION")
                if pos is None:
                    continue
                n += acc[pos]["count"] // 3
    print(n)


def muestras(ruta, toma):
    p = json.loads(leer(ruta).decode("utf-8"))
    for m in p.get("modulos") or []:
        if m.get("nombre") == "pantalla":
            img = ((m.get("datos") or {}).get("imagen") or {}).get(toma) or {}
            if "muestras" in img:
                print(int(img["muestras"]))
                return
    fallo("no informa muestras de " + toma)


def origen(ruta):
    p = json.loads(leer(ruta).decode("utf-8"))
    for m in p.get("modulos") or []:
        if m.get("nombre") == "origenes":
            piezas = (m.get("datos") or {}).get("piezas") or []
            for o in piezas:
                linea = "%s|%s|%s" % (o.get("licencia", ""), o.get("autor", ""), o.get("fuente", ""))
                if o.get("licencia") or o.get("autor") or o.get("fuente"):
                    print(linea)
                    return
    fallo("el origen no está en el proyecto")


def marcar_mano(ruta, marca):
    p = json.loads(leer(ruta).decode("utf-8"))
    mods = p.setdefault("modulos", [])
    comodo = None
    for m in mods:
        if m.get("nombre") == "comodo":
            comodo = m
            break
    if comodo is None:
        comodo = {"nombre": "comodo", "datos": {}}
        mods.append(comodo)
    datos = comodo.setdefault("datos", {})
    manos = list(datos.get("manos") or [])
    if marca not in manos:
        manos.append(marca)
    datos["manos"] = manos
    with open(ruta, "w", encoding="utf-8") as f:
        json.dump(p, f, ensure_ascii=False)


def entorno_espacio(ruta, toma):
    p = json.loads(leer(ruta).decode("utf-8"))
    mods = p.setdefault("modulos", [])
    pant = None
    for m in mods:
        if m.get("nombre") == "pantalla":
            pant = m
            break
    if pant is None:
        pant = {"nombre": "pantalla", "datos": {}}
        mods.append(pant)
    datos = pant.setdefault("datos", {})
    imagen = datos.setdefault("imagen", {})
    img = imagen.setdefault(toma, {})
    img["ambiente"] = "espacio"
    img["entorno"] = {"fuerza": 2, "estrellas": 3, "ventanas": [{"direccion": [0, 0, 1], "fuerza": 9}]}
    with open(ruta, "w", encoding="utf-8") as f:
        json.dump(p, f, ensure_ascii=False)


def sprites(png, js):
    w, h, pix, tipo, paleta = png_rgba(png)
    if w < 8 or h < 8:
        fallo("hoja demasiado chica")
    meta = json.loads(leer(js).decode("utf-8"))
    lista = meta.get("paleta") or []
    if len(lista) < 2 or len(lista) > 8:
        fallo("la paleta no quedó en el JSON")
    colores = set((p[0], p[1], p[2]) for p in pix if p[3] > 0)
    if len(colores) < 2:
        fallo("la hoja no tiene paleta útil")
    if len(colores) > 8:
        fallo("la paleta no se aplicó")
    borde = False
    for y in range(h):
        for x in range(w):
            p = pix[y * w + x]
            if p != (0x14, 0x18, 0x20, 255):
                continue
            for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                xx, yy = x + dx, y + dy
                if xx < 0 or yy < 0 or xx >= w or yy >= h or pix[yy * w + xx][3] == 0:
                    borde = True
                    break
            if borde:
                break
        if borde:
            break
    if not borde:
        fallo("no aparece el contorno")
    if tipo == 3 and not paleta:
        fallo("PNG indexado sin paleta")


def textos(a, b):
    wa, ha, pa, _, _ = png_rgba(a)
    wb, hb, pb, _, _ = png_rgba(b)
    if (wa, ha) != (wb, hb):
        fallo("las tomas no miden igual")
    dif = []
    for i, (x, y) in enumerate(zip(pa, pb)):
        if x != y:
            dif.append((i % wa, i // wa))
    if not dif:
        fallo("el texto no cambió la imagen")
    margen = 4
    # El rótulo centra HOLA en x=0.15 y=0.75; alto=0.2 es la mayúscula. HOLA cabe en cinco altos.
    alto_px = 0.2 * ha
    ancho_hola = 5.0 * alto_px
    x0 = max(0, int(0.15 * wa - ancho_hola / 2) - margen)
    x1 = min(wa - 1, int(0.15 * wa + ancho_hola / 2) + margen)
    y0 = max(0, int(0.75 * ha - alto_px / 2) - margen)
    y1 = min(ha - 1, int(0.75 * ha + alto_px / 2) + margen)
    for i, (x, y) in enumerate(zip(pa, pb)):
        px, py = i % wa, i // wa
        if x != y and not (x0 <= px <= x1 and y0 <= py <= y1):
            fallo("hay cambios fuera del texto")


def igual_cuadros(a, b):
    na = sorted(x for x in os.listdir(a) if x.endswith(".png"))
    nb = sorted(x for x in os.listdir(b) if x.endswith(".png"))
    if not na or na != nb:
        fallo("no coinciden los cuadros")
    for n in na:
        if leer(os.path.join(a, n)) != leer(os.path.join(b, n)):
            fallo("difiere " + n)


def main():
    if len(sys.argv) < 2:
        return 2
    op = sys.argv[1]
    try:
        if op == "wav":
            wav(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else "")
        elif op == "exr":
            exr(sys.argv[2], sys.argv[3], sys.argv[4])
        elif op == "stl":
            stl_tris(sys.argv[2])
        elif op == "glb":
            glb_tris(sys.argv[2])
        elif op == "muestras":
            muestras(sys.argv[2], sys.argv[3])
        elif op == "origen":
            origen(sys.argv[2])
        elif op == "mano":
            marcar_mano(sys.argv[2], sys.argv[3])
        elif op == "entorno":
            entorno_espacio(sys.argv[2], sys.argv[3])
        elif op == "sprites":
            sprites(sys.argv[2], sys.argv[3])
        elif op == "textos":
            textos(sys.argv[2], sys.argv[3])
        elif op == "cuadros":
            igual_cuadros(sys.argv[2], sys.argv[3])
        else:
            return 2
    except SystemExit:
        raise
    except Exception as e:
        fallo(str(e))
    return 0


if __name__ == "__main__":
    sys.exit(main())
