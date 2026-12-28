# Capas de la toma

`--tarjeta --capas color,directa,rebotes,profundidad,normales,movimiento,objeto` conserva el PNG del cuadro y guarda un PNG por nombre. También se admite `todas`. Las máscaras corresponden a la muestra cero. Movimiento guarda en R y G el desplazamiento del primer punto visible desde el cuadro anterior, en alturas de imagen, hacia la derecha y hacia abajo. 0,5 equivale a reposo. B vale uno si se pudo proyectar. En el primer cuadro se usa la misma pose.

El programa con capas usa los campos 0–12 de foto, 13–15 y 16–18 de luz par e impar, 19 pieza desde uno, 20 pieza reflejada, 21–23 punto reflejado y 24 muestras, en el orden de medir-limpiador. Desde 25 se añaden solo los RGB pedidos, en orden de petición. Cada uno añade 12 B por píxel o 24 883 200 B en 1920 × 1080. El halo sigue saliendo de la luz limpia al revelar.

| Capas | B/píxel | Acumulador a 1080p en B |
|---|---:|---:|
| Ninguna | 52 | 107 827 200 |
| Una | 112 | 232 243 200 |
| Las siete | 184 | 381 542 400 |
| Todas (16) | 292 | 605 491 200 |

La descarga ocupa otro tanto en RAM y al separar se extraen 52 B/píxel para limpiar. La tabla excluye la escena, las copias del controlador y la memoria temporal de revelado. Movimiento añade un marco de 80 B por pieza y dos por las cámaras.

En GitHub, regenerar con `sh tarjeta/gpu/generar.sh luz` antes de construir Windows. Con Pillow y una tarjeta real, correr `python tarjeta/probar_capas.py salida/formir-pantalla.exe` con `FORMIR_RAYOS=mano` y después con `FORMIR_RAYOS=tarjeta`. Comprueba que hubo trazado en la tarjeta y limita la diferencia media por canal sobre 255 a 2, o 0,25 en objeto y movimiento. Sin ejecutable solo comprueba las cuentas.
