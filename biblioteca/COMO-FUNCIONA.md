# La biblioteca

Piezas y materiales listos para poner en un proyecto. Cada entrada es una carpeta:

```
entradas/piezas/perilla/        ficha.json · datos.formir · vista.png
entradas/materiales/vidrio/     ficha.json · datos.json · vista.png
```

`vista.png` la crea el programa. `./construir.sh orden` copia las entradas a `salida/biblioteca`, junto a `formir`.

```sh
./salida/formir biblioteca buscar cable
./salida/formir biblioteca ver caja-con-tapa
./salida/formir biblioteca poner caja-con-tapa mi.formir --en 0,80,0 --con ancho=80 --con alto=25
./salida/formir biblioteca poner vidrio mi.formir --pieza Tapa
./salida/formir biblioteca guardar mi.formir --nombre "Mi caja" --para "Guardar llaves"
./salida/formir biblioteca probar
./salida/formir biblioteca vistas
```

- **Buscar** no distingue acentos ni mayúsculas. Vale más el nombre, luego `palabras` y al final `sirve_para`.
- **Poner** agrega las piezas con ids nuevos y nombres que no se repiten, y trae su color. Queda como una sola versión en el historial.
- **Guardar** crea una entrada con lo que la pieza mide hoy como comprobación. Nunca pisa otra. Para que tenga medidas que se puedan
  cambiar, se agregan a su `ficha.json`. Las texturas y las figuras aún no se guardan.
- **Probar** construye cada pieza como viene y con cada medida en su mínimo y en su máximo. Falla si la malla no cierra, si la pieza se
  parte o si una medida no cambia nada. No prueba todas las combinaciones, pero `poner` siempre construye antes de guardar.

## La ficha

```json
"medidas": {
  "ancho": { "de": 60, "min": 30, "max": 120, "unidad": "mm", "cambia": { "cuerpo.ancho": [1, 0], "hueco.ancho": [1, -4] } }
},
"espera": ["alto=30", "cuerpos=1"]
```

`cambia` dice qué mueve esa medida: `hueco.ancho` queda en el valor × 1 − 4. `de` es como viene y debe coincidir con `datos.formir`.
`espera` usa lo mismo que `--espera`. Un campo mal escrito se rechaza.

Un material lleva su color y su acabado: `{ "color": "#c9ccd1", "acabado": { "metal": 1, "aspereza": 0.2 } }`.
