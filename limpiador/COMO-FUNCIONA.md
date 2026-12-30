# El limpiador

Un módulo opcional con **Open Image Denoise 2.5.1** de Intel (Apache-2.0). Quita el grano que queda al trazar con pocas muestras.
No es un programa: `formir-pantalla` lo abre si está instalado y encendido, y sin él limpia el de FORMIR.

```sh
./limpiador/traer.sh windows      # baja la publicación oficial, comprueba su huella y saca lo necesario
./construir.sh paquetes
./salida/formir modulos instalar limpiador
```

| `FORMIR_LIMPIADOR` | Qué hace |
|---|---|
| vacío | lo usa donde gana: hasta 128 muestras por punto |
| `oidn` | lo usa siempre |
| `propio` | no lo usa |

- **Dónde corre.** Elige solo: en una NVIDIA con CUDA o en el procesador. Las notas de la toma dicen cuál tocó y cuánto tardó.
  El paquete no lleva lo de Intel ni AMD.
- **Qué recibe.** La luz sin limpiar y, de cada punto, el color y la dirección de la primera superficie. Primero limpia esas dos guías y
  después la luz.
- **Video.** Limpia cada cuadro solo, sin mirar los vecinos: no deja estelas y no hace falta trazar los cuadros de al lado.
- **Memoria.** 48 bytes por punto para las imágenes (100 MB en 1080p) y hasta 640 MB para la red.
- **Si falla**, lo dice en las notas, repite ese cuadro con el nuestro y no lo vuelve a intentar en esa corrida.

## Lo que no hace

- Detrás de un vidrio o en un espejo las guías son las del vidrio, no las de lo que se ve a través: ahí puede borrar detalle.
- Con `--capas`, con `FORMIR_REVELAR_TARJETA=1` en la parte de revelar y en la ventana sigue el camino de siempre.

`limpiador/probar.sh` lo instala, compara y quita con el programa ya compilado.
