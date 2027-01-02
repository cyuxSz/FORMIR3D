# DXIL de la unión del 28

Antes de compilar para Windows, ejecutar desde la raíz con DXC 1.9 del SDK 26100

```sh
sh tarjeta/gpu/generar.sh
```

Git combinó automáticamente los datos compilados de `programas.inc` y `unidad.inc`.
Se conservaron enteros los dos de `a1ac11e` como referencia provisional.
Hay que regenerarlos juntos con `programas-video.inc` para usar las guías de 25 campos,
la iluminación de la base y los materiales de esta rama. El flujo de ejecutable
usa el argumento `luz`, que omite únicamente el banco de materiales.

`FORMIR_PIEZAS` queda apagado hasta regenerar `unidad.inc`, porque el guion le añade `DXR_INDICE_POR_INSTANCIA`.
La misma orden crea `variantes.inc`. `ordenar.inc` es opcional, con `sh tarjeta/gpu/generar.sh ser` y DXC 1.9.2602.16
o posterior. Los dos deben salir de los mismos fuentes que `programas.inc` y `unidad.inc`.

El guion traduce con `a_hlsl.py` y compila las siguientes fuentes en `tarjeta/gpu`.

- `programas.inc` y `unidad.inc` usan `rayos.inc`, `vuelta.inc`, `materia.inc` y `camino.inc`.
  Las variantes completas añaden `modo.inc`, `brillos.inc`, `procesos.inc`, `cielo.inc`
  y `planeta.inc`. Las rápidas, que solo se usan con `FORMIR_MATERIA_DERIVADA=1`, suman `materia_rapida.inc`. La unidad de rayos añade `consulta.hlsl`.
- `programas-imagen.inc` lleva el programa con imágenes, recetas y capas de material. Es el amplio con `imagen.inc`, `receta.inc` y `capas.inc`.
  `sh tarjeta/gpu/generar.sh imagen` genera solo ese archivo. Si cambia algo que comparte con los demás, hay que regenerarlos todos con `luz`.
- `programas-video.inc` usa `video.inc`.
- El guion también reconstruye `contraste.inc` desde `rayos.inc` y `consulta.hlsl`,
  y `materiales/programas-materia.inc` desde `modo.inc`, `materia.inc`, `materia_rapida.inc` y la sección
  `PRUEBA` de `materiales/gpu.c`.
