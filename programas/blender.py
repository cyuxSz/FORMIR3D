"""Abre archivos .glb en Blender y escribe lo que entendió. Uso: blender -b --factory-startup -P blender.py -- salida.json a.glb b.glb"""
import json
import os
import sys

import bpy


def entrada(m, nombre):
    """El valor de una entrada del material y la imagen que tenga conectada, aunque pase por otros nodos."""
    nodo = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    e = nodo.inputs[nombre]
    v = e.default_value
    por_ver, imagen = [x.from_node for x in e.links], None
    while por_ver:
        n = por_ver.pop()
        if n.type == "TEX_IMAGE":
            imagen = list(n.image.size)
        for x in n.inputs:
            por_ver += [k.from_node for k in x.links]
    return (list(v) if hasattr(v, "__len__") else v), imagen


def material(m):
    color, imagen = entrada(m, "Base Color")
    luz, _ = entrada(m, "Emission Color")
    fuerza, _ = entrada(m, "Emission Strength")
    _, relieve = entrada(m, "Normal")
    return {
        "nombre": m.name, "color": color[:3], "opaco": entrada(m, "Alpha")[0], "metal": entrada(m, "Metallic")[0],
        "aspereza": entrada(m, "Roughness")[0], "luz": [c * fuerza for c in luz[:3]], "imagen": imagen, "relieve": relieve,
    }


def leer(ruta):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=os.path.abspath(ruta))
    piezas, vacios = [], []
    for o in bpy.data.objects:
        if o.type != "MESH":
            vacios.append(o.name)
            continue
        m = o.data
        m.calc_loop_triangles()
        # Blender tiene Z arriba: se vuelve a los ejes del archivo.
        puntos = [o.matrix_world @ v.co for v in m.vertices]
        puntos = [(p.x, p.z, -p.y) for p in puntos]
        piezas.append({
            "nombre": o.name, "malla": o.data.name, "puntos": puntos, "caras": [list(t.vertices) for t in m.loop_triangles],
            "materiales": [material(s.material) for s in o.material_slots], "con_uv": len(m.uv_layers) > 0,
        })
    return {"piezas": piezas, "vacios": vacios}


args = sys.argv[sys.argv.index("--") + 1:]
todo = {os.path.basename(r): leer(r) for r in args[1:]}
with open(args[0], "w", encoding="utf-8") as f:
    json.dump({"programa": "Blender " + bpy.app.version_string, "archivos": todo}, f, ensure_ascii=False)
