"""Presupuesto estático del recorrido WGSL. El recuento de la escena está en arbol_tests."""
from pathlib import Path
import re

gpu = Path(__file__).parent / "gpu"
rayos = (gpu / "rayos.inc").read_text(encoding="utf8")
camino = (gpu / "camino.inc").read_text(encoding="utf8")


def funcion(nombre):
    return rayos.split("fn " + nombre + "(", 1)[1].split("\n}", 1)[0]


def presupuesto(nombre):
    # Bytes de pila por hilo y escrituras posibles en el cuerpo de una rama.
    cuerpo = funcion(nombre)
    memoria = escrituras = 0
    for pila, tipo, n in re.findall(r"var<private> (\w+): array<(\w+), (\d+)>;", rayos):
        if pila + "[" in cuerpo:
            ancho = {"vec2u": 8, "f32": 4}[tipo]
            memoria += ancho * int(n)
            escrituras += len(re.findall(rf"\b{pila}\[alto\]\s*=", cuerpo)) * ancho
    return memoria, escrituras


original = presupuesto("elegir")
corto = presupuesto("recorrer_corto")
assert corto == (256, 8) and original == (768, 24), (original, corto)
assert "recorrer_corto(r, true," in camino and "recorrer_corto(r, false," in camino
assert "va = select(b, a, ca <= cb)" in funcion("recorrer_corto")
assert "alto >= 32u" in funcion("recorrer_corto") and "vec2u(0u, cantidad)" in funcion("recorrer_corto")
print(f"Bytes por hilo y por rama con dos hijos: {original} -> {corto}")
