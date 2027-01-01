// Un estado de cómputo por programa, en la misma .mallas que usa el rodaje.
// Los nombres de archivo son internos. Sin ruta, versión del controlador o
// permiso para escribir, se sigue usando el programa incluido en el ejecutable.
#include <wchar.h>
#define MAX_ESTADO (32u << 20)
typedef struct {
    uint64_t formato, tarjeta, modelo, revision, controlador, firma, programa;
} ClavePrograma;
typedef struct { ClavePrograma clave; uint64_t bytes, suma; } CabeceraPrograma;
static wchar_t directorio[MAX_PATH];
static ClavePrograma equipo;

void ft_luz_salida(const uint8_t *ruta, size_t n) {
    directorio[0] = 0;
    if (!n || n > 4 * MAX_PATH || memchr(ruta, 0, n)) return;
    int fin = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)ruta, (int)n, directorio, MAX_PATH - 64);
    if (!fin) { directorio[0] = 0; return; }
    wcscpy(directorio + fin, L"\\.mallas");
}

// Suma de comprobación de los bytes de DXIL o del estado opaco del controlador.
static uint64_t huella(const void *datos, size_t n) {
    const uint8_t *p = datos;
    uint64_t h = UINT64_C(14695981039346656037) ^ n;
    while (n >= 8) {
        uint64_t x;
        memcpy(&x, p, 8);
        h = (h ^ x) * UINT64_C(1099511628211);
        h = (h << 27) | (h >> 37);
        p += 8; n -= 8;
    }
    while (n--) h = (h ^ *p++) * UINT64_C(1099511628211);
    return h;
}
static void identificar_equipo(IDXGIAdapter1 *a, const DXGI_ADAPTER_DESC1 *d) {
    LARGE_INTEGER version = {0};
    equipo = (ClavePrograma){0};
    if (!directorio[0] || FAILED(IDXGIAdapter1_CheckInterfaceSupport(a, &IID_IDXGIDevice, &version)) || !version.QuadPart) return;
    equipo = (ClavePrograma){
        .formato = UINT64_C(0x464d50534f000001),
        // El LUID cambia en cada arranque de Windows: el modelo y el controlador bastan, y el controlador valida su copia.
        .tarjeta = d->DedicatedVideoMemory,
        .modelo = ((uint64_t)d->VendorId << 32) | d->DeviceId,
        .revision = ((uint64_t)d->SubSysId << 32) | d->Revision,
        .controlador = (uint64_t)version.QuadPart,
        .firma = huella(dx_exponer, sizeof dx_exponer)
    };
}
static bool carpeta_valida(void) {
    DWORD a = GetFileAttributesW(directorio);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
}
static D3D12_CACHED_PIPELINE_STATE leer_estado(const wchar_t *ruta, ClavePrograma clave) {
    D3D12_CACHED_PIPELINE_STATE estado = {0};
    if (!carpeta_valida()) return estado;
    HANDLE f = CreateFileW(ruta, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (f == INVALID_HANDLE_VALUE) return estado;
    CabeceraPrograma h;
    LARGE_INTEGER total;
    DWORD leidos;
    if (GetFileSizeEx(f, &total) && ReadFile(f, &h, sizeof h, &leidos, NULL) && leidos == sizeof h &&
        !memcmp(&clave, &h.clave, sizeof clave) && h.bytes && h.bytes <= MAX_ESTADO &&
        (uint64_t)total.QuadPart == sizeof h + h.bytes) {
        void *datos = malloc((size_t)h.bytes);
        if (datos && ReadFile(f, datos, (DWORD)h.bytes, &leidos, NULL) && leidos == h.bytes &&
            h.suma == huella(datos, leidos)) estado = (D3D12_CACHED_PIPELINE_STATE){datos, leidos};
        else free(datos);
    }
    CloseHandle(f);
    return estado;
}
static void guardar_estado(const wchar_t *ruta, ClavePrograma clave, const void *datos, size_t n) {
    if (!datos || !n || n > MAX_ESTADO) return;
    CreateDirectoryW(directorio, NULL);
    if (!carpeta_valida()) return;
    wchar_t tmp[MAX_PATH];
    swprintf(tmp, MAX_PATH, L"%ls.%lu.tmp", ruta, GetCurrentProcessId());
    HANDLE f = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    CabeceraPrograma h = {clave, n, huella(datos, n)};
    DWORD escritos;
    bool bien = WriteFile(f, &h, sizeof h, &escritos, NULL) && escritos == sizeof h &&
                WriteFile(f, datos, (DWORD)n, &escritos, NULL) && escritos == n;
    if (!CloseHandle(f) || !bien || !MoveFileExW(tmp, ruta, MOVEFILE_REPLACE_EXISTING)) DeleteFileW(tmp);
    else if (etapas.activa) etapas.guardados++;
}

// Si el controlador rechaza la copia, repetir sin ella antes de informar un fallo.
static HRESULT crear_paso(ID3D12Device *disp, D3D12_COMPUTE_PIPELINE_STATE_DESC *d, ID3D12PipelineState **paso) {
    ClavePrograma clave = equipo;
    wchar_t ruta[MAX_PATH];
    bool usar = directorio[0] && clave.controlador;
    if (usar) {
        clave.programa = huella(d->CS.pShaderBytecode, d->CS.BytecodeLength);
        swprintf(ruta, MAX_PATH, L"%ls\\luz-%016llx.pso", directorio, (unsigned long long)clave.programa);
        d->CachedPSO = leer_estado(ruta, clave);
        if (d->CachedPSO.pCachedBlob) {
            HRESULT hr = ID3D12Device_CreateComputePipelineState(disp, d, &IID_ID3D12PipelineState, (void **)paso);
            free((void *)d->CachedPSO.pCachedBlob);
            d->CachedPSO = (D3D12_CACHED_PIPELINE_STATE){0};
            if (SUCCEEDED(hr)) {
                if (etapas.activa) etapas.aciertos++;
                return hr;
            }
            if (etapas.activa) etapas.rechazos++;
        }
    }
    HRESULT hr = ID3D12Device_CreateComputePipelineState(disp, d, &IID_ID3D12PipelineState, (void **)paso);
    if (usar && SUCCEEDED(hr)) {
        ID3DBlob *b = NULL;
        if (SUCCEEDED(ID3D12PipelineState_GetCachedBlob(*paso, &b)) && b) {
            guardar_estado(ruta, clave, ID3D10Blob_GetBufferPointer(b), ID3D10Blob_GetBufferSize(b));
            ID3D10Blob_Release(b);
        }
    }
    return hr;
}
