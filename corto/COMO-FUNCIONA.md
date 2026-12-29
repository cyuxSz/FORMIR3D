# Cortos

Un `.corto` guarda un video como datos: qué planos lleva, en qué orden, cómo se unen y qué suena. El video sale de él, así que
siempre se puede cambiar una parte y volver a filmar.

```sh
formir corto mi.corto "corto ancho=960 alto=540 cps=24" "plano taller.formir cerca dura=4s"
formir corto mi.corto "plano titulo.png dura=2s en=1" "transicion cerca fundido 12"
formir pantalla mi.corto cuadros          # filma todo y da la orden para juntar el video
formir pantalla mi.corto prueba --desde 40 --hasta 60 --tamano 480x270
formir pantalla mi.corto --revisar        # uniones y textos, sin filmar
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
- **Cambios.** Una toma puede llevar otro planeta u otro cielo solo en ese plano, sin tocar el proyecto:
  `formir corto mi.corto "planeta cerca Mundo familia=desierto semilla=4" "cielo cerca tipo=nebulosa semilla=2"`. Lo que escribas se suma a
  lo que había; otra familia u otro tipo empieza de cero, y `original` lo quita.
- **Guardados.** `guardar Rojizo cerca Mundo` le pone nombre a ese planeta (sin pieza, a ese cielo). `usa=Rojizo` lo pone en otro plano y
  `traer Rojizo otro.corto` lo copia de otro corto.
- **Transiciones.** `corte`, `fundido`, `negro` o `sigue`, al principio del plano. No cambian lo que dura el corto: en un fundido el
  plano anterior sigue corriendo por detrás. Con `sigue` no se ve el corte: la cámara entra en el lugar, la dirección y la velocidad
  que llevaba la anterior, y en esos cuadros llega a la suya. Los dos planos necesitan una toma.
- **Textos y dibujos.** Una capa `texto` o `dibujo` no lleva archivo sino `rotulo`: `x`, `y`, `alto` y `grosor` son partes del cuadro, así que se ve
  igual a cualquier tamaño. `aparece` es `nada`, `opacidad` o `traza`, que lo va dibujando. Con `punto` se pega a un lugar de la escena, y con
  `pieza` viaja con ella.
- **Sonidos.** `desde` es un cuadro del material de su plano. Por eso siguen en su sitio si el plano se mueve, se recorta o se
  parte. Con `plano` en 0, `desde` cuenta desde el principio del corto.
- **Espacio.** Un plano lleva `espacio` `real` o `cine` si ahí no hay aire, y un sonido lleva `oye` si llega por `contacto`, `cabina`,
  `traje` o `radio`. Los usa la mezcla.
- **Ids.** Cada plano, capa y sonido conserva el suyo aunque cambie de lugar, y uno borrado no se vuelve a usar. Si escribes el
  archivo a mano puedes dejarlos fuera. Las tomas de un proyecto, sus claves y sus luces también pueden llevar `id`.
- **Seguir donde se cortó.** La carpeta de cuadros guarda en `avance.json` de qué salió cada uno. Al volver a filmar solo se hace lo que falta
  o lo que cambió; `--rehacer` repite todo.
- **Revisar.** `--revisar` avisa de una unión donde la cámara salta, un corte que parece tropiezo, un texto que no cabe o no da tiempo de
  leerse. `"a_proposito": ["corte"]` en el plano calla esa regla; son `corte`, `union`, `texto` y `grano`.
- **Archivos.** Todos están dentro de la carpeta del corto.

`corto/` no sabe dibujar ni depende de las piezas. Dibuja `pantalla/corto.blood`, que construye cada proyecto una vez y lo suelta
cuando ya no se ve.
