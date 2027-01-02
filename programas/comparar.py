"""Compara lo que entendieron Blender y Godot con lo que dice el archivo .glb. Uso: comparar.py carpeta-de-glb leido.json..."""
import json
import os
import struct
import sys

# Un milésimo de milímetro, en metros.
CERCA = 1e-6
# Blender y Godot guardan los lugares con 32 bits: lejos del origen no pueden acercarse más que un escalón de esos.
ESCALON = 2.0 ** -23
# Los programas guardan el color y el acabado con menos cifras.
TONO = 2e-3


def dimensiones(b):
    """Ancho y alto de un PNG o JPEG."""
    if b[:4] == b"\x89PNG":
        return list(struct.unpack(">II", b[16:24]))
    i = 2
    while i < len(b):
        marca, largo = b[i + 1], struct.unpack(">H", b[i + 2:i + 4])[0]
        if 0xC0 <= marca <= 0xC3:
            alto, ancho = struct.unpack(">HH", b[i + 5:i + 9])
            return [ancho, alto]
        i += 2 + largo
    raise ValueError("imagen sin tamaño")


def abrir(ruta):
    """Lee el .glb sin ninguna biblioteca, para no heredar los errores de otra."""
    b = open(ruta, "rb").read()
    assert struct.unpack("<III", b[:12]) == (0x46546C67, 2, len(b)), ruta
    n = struct.unpack("<I", b[12:16])[0]
    g, bin_ = json.loads(b[20:20 + n]), b[28 + n:]

    def bloque(k):
        a = g["accessors"][k]
        letra = {5126: "f", 5123: "H", 5125: "I"}[a["componentType"]]
        por = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        desde = g["bufferViews"][a["bufferView"]].get("byteOffset", 0) + a.get("byteOffset", 0)
        v = struct.unpack_from("<%d%s" % (a["count"] * por, letra), bin_, desde)
        return v if por == 1 else [v[i:i + por] for i in range(0, len(v), por)]

    def foto(t):
        if t is None:
            return None
        v = g["bufferViews"][g["images"][g["textures"][t["index"]]["source"]]["bufferView"]]
        return dimensiones(bin_[v.get("byteOffset", 0):][:v["byteLength"]])

    def material(m):
        p = m["pbrMetallicRoughness"]
        c = p.get("baseColorFactor", [1, 1, 1, 1])
        return {"nombre": m.get("name", ""), "color": c[:3], "opaco": c[3], "metal": p.get("metallicFactor", 1), "aspereza": p.get("roughnessFactor", 1),
                "luz": m.get("emissiveFactor", [0, 0, 0]), "imagen": foto(p.get("baseColorTexture")), "relieve": foto(m.get("normalTexture")), "mezcla": m.get("alphaMode") == "BLEND"}

    piezas, choques = [], []
    formas = g.get("extensions", {}).get("OMI_physics_shape", {}).get("shapes", [])

    def por(a, b):
        return [sum(a[k * 4 + r] * b[c * 4 + k] for k in range(4)) for c in range(4) for r in range(4)]

    def local(o):
        if "matrix" in o:
            return list(o["matrix"])
        t = o.get("translation", [0, 0, 0])
        x, y, z, w = o.get("rotation", [0, 0, 0, 1])
        sx, sy, sz = o.get("scale", [1, 1, 1])
        xx, yy, zz, xy, xz, yz = x * x, y * y, z * z, x * y, x * z, y * z
        wx, wy, wz = w * x, w * y, w * z
        return [
            (1 - 2 * (yy + zz)) * sx, (2 * (xy + wz)) * sx, (2 * (xz - wy)) * sx, 0,
            (2 * (xy - wz)) * sy, (1 - 2 * (xx + zz)) * sy, (2 * (yz + wx)) * sy, 0,
            (2 * (xz + wy)) * sz, (2 * (yz - wx)) * sz, (1 - 2 * (xx + yy)) * sz, 0,
            t[0], t[1], t[2], 1,
        ]

    def punto(m, v):
        x, y, z = v
        return [m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13], m[2] * x + m[6] * y + m[10] * z + m[14]]

    def ver(k, padre):
        o = g["nodes"][k]
        m = por(padre, local(o))
        if "mesh" in o:
            puntos, caras, mats, uv = [], [], [], False
            for p in g["meshes"][o["mesh"]]["primitives"]:
                base = len(puntos)
                puntos += [punto(m, v) for v in bloque(p["attributes"]["POSITION"])]
                i = bloque(p["indices"])
                caras += [[base + x for x in i[j:j + 3]] for j in range(0, len(i), 3)]
                if "material" in p:
                    mats.append(material(g["materials"][p["material"]]))
                uv = uv or "TEXCOORD_0" in p["attributes"]
            piezas.append({"nombre": o.get("name", ""), "malla": g["meshes"][o["mesh"]].get("name", ""), "puntos": puntos, "caras": caras, "materiales": mats, "con_uv": uv})
        cuerpo = o.get("extensions", {}).get("OMI_physics_body")
        if cuerpo:
            f = formas[cuerpo["collider"]["shape"]]
            centro, arriba = punto(m, [0, 0, 0]), punto(m, [0, 1, 0])
            eje = [arriba[i] - centro[i] for i in range(3)]
            largo = (eje[0] ** 2 + eje[1] ** 2 + eje[2] ** 2) ** 0.5 or 1
            c = {"nombre": o["name"], "centro": centro, "eje": [eje[0] / largo, eje[1] / largo, eje[2] / largo]}
            if f["type"] == "box":
                c["caja"] = f["box"]["size"]
            else:
                c["cilindro"] = [f["cylinder"]["radius"], f["cylinder"]["height"]]
            choques.append(c)
        for h in o.get("children", []):
            ver(h, m)

    identidad = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
    for k in g["scenes"][g["scene"]]["nodes"]:
        ver(k, identidad)
    return {"piezas": piezas, "choques": choques}


def medir(p):
    """Límites, área y volumen, solo de los puntos que usa una cara."""
    v, usados = p["puntos"], {i for c in p["caras"] for i in c}
    lo = [min(v[i][k] for i in usados) for k in range(3)]
    hi = [max(v[i][k] for i in usados) for k in range(3)]
    volumen = 0.0
    for a, b, c in p["caras"]:
        # Desde una esquina de la pieza: así un lugar lejano no quita cifras.
        a, b, c = ([v[i][k] - lo[k] for k in range(3)] for i in (a, b, c))
        volumen += (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6
    return lo + hi, volumen


def lejos(a, b):
    a, b = (x if isinstance(x, (list, tuple)) else [x] for x in (a, b))
    return max((abs(x - y) for x, y in zip(a, b)), default=0) if len(a) == len(b) else float("inf")


def mismo_lugar(a, b):
    """Si dos medidas son la misma, sin pedirles más cifras de las que caben en 32 bits."""
    return len(a) == len(b) and all(abs(x - y) <= CERCA + ESCALON * abs(x) for x, y in zip(a, b))


def main():
    carpeta, mal, vistos = sys.argv[1], [], 0
    for leido in sys.argv[2:]:
        d = json.load(open(leido, encoding="utf-8"))
        print("== " + d["programa"])
        for archivo, hay in d["archivos"].items():
            debe = abrir(os.path.join(carpeta, archivo))
            vistos += 1
            quejas, peor, sin_nombre = [], 0.0, False
            suyas = {p["nombre"]: p for p in hay["piezas"]}
            if len(suyas) != len(debe["piezas"]):
                quejas.append("piezas %s y debían ser %s" % (sorted(suyas), sorted(p["nombre"] for p in debe["piezas"])))
            for p in debe["piezas"]:
                q = suyas.get(p["nombre"])
                # Una malla sola y sin nombre, como la del .glb exacto: cada programa le inventa uno.
                if q is None and not p["nombre"] and len(debe["piezas"]) == len(hay["piezas"]) == 1:
                    q, sin_nombre = hay["piezas"][0], True
                if q is None:
                    quejas.append("no está «%s»; hay %s" % (p["nombre"], sorted(suyas)))
                    continue
                if p["malla"] and q.get("malla", p["malla"]) != p["malla"]:
                    quejas.append("%s: su malla se llama «%s» y debía «%s»" % (p["nombre"], q["malla"], p["malla"]))
                (ea, va), (eb, vb) = medir(p), medir(q)
                peor = max(peor, lejos(ea, eb))
                if not mismo_lugar(ea, eb):
                    quejas.append("%s: mide %s y debía %s" % (p["nombre"], eb, ea))
                if len(p["caras"]) != len(q["caras"]):
                    quejas.append("%s: %d triángulos y debían ser %d" % (p["nombre"], len(q["caras"]), len(p["caras"])))
                if abs(va - vb) > abs(va) * 1e-4:
                    quejas.append("%s: volumen %.9g y debía %.9g" % (p["nombre"], vb, va))
                if p["con_uv"] and not q["con_uv"]:
                    quejas.append("%s: perdió cómo se apoya la textura" % p["nombre"])
                suyos = {m["nombre"]: m for m in q["materiales"]}
                for m in p["materiales"]:
                    n = suyos.get(m["nombre"])
                    if n is None and not m["nombre"] and len(p["materiales"]) == len(q["materiales"]) == 1:
                        n = q["materiales"][0]
                    if n is None:
                        quejas.append("%s: falta el material «%s»; hay %s" % (p["nombre"], m["nombre"], sorted(suyos)))
                        continue
                    for que in ("color", "opaco", "metal", "aspereza", "luz"):
                        # Con imagen, Blender guarda el color en otro nodo.
                        if que == "color" and m["imagen"] and d["programa"].startswith("Blender"):
                            continue
                        if lejos(m[que], n[que]) > TONO:
                            quejas.append("%s, %s: %s es %s y debía %s" % (p["nombre"], m["nombre"], que, n[que], m[que]))
                    for que in ("imagen", "relieve", "mezcla"):
                        if que in n and m[que] != n[que]:
                            quejas.append("%s, %s: %s es %s y debía %s" % (p["nombre"], m["nombre"], que, n[que], m[que]))
            if "choques" in hay:
                if len(hay["choques"]) != len(debe["choques"]):
                    quejas.append("%d cuerpos de choque y debían ser %d" % (len(hay["choques"]), len(debe["choques"])))
                for c in debe["choques"]:
                    if not any(all(k in x and lejos(c[k], x[k]) < 1e-5 for k in c if k != "nombre") for x in hay["choques"]):
                        quejas.append("no está el choque %s" % c)
            else:
                faltan = {c["nombre"] for c in debe["choques"]} - set(hay["vacios"])
                if faltan:
                    quejas.append("faltan los nodos de choque %s" % sorted(faltan))
            print("%-28s %d piezas, %d materiales, %d choques, diferencia máxima %.6f mm: %s" % (
                archivo, len(debe["piezas"]), sum(len(p["materiales"]) for p in debe["piezas"]), len(debe["choques"]), peor * 1000, ("igual" if not quejas else "DISTINTO") + (", sin nombre en el archivo" if sin_nombre else "")))
            for x in quejas:
                print("   - " + x)
            mal += quejas
    print("%d lecturas, %d diferencias" % (vistos, len(mal)))
    return 1 if mal or not vistos else 0


if __name__ == "__main__":
    sys.exit(main())
