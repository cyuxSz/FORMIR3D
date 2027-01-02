// Caras consecutivas en el mismo orden que la lista de sombreado.
// La posición y los ejes llegan aparte. Nunca se deshace un giro en precisión simple.
#include <math.h>
typedef struct { Vertices v; uint32_t pieza; } Local;
typedef D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS EntradaAS;
typedef D3D12_RAYTRACING_INSTANCE_DESC Instancia;
// Una copia de la pieza `de`: la misma malla puesta con estos ejes y este origen.
typedef struct { uint32_t pieza, de; float m[3][4]; } Liga;
typedef struct {
    Caja caja;
    size_t inicio, n;
    // Con `liga`, no tiene malla propia: usa la de la pieza número `de` de la lista.
    const Liga *liga;
    size_t de;
    uint32_t id;
    // `viva`: cambia de forma seguido (una tela, un grupo de partículas). No se compacta: habría que hacerlo en cada cuadro.
    bool sucia, actualizar, viva;
    unsigned ajustes;
    double escala, recorrido;
    uint64_t original;
    Instancia instancia;
} PiezaAS;

static struct {
    PiezaAS *p;
    size_t n;
    bool habilitada;
    uint64_t hechas, ajustes, altas, compactas, antes, bytes, subidos;
} P;

static struct { Liga *l; size_t n; bool cambio; } F;

static void ligas_soltar(void) {
    free(F.l);
    F.l = NULL;
    F.n = 0;
    F.cambio = true;
}
// Van antes que las caras, en orden de pieza. Si no hay memoria, cada pieza lleva su malla.
static void ligas_poner(const Liga *l, size_t n) {
    if (n == F.n && (!n || !memcmp(l, F.l, n * sizeof *l))) return;
    // Las piezas apuntan a la lista vieja: se arman otra vez con las caras que siguen.
    piezas_soltar();
    R.n = 0;
    ligas_soltar();
    if (!n || !(F.l = malloc(n * sizeof *l))) return;
    memcpy(F.l, l, n * sizeof *l);
    F.n = n;
}
static PiezaAS *pieza_de(uint32_t id) {
    size_t a = 0, b = P.n;
    while (a < b) {
        size_t m = (a + b) / 2;
        if (P.p[m].id < id) a = m + 1; else b = m;
    }
    return a < P.n && P.p[a].id == id ? &P.p[a] : NULL;
}
static void piezas_ligar(void) {
    for (size_t i = 0; i < F.n; i++) {
        PiezaAS *p = pieza_de(F.l[i].pieza), *q = pieza_de(F.l[i].de);
        if (!p || !q || p == q || p->n != q->n || q->liga) continue;
        p->liga = &F.l[i];
        p->de = (size_t)(q - P.p);
    }
    F.cambio = false;
}

static void piezas_soltar(void) {
    for (size_t i = 0; i < P.n; i++) g_soltar(&P.p[i].caja);
    free(P.p);
    P.p = NULL;
    P.n = P.antes = P.bytes = 0;
}

// La suma de desplazamientos máximos acota cuánto se apartan las hojas del último armado.
static bool pieza_forma(PiezaAS *p, const Local *v, bool nueva) {
    double lo[3] = {INFINITY, INFINITY, INFINITY}, hi[3] = {-INFINITY, -INFINITY, -INFINITY};
    double paso = 0;
    for (size_t j = 0; j < p->n; j++) {
        Vertices *a = &R.vertices[p->inicio + j];
        const Vertices *b = &v[j].v;
        const float *x[] = {a->p, a->b, a->c}, *y[] = {b->p, b->b, b->c};
        for (int k = 0; k < 3; k++) for (int d = 0; d < 3; d++) {
            double t = y[k][d];
            if (!isfinite(t)) return false;
            if (!nueva) paso = fmax(paso, fabs(t - x[k][d]));
            lo[d] = fmin(lo[d], t);
            hi[d] = fmax(hi[d], t);
        }
        *a = *b;
    }
    if (!nueva && !paso) return true;
    R.pendiente = p->sucia = true;
    p->recorrido += paso;
    p->actualizar = p->caja.r && p->ajustes < 16 && p->recorrido < p->escala * 0.25;
    if (!p->actualizar) {
        p->escala = fmax(hi[0]-lo[0], fmax(hi[1]-lo[1], hi[2]-lo[2]));
        p->recorrido = 0;
        p->ajustes = 0;
    }
    return true;
}

// Con la misma partición, solo se invalidan las piezas cuyos vértices locales cambian.
static bool piezas_locales(const Local *v, size_t n) {
    if (!R.disp || !n || n > UINT32_MAX / 3) return false;
    size_t grupos = 1;
    for (size_t i = 1; i < n; i++) {
        if (v[i].pieza < v[i-1].pieza) return false;
        // InstanceID lleva 24 bits y dice en qué triángulo empieza la pieza.
        if (v[i].pieza != v[i-1].pieza) { if (i >> 24) return false; grupos++; }
    }
    bool nueva = n != R.n || grupos != P.n || F.cambio;
    for (size_t i = 0; !nueva && i < P.n; i++) {
        PiezaAS *p = &P.p[i];
        nueva = p->id != v[p->inicio].pieza || p->id != v[p->inicio+p->n-1].pieza;
    }
    if (nueva) {
        piezas_soltar();
        g_soltar(&R.malla);
        g_soltar(&R.mundo);
        free(R.vertices);
        R.vertices = malloc(n * sizeof(Vertices));
        P.p = calloc(grupos, sizeof(PiezaAS));
        if (!R.vertices || !P.p) { dxr_memoria(); return false; }
        R.n = n;
        for (size_t i = 0; i < n;) {
            PiezaAS *p = &P.p[P.n++];
            p->inicio = i;
            p->id = v[i].pieza;
            while (i < n && v[i].pieza == p->id) i++;
            p->n = i - p->inicio;
        }
        piezas_ligar();
    }
    for (size_t i = 0; i < P.n; i++) if (!P.p[i].liga && !pieza_forma(&P.p[i], v + P.p[i].inicio, nueva)) return false;
    return true;
}

// Cambia la forma de piezas enteras; las demás conservan su malla.
static bool piezas_cambiar(size_t desde, const Local *v, size_t n) {
    if (!R.disp || !n || desde > R.n || n > R.n - desde) return false;
    size_t i = 0;
    while (i < P.n && P.p[i].inicio < desde) i++;
    for (size_t j = 0; j < n;) {
        PiezaAS *p = i < P.n ? &P.p[i++] : NULL;
        if (!p || p->liga || p->inicio != desde + j || p->n > n - j) return false;
        for (size_t k = 0; k < p->n; k++) if (v[j + k].pieza != p->id) return false;
        p->viva = true;
        if (!pieza_forma(p, v + j, false)) return false;
        j += p->n;
    }
    return true;
}

static bool piezas_marcos(const void *datos, size_t n) {
    for (size_t i = 0; i < P.n; i++) {
        PiezaAS *p = &P.p[i];
        if (p->id >= n) return false;
        float m[4][4], t[3][4];
        memcpy(m, (const uint8_t *)datos + 80ull * p->id, sizeof m);
        for (int j = 0; j < 3; j++) for (int k = 0; k < 4; k++) {
            if (!p->liga) { t[j][k] = m[k][j]; continue; }
            // Primero a su lugar de copia y luego lo que la mueva la toma.
            double x = k == 3 ? m[3][j] : 0;
            for (int h = 0; h < 3; h++) x += (double)m[h][j] * p->liga->m[h][k];
            t[j][k] = (float)x;
        }
        if (memcmp(t, p->instancia.Transform, sizeof t)) R.pendiente = true;
        memcpy(p->instancia.Transform, t, sizeof t);
        p->instancia.InstanceID = (UINT)p->inicio;
        p->instancia.InstanceMask = 255;
    }
    return true;
}

static D3D12_GPU_VIRTUAL_ADDRESS direccion(Caja c) {
    return ID3D12Resource_GetGPUVirtualAddress((ID3D12Resource *)c.r);
}

#define AS_OPCION(x) D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_##x
static EntradaAS pieza_entrada(PiezaAS *p, D3D12_RAYTRACING_GEOMETRY_DESC *g) {
    *g = (D3D12_RAYTRACING_GEOMETRY_DESC){
        .Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES, .Flags = D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE,
        .Triangles = {.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT, .VertexCount = (UINT)(p->n * 3),
                      .VertexBuffer = {.StrideInBytes = 12}}
    };
    return (EntradaAS){
        .Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL,
        .Flags = AS_OPCION(PREFER_FAST_TRACE) | AS_OPCION(ALLOW_UPDATE) | AS_OPCION(ALLOW_COMPACTION),
        .NumDescs = 1, .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY, .pGeometryDescs = g
    };
}

// Una lectura para todas las BLAS nuevas. Se retienen los originales hasta la valla.
static bool compactar(Caja info, size_t cuantas) {
    uint64_t *tamanos = malloc(cuantas * sizeof *tamanos);
    Caja *otras = calloc(P.n, sizeof *otras);
    if (!tamanos || !otras) {
        free(tamanos); free(otras);
        // Aún están grabadas las construcciones. Ejecutarlas sin compactación.
        return g_envia();
    }
    size_t j = 0;
    for (size_t i = 0; i < P.n; i++) {
        PiezaAS *p = &P.p[i];
        if (!p->sucia || p->actualizar || p->viva) continue;
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC d = {
            .DestBuffer = direccion(info) + 8 * j++,
            .InfoType = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_COMPACTED_SIZE
        };
        D3D12_GPU_VIRTUAL_ADDRESS a = direccion(p->caja);
        ID3D12GraphicsCommandList4_EmitRaytracingAccelerationStructurePostbuildInfo(R.lista, &d, 1, &a);
    }
    // Los buffers vuelven a COMMON al acabar ExecuteCommandLists.
    bool bien = g_envia() && g_leer(&info, tamanos, cuantas * 8);
    j = 0;
    for (size_t i = 0; bien && i < P.n; i++) {
        PiezaAS *p = &P.p[i];
        if (!p->sucia || p->actualizar || p->viva) continue;
        uint64_t bytes = tamanos[j++];
        if (!bytes || alinear_as(bytes) >= p->caja.bytes || !dxr_resultado(&otras[i], bytes)) continue;
        ID3D12GraphicsCommandList4_CopyRaytracingAccelerationStructure(R.lista, direccion(otras[i]),
            direccion(p->caja), D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_COMPACT);
    }
    if (bien) {
        D3D12_RESOURCE_BARRIER b = {.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV, .UAV = {NULL}};
        ID3D12GraphicsCommandList_ResourceBarrier(G.lista, 1, &b);
        bien = g_envia();
    }
    for (size_t i = 0; i < P.n; i++) if (otras[i].r) {
        if (bien) {
            g_soltar(&P.p[i].caja);
            P.p[i].caja = otras[i];
            P.compactas++;
        } else g_soltar(&otras[i]);
    }
    free(otras);
    free(tamanos);
    return bien;
}

static bool piezas_armar(void) {
    EntradaAS mundo = {.Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL,
        .Flags = AS_OPCION(ALLOW_UPDATE), .NumDescs = (UINT)P.n, .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY};
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO b = {0};
    ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(R.disp, &mundo, &b);
    if (!b.ResultDataMaxSizeInBytes) return dxr_mano(SIN_MALLA);
    bool mover = R.mundo.r != NULL;
    if (!mover && !dxr_resultado(&R.mundo, b.ResultDataMaxSizeInBytes)) return dxr_memoria();
    uint64_t scratch = mover ? b.UpdateScratchDataSizeInBytes : b.ScratchDataSizeInBytes;
    size_t nuevas = 0, bytes = P.n * sizeof(Instancia);
    uint64_t sin_compactar = 0;
    for (size_t i = 0; i < P.n; i++) {
        PiezaAS *p = &P.p[i];
        if (!p->sucia) continue;
        D3D12_RAYTRACING_GEOMETRY_DESC g;
        EntradaAS e = pieza_entrada(p, &g);
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO a = {0};
        ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(R.disp, &e, &a);
        if (!a.ResultDataMaxSizeInBytes) return dxr_mano(SIN_MALLA);
        if (!p->actualizar) {
            // Una pieza viva se rehace en su mismo lugar si cabe.
            if (!p->viva || p->caja.bytes < alinear_as(a.ResultDataMaxSizeInBytes)) {
                g_soltar(&p->caja);
                if (!dxr_resultado(&p->caja, a.ResultDataMaxSizeInBytes)) return dxr_memoria();
            }
            p->original = p->caja.bytes;
            if (!p->viva) { sin_compactar += p->caja.bytes; nuevas++; }
        }
        uint64_t u = p->actualizar ? a.UpdateScratchDataSizeInBytes : a.ScratchDataSizeInBytes;
        if (u > scratch) scratch = u;
        bytes += p->n * sizeof(Vertices);
    }
    R.temporal = alinear_as(scratch);
    // Mientras se compactan están las dos versiones de cada malla nueva.
    if (!cabe_video(0, sin_compactar + R.temporal + bytes)) return dxr_memoria();
    Caja info = {0};
    if (nuevas && (!g_bajada(nuevas * 8) || !R.disp || !g_caja(&info, nuevas * 8) || !R.disp)) {
        g_soltar(&info);
        return R.disp ? dxr_memoria() : R.nota == SIN_MEMORIA;
    }
    ID3D12Resource *sube = reservar(bytes, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    ID3D12Resource *temp = scratch ? reservar(R.temporal, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_UNORDERED_ACCESS) : NULL;
    D3D12_RANGE nada = {0, 0};
    void *mapa = NULL;
    if (!sube || (scratch && !temp) || FAILED(ID3D12Resource_Map(sube, 0, &nada, &mapa))) {
        SUELTA(sube); SUELTA(temp); g_soltar(&info);
        return dxr_memoria();
    }
    mundo.InstanceDescs = ID3D12Resource_GetGPUVirtualAddress(sube);
    size_t pos = P.n * sizeof(Instancia);
    for (size_t i = 0; i < P.n; i++) {
        PiezaAS *p = &P.p[i];
        if (!p->sucia) continue;
        D3D12_RAYTRACING_GEOMETRY_DESC g;
        EntradaAS e = pieza_entrada(p, &g);
        if (p->actualizar) { e.Flags |= AS_OPCION(PERFORM_UPDATE); p->ajustes++; P.ajustes++; }
        else P.hechas++;
        g.Triangles.VertexBuffer.StartAddress = mundo.InstanceDescs + pos;
        memcpy((uint8_t *)mapa + pos, R.vertices + p->inicio, p->n * sizeof(Vertices));
        pos += p->n * sizeof(Vertices);
        dxr_construir(e, p->caja, temp);
    }
    bool bien = !nuevas || compactar(info, nuevas);
    g_soltar(&info);
    P.antes = P.bytes = 0;
    for (size_t i = 0; bien && i < P.n; i++) {
        PiezaAS *p = &P.p[i];
        p->sucia = false;
        P.antes += p->original;
        P.bytes += p->caja.bytes;
        p->instancia.AccelerationStructure = direccion(p->liga ? P.p[p->de].caja : p->caja);
        ((Instancia *)mapa)[i] = p->instancia;
    }
    ID3D12Resource_Unmap(sube, 0, NULL);
    if (bien && R.disp) {
        if (mover) { mundo.Flags |= AS_OPCION(PERFORM_UPDATE); P.altas++; }
        dxr_construir(mundo, R.mundo, temp);
        bien = g_envia();
    }
    SUELTA(sube); SUELTA(temp);
    if (!bien) return dxr_reintentar();
    if (!R.disp) return true;
    P.subidos += bytes;
    R.pendiente = false;
    R.veces++;
    return true;
}
#undef AS_OPCION
