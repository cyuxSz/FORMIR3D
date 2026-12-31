// Prueba independiente de Windows. Simula carencias en las llamadas del controlador.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d12.h>
#include <math.h>

static enum { NORMAL, NIVEL, MODELO, MEMORIA } simula;
static unsigned reservas;
static unsigned fallo_al_cerrar, para_al_cerrar;
static BOOL WINAPI interrumpir(DWORD tipo);
static HRESULT cerrar_prueba(ID3D12GraphicsCommandList *lista) {
    HRESULT hr = lista->lpVtbl->Close(lista);
    if (para_al_cerrar && !--para_al_cerrar) interrumpir(CTRL_BREAK_EVENT);
    if (fallo_al_cerrar && !--fallo_al_cerrar) return E_OUTOFMEMORY;
    return hr;
}
#undef ID3D12GraphicsCommandList_Close
#define ID3D12GraphicsCommandList_Close(l) cerrar_prueba(l)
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
    EXIGE(ft_luz_abrir(0) && ft_luz_empezar(1, 1));
    escena(0);
    comprobar_muestra(0, 1);
    EXIGE(!ft_luz_medida(9) && !ft_luz_medida(11) && !ft_luz_medida(12));
    EXIGE(ft_luz_medida(13) == causa);
    ft_luz_cerrar();
}

static void probar_piezas(void) {
    EXIGE(!_putenv_s("FORMIR_PIEZAS", "1"));
    EXIGE(ft_luz_abrir(0) && ft_luz_empezar(1, 1));
    EXIGE(ft_luz_medida(60)); // generar.sh luz debe haber incluido el índice de instancia
    Local v[] = {{{{0,0,-1},{1,0,-1},{0,1,-1}},0}, {{{0,0,0},{1,0,0},{0,1,0}},1}};
    float m[2][20] = {0};
    for (int i = 0; i < 2; i++) m[i][0] = m[i][5] = m[i][10] = 1;
    EXIGE(ft_luz_locales(v, 2) && ft_luz_marcos(m, 2) && dxr_preparar());
    EXIGE(ft_luz_medida(61) == 2 && ft_luz_medida(65) >= ft_luz_medida(14) && ft_luz_medida(14));
    EXIGE(ft_luz_empezar(1, 1) && ft_luz_marcos(m, 2) && dxr_preparar());
    EXIGE(ft_luz_medida(12) == 1 && !ft_luz_medida(66));
    for (int i = 1; i <= 8; i++) {
        m[1][12] = (float)i;
        EXIGE(ft_luz_marcos(m, 2) && dxr_preparar());
    }
    EXIGE(ft_luz_medida(61) == 2 && !ft_luz_medida(62) && ft_luz_medida(63) == 8);
    EXIGE(ft_luz_medida(66) == 8 * 2 * sizeof(Instancia));
    TrianguloPlano caras[] = {cara(0,-1,0), cara(8,0,1)};
    Hijo rama[] = {{{0,0,-1},0,{1,1,-1},1}, {{8,0,0},1,{9,1,0},1}};
    Rayo rayos[] = {{{0.25f,0.25f,1},0,{0,0,-1},3}, {{8.25f,0.25f,1},0,{0,0,-1},3}};
    Par pares[2];
    EXIGE(llenar(0, rama, 1) && ft_luz_triangulos(caras, 2));
    comparar(rayos, 2, pares);
    EXIGE(pares[0].tarjeta == 0 && pares[1].tarjeta == 1);
    v[1].v.b[0] += 0.01f;
    EXIGE(ft_luz_locales(v, 2) && dxr_preparar());
    EXIGE(ft_luz_medida(61) == 2 && ft_luz_medida(62) == 1);
    v[1].v.b[0] += 1;
    EXIGE(ft_luz_locales(v, 2) && dxr_preparar());
    EXIGE(ft_luz_medida(61) == 3 && ft_luz_medida(62) == 1);
    // Una pieza viva se ajusta o se rehace sola: ni otra subida completa ni otra compactación, y la quieta conserva su malla.
    uint64_t compactas = ft_luz_medida(64), completas = ft_luz_medida(8);
    D3D12_GPU_VIRTUAL_ADDRESS quieta = direccion(P.p[0].caja);
    for (int i = 0; i < 3; i++) {
        v[1].v.b[0] += 0.01f;
        EXIGE(ft_luz_cambia_locales(1, v + 1, 1) && dxr_preparar());
    }
    EXIGE(ft_luz_medida(61) == 3 && ft_luz_medida(62) == 4);
    for (int i = 0; i < 3; i++) {
        v[1].v.p[0] += 3; v[1].v.b[0] += 3; v[1].v.c[0] += 3;
        EXIGE(ft_luz_cambia_locales(1, v + 1, 1) && dxr_preparar());
    }
    EXIGE(ft_luz_medida(61) == 6 && ft_luz_medida(64) == compactas && ft_luz_medida(8) == completas);
    EXIGE(direccion(P.p[0].caja) == quieta);
    TrianguloPlano lejos = cara(17,0,1);
    Rayo otros[] = {{{0.25f,0.25f,1},0,{0,0,-1},3}, {{17.25f,0.25f,1},0,{0,0,-1},3}, {{8.25f,0.25f,1},0,{0,0,-1},3}};
    Par tres[3];
    EXIGE(ft_luz_cambia_triangulos(1, &lejos, 1));
    comparar(otros, 3, tres);
    EXIGE(tres[0].tarjeta == 0 && tres[1].tarjeta == 1 && tres[2].tarjeta == UINT32_MAX);
    // Otra pieza o fuera de la lista no se aceptan.
    EXIGE(!ft_luz_cambia_locales(0, v + 1, 1) && !ft_luz_cambia_locales(2, v + 1, 1) && !ft_luz_cambia_locales(1, v, 2));
    // Tampoco empezar a media pieza ni dejarla a medias, aunque las caras digan ser de la que sigue.
    Local w[] = {v[0], v[0], v[1], v[1]};
    EXIGE(ft_luz_locales(w, 4) && ft_luz_marcos(m, 2) && dxr_preparar());
    EXIGE(!ft_luz_cambia_locales(1, w + 2, 2) && !ft_luz_cambia_locales(0, w, 1) && !ft_luz_cambia_locales(0, w, 3));
    EXIGE(ft_luz_cambia_locales(0, w, 2) && ft_luz_cambia_locales(2, w + 2, 2) && ft_luz_cambia_locales(0, w, 4));
    ft_luz_cerrar();
}

static void probar_residencia(void) {
    EXIGE(!_putenv_s("FORMIR_RESIDENTE", "1"));
    EXIGE(ft_luz_abrir(0) && ft_luz_empezar(1, 1));
    escena(0);
    EXIGE(ft_luz_medida(71) == 5 * 48 && ft_luz_medida(73) == 112);
    EXIGE(ft_luz_empezar(1, 1));
    escena(0);
    for (unsigned i = 70; i <= 76; i++) EXIGE(!ft_luz_medida(i));
    TrianguloPlano otra = cara(2,0,3);
    EXIGE(ft_luz_cambia_triangulos(1, &otra, 1) && ft_luz_cambia_triangulos(1, &otra, 1));
    EXIGE(ft_luz_medida(71) == 48);
    escena(0);
    EXIGE(ft_luz_medida(71) == 96 && !ft_luz_medida(73));
    ft_luz_cerrar();
    EXIGE(!_putenv_s("FORMIR_RESIDENTE", ""));
}

static void probar_continua(bool dxr) {
    enum { ANCHO = 65, ALTO = 137, N = ANCHO * ALTO, M = 19 };
    struct { float camara[16]; uint32_t ancho, alto, van, cuantas, resto[28]; } a = {
        .camara = {0.25f,0.25f,1,0, 0,0,-1}, .ancho = ANCHO, .alto = ALTO, .cuantas = M
    };
    static float suma[N * 13 + 1];
    suma[N * 13] = -1;
    EXIGE(!_putenv_s("FORMIR_RAYOS", dxr ? "tarjeta" : "mano"));
    EXIGE(!_putenv_s("FORMIR_CONTINUA", "1") && !_putenv_s("FORMIR_RITMO", "1"));
    EXIGE(!_putenv_s("FORMIR_COPIA", "1") && !_putenv_s("FORMIR_DIRECTA", "1"));
    EXIGE(!_putenv_s("FORMIR_MEDIR", "1"));
    EXIGE(ft_luz_abrir(0) && ft_luz_empezar(ANCHO, ALTO));
    EXIGE(vuelo.base && copia.cola && ft_luz_medida(26) == 140000);
    escena(0);
    L.por_envio = 4096;
    if (dxr) {
        EXIGE(ft_luz_ramas(NULL, 0) && !ft_luz_medida(46) && dxr_preparar());
        fallo_al_cerrar = 2;
        EXIGE(!ft_luz_trazar(&a, 1) && ft_luz_medida(45));
        EXIGE(!vuelo.pendientes && L.muestra == 0 && L.fila == 56);
        escena(0);
    }
    EXIGE(ft_luz_trazar(&a, 1) && !vuelo.pendientes && !ft_luz_medida(45));
    EXIGE(ft_luz_medida(25) == N * M && ft_luz_medida(5) > TURNOS);
    if (ft_luz_medida(7) < ft_tibia()) {
        EXIGE(ft_luz_medida(42) == TURNOS && ft_luz_medida(49) == 1 + dxr);
        EXIGE(ft_luz_medida(50) + TURNOS + dxr == ft_luz_medida(5));
    }
    EXIGE(ft_luz_bajar(suma, N * 13) && suma[N * 13] == -1);
    EXIGE(ft_luz_medida(47) && ft_luz_medida(48) == 1);
    for (unsigned i = 0; i < N; i++) EXIGE(suma[i * 13 + 9] == M);
    EXIGE(ft_luz_empezar(ANCHO, ALTO));
    fallo_al_cerrar = 1;
    escena(0);
    EXIGE(!copia.cola && !ft_luz_medida(47));
    L.por_envio = 4096;
    para_al_cerrar = 2;
    EXIGE(!ft_luz_trazar(&a, 1) && ft_luz_medida(43));
    EXIGE(ft_luz_medida(5) == 2 && !vuelo.pendientes);
    ft_luz_cerrar();
}

int main(void) {
    EXIGE(!_putenv_s("FORMIR_CONTINUA", "") && !_putenv_s("FORMIR_RITMO", ""));
    EXIGE(!_putenv_s("FORMIR_COPIA", "") && !_putenv_s("FORMIR_DIRECTA", ""));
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
    EXIGE(ft_luz_abrir(0));
    if (ft_luz_medida(13) == SIN_NIVEL || ft_luz_medida(13) == SIN_MODELO) {
        puts("Sin nivel 1.1 o modelo 6.5. Solo se comprobó la vuelta a mano.");
        sin_unidad((unsigned)ft_luz_medida(13));
        probar_continua(false);
        return 0;
    }
    EXIGE(ft_luz_medida(9));
    EXIGE(!L.paso.paso && !R.paso.paso);
    ft_luz_cerrar();
    simula = MODELO;
    sin_unidad(SIN_MODELO);
    simula = MEMORIA;
    sin_unidad(SIN_MEMORIA);
    simula = NORMAL;
    EXIGE(ft_luz_abrir(0) && ft_luz_empezar(1, 1));
    escena(0);
    comprobar_muestra(0, 1);
    EXIGE(R.paso.paso && !L.paso.paso);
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
    simula = NORMAL;
#ifdef DXR_INDICE_POR_INSTANCIA
    probar_piezas();
    EXIGE(!_putenv_s("FORMIR_PIEZAS", ""));
#else
    puts("Falta generar.sh luz para probar instancias.");
#endif
    probar_continua(false);
    probar_continua(true);
    puts("Pruebas de rayos correctas.");
    return 0;
}
