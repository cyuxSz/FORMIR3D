# Comparar recorridos

Todo empieza apagado. Leer las variables al abrir el proceso. En GitHub, antes de construir para Windows, ejecutar `sh tarjeta/gpu/generar.sh luz` (programas.inc, unidad.inc y contraste.inc). Linux usa directamente los textos WGSL. Los programas se especializan al abrir para que el caso normal descarte las ramas experimentales.

- `FORMIR_LUCES=escena` conserva el reparto anterior en ambiente o toma `interior`. `probar` fuerza la prueba también ahí. Hasta cuatro lámparas se prueban todas. En rebotes indirectos cada aporte recibe el tope aplicado al valor que habría tenido de ganar el sorteo, por su probabilidad. Con más de cuatro, dos marcas equidistantes en la distribución de brillo eligen dos sombras distintas en cámara. Si una pesa al menos la mitad, entra segura y se sortea la otra entre las restantes. Después se mantiene un sorteo por rebote. La niebla conserva su propio muestreo.
- `FORMIR_AZAR=32` usa tres sales de 32 bits para conservar el reparto por niveles. Comparar por separado y junto con el modo por escena. Sin la variable sigue la mezcla de 64 bits. `--sin reparto` conserva los números sueltos originales. Ejecutar `python tarjeta/probar-reparto.py` para comprobar las celdas y los pares entre rebotes.
- `FORMIR_REFERENCIA=1` cambia solo la serie de caminos para evitar compartir muestras con la referencia. `FORMIR_ZONAS=1` imprime la luminancia lineal por zona antes del revelado.

Desde la raíz, con NumPy y Pillow, pasar el proyecto, toma y tamaño originales de cada escena (simple, piezas, interior) y una carpeta nueva. Ejemplo de uso con la toma incluida en este repositorio:

```sh
python tarjeta/medir-luces.py ./salida/formir-pantalla.exe tarjeta/medir.formir medir 640x360 salida/medir-mano
```

Repetir con `--rayos tarjeta` donde haya unidad de rayos y `--rayos cpu` para procesador. Añadir `--interior` para exigir identidad del modo por escena en interior. Se rechaza una caída al procesador o un cambio de recorrido. Se conserva cada PNG y su registro. No se apaga ningún efecto.

Se usa una referencia independiente de 16384 muestras y la mediana de cinco pasadas alternadas de 1024. Se informa el tiempo de trazado (en CPU, proceso completo) multiplicado por el cuadrado del cociente de RMSE RGB revelado frente al de base. Es una estimación. Revisar las 16 diferencias lineales, con aviso por encima de 0.001 más 1 % de la media de referencia. El aviso es orientativo, una pasada no demuestra ausencia de sesgo. No activar si deriva una zona, si no gana 3 % o si pierde más de 1 % en otra escena. En interior exigir que no empeore.

## Búsqueda a mano

`FORMIR_MANO=corta` deja el hijo cercano en una variable. En CPU se aplica al árbol ancho de cada pieza y al de las quietas. En la tarjeta se prueban antes las sombras cercanas. En ambos se conservan las tolerancias de cajas paralelas y el menor id en empate. La unidad de rayos no cambia. El programa manual guarda hasta 32 pendientes de ocho bytes. Si no caben, recorre todos los triángulos sin recortar la búsqueda.

Para A añadir `--mano-corta --anterior RUTA_AL_EJECUTABLE_PREVIO` al guion. Repetir con `--rayos mano` y `--rayos cpu`, usando carpetas nuevas. Compara los bytes de todos los PNG, con seis pasadas rotadas de 1024 muestras. Sin el ejecutable anterior compara apagado contra encendido. Usar el mismo entorno y compilador en los dos ejecutables. `python tarjeta/probar-mano.py` comprueba el tamaño estático de pila y las escrituras de una rama con dos hijos en WGSL. La prueba de los cien cubos en `trazo/arbol_tests.blood` cuenta pendientes frente al mínimo de entradas que antes pasaban por la pila. La de piezas móviles contrasta aciertos, distancias y sombras con la búsqueda original.
