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
            ordenes.append(shlex.split(linea.replace("$v", str(v)))[2:])
# Ocho de luz, el contraste, el vídeo, el banco, ocho de `ser` y nueve variantes en sus dos recorridos.
assert len(ordenes) == 37
assert sum("modo.inc:AMPLIO" in orden for orden in ordenes) == 2
with TemporaryDirectory(dir=gpu) as carpeta:
    for archivo, *args in ordenes:
        destino = Path(carpeta) / Path(archivo).name
        subprocess.run([sys.executable, "a_hlsl.py", destino, *args], check=True, cwd=gpu)
        texto = destino.read_text(encoding="utf8")
        assert texto.count("{") == texto.count("}")
        assert not re.search(r"@si|@no|@fin|@amplio|#include_|(?:let|var|fn) \w+|(?:uint|float)\d? val =", texto)
        if "--contrastar" in args or "video.inc" in args:
            continue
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
