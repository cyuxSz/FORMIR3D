# Cielos de luz lineal

`cielos` usa los vectores de `motor`. Para usarlo desde otro paquete se agrega `Dep { name: "cielos", allow_ffi: true }` a sus dependencias.

```blood
let o = cielos.Opciones { ancho_maximo: 2048, giro: 90.0, fuerza: 0.7 }
let cielo = cielos.abrir("patio.hdr", o)?
let fondo = cielo.en(direccion)?
let muestra = cielo.elegir(u, v)?
let densidad = cielo.probabilidad(direccion)?
```

- `abrir` necesita `std.sys.Fs`. Con los bytes en memoria se usa `cielos.leer(bytes.view_of(), o)?`. Los errores llevan la explicación en `Falla.por`.
- La imagen cubre toda la esfera. Arriba es +Z, el centro es +X y la costura queda en −X. El giro va en grados de +X a +Y. La fuerza multiplica los tres canales.
- `en` da el RGB lineal del fondo. `elegir` toma dos números uniformes de 0 a menos de 1 y devuelve dirección unitaria, luz y densidad por estereorradián. En un camino de luz se prueba la sombra hacia esa dirección y se divide el aporte por la densidad. `probabilidad` da la misma densidad para una dirección elegida por otro medio.
- La tabla pesa cada punto por su brillo y su área en la esfera. El área de una fila depende de la diferencia de alturas de sus bordes. La mezcla entre vecinos conserva esa área. Un cielo apagado se muestrea de manera uniforme.
- Los archivos llegan a 256 MB y 16384 × 8192 puntos. Se comprueban las líneas antes de reservar la imagen. La reducción suma en doble precisión por área cubierta, sin recortar los brillos. El ancho máximo por omisión es 16384. Los puntos y sus tablas ocupan unos 20 bytes por punto de salida, unos 40 MiB para 2048 × 1024.
- HDR admite RGBE directo y ambos RLE. EXR admite una parte por líneas, canales R, G y B en HALF o FLOAT, sin submuestreo, con NONE, RLE, ZIPS o ZIP. La cabecera admite hasta 8192 bytes por renglón HDR y 4096 atributos EXR.
