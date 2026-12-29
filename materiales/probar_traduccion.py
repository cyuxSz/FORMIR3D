"""Prueba las entradas de generar.sh sin ejecutar DXC."""
import os
import re
import shlex
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

gpu = Path(__file__).resolve().parents[1] / "tarjeta/gpu"
ordenes = [shlex.split(linea)[2:] for linea in (gpu / "generar.sh").read_text(encoding="utf8").splitlines()
           if linea.startswith('"$PY" a_hlsl.py ')]
assert len(ordenes) == 6
with TemporaryDirectory(dir=gpu) as carpeta:
    for nativo in ("0", "1"):
        for archivo, *args in ordenes:
            destino = Path(carpeta) / Path(archivo).name
            subprocess.run([sys.executable, "a_hlsl.py", destino, *args], check=True, cwd=gpu,
                           env=dict(os.environ, FORMIR_MATERIA_U64=nativo))
            texto = destino.read_text(encoding="utf8")
            assert texto.count("{") == texto.count("}")
            assert not re.search(r"@si|@no|@fin|#include_|(?:let|var|fn) \w+|(?:uint|float)\d? val =", texto)
            if "--contrastar" in args:
                continue
            assert ("uint64_t" in texto) == (nativo == "1")
            assert ("por32_k(" in texto) == (nativo == "0")
            assert ("crateres_grad(" in texto) == ("modo.inc:COMPLETO" in args)
            for nombre in ("en", "en_grad", "en3_atajos", "en_atajos"):
                assert len(re.findall(rf"^Toca\w* {nombre}\(", texto, re.M)) == 1
            assert not re.search(r"\bval\s*=", texto)  # oculta la plantilla de __decltype
print("Traducción HLSL de luz, RayQuery, contraste y banco en ambos modos")
