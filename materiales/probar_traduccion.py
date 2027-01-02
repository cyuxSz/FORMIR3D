"""Prueba las entradas de generar.sh sin ejecutar DXC."""
import re
import shlex
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

gpu = Path(__file__).resolve().parents[1] / "tarjeta/gpu"
ordenes = []
for linea in (gpu / "generar.sh").read_text(encoding="utf8").splitlines():
    linea = linea.strip()
    if linea.startswith('"$PY" a_hlsl.py '):
        # `$v` recorre las variantes del programa sencillo: 0 a 7 al ordenar rayos y 1 a 9 en las demás.
        vueltas = range(8) if "--ser" in linea else range(1, 10)
        for v in vueltas if "$v" in linea else [0]:
            # `$opcion` da las dos versiones de cada programa: sin parejas y con ellas.
            for opcion in ("--sin-parejas", "") if "$opcion" in linea else ("",):
                orden = shlex.split(linea.replace("$v", str(v)).replace("$opcion", opcion))[2:]
                # La salida va primero; `a_hlsl.py` admite la opción al final.
                ordenes.append(orden[1:] + orden[:1] if orden[0] == "--sin-parejas" else orden)
# Doce de luz en sus dos versiones, el contraste, el vídeo, el revelado, las curvas, el banco, ocho de `ser` y nueve variantes en sus dos recorridos.
assert len(ordenes) == 55
assert sum("modo.inc:AMPLIO" in orden for orden in ordenes) == 8
assert sum("modo.inc:DIBUJO" in orden for orden in ordenes) == 4
with TemporaryDirectory(dir=gpu) as carpeta:
    for archivo, *args in ordenes:
        destino = Path(carpeta) / Path(archivo).name
        subprocess.run([sys.executable, "a_hlsl.py", destino, *args], check=True, cwd=gpu)
        texto = destino.read_text(encoding="utf8")
        assert texto.count("{") == texto.count("}")
        assert not re.search(r"@si|@no|@dib|@medio|@base|@fin|@amplio|#include_|(?:let|var|fn) \w+|(?:uint|float)\d? val =", texto)
        # WGSL deja usar una función antes de declararla; HLSL no.
        limpio = re.sub(r"//[^\n]*", "", texto)
        declaradas = {}
        for m in re.finditer(r"^\w+ (\w+)\([^;{]*\)[^;{]*\{", limpio, re.M):
            declaradas.setdefault(m[1], m.start())
        for m in re.finditer(r"\b(\w+)\(", limpio):
            assert m.start() >= declaradas.get(m[1], 0), f"{m[1]} se usa antes de declararse en {archivo}"
        if "--contrastar" in args or "video.inc" in args or "revelar_gpu.inc" in args or "curvas_gpu.inc" in args:
            continue
        # Lo que se llama debe existir: así un nombre viejo no llega a dxc.
        for nombre in ("madera_en", "dibujo_en", "tabla_nueva", "ladrillo_nuevo"):
            assert nombre in declaradas or not re.search(rf"\b{nombre}\(", limpio), f"falta {nombre} en {archivo}"
        dibujo = "modo.inc:DIBUJO" in args
        completo = "modo.inc:COMPLETO" in args or "modo.inc:AMPLIO" in args
        for nombre in ("tabla_nueva", "ladrillo_nuevo", "dibujo_en"):
            assert (nombre in declaradas) == (dibujo or completo)
        if dibujo:
            assert limpio.count("dibujo_en(") == 2
            assert "con_bisel" in declaradas
            assert not {"historia", "globo", "suelo", "pared_lados", "vidrio_deja", "manda_piel"} & declaradas.keys()
        # Con unidad de rayos `por64` siempre usa enteros de 64 bits.
        amplio = "modo.inc:AMPLIO" in args
        assert ("struct Reflejo {" in texto) == amplio
        if amplio:
            assert "cruzadas[" not in texto and "pruebas[" not in texto
            assert "reflejo.mate" in texto and "sigue_reflejo" in texto
        # La derivada se incluye en el rápido, el amplio y el banco.
        rapida = "materia_rapida.inc" in args
        assert ("uint64_t" in texto) == ("--rayquery" in args)
        assert "bool a32" in texto
        assert ("crateres_grad(" in texto) == rapida
        for nombre in ("en", "en_grad"):
            assert len(re.findall(rf"^Toca\w* {nombre}\(", texto, re.M)) == (nombre == "en" or rapida)
        assert not re.search(r"\bval\s*=", texto)  # oculta la plantilla de __decltype
print("Traducción HLSL de luz, RayQuery, contraste y banco")
