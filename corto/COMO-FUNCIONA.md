# Cortos

Un `.corto` guarda un video como datos: qué planos lleva, en qué orden, cómo se unen y qué suena. El video sale de él, así que
siempre se puede cambiar una parte y volver a filmar.

```sh
formir corto mi.corto "corto ancho=960 alto=540 cps=24" "plano taller.formir cerca dura=4s"
formir corto mi.corto "plano titulo.png dura=2s en=1" "transicion cerca fundido 12"
formir pantalla mi.corto cuadros          # filma todo y da la orden para juntar el video
formir pantalla mi.corto prueba --desde 40 --hasta 60 --tamano 480x270
```

`formir funcion corto` dice todas las órdenes. Una llamada las aplica todas o ninguna y deja una sola versión; `--versiones` las
lista y `--volver N` regresa a una.

## El archivo

```json
{"formato": 1, "nombre": "Mi corto", "cuadros_por_segundo": 24, "ancho": 960, "alto": 540, "siguiente": 6,
 "planos": [
   {"id": 1, "nombre": "cerca", "entra": 0, "sale": 96, "transicion": {"tipo": "fundido", "cuadros": 12},
    "capas": [{"id": 2, "tipo": "toma", "archivo": "taller.formir", "toma": "cerca"},
              {"id": 3, "tipo": "dibujos", "archivo": "humo", "cada": 2, "opacidad": 0.6}]}],
 "sonidos": [{"id": 5, "archivo": "voz.wav", "plano": 1, "desde": 10}]}
```

- **Tiempos.** Van en cuadros enteros. `entra` es el primer cuadro del material que se ve y `sale` el primero que ya no.
- **Capas.** De abajo hacia arriba: una toma de un proyecto, una imagen quieta o una carpeta de dibujos `cuadro-0000.png`. Un
  corto de puros dibujos no necesita ninguna pieza. Si el material se acaba, se queda su último cuadro.
- **Transiciones.** `corte`, `fundido` o `negro`, al principio del plano. No cambian lo que dura el corto: el plano anterior sigue
  corriendo por detrás.
- **Sonidos.** `desde` es un cuadro del material de su plano. Por eso siguen en su sitio si el plano se mueve, se recorta o se
  parte. Con `plano` en 0, `desde` cuenta desde el principio del corto.
- **Ids.** Cada plano, capa y sonido conserva el suyo aunque cambie de lugar, y uno borrado no se vuelve a usar. Si escribes el
  archivo a mano puedes dejarlos fuera. Las tomas de un proyecto, sus claves y sus luces también pueden llevar `id`.
- **Archivos.** Todos están dentro de la carpeta del corto.

`corto/` no sabe dibujar ni depende de las piezas. Dibuja `pantalla/corto.blood`, que construye cada proyecto una vez y lo suelta
cuando ya no se ve.
