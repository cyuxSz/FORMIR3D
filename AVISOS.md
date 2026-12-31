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
