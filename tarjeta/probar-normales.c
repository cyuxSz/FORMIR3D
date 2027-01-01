// Sin tarjeta: las normales juntas devuelven los mismos bits, también después de cambiar piezas sueltas.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gpu/normales.inc"

static uint32_t azar_ = 7;
static uint32_t azar(void) { azar_ ^= azar_ << 13; azar_ ^= azar_ >> 17; azar_ ^= azar_ << 5; return azar_; }
static uint32_t *arriba;

// Lo mismo que hace `chocar` en camino.inc.
static void comparar(const uint32_t *t, size_t n) {
    for (size_t id = 0; id < n; id++) {
        uint32_t grupo = arriba[id >> 8], junto = arriba[grupo + (id & 255)], valores = grupo + 256 + ((junto >> 30) << 8);
        for (int j = 0; j < 3; j++) assert(!memcmp(&arriba[valores + (junto >> (10 * j) & 1023) * 3], t + id * 12 + j * 4, 12));
        for (unsigned j = 0; j < 3; j++)
            assert((j < (junto >> 30) ? arriba[grupo + 256 * (1+j) + (id & 255)] : 0) == t[id * 12 + 3 + 4*j]);
    }
}
static void subir(const uint32_t *t, size_t n) {
    n_olvidar();
    free(arriba);
    N.n = n;
    N.grupos = (uint32_t)((n + N_GRUPO - 1) / N_GRUPO);
    uint32_t *l;
    arriba = n_armar(NULL, 0, t, n, &l, &N.palabras);
    assert(arriba && N.palabras % 12 == 0);
    N.lugar = l;
    N.cabe = l + N.grupos;
    comparar(t, n);
}
static void cambiar(uint32_t *t, size_t desde, size_t n) {
    uint32_t *l;
    uint64_t van;
    uint32_t *nuevo = n_armar(arriba, desde, t + desde * 12, n, &l, &van);
    assert(nuevo && van % 12 == 0);
    free(arriba);
    free(N.lugar);
    arriba = nuevo;
    N.lugar = l;
    N.cabe = l + N.grupos;
    N.palabras = van;
    comparar(t, N.n);
}

int main(void) {
    uint32_t agua[256*12], vuelta[256*12], grupo[N_PEOR];
    for (unsigned i=0; i<256*12; i++) agua[i]=i+1;
    assert(n_tramo(n_juntar(agua,256,grupo)) == N_PEOR);
    n_abrir(grupo,256,vuelta);
    assert(!memcmp(agua,vuelta,sizeof agua));
    const size_t casos[] = {1, 255, 256, 257, 65535, 65536, 200003};
    for (int modo = 0; modo < 4; modo++) for (size_t c = 0; c < sizeof casos / sizeof *casos; c++) {
        size_t n = casos[c];
        uint32_t *t = calloc(n, 48);
        // 0 todas iguales, 1 una malla suave que comparte esquinas, 2 todas distintas con filos, 3 bits raros: -0, NaN, infinito.
        for (size_t i = 0; i < n; i++) for (int j = 0; j < 3; j++) {
            uint32_t *v = t + i * 12 + j * 4;
            if (modo == 1) { uint32_t p = (uint32_t)(i / 2 + (size_t)j * (i % 2 ? 1 : 100)); v[0] = p * 2654435761u; v[1] = p; v[2] = ~p; }
            if (modo == 2) { v[0] = azar(); v[1] = azar(); v[2] = azar(); t[i * 12 + 3] = azar(); }
            if (modo == 3) { const uint32_t r[] = {0, 0x80000000u, 0x7fc00001u, 0x7f800000u, 1}; for (int k = 0; k < 3; k++) v[k] = r[azar() % 5]; if (i % 700 == 3) t[i * 12 + 3] = 0x3f000000u; }
        }
        subir(t, n);
        printf("modo %d, %zu triángulos: %zu -> %llu bytes\n", modo, n, n * 48, (unsigned long long)N.palabras * 4);
        if (n > 1000) assert(N.palabras * 4 < n * 48);
        for (int v = 0; v < 6; v++) {
            size_t desde = azar() % n, van = 1 + azar() % (n - desde);
            for (size_t i = desde; i < desde + van; i++) for (int k = 0; k < 11; k++) if (k % 4 != 3) t[i * 12 + k] = azar() % (v % 2 ? 3 : 1000000);
            cambiar(t, desde, van);
        }
        free(t);
    }
    n_olvidar();
    free(arriba);
    puts("normales: bien");
    return 0;
}
