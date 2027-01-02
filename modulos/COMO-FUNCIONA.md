# Los módulos

La base construye, mide y guarda piezas. Lo demás se instala aparte: lo que no instalas no ocupa disco, no se carga y no aparece en
`formir funciones`.

```sh
./salida/formir modulos                     # qué hay, cuánto pesa, su licencia y si está encendido
./salida/formir modulos instalar pantalla
./salida/formir pantalla pieza.formir juego.glb
./salida/formir modulos apagar pantalla     # sigue en el disco, pero no corre ni aparece
./salida/formir modulos encender pantalla
./salida/formir modulos quitar pantalla
```

- Un módulo es un programa, o solo datos, en su propia carpeta junto a `formir`: `modulos/pantalla/`. La base nunca lo carga dentro:
  abre su programa, espera y devuelve su mismo código de salida. No le pasa lo que se escriba en el teclado.
- Si usas uno que falta, `formir` dice cuánto pesa, su licencia y cómo instalarlo.
- Un corto con sonidos de receta abre, cambia y se guarda sin el módulo `sonido`; `formir corto` avisa que falta o que está apagado.
- **Al instalar** se comprueban el tamaño y la huella SHA-256 antes de escribir. Un paquete con rutas que salen de su carpeta se rechaza.
  La versión nueva se arma aparte y entra de una vez: si algo falla, queda la que había.
- La huella dice que el paquete es el de la lista, no que la lista sea de confianza: un módulo es un programa y corre con tus permisos.
  Instala solo de una fuente que conozcas.
- Los paquetes salen de `paquetes/` junto a `formir`, o de la carpeta de `--fuente`. Si la lista trae la dirección de uno y no está ahí, se
  descarga por HTTPS con el `curl` del sistema. La huella viene en la lista que llega con la app: si lo descargado no coincide, se borra.
- Para que la lista lleve direcciones se empaca con `FORMIR_DESCARGA=https://…`, la carpeta donde se publicarán. Viene apagado: solo se usan
  si `lista.json` dice además `"internet": true`.

## Hacer un paquete

`./construir.sh paquetes` arma los que ya se compilaron: `pantalla`, `fisica`, `sonido`, `estudio` y `puente`. Para otro módulo se escribe su ficha, como
[pantalla/modulo.json](../pantalla/modulo.json), y se llama a `empacar.py`:

```sh
python modulos/empacar.py mio/modulo.json linux salida/paquetes salida/mi-programa=mi-programa mio/LICENCIA=LICENCIA
```

`programa` va sin `.exe`. Un sistema `todos` sirve para los que solo traen datos.
