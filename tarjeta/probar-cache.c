// Windows, sin tarjeta. Simula el estado que devuelve el controlador y su rechazo.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>

static const uint8_t dx_exponer[] = {1, 2, 3}, blob[] = {5, 6, 7, 8};
static int nuevos, aciertos, rechazos;
static bool rechazar;
static HRESULT crear(const D3D12_COMPUTE_PIPELINE_STATE_DESC *d, void **out) {
    if (d->CachedPSO.pCachedBlob) {
        assert(d->CachedPSO.CachedBlobSizeInBytes == sizeof blob);
        assert(!memcmp(d->CachedPSO.pCachedBlob, blob, sizeof blob));
        if (rechazar) { rechazos++; return E_INVALIDARG; }
        aciertos++;
    } else nuevos++;
    *out = (void *)blob;
    return S_OK;
}
#undef ID3D12Device_CreateComputePipelineState
#undef ID3D12PipelineState_GetCachedBlob
#undef ID3D10Blob_GetBufferPointer
#undef ID3D10Blob_GetBufferSize
#undef ID3D10Blob_Release
#undef IDXGIAdapter1_CheckInterfaceSupport
#define ID3D12Device_CreateComputePipelineState(dev,d,i,p) ((void)(dev), crear(d,p))
#define ID3D12PipelineState_GetCachedBlob(p,b) (*(b) = (ID3DBlob *)blob, S_OK)
#define ID3D10Blob_GetBufferPointer(b) blob
#define ID3D10Blob_GetBufferSize(b) sizeof blob
#define ID3D10Blob_Release(b) ((void)(b))
#define IDXGIAdapter1_CheckInterfaceSupport(a,i,v) ((void)(a), (v)->QuadPart = 123, S_OK)
static uint64_t ahora(void) { return GetTickCount64() * 1000; }
#include "gpu/etapas.inc"
#include "gpu/cache.inc"

static void pedir(void) {
    ID3D12PipelineState *p = NULL;
    D3D12_COMPUTE_PIPELINE_STATE_DESC d = {.CS = {dx_exponer, sizeof dx_exponer}};
    assert(crear_paso(NULL, &d, &p) == S_OK && p && !d.CachedPSO.pCachedBlob);
}

int main(void) {
    char salida[96];
    snprintf(salida, sizeof salida, "prueba-\xc3\xb1-%lu", GetCurrentProcessId());
    ft_luz_salida((const uint8_t *)salida, strlen(salida));
    wchar_t base[MAX_PATH];
    assert(MultiByteToWideChar(CP_UTF8, 0, salida, -1, base, MAX_PATH));
    assert(CreateDirectoryW(base, NULL));
    ft_etapas(1);
    pedir();
    assert(nuevos == 1 && !carpeta_valida()); // Sin versión conocida.
    DXGI_ADAPTER_DESC1 d = {.DeviceId = 99, .AdapterLuid = {4, 8}};
    identificar_equipo(NULL, &d);
    pedir();
    pedir();
    assert(nuevos == 2 && aciertos == 1);
    WIN32_FIND_DATAW info;
    wchar_t ruta[MAX_PATH];
    swprintf(ruta, MAX_PATH, L"%ls\\*.pso", directorio);
    HANDLE lista = FindFirstFileW(ruta, &info);
    assert(lista != INVALID_HANDLE_VALUE);
    FindClose(lista);
    swprintf(ruta, MAX_PATH, L"%ls\\%ls", directorio, info.cFileName);
    ClavePrograma clave = equipo;
    clave.programa = huella(dx_exponer, sizeof dx_exponer);
#define CAMBIO(campo) do { ClavePrograma otra = clave; otra.campo++; assert(!leer_estado(ruta, otra).pCachedBlob); } while (0)
    CAMBIO(formato); CAMBIO(tarjeta); CAMBIO(modelo); CAMBIO(revision);
    CAMBIO(controlador); CAMBIO(firma); CAMBIO(programa);
    rechazar = true;
    pedir();
    assert(rechazos == 1 && nuevos == 3);
    rechazar = false;
    FILE *f = _wfopen(ruta, L"r+b");
    assert(f && !fseek(f, -1, SEEK_END) && fputc(0, f) == 0 && !fclose(f));
    pedir();
    assert(nuevos == 4 && aciertos == 1);
    CabeceraPrograma enorme = {clave, MAX_ESTADO + 1, 0};
    f = _wfopen(ruta, L"wb");
    assert(f && fwrite(&enorme, sizeof enorme, 1, f) == 1 && !fclose(f));
    assert(!leer_estado(ruta, clave).pCachedBlob);
    f = _wfopen(ruta, L"wb");
    assert(f && !fclose(f));
    assert(SetFileAttributesW(ruta, FILE_ATTRIBUTE_READONLY));
    pedir();
    assert(nuevos == 5 && !leer_estado(ruta, clave).pCachedBlob);
    assert(SetFileAttributesW(ruta, FILE_ATTRIBUTE_NORMAL));
    pedir();
    pedir();
    assert(nuevos == 6 && aciertos == 2);
    assert(etapas.aciertos == 2 && etapas.rechazos == 1 && etapas.guardados == 4);
    assert(DeleteFileW(ruta) && RemoveDirectoryW(directorio) && RemoveDirectoryW(base));
    puts("Correctos: identidad, acierto, rechazo, datos rotos, solo lectura y recuperacion.");
}
