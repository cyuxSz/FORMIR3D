# Personajes por partes

Un personaje es una pieza con **controles**: números con nombre que cambian su forma. Sirve igual para una persona, un animal o cualquier escultura, porque un control solo dice qué zona mueve y cuánto. Son datos del proyecto, no código.

```sh
formir hacer mi.formir "biblioteca poner cuerpo-adulto" "control 'Cuerpo adulto' altura_piernas=40 brazo_largo=12"
formir hacer mi.formir "control 'Cuerpo adulto' brazo_largo.espejo=5" "control 'Cuerpo adulto' ver brazo"
formir hacer mi.formir "nueva saludo 3" "esqueleto saludo cuerpo de 'Cuerpo adulto'"
```

## El formato

Va dentro de la pieza, en `controles`:

```json
"controles": {
  "base": "adulto-1",
  "lista": [
    { "nombre": "brazo_largo", "parte": "brazo", "dice": "largo del brazo", "unidad": "mm",
      "min": -60, "max": 60, "neutro": 0, "valor": 12, "otro": 5, "espejo": "x", "fijo": true,
      "efectos": [
        { "zona": ["BrazoIzq", "AntebrazoIzq", "ManoIzq*"], "suave": 20,
          "desde": [190, 0, 1400], "hasta": [330, 0, 1150], "mueve": [0.49, 0, -0.87] }
      ] }
  ],
  "juntas": [
    { "id": 1, "nombre": "cadera", "lugar": [0, 0, 950] },
    { "id": 2, "nombre": "pecho", "padre": 1, "lugar": [0, 0, 1200], "min": [-30, -20, -30], "max": [45, 20, 30] }
  ]
}
```

| Del control | Qué es |
|---|---|
| `nombre` | Único. Sin espacios, puntos, comas, `/`, `=`, `#` ni `*` |
| `parte` | Su grupo: `cabeza`, `torso`, `brazo`, `mano`, `pierna` o el que haga falta. `neutro`, `espejar`, `mezclar` y `ver` lo aceptan |
| `min`, `max`, `neutro` | Límites y dónde no cambia nada. `neutro` es 0 si no se dice |
| `valor` | Lo que vale. Sin él, neutro |
| `espejo` | `x`, `y` o `z`: repite los efectos del otro lado de ese plano. Los efectos se escriben de un solo lado |
| `otro` | El valor del lado reflejado, si es distinto. En las órdenes es `nombre.espejo`; el escrito es `nombre.propio` |
| `fijo` | Nada lo cambia hasta soltarlo |
| `efectos` | Lo que mueve. Puede llevar varios |

| Del efecto | Qué es |
|---|---|
| `zona` | Partes de la escultura, zonas marcadas, zonas de una jaula o pasos. Un `*` al final abarca los que empiezan igual. Sin `zona`, toda la pieza |
| `linea`, `puntos`, `juntas`, `en` | Uno de ellos: cerca de esa línea, de esos puntos de la jaula, de esas juntas o de un lugar. Lleva `radio`, hasta donde llega entero. Con `zona` se multiplican |
| `suave` | Milímetros en que se apaga. En una zona es el ancho de la mezcla con la de junto |
| `peso` | De 0 a 1 |
| `desde`, `hasta`, `perfil` | Un tramo. `rampa` crece de 0 a 1 y sigue en 1 (alargar un hueso), `bulto` es 1 en medio (un músculo), `parejo` solo da el eje |
| `mueve`, `escala`, `gira`, `engorda` | Milímetros, parte del tamaño, grados y milímetros hacia fuera del tramo o del centro, **por cada unidad** que el valor se aleja del neutro |
| `centro` | De `escala`, `gira` y `engorda`. Sin él, el centro de lo que abarca |
| `solo` | `piel` o `juntas` |

Un proyecto con controles usa el formato 7. Sin controles no cambia nada.

## Cómo se mueve

- Cada efecto se mide sobre la forma neutra y todos se suman. Por eso el orden no importa y en neutro la malla sale idéntica.
- Entre partes, los pesos suman 1. Si un control sube el torso y otro efecto suyo estira la pierna, usa el mismo `suave` en los dos y la unión no se abre.
- Las juntas pasan por la misma cuenta que la piel. En una toma se escriben sobre la forma neutra y siguen al personaje. `esqueleto TOMA NOMBRE de Pieza` copia las suyas y le pone la piel.
- Los pinceles trabajan sobre la forma neutra: esculpe con los controles en neutro.

## Órdenes

`control Pieza ...`, igual en la terminal y por MCP. `buscar «ayuda control»` da la lista y `campos control`, `campos 'efecto de control'` y `campos 'junta de control'`, las tablas.

- `crear NOMBRE min= max= ...` crea o cambia uno. `efecto NOMBRE zona=... mueve=...` agrega; con un número, `efecto NOMBRE 2 suave=30` cambia ese.
- `neutro`, `espejar` y `mezclar con=Otra cuanto=0.5` van para todo o para una `parte`.
- `mezclar` pide que las dos piezas tengan la misma `base` y los mismos controles.
- `biblioteca guardar Pieza nombre= para=` guarda el personaje entero, con sus valores.
- En la ficha de la biblioteca, una medida cambia un control con `"Pieza/control.brazo_largo": [1, 0]`.

## Agregar una cara

No hace falta código: esculpe los rasgos como partes con nombre dentro de la misma pieza, o marca zonas y líneas, y crea controles con `parte=cara`. El centro de la cabeza y sus medidas están en las partes `Cabeza`, `Mandibula` y `Cuello*` del ejemplo. Los que quedan a la mitad del cuerpo no llevan `espejo`; los de ojos, cejas u orejas, sí. Si cambias la lista de controles, cambia también `base`.
