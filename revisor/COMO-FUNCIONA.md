# Cómo revisar un giro

`formir revisar vuelta` busca los PNG desde `cuadro-0000.png` hasta el último número de la carpeta.
Con `--cuadros 120` espera del 0 al 119. El tiempo se calcula a 30 cuadros por segundo, salvo que indiques
otra velocidad con `--cps` (de 0.01 a 1000). Admite hasta un millón de cuadros, 64 MiB por archivo y
16 777 216 píxeles por imagen. Lee hasta cuatro imágenes a la vez.

Compara el color medio de 32 × 18 casillas entre cuadros. Busca cambios bruscos respecto del movimiento
cercano, destellos que duran un cuadro y pasos a destiempo. Para detectar repeticiones compara todos los
píxeles. Un hueco, un archivo ilegible o un cambio de tamaño interrumpe la comparación. También la
interrumpe un corte declarado. Por ejemplo, `--cortes 48,96` empieza tomas nuevas en los cuadros 48 y 96.

La transparencia se ve sobre negro. Se distingue una imagen totalmente negra de otra con al menos un
10 % de píxeles de luminancia 4 o menor, en una escala de 0 a 255. Se avisa si el 3 % llega a 251 o,
en su defecto, si el 20 % tiene algún canal a 255. Las chispas son puntos claros aislados que aparecen
y desaparecen entre dos cuadros oscuros en ese sitio.

Para medir grano se buscan casillas de al menos 3 × 3 píxeles donde los promedios de luz de los cuatro
cuadrantes difieran como máximo 6 niveles. Si al menos el 5 % son así de lisas, se estima el ruido con
el operador de Laplace doble. Se avisa cuando la mediana alcanza 2.5 niveles.

Los avisos seguidos del mismo tipo se agrupan. Se muestra el tiempo inicial y el valor más alto del rango.
Un aviso señala algo que conviene mirar. Una pausa, una sombra o una textura fina pueden ser intencionales.
