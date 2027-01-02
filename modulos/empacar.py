"""Arma el paquete de un módulo y lo anota en lista.json.
Uso: python empacar.py modulo.json sistema carpeta_de_paquetes archivo=nombre_adentro [...]
Con FORMIR_DESCARGA=https://... la lista también dice de dónde se descarga."""
import hashlib, json, os, sys, zipfile

ficha, sistema, destino, *archivos = sys.argv[1:]
with open(ficha, encoding="utf-8") as f:
    modulo = json.load(f)
os.makedirs(destino, exist_ok=True)
nombre = f"{modulo['nombre']}-{modulo['version']}-{sistema}.zip"
ruta = os.path.join(destino, nombre)
temporal = ruta + ".nuevo"
try:
    with zipfile.ZipFile(temporal, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for par in archivos:
            de, adentro = par.rsplit("=", 1)
            # Sin la fecha del disco: lo mismo adentro da el mismo paquete.
            datos = zipfile.ZipInfo(adentro, (2020, 1, 1, 0, 0, 0))
            datos.compress_type = zipfile.ZIP_DEFLATED
            with open(de, "rb") as f:
                z.writestr(datos, f.read())
    with open(temporal, "rb") as f:
        todo = f.read()
    os.replace(temporal, ruta)
except Exception:
    if os.path.exists(temporal):
        os.remove(temporal)
    raise
paquete = {"sistema": sistema, "archivo": nombre, "bytes": len(todo), "sha256": hashlib.sha256(todo).hexdigest()}
if os.environ.get("FORMIR_DESCARGA"):
    paquete["url"] = os.environ["FORMIR_DESCARGA"].rstrip("/") + "/" + nombre

lista = os.path.join(destino, "lista.json")
datos = {"lista": 1, "modulos": []}
if os.path.exists(lista):
    with open(lista, encoding="utf-8") as f:
        datos = json.load(f)
otros = []
for m in datos["modulos"]:
    if m["nombre"] != modulo["nombre"]:
        otros.append(m)
    elif m["version"] == modulo["version"]:
        modulo["paquetes"] = [p for p in m["paquetes"] if p["sistema"] != sistema]
modulo.setdefault("paquetes", []).append(paquete)
datos["modulos"] = sorted(otros + [modulo], key=lambda m: m["nombre"])
with open(lista, "w", encoding="utf-8", newline="\n") as f:
    json.dump(datos, f, ensure_ascii=False, indent=2)
    f.write("\n")
print(f"{nombre}: {len(todo)} bytes")
