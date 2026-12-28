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

// Se cuentan las órdenes reales, independientemente de las notas del motor.
static unsigned inferiores, superiores, caras, ajustes, compactas;
static void contar(const D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC *d) {
    if (d->Inputs.Type == D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL) { superiores++; return; }
    inferiores++;
    caras += d->Inputs.pGeometryDescs->Triangles.VertexCount / 3;
    if (d->Inputs.Flags & D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE) ajustes++;
}
#undef ID3D12GraphicsCommandList4_BuildRaytracingAccelerationStructure
#define ID3D12GraphicsCommandList4_BuildRaytracingAccelerationStructure(l,d,n,p) \
    (contar(d), (l)->lpVtbl->BuildRaytracingAccelerationStructure(l,d,n,p))
#undef ID3D12GraphicsCommandList4_CopyRaytracingAccelerationStructure
#define ID3D12GraphicsCommandList4_CopyRaytracingAccelerationStructure(l,d,s,m) \
    (compactas += (m) == D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_COMPACT, \
     (l)->lpVtbl->CopyRaytracingAccelerationStructure(l,d,s,m))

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

static void por_pieza(void) {
    inferiores = superiores = caras = ajustes = compactas = 0;
    EXIGE(ft_luz_abrir() && ft_luz_empezar(1, 1));
    Rango rangos[] = {{0,1,0}, {1,1,1}};
    float p[6][3] = {{0}, {1,0,0}, {0,1,0}, {0}, {1,0,0}, {0,1,0}};
    float n[9][3] = {0};
    for (unsigned i = 0; i < 9; i++) n[i][2] = 1;
    for (unsigned i = 3; i < 6; i++) { n[i][0] = .6f; n[i][2] = .8f; }
    uint32_t tintas[] = {0, 1, 0};
    float pintura[2][28] = {0};
    pintura[0][20] = pintura[1][21] = .5f;
    EXIGE(ft_luz_pintadas(pintura, 2) && ft_luz_lamparas(NULL, 0) && ft_luz_claros(NULL, 0));
    EXIGE(ft_luz_locales(rangos, 2, p, 6, n, 9, tintas, 3, 3));
    EXIGE(compactas == 2 && inferiores == 2 && caras == 2);
    EXIGE(!R.vertices && !L.lista[0].r && L.lista[1].bytes == 72 && L.lista[2].bytes == 120);
    EXIGE(R.malla.bytes && R.malla.bytes <= D.sin_compactar);
    MarcoLocal m[] = {
        {.x={1}, .y={0,1}, .z={0,0,1}, .normal=3},
        {.x={0,1}, .y={-1,0}, .z={0,0,1}, .id=1, .normal=12, .origen={.5f,0,0}},
        {.x={1}, .y={0,1}, .z={0,0,1}, .malla=1, .id=2, .normal=21, .base=1, .origen={4}}
    };
    for (unsigned i = 0; i < 64; i++) {
        EXIGE(ft_luz_empezar(1, 1));
        m[0].origen[0] = i & 1 ? 3 : 0;
        m[1].origen[2] = i & 1 ? 0 : -1;
        EXIGE(ft_luz_instancias(m, 3));
        comprobar_muestra(0, 1);
        float suma[13];
        EXIGE(ft_luz_bajar(suma, 13));
        EXIGE(fabsf(suma[3 + (i & 1)] - .54f) < 1e-5f);
        EXIGE(fabsf(suma[7] - (i & 1 ? .6f : 0)) < 1e-5f);
        EXIGE(fabsf(suma[8] - (i & 1 ? .8f : 1)) < 1e-5f);
    }
    EXIGE(superiores == 64 && inferiores == 2 && caras == 2 && !ajustes);
    EXIGE(!ft_luz_deformar(0, 3, p, 3, n, 3));
    m[1].origen[0] = 3;
    m[2].origen[0] = 0;
    EXIGE(ft_luz_instancias(m, 3));
    for (unsigned i = 1; i <= 2; i++) {
        EXIGE(ft_luz_empezar(1, 1));
        p[3][2] = -(float)i;
        EXIGE(ft_luz_deformar(1, 21, p + 3, 3, n + 6, 3));
        comprobar_muestra(0, 1.0f / (1 + .5f * i));
    }
    EXIGE(superiores == 66 && inferiores == 4 && caras == 4 && ajustes == 2);
    EXIGE(ft_luz_medida(19) == 2 && ft_luz_medida(20) == 4 && ft_luz_medida(24) == 2);
    ft_luz_cerrar();
}

int main(void) {
    EXIGE(!_putenv_s("FORMIR_RAYOS", "mano"));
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
    por_pieza();
    puts("Pruebas de rayos correctas.");
    return 0;
}
