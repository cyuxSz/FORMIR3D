// Prueba independiente de Windows. Simula carencias en las llamadas del controlador.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d12.h>
#include <math.h>

static enum { NORMAL, NIVEL, MODELO, MEMORIA } simula;
static unsigned reservas;
#undef ID3D12Device_CheckFeatureSupport
#define ID3D12Device_CheckFeatureSupport(d,f,p,n) \
    ((simula == NIVEL && (f) == D3D12_FEATURE_D3D12_OPTIONS5) || \
     (simula == MODELO && (f) == D3D12_FEATURE_SHADER_MODEL) ? E_INVALIDARG : (d)->lpVtbl->CheckFeatureSupport(d,f,p,n))
#undef ID3D12Device_CreateCommittedResource
#define ID3D12Device_CreateCommittedResource(d,h,f,r,e,c,i,p) \
    (simula == MEMORIA && (e) == D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE && ++reservas == 2 ? E_OUTOFMEMORY : \
     (d)->lpVtbl->CreateCommittedResource(d,h,f,r,e,c,i,p))

#include "gpu/tarjeta.c"
#include "gpu/contraste.inc"

#define EXIGE(x) do { if (!(x)) { fprintf(stderr, "Fallo en %d: %s (%s)\n", __LINE__, #x, motivo); exit(1); } } while (0)
#define CUANTOS(x) (sizeof(x) / sizeof((x)[0]))

typedef struct { float lo[3]; uint32_t desde; float hi[3]; uint32_t n; } Hijo;
typedef struct { float o[3], cerca, d[3], lejos; } Rayo;
typedef struct { uint32_t mano, tarjeta; float a, b; uint32_t sombra_a, sombra_b; } Par;

static void comparar(const Rayo *rayos, uint32_t n, Par *pares) {
    Paso paso = {0};
    Caja entrada = {0}, salida = {0};
    EXIGE(n && n <= 65535 * 64);
    EXIGE(g_paso(&paso, "contrastar", CODIGO(contrastar)));
    EXIGE(g_caja(&entrada, n * sizeof *rayos) && g_caja(&salida, n * sizeof *pares));
    EXIGE(g_poner(&entrada, 0, rayos, entrada.bytes));
    EXIGE(dxr_preparar() && R.mundo.r);
    Caja *cajas[8] = {&L.lista[0], &L.lista[1], &entrada, &R.mundo, NULL, NULL, NULL, &salida};
    EXIGE(g_correr(&paso, cajas, NULL, n, (n + 63) / 64, 1));
    EXIGE(g_leer(&salida, pares, salida.bytes));
    g_soltar(&entrada);
    g_soltar(&salida);
    g_soltar_paso(&paso);

    unsigned mismo = 0, empate = 0, distinta = 0, uno = 0, sombras = 0, ninguno = 0;
    double mayor = 0;
    for (uint32_t i = 0; i < n; i++) {
        Par p = pares[i];
        sombras += p.sombra_a != p.sombra_b;
        if (p.mano == UINT32_MAX && p.tarjeta == UINT32_MAX) ninguno++;
        else if (p.mano == UINT32_MAX || p.tarjeta == UINT32_MAX) uno++;
        else if (p.a != p.b) {
            distinta++;
            mayor = fmax(mayor, fabs((double)p.a - p.b));
        } else if (p.mano == p.tarjeta) mismo++;
        else empate++;
    }
    printf("rayos=%u mismo=%u empate=%u distancia_distinta=%u mayor=%.9g solo_uno=%u ninguno=%u sombras_distintas=%u\n",
           n, mismo, empate, distinta, mayor, uno, ninguno, sombras);
}

static TrianguloPlano cara(float x, float z, uint32_t id) {
    return (TrianguloPlano){.p = {x,0,z}, .id = id, .u = {1,0,0}, .v = {0,1,0}};
}
static void escena(float x) {
    TrianguloPlano t[] = {cara(0,-1,4), cara(x,0,3), cara(4,0,2), cara(4,0,1), cara(16777216,0,0)};
    Hijo rama[] = {{{0,0,-1},0,{5,1,0},2}, {{4,0,0},2,{16777220,1,0},3}};
    float normales[5 * 3][4] = {0}, ceros[28] = {0};
    for (size_t i = 0; i < CUANTOS(normales); i++) normales[i][2] = 1;
    EXIGE(ft_luz_ramas(rama, 1) && ft_luz_triangulos(t, CUANTOS(t)));
    EXIGE(ft_luz_normales(normales, CUANTOS(t)) && ft_luz_pintadas(ceros, 1));
    EXIGE(ft_luz_marcos(ceros, 1) && ft_luz_lamparas(NULL, 0) && ft_luz_claros(NULL, 0));
}

// Un píxel sin apertura. suma[9] guarda la suma de las distancias inversas.
static void comprobar_muestra(unsigned van, float esperado) {
    struct { float camara[16]; uint32_t ancho, alto, van, cuantas, resto[28]; } a = {
        .camara = {0.25f,0.25f,1,0, 0,0,-1}, .ancho = 1, .alto = 1, .van = van, .cuantas = 1
    };
    float suma[13];
    EXIGE(ft_luz_trazar(&a, 1) && ft_luz_bajar(suma, 13));
    EXIGE(fabsf(suma[9] - esperado) < 1e-5f);
}

static void sin_unidad(unsigned causa) {
    EXIGE(ft_luz_abrir() && ft_luz_empezar(1, 1));
    escena(0);
    comprobar_muestra(0, 1);
    EXIGE(!ft_luz_medida(9) && !ft_luz_medida(11) && !ft_luz_medida(12));
    EXIGE(ft_luz_medida(13) == causa);
    ft_luz_cerrar();
}

static void probar_piezas(void) {
    EXIGE(!_putenv_s("FORMIR_PIEZAS", "1"));
    EXIGE(ft_luz_abrir() && ft_luz_empezar(1, 1));
    EXIGE(ft_luz_medida(19)); // generar.sh luz debe haber incluido el índice de instancia
    Local v[] = {{{{0,0,-1},{1,0,-1},{0,1,-1}},0}, {{{0,0,0},{1,0,0},{0,1,0}},1}};
    float m[2][20] = {0};
    for (int i = 0; i < 2; i++) m[i][0] = m[i][5] = m[i][10] = 1;
    EXIGE(ft_luz_locales(v, 2) && ft_luz_marcos(m, 2) && dxr_preparar());
    EXIGE(ft_luz_medida(20) == 2 && ft_luz_medida(24) >= ft_luz_medida(14) && ft_luz_medida(14));
    EXIGE(ft_luz_empezar(1, 1) && ft_luz_marcos(m, 2) && dxr_preparar());
    EXIGE(ft_luz_medida(12) == 1 && !ft_luz_medida(25));
    for (int i = 1; i <= 8; i++) {
        m[1][12] = (float)i;
        EXIGE(ft_luz_marcos(m, 2) && dxr_preparar());
    }
    EXIGE(ft_luz_medida(20) == 2 && !ft_luz_medida(21) && ft_luz_medida(22) == 8);
    EXIGE(ft_luz_medida(25) == 8 * 2 * sizeof(Instancia));
    TrianguloPlano caras[] = {cara(0,-1,0), cara(8,0,1)};
    Hijo rama[] = {{{0,0,-1},0,{1,1,-1},1}, {{8,0,0},1,{9,1,0},1}};
    Rayo rayos[] = {{{0.25f,0.25f,1},0,{0,0,-1},3}, {{8.25f,0.25f,1},0,{0,0,-1},3}};
    Par pares[2];
    EXIGE(llenar(0, rama, 1) && ft_luz_triangulos(caras, 2));
    comparar(rayos, 2, pares);
    EXIGE(pares[0].tarjeta == 0 && pares[1].tarjeta == 1);
    v[1].v.b[0] += 0.01f;
    EXIGE(ft_luz_locales(v, 2) && dxr_preparar());
    EXIGE(ft_luz_medida(20) == 2 && ft_luz_medida(21) == 1);
    v[1].v.b[0] += 1;
    EXIGE(ft_luz_locales(v, 2) && dxr_preparar());
    EXIGE(ft_luz_medida(20) == 3 && ft_luz_medida(21) == 1);
    ft_luz_cerrar();
}

static void probar_residencia(void) {
    EXIGE(!_putenv_s("FORMIR_RESIDENTE", "1"));
    EXIGE(ft_luz_abrir() && ft_luz_empezar(1, 1));
    escena(0);
    EXIGE(ft_luz_medida(28) == 5 * 48 && ft_luz_medida(30) == 112);
    EXIGE(ft_luz_empezar(1, 1));
    escena(0);
    for (unsigned i = 27; i <= 33; i++) EXIGE(!ft_luz_medida(i));
    TrianguloPlano otra = cara(2,0,3);
    EXIGE(ft_luz_cambia_triangulos(1, &otra, 1) && ft_luz_cambia_triangulos(1, &otra, 1));
    EXIGE(ft_luz_medida(28) == 48);
    escena(0);
    EXIGE(ft_luz_medida(28) == 96 && !ft_luz_medida(30));
    ft_luz_cerrar();
    EXIGE(!_putenv_s("FORMIR_RESIDENTE", ""));
}

int main(void) {
    EXIGE(!_putenv_s("FORMIR_RAYOS", "mano"));
    probar_residencia();
    sin_unidad(0);
    EXIGE(!_putenv_s("FORMIR_RAYOS", "tarjeta"));
    simula = NIVEL;
    sin_unidad(SIN_NIVEL);
    // Sin decir nada también se intenta con la unidad.
    EXIGE(!_putenv_s("FORMIR_RAYOS", ""));
    sin_unidad(SIN_NIVEL);
    simula = NORMAL;
    EXIGE(ft_luz_abrir());
    if (ft_luz_medida(13) == SIN_NIVEL || ft_luz_medida(13) == SIN_MODELO) {
        puts("Sin nivel 1.1 o modelo 6.5. Solo se comprobó la vuelta a mano.");
        sin_unidad((unsigned)ft_luz_medida(13));
        return 0;
    }
    EXIGE(ft_luz_medida(9));
    ft_luz_cerrar();
    simula = MODELO;
    sin_unidad(SIN_MODELO);
    simula = MEMORIA;
    sin_unidad(SIN_MEMORIA);
    simula = NORMAL;
    EXIGE(ft_luz_abrir() && ft_luz_empezar(1, 1));
    escena(0);
    comprobar_muestra(0, 1);
    EXIGE(ft_luz_medida(9) && ft_luz_medida(11) && ft_luz_medida(12) == 1);
    Rayo rayos[] = {
        {{0.25f,0.25f,1},0,{0,0,-1},3}, {{0.25f,0.25f,-2},0,{0,0,1},3},
        {{2.25f,0.25f,1},0,{0,0,-1},3}, {{4.25f,0.25f,1},0,{0,0,-1},3},
        {{0.25f,0.25f,1},1,{0,0,-1},3}, {{0.25f,0.25f,1},0,{0,0,-1},1},
        {{16777216,0.25f,1},0,{0.25f,0,-1},3}
    };
    Par p[CUANTOS(rayos)];
    comparar(rayos, CUANTOS(rayos), p);
    EXIGE(p[0].mano == 1 && p[0].tarjeta == 1 && p[0].sombra_a && p[0].sombra_b);
    EXIGE(p[1].mano == UINT32_MAX && p[1].tarjeta == UINT32_MAX && !p[1].sombra_a && !p[1].sombra_b);
    EXIGE(p[2].tarjeta == UINT32_MAX && !p[2].sombra_b);
    EXIGE(p[3].mano == 3 && (p[3].tarjeta == 2 || p[3].tarjeta == 3));
    EXIGE(p[4].mano == 1 && p[5].mano == 1 && p[6].mano == 4);

    EXIGE(ft_luz_empezar(1, 1));
    escena(0);
    comprobar_muestra(0, 1);
    EXIGE(ft_luz_medida(12) == 1);
    EXIGE(ft_luz_empezar(1, 1));
    TrianguloPlano movida = cara(2,0,3);
    EXIGE(ft_luz_cambia_triangulos(1, &movida, 1));
    comprobar_muestra(0, 0.5f);
    comparar(rayos, CUANTOS(rayos), p);
    EXIGE(p[0].tarjeta == 0 && p[2].tarjeta == 1 && p[2].sombra_b);
    EXIGE(ft_luz_medida(12) == 2);
    EXIGE(ft_luz_empezar(1, 1));
    escena(0);
    comprobar_muestra(0, 1);
    EXIGE(ft_luz_medida(12) == 3);
    // La segunda tanda pierde la instancia, pero conserva la primera muestra.
    simula = MEMORIA;
    reservas = 0;
    EXIGE(ft_luz_cambia_triangulos(1, &movida, 1));
    comprobar_muestra(1, 1.5f);
    EXIGE(ft_luz_medida(18) == 1);
    EXIGE(!ft_luz_medida(9) && !ft_luz_medida(11) && ft_luz_medida(12) == 3 && ft_luz_medida(13) == SIN_MEMORIA);
    ft_luz_cerrar();
#ifdef DXR_INDICE_POR_INSTANCIA
    probar_piezas();
#else
    puts("Falta generar.sh luz para probar instancias.");
#endif
    puts("Pruebas de rayos correctas.");
    return 0;
}
