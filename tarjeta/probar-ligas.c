// Las copias que comparten malla en la tarjeta, con un Direct3D de mentira: gcc -std=gnu17 tarjeta/probar-ligas.c -lm -o probar-ligas
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
typedef unsigned UINT; typedef uint64_t D3D12_GPU_VIRTUAL_ADDRESS;
typedef struct { uint64_t dir; void *mem; } ID3D12Resource;
typedef struct { ID3D12Resource *r; uint64_t bytes; } Caja;
typedef struct { float p[3], b[3], c[3]; } Vertices;
enum {SIN_MALLA=5,SIN_MEMORIA=3};
typedef struct { float Transform[3][4]; UINT InstanceID:24, InstanceMask:8, x:24, Flags:8; uint64_t AccelerationStructure; } D3D12_RAYTRACING_INSTANCE_DESC;
typedef struct { int Type, Flags; struct { int VertexFormat; UINT VertexCount; struct { uint64_t StartAddress, StrideInBytes; } VertexBuffer; } Triangles; } D3D12_RAYTRACING_GEOMETRY_DESC;
typedef struct { int Type, Flags; UINT NumDescs; int DescsLayout; union { uint64_t InstanceDescs; const D3D12_RAYTRACING_GEOMETRY_DESC *pGeometryDescs; }; } D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS;
typedef struct { uint64_t ResultDataMaxSizeInBytes, ScratchDataSizeInBytes, UpdateScratchDataSizeInBytes; } D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO;
typedef struct { uint64_t DestBuffer; int InfoType; } D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_DESC;
typedef struct { int Type; struct { void *p; } UAV; } D3D12_RESOURCE_BARRIER;
typedef struct { uint64_t a, b; } D3D12_RANGE;
enum { D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES, D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE, DXGI_FORMAT_R32G32B32_FLOAT, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL=10, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL, D3D12_ELEMENTS_LAYOUT_ARRAY, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_POSTBUILD_INFO_COMPACTED_SIZE, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_COPY_MODE_COMPACT, D3D12_RESOURCE_BARRIER_TYPE_UAV, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_UNORDERED_ACCESS };
#define D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE 1
#define D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE 2
#define D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_COMPACTION 4
#define D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE 8
static struct { int *disp; int lista; Caja malla, mundo; Vertices *vertices; size_t n; bool pendiente; uint64_t veces, temporal; unsigned nota; } R;
static struct { int lista; } G;
static uint64_t sigue = 4096; static int blas, tlas; static D3D12_RAYTRACING_INSTANCE_DESC vistas[16];
static ID3D12Resource *reservar(uint64_t n, int a, int b) { (void)a;(void)b; ID3D12Resource *r = malloc(sizeof *r); r->mem = malloc(n); r->dir = sigue; sigue += n + 4096; return r; }
static ID3D12Resource *ultimo;
static void g_soltar(Caja *c) { if (c->r) { free(c->r->mem); free(c->r); } *c = (Caja){0}; }
static uint64_t alinear_as(uint64_t b) { return (b + 255) / 256 * 256; }
static bool dxr_resultado(Caja *c, uint64_t b) { c->r = reservar(b, 0, 0); c->bytes = alinear_as(b); return true; }
static bool dxr_mano(unsigned x) { (void)x; return true; } static bool dxr_memoria(void) { return false; } static bool dxr_reintentar(void) { return false; }
static bool g_envia(void) { return true; } static bool g_bajada(uint64_t n) { (void)n; return true; } static bool cabe_video(uint64_t a, uint64_t b) { (void)a; (void)b; return true; }
static bool g_caja(Caja *c, uint64_t b) { return dxr_resultado(c, b); }
static bool g_leer(Caja *c, void *d, size_t n) { (void)c; for (size_t i = 0; i < n / 8; i++) ((uint64_t *)d)[i] = 64; return true; }
static uint64_t ID3D12Resource_GetGPUVirtualAddress(ID3D12Resource *r) { return r->dir; }
static int ID3D12Resource_Map(ID3D12Resource *r, int a, D3D12_RANGE *n, void **p) { (void)a; (void)n; ultimo = r; *p = r->mem; return 0; }
#define ID3D12Resource_Unmap(a,b,c) (void)(a)
#define FAILED(x) ((x) < 0)
#define SUELTA(x) do { if (x) { free((x)->mem); free(x); } (x) = NULL; } while (0)
#define ID3D12GraphicsCommandList4_EmitRaytracingAccelerationStructurePostbuildInfo(a,b,c,d) (void)(b)
#define ID3D12GraphicsCommandList4_CopyRaytracingAccelerationStructure(a,b,c,d) (void)(b)
#define ID3D12GraphicsCommandList_ResourceBarrier(a,b,c) (void)(c)
#define ID3D12Device5_GetRaytracingAccelerationStructurePrebuildInfo(d,e,i) (*(i) = (D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO){1000, 100, 50})
static void dxr_construir(D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS e, Caja c, ID3D12Resource *t) { (void)t; (void)c; if (e.Type == D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL) { tlas++; memcpy(vistas, ultimo->mem, e.NumDescs * sizeof *vistas); } else blas++; }
static void piezas_soltar(void);
#include "gpu/piezas.inc"
#define E(x) do { if (!(x)) { printf("FALLA %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main(void) {
    int d = 1; R.disp = &d;
    // 0 y 2 sueltas, 1 copia de 0 girada 90 grados y corrida; 5 copia de 0 pero con otro tamaño de lista.
    Local v[6] = {0};
    uint32_t de[6] = {0, 0, 1, 1, 2, 5};
    for (int i = 0; i < 6; i++) { v[i].pieza = de[i]; for (int k = 0; k < 3; k++) { v[i].v.p[k] = i + k; v[i].v.b[k] = i * k + 1; v[i].v.c[k] = 3 - i * k; } }
    Liga l[2] = {{1, 0, {{0, -1, 0, 10}, {1, 0, 0, 20}, {0, 0, 1, 30}}}, {5, 0, {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}}};
    uint8_t marcos[6 * 80] = {0};
    for (int i = 0; i < 6; i++) { float m[4][4] = {{1}, {0, 1}, {0, 0, 1}, {0, 0, 0}}; if (i == 1) { m[3][0] = 5; } memcpy(marcos + 80 * i, m, sizeof m); }
    ligas_poner(l, 2);
    E(piezas_locales(v, 6) && P.n == 4 && P.p[1].liga && P.p[1].de == 0 && !P.p[3].liga);
    E(piezas_marcos(marcos, 6) && piezas_armar() && blas == 3 && tlas == 1);
    E(vistas[1].AccelerationStructure == vistas[0].AccelerationStructure && vistas[2].AccelerationStructure != vistas[0].AccelerationStructure);
    E(vistas[1].InstanceID == 2 && vistas[1].Transform[0][1] == -1 && vistas[1].Transform[0][3] == 15 && vistas[1].Transform[1][0] == 1 && vistas[1].Transform[2][3] == 30);
    // Lo mismo otra vez no rehace nada; cambiar la copia suelta se rechaza y la original sí cambia.
    ligas_poner(l, 2);
    R.pendiente = false;
    E(piezas_locales(v, 6) && piezas_marcos(marcos, 6) && !R.pendiente);
    E(!piezas_cambiar(2, v + 2, 2));
    // Mover la copia solo cambia su lugar.
    float x = 7; memcpy(marcos + 80 + 48, &x, 4);
    E(piezas_marcos(marcos, 6) && R.pendiente && piezas_armar() && blas == 3 && tlas == 2 && vistas[1].Transform[0][3] == 17);
    // Sin ligas cada una arma la suya.
    ligas_poner(NULL, 0);
    E(piezas_locales(v, 6) && !P.p[1].liga && piezas_marcos(marcos, 6) && piezas_armar() && blas == 7);
    piezas_soltar(); ligas_soltar(); g_soltar(&R.mundo); free(R.vertices);
    puts("bien"); return 0;
}
