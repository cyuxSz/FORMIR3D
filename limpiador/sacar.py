"""Saca de la publicación de Open Image Denoise lo que lleva el módulo: su biblioteca, el procesador, NVIDIA (CUDA) y las licencias.
Uso: python sacar.py publicacion.zip|.tar.gz carpeta"""
import os, re, sys, tarfile, zipfile

de, carpeta = sys.argv[1:]
LLEVA = re.compile(r"(lib)?(OpenImageDenoise(_core|_device_cpu|_device_cuda)?|tbb(12)?)(\.dll|\.so[.\d]*)|LICENSE\.txt|third-party-programs[\w-]*\.txt")
os.makedirs(carpeta)
puestos = {}
if de.endswith(".zip"):
    with zipfile.ZipFile(de) as z:
        for x in z.infolist():
            if not x.is_dir() and LLEVA.fullmatch(os.path.basename(x.filename)):
                puestos[os.path.basename(x.filename)] = z.read(x)
else:
    # Un paquete no guarda enlaces: cada biblioteca va con el nombre con que otra la pide.
    with tarfile.open(de) as t:
        for x in t.getmembers():
            n = os.path.basename(x.name)
            if LLEVA.fullmatch(n) and (x.issym() or x.isfile()):
                puestos[n] = t.extractfile(x).read()
    datos = {}
    for n in sorted(puestos, key=len):
        corto = re.fullmatch(r".*\.so", n)
        if not corto and puestos[n] not in datos.values():
            datos[n] = puestos[n]
    puestos = datos
for n, x in puestos.items():
    with open(os.path.join(carpeta, n), "wb") as f:
        f.write(x)
falta = [s for s in ("OpenImageDenoise.", "OpenImageDenoise_core.", "_device_cpu.", "_device_cuda.", "tbb", "LICENSE.txt") if not any(s in n for n in puestos)]
if falta:
    raise SystemExit(f"a la publicación le falta: {', '.join(falta)}")
for n, x in sorted(puestos.items()):
    print(n, len(x))
