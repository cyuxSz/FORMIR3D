// Lo que la tarjeta no necesita recibir otra vez ni dibujar: qué cambió de la malla y qué queda fuera de la vista.
// No usa Direct3D, así que se prueba igual en cualquier sistema.
#ifndef FG_TROZOS_H
#define FG_TROZOS_H
#include <stddef.h>
#include <stdint.h>

enum { L_PUNTOS, L_NORMALES, L_ESQUINAS, L_ARISTAS, L_SUAVES, L_SOMBRA, L_CARAS, L_PINTURA, LISTAS };
enum { T_CARAS, T_ARISTAS, T_SUAVES, TIPOS };
#define BLOQUE 65536u // Lo mínimo que se compara y se vuelve a subir.
#define MUEVE 8u      // Lo que pide `fg_draw`: la cámara se mueve y vale la versión lejana.

// Un pedazo seguido de una lista, con la esfera que lo rodea y los puntos y luces que usa.
typedef struct {
    uint32_t desde, cuantos, p0, p1, n0, n1;
    float c[3], r;
    float eje[3], cose, seno; // Hacia dónde miran sus caras; `cose` queda en -2 si miran a todos lados.
    uint32_t lejos, lejos_n;  // Sus triángulos en la versión lejana, y lo más que se corre un punto en ella.
    float error;
} Trozo;

// Lo que se dibuja de una vez.
typedef struct { uint32_t desde, cuantos, lejos; } Tanda;

typedef struct {
    uint64_t cabe[LISTAS]; // Lo apartado para cada lista: si cambia de tamaño y cabe, no hay que subirla entera.
    uint64_t bytes[LISTAS], at[LISTAS], total; // Dónde empieza cada lista en el bloque de la tarjeta.
    uint32_t flat;
    uint64_t *huella; // Una por bloque de cada lista, seguidas; `bloque[l]` es la primera de la lista `l`.
    uint8_t *cambio;
    uint64_t bloque[LISTAS + 1];
    Trozo *t[TIPOS];
    uint32_t nt[TIPOS];
    Tanda *v[TIPOS];
    uint32_t nv[TIPOS], vistos[TIPOS];
    float medio[3], alcance; // La esfera que rodea toda la malla.
    float error; // Lo más que se corre un punto en la versión lejana.
    float filo; // Lo que mide en promedio el lado más corto de un triángulo.
    uint32_t *lejos, *origen; // Esquinas de la versión lejana, y de qué triángulo salió cada uno.
    uint32_t lejos_n;
    int sin_lejos, quiere_lejos;
} Malla;

// Anota las listas nuevas. 0 si falta memoria, 1 si hay que subir todo y 2 si solo lo marcado en `cambio`.
int malla_cambia(Malla *m, const void *const de[LISTAS], const uint64_t bytes[LISTAS], uint32_t flat);
// Llena `v` con lo que puede verse. `hoja` es `Solid.sheet` y `sitios`, `Solid.seats`.
void malla_ve(Malla *m, const float *hoja, const float *sitios, size_t nsitios, uint32_t pide);
// Lo mismo con una forma que se repite: deja en `salen` los lugares de las copias que pueden verse y devuelve cuántas son. Primero van las
// cercanas, que son `*cerca`, y luego las que bastan con la versión lejana. `marca` llega con las copias que llevan una cara marcada y sale
// con su lugar en `salen`; una que no se ve sale en -1.
uint32_t malla_copias(Malla *m, const float *hoja, const float *sitios, size_t nsitios, uint32_t pide, float *salen, uint32_t *cerca, float marca[3]);
// Prepara la versión lejana. 0 si no vale la pena.
int malla_lejos(Malla *m, const float *pts, const uint32_t *esquinas);
void malla_olvida(Malla *m);
#endif
