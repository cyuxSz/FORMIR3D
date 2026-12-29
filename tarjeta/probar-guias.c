// Prueba aislada del productor. Lee los campos en lugar de ejecutar el filtro.
#include <math.h>
#include "gpu/tarjeta.c"

#if HAY_TARJETA || defined(HAY_VIDEO_DX)
#define EXIGE(x) do { if (!(x)) { fprintf(stderr, "%d: %s (%s)\n", __LINE__, #x, motivo); exit(1); } } while (0)

int main(void) {
    struct Hijo { float lo[3]; uint32_t desde; float hi[3]; uint32_t n; };
    struct Cara { float p[3]; uint32_t id; float u[3]; uint32_t tinta; float v[3]; uint32_t pieza; };
    struct Hijo ramas[] = {{{0,0,0},0,{1,1,0},1}, {{0,0,2},1,{1,1,2},1}};
    struct Cara caras[] = {
        {{0,0,0},0,{1,0,0},0,{0,1,0},0},
        {{0,0,2},1,{0,1,0},1,{1,0,0},1}
    };
    float normales[6][4] = {0}, pintura[2][28] = {0}, marcos[2][20] = {0};
    for (int i = 0; i < 6; i++) normales[i][2] = i < 3 ? 1 : -1;
    struct {
        float camara[16];
        uint32_t w, h, van, cuantas, fila, filas, luces, claros, semilla[2], rebotes, sin_mezcla;
        float punto, tope, resto[18];
    } a = {.camara = {0.25f,0.25f,1,0, 0,0,-1,0, 1,0,0,0, 0,1,0,2},
           .w=1, .h=1, .cuantas=1, .tope=8};
    _Static_assert(sizeof a == AJUSTES, "Ajustes");
    EXIGE(ft_video_iniciar(1, 1, 2, 1, 1));
    EXIGE(ft_luz_ramas(ramas, 1) && ft_luz_triangulos(caras, 2));
    EXIGE(ft_luz_normales(normales, 2) && ft_luz_marcos(marcos, 2));
    EXIGE(ft_luz_lamparas(NULL, 0) && ft_luz_claros(NULL, 0));
    for (a.van = 0; a.van < 3; a.van++) {
        for (int c = 0; c < 3; c++) pintura[0][24+c] = (float)(1u << a.van);
        EXIGE(ft_luz_pintadas(pintura, 2) && ft_video_trazar(&a, 1));
    }
    float guia[25];
    const float esperada[] = {7,7,7, 3,3,3, 0,0,3, 3,21/1.02f,3,3, 5,5,5, 2,2,2, 1,0, 0,0,0, 3};
    EXIGE(g_leer(&V.trabajo, guia, sizeof guia));
    for (int i = 0; i < 25; i++) {
        if (!(fabsf(guia[i] - esperada[i]) < 1e-4f)) {
            fprintf(stderr, "campo %d: %g en lugar de %g\n", i, guia[i], esperada[i]);
            return 1;
        }
    }
    // El espejo mira hacia el segundo triángulo, a dos unidades del primero.
    EXIGE(ft_video_iniciar(1, 1, 2, 1, 1));
    for (int c = 0; c < 3; c++) { pintura[0][24+c] = 0; pintura[0][20+c] = 1; }
    pintura[0][23] = 1;
    a.van = 0;
    a.rebotes = 1;
    EXIGE(ft_luz_pintadas(pintura, 2) && ft_video_trazar(&a, 1));
    EXIGE(g_leer(&V.trabajo, guia, sizeof guia));
    EXIGE(guia[19] == 1 && guia[20] == 2 && fabsf(guia[23] - 2) < 1e-5f);
    const char *pedido = getenv("FORMIR_RAYOS");
    bool unidad = ft_luz_medida(9) != 0;
    printf("25 campos y reflejo correctos, rayos=%s\n", unidad ? "tarjeta" : "mano");
    if (pedido && !strcmp(pedido, "tarjeta")) EXIGE(unidad);
    if (pedido && !strcmp(pedido, "mano")) EXIGE(!unidad);
    ft_luz_cerrar();
    return 0;
}
#else
int main(void) { fprintf(stderr, "Falta el soporte de vídeo\n"); return 1; }
#endif
