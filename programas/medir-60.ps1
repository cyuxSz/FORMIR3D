# Windows PowerShell 5.1. Usa la ventana ya construida.
[CmdletBinding()]
param(
    [switch]$Prueba,
    [string]$Programa = (Join-Path $PSScriptRoot '..\salida\formir3d.exe')
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$reloj = [Diagnostics.Stopwatch]::StartNew()

function Mostrar-Medicion60($informe) {
    if ($informe.motivo) { Write-Output "$($informe.resultado) - $($informe.motivo)" }
    if ($informe.tramos.Count -eq 0) { return }
    $hz = if ($informe.hz) { "$($informe.hz) Hz" } else { 'Hz desconocidos' }
    $sync = if ($informe.sincronizacion_vertical) { 'VSync activa' } else { 'sin VSync' }
    Write-Output "$($informe.tarjeta) | $($informe.ancho)x$($informe.alto) | $hz | $sync"
    if ($informe.sincronizacion_vertical) {
        Write-Output 'Con VSync el monitor pone el techo (60 cuadros/s a 60 Hz). Trabajo excluye Present.'
    }
    Write-Output ('{0} piezas, {1} triangulos, {2} vueltas | RAM pico {3:N1} MiB, video {4:N1} MiB' -f
        $informe.piezas, $informe.triangulos, $informe.repeticiones,
        ($informe.memoria_pico_bytes / 1MB), ($informe.video_bytes / 1MB))
    $filas = foreach ($tramo in $informe.tramos) {
        $p = $tramo.presentacion
        [pscustomobject]@{
            Tramo = $tramo.nombre
            N = $p.cuadros
            Mediana = [math]::Round($p.mediana_ms, 3)
            P95 = [math]::Round($p.p95_ms, 3)
            P99 = [math]::Round($p.p99_ms, 6)
            Peor = [math]::Round($p.peor_ms, 3)
            Lentos = $p.lentos
            TrabajoP99 = [math]::Round($tramo.trabajo_sin_presentar.p99_ms, 3)
        }
    }
    $filas | Format-Table -AutoSize | Out-String -Width 120
    Write-Output "$($informe.resultado) | ms por cuadro, limite P99 de $($informe.limite_ms) ms en cada tramo"
}

$exe = (Get-Item -LiteralPath $Programa).FullName
$carpeta = Split-Path -Parent $exe
$archivo = if ($Prueba) { 'medir-60-prueba.json' } else { 'medir-60.json' }
$destino = Join-Path $carpeta $archivo
$temporal = Join-Path $carpeta ('medir-60-' + [guid]::NewGuid().ToString('N') + '.json')
$inicio = [Diagnostics.ProcessStartInfo]::new()
$inicio.FileName = $exe
$inicio.UseShellExecute = $false
$inicio.WorkingDirectory = $carpeta
$inicio.Arguments = '--medir-60 "' + $temporal + '"'
if ($Prueba) { $inicio.Arguments += ' --prueba' }

$fallo = $false
$proceso = [Diagnostics.Process]::Start($inicio)
try {
    $restan = [math]::Max(0L, 56000L - $reloj.ElapsedMilliseconds)
    if (!$proceso.WaitForExit([int]$restan)) { throw 'Tiempo agotado' }
    if ($proceso.ExitCode -ne 0) { throw "La ventana termino con codigo $($proceso.ExitCode)" }
    $resumen = [IO.File]::ReadAllText($temporal) | ConvertFrom-Json
    if ($resumen.prueba -ne $Prueba.IsPresent) { throw 'Modo incorrecto' }
    if ($resumen.resultado -ne 'no vale') {
        if ($resumen.software) { throw 'Tarjeta por software' }
        if ($resumen.tramos.Count -ne 5) { throw 'Faltan tramos' }
        if ($Prueba -and $resumen.resultado -ne 'prueba') { throw 'Resultado de prueba incorrecto' }
        if (!$Prueba -and $resumen.resultado -notin 'cumple', 'falla') { throw 'Resultado desconocido' }
    }
} catch {
    $fallo = $true
    $resumen = [pscustomobject]@{ resultado = 'no vale'; motivo = $_.Exception.Message; prueba = $Prueba.IsPresent; tramos = @() }
} finally {
    try {
        if (!$proceso.HasExited) {
            $proceso.Kill()
            $null = $proceso.WaitForExit(1000)
        }
    } finally {
        $proceso.Dispose()
    }
}
if ($fallo) {
    [IO.File]::WriteAllText($temporal, ($resumen | ConvertTo-Json), [Text.UTF8Encoding]::new($false))
}
Move-Item -LiteralPath $temporal -Destination $destino -Force
Mostrar-Medicion60 $resumen
Write-Output $destino
