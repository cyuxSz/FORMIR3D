# Avisos

## Bob

El corte por regiones, la triangulación con huecos y la prueba de punto interior de `motor/malla.blood` y `motor/cortes.blood`
están adaptados de **Bob** (https://github.com/bndrwe/bob), con licencia MIT:

MIT License

Copyright (c) 2026 Andrew

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## MuJoCo

`simulacion/terceros/include/` contiene las cabeceras de **MuJoCo 4.2.0**, con licencia Apache 2.0
(`simulacion/terceros/LICENSE`). Las licencias de sus dependencias están en `simulacion/terceros/LICENSES_THIRD_PARTY.md`.
La biblioteca compilada no se incluye.

## Jolt Physics

`simulacion/jolt/armar.sh` baja **Jolt Physics 5.7.0** de https://github.com/jrouwe/JoltPhysics, comprueba que sea el commit
`cf16769bb0ede9c45d57d06068ff0689e9702f5c` y lo compila junto con `simulacion/jolt/jolt.cpp`. Su código no se incluye aquí. Licencia MIT:

Copyright 2021 Jorrit Rouwe

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

## Open Image Denoise

El módulo opcional `limpiador` lleva, sin cambios, bibliotecas de **Open Image Denoise 2.5.1** de Intel
(https://github.com/RenderKit/oidn), con licencia Apache 2.0. `limpiador/traer.sh` las baja de su publicación oficial y comprueba su
huella. Su licencia y las de sus dependencias van dentro del paquete. FORMIR no incluye su código ni sus pesos.

## Blood

Los archivos de `parches/` modifican código de **Blood** (https://github.com/anomalyco/blood), con licencia MIT:

MIT License

Copyright (c) 2026 Anomaly

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Letras

`visor/recursos/letras/` contiene dos familias con licencia **SIL Open Font License 1.1**. `construir.sh ventana` las copia,
con sus licencias, a `salida/letras/`:

- **Chakra Petch**, Copyright 2018 The Chakra Petch Project Authors (https://github.com/m4rc1e/Chakra-Petch.git).
  Licencia en `visor/recursos/letras/ChakraPetch-OFL.txt`.
- **Barlow**, Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow).
  Licencia en `visor/recursos/letras/Barlow-OFL.txt`.

## Terreno: agua y erosión

Código propio en `terreno/flujo.blood`. Las ideas vienen de estos artículos:

- Adaptado de R. Barnes, C. Lehman y D. Mulla, «Priority-flood» (2014): llenar hoyos desde la orilla.
- Adaptado de T. G. Freeman, «Calculating catchment area with divergent flow based on a regular grid» (1991): repartir el agua de una ladera entre sus vecinos más bajos.
- Adaptado de J. Braun y S. D. Willett (2013): tallar cauces en orden, sin pasos diminutos.
- Adaptado de X. P. Yuan y otros (2019): la tierra que se queda río abajo.

## Revisión de video

Las mediciones, la lectura de imágenes y las reglas de `revisor/` se adaptaron de
[skit-studio](https://github.com/twister8989/skit-studio), revisión `a079097`.

MIT License

Copyright (c) 2026 Skit contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Ideas de artículos

El código es propio; la idea sale de:

- `trazo/lampara.blood` y `tarjeta/gpu/camino.inc`, cómo se elige un punto de la luz de panel. Adaptado de Carlos Ureña, Marcos Fajardo y Alan King,
  «An Area-Preserving Parametrization for Spherical Rectangles», *Computer Graphics Forum* 32(4), 2013.
- `trazo/cercana.blood`, `pantalla/cercanas.blood` y `tarjeta/gpu/camino.inc`, cómo se elige una luz entre muchas. Adaptado de Alejandro Conty
  Estevez y Christopher Kulla, «Importance Sampling of Many Lights with Adaptive Tree Splitting», *Proceedings of the ACM on Computer Graphics and
  Interactive Techniques* 1(2), 2018. Sin la división adaptativa: salen una luz de cada lado del árbol.
- `pantalla/cine.blood`, la curva de cine. Parte de la idea de AgX, de Troy Sobotka.
- `escultura/pinceles.blood`, alisar con `conserva`: adaptado de G. Taubin, «A Signal Processing Approach to Fair Surface Design», SIGGRAPH 1995.
- `escultura/caida.blood`, la curva por puntos: adaptado de F. N. Fritsch y J. Butland, «A Method for Constructing Local Monotone Piecewise Cubic Interpolants», SIAM J. Sci. Stat. Comput., 1984.

## Ideas de artículos en `agua/`

El código es propio; las ideas vienen de:

- Piel por cubos (`agua/superficie.blood`): adaptada de W. Lorensen y H. Cline, «Marching Cubes» (1987).
- Relleno de láminas (`agua/relleno.blood`): adaptado de R. Ando, N. Thürey y R. Tsuruno, «Preserving Fluid Sheets with Adaptively Sampled Anisotropic Particles» (2012).
- Giro propio al partir y juntar partículas (`agua/relleno.blood`): adaptado de C. Jiang, C. Schroeder y J. Teran, «An Angular Momentum Conserving Affine-Particle-In-Cell Method» (2015).
- Orilla del mar que absorbe olas (`agua/abierto_3d.blood`): adaptado de N. G. Jacobsen, D. R. Fuhrman y J. Fredsøe, «A wave generation toolbox for the open-source CFD library: OpenFoam®» (2012). Solo el método publicado.
- `orden/buscador.blood`, cómo se buscan los números de `ajustar`. Adaptado de Nikolaus Hansen, «The CMA Evolution Strategy: A Tutorial», arXiv:1604.00772,
  y de Stephen Joe y Frances Y. Kuo, «Constructing Sobol Sequences with Better Two-Dimensional Projections», *SIAM J. Sci. Comput.* 30(5), 2008.
