# La biblioteca

Piezas, materiales y series listos para poner en un proyecto. Cada entrada es una carpeta:

```
entradas/piezas/perilla/        ficha.json · datos.formir · vista.png
entradas/materiales/vidrio/     ficha.json · datos.json · vista.png
```

Una serie lleva `ordenes.txt` en vez de `datos.formir`. `vista.png` la crea el programa. `./construir.sh orden` copia las entradas a `salida/biblioteca`, junto a `formir`.

Hay tres sitios: la del proyecto (`biblioteca/` junto al `.formir`), otra si se pide, y la de fábrica junto al programa. Se busca primero en la del proyecto, luego en la otra y al final en la de fábrica. Lo que se guarda desde `hacer` queda junto al proyecto. Nunca se pisa una entrada.

```sh
./salida/formir biblioteca buscar cable
./salida/formir biblioteca ver caja-con-tapa
./salida/formir biblioteca poner caja-con-tapa mi.formir --en 0,80,0 --con ancho=80 --con alto=25
./salida/formir biblioteca poner vidrio mi.formir --pieza Tapa
./salida/formir biblioteca guardar mi.formir --nombre "Mi caja" --para "Guardar llaves"
./salida/formir biblioteca probar
./salida/formir biblioteca vistas
./salida/formir hacer mi.formir "biblioteca poner perilla en=0,0,0 diametro=30"
./salida/formir hacer mi.formir "biblioteca guardar Perilla nombre=mia para='girar un eje' medidas=cuerpo.diametro"
./salida/formir hacer mi.formir "biblioteca material vidrio en=Tapa"
./salida/formir buscar mi.formir biblioteca: perilla
```

- **Buscar** no distingue acentos ni mayúsculas. Vale más el nombre, luego `palabras` y al final `sirve_para`.
- **Poner** agrega las piezas con ids nuevos y nombres que no se repiten, y trae su aspecto. Queda como una sola versión en el historial. Una serie ejecuta sus órdenes como un grupo.
- **Guardar** crea una entrada con lo que la pieza mide hoy como comprobación. Nunca pisa otra. `medidas=` anota las que se podrán cambiar; el mínimo y el máximo se comprueban construyendo. También guarda colores, acabados, materiales, brillos y texturas. Las imágenes se copian dentro de la carpeta con su licencia y autor. Si se guarda una sola pieza, lo de las demás y lo de las tomas se deja fuera y se avisa.
- **Material** de una pieza se guarda como entrada nueva. Al ponerlo se aplica a la pieza o al paso.
- **Probar** construye cada pieza como viene y con cada medida en su mínimo y en su máximo. Falla si la malla no cierra, si la pieza se parte o si una medida no cambia nada. No prueba todas las combinaciones, pero `poner` siempre construye antes de guardar.

Una serie solo admite órdenes de `hacer`, sin rutas fuera de su carpeta, sin llamarse a sí misma y hasta 32 órdenes. Es dato: se lee y se ejecuta, no se interpreta como programa. Los huecos van como `{ancho}` y salen de las medidas de la ficha.

Un nombre de carpeta no puede salir de su sitio ni seguir un enlace.

## Primero reutilizar

```sh
./salida/formir hacer uno.formir "biblioteca recoger"
./salida/formir hacer dos.formir "biblioteca parecidas 'mesa redonda'" "biblioteca usar mesa en=0,0,0" "biblioteca usadas"
./salida/formir hacer dos.formir "biblioteca actualizar mesa"
```

- **Parecidas** busca por palabras o por una pieza: dice si es igual, si son los mismos pasos con otras medidas o si solo se llama parecido. Al escribir `pieza Mesa`, `hacer` avisa solo si ya hay una.
- **Recoger** guarda una vez cada pieza distinta y liga las que ya estaban.
- **Lo igual no se guarda dos veces.** Se compara el contenido; no cuentan el nombre, el lugar, los ids ni el nombre de una imagen. **Repetidas** lo lista.
- El proyecto anota en `usos` de dónde salió cada cosa, su versión y sus medidas. **Usadas** lo dice y cuenta cuánto se reutiliza.
- **Una versión nueva no cambia un proyecto viejo.** `usadas` avisa y `actualizar` la trae: conserva nombre, id y lugar. Lo que se cambió en el proyecto se queda, salvo con `encima=si`.
- La forma sigue dentro del proyecto, así abre aunque falte la biblioteca.

| Tipo | Sale de | Qué guarda |
|---|---|---|
| `sustancia` | `TOMA/Líquido` | densidad, viscosidad, tensión, índice, distancia y espuma |
| `cuerpo` | `TOMA/Pieza` | tipo, materia, densidad, roce y rebote |
| `accion` | `TOMA/Pieza` | las claves de movimiento de esa pieza |
| `terreno` | `Nombre` | medidas y pasadas |
| `lente` | `TOMA` | apertura, distancia y milímetros |
| `emisor` | `TOMA/particulas`, `volumenes` o `fuego` | lo que suelta |

## La ficha

```json
"medidas": {
  "ancho": { "de": 60, "min": 30, "max": 120, "unidad": "mm", "cambia": { "cuerpo.ancho": [1, 0], "hueco.ancho": [1, -4] } }
},
"espera": ["alto=30", "cuerpos=1"]
```

`cambia` dice qué mueve esa medida: `hueco.ancho` queda en el valor × 1 − 4. `de` es como viene y debe coincidir con `datos.formir`.
`espera` usa lo mismo que `--espera`. Un campo mal escrito se rechaza. Las fichas de antes siguen abriendo.

Un material lleva su color y su acabado: `{ "color": "#c9ccd1", "acabado": { "metal": 1, "aspereza": 0.2 } }`.
