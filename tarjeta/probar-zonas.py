"""Modelo de brillo escalar, con verdad analítica y dos series independientes.
Uso: python tarjeta/probar-zonas.py (NumPy). No requiere tarjeta ni ejecutable.
"""
import numpy as np

LADO, TOPE, RUIDO = 16, 512, 0.015
Y, X = np.indices((8 * LADO, 12 * LADO))
FORMA = (8, 12)
BASE = 0.06 + X * 0.0004


def revelar(x):
    p = np.maximum(x, 0) ** 1.2
    v = p / (p + 0.18**1.2 * (0.82 / 0.18))
    return np.where(v <= 0.0031308, 12.92 * v, 1.055 * v ** (1 / 2.4) - 0.055)


def zonas(x):
    return x.reshape(8, LADO, 12, LADO).transpose(0, 2, 1, 3)


def puntos(z):
    return z[Y // LADO, X // LADO]


def vecinas(racha):
    borde = np.pad(racha, 1, constant_values=2)
    return np.lib.stride_tricks.sliding_window_view(borde, (3, 3)).min(axis=(-2, -1))


def simular(p, fuerza, semilla, previo=None, potencial=0):
    # Cada camino suma BASE y, con probabilidad p, una contribución de fuerza conocida.
    a, b, uniforme = map(np.random.default_rng, np.random.SeedSequence(semilla).spawn(3))
    if previo is None:
        previo = np.zeros(FORMA)
    activas = np.ones(FORMA, bool)
    racha = np.zeros(FORMA, int)
    cuenta = np.zeros(FORMA, int)
    memoria = np.zeros(FORMA)
    ha = np.zeros_like(X)
    hb = np.zeros_like(X)
    # Se precomputan los bloques para que dos estrategias vean los mismos caminos.
    bloques = [(a.binomial(k, p), b.binomial(k, p)) for k in (16, 16, 32, 64, 128)]
    van, evaluar = 0, True
    for da, db in bloques:
        toca = max(32, van)
        ha += da * puntos(activas)
        hb += db * puntos(activas)
        cuenta[activas] += toca
        van += toca
        if van == TOPE or not activas.any():
            break
        if not evaluar:
            continue
        luz = BASE * van + fuerza * (ha + hb)
        pico = BASE + fuerza * (ha + hb > 0)
        pico = np.maximum(pico, potencial)
        delta = abs(revelar(BASE + 2 * fuerza * ha / van) - revelar(BASE + 2 * fuerza * hb / van)) / 2
        rms = np.sqrt(zonas(delta**2).mean(axis=(2, 3)))
        raro = np.where((pico > 8 * luz / van) & (pico > 0.001 * van), 8 * pico / luz, 0)
        error = np.maximum(np.maximum(rms, zonas(delta).max(axis=(2, 3)) / 6) / RUIDO,
                           zonas(raro).max(axis=(2, 3)))
        memoria[activas] = np.maximum(memoria[activas], np.minimum(error[activas], 4) * np.sqrt(van))
        pasa = np.maximum(error, 0.5 * error + 0.5 * previo / np.sqrt(van)) <= 1
        racha[activas] = ((racha + 1) * pasa)[activas]
        borde = vecinas(racha)
        activas &= borde < 2
        toca = min(van, TOPE - van)
        candidatas = np.count_nonzero(activas & (borde >= 1))
        ahorro = candidatas * LADO**2 * (TOPE - van - toca) * 17940000 / (2073600 * 512)
        if ahorro <= 500 + X.size * 0.001:
            evaluar = False

    n = puntos(cuenta)
    verdad = revelar(BASE + fuerza * p)
    diferencia = revelar(BASE + fuerza * (ha + hb) / n) - verdad
    todos = sum(da + db for da, db in bloques)
    lleno = revelar(BASE + fuerza * todos / TOPE) - verdad
    igual = round(n.mean())
    parejo = revelar(BASE + fuerza * uniforme.binomial(igual, p) / igual) - verdad
    rmse = lambda d: np.sqrt(np.mean(d**2))
    return (n.mean(), rmse(diferencia), rmse(lleno), rmse(parejo), diferencia.mean(),
            abs(diferencia).max()), cuenta, np.maximum(memoria, 0.75 * previo + 0.25 * memoria)


def probar():
    foco = (X - 96)**2 + (Y - 64)**2
    casos = {
        "lisa": (0 * X, 0),
        "sombra": (0.45 * (foco < 24**2), 0.8),
        "caustica": (0.02 * (abs(Y - 60 - 5 * np.sin(X / 10)) < 1.5), 8),
        "reflejo": (0.04 * (foco < 2), 5),
        "sin pista": (0.002 * (foco == 0), 60),
        "tapada": (0.002 * (foco == 0), 60),
        "extendido": (0.25 + 0 * X, 1.5),
        "suave": (0.4 + 0 * X, 0.06),
    }
    print("Caso       muestras   RMSE zonas   RMSE 512   RMSE parejo*    sesgo    pico")
    for nombre, escena in casos.items():
        potencial = np.where(foco == 0, 60, 0) if nombre == "tapada" else 0
        filas = [simular(*escena, i, potencial=potencial)[0] for i in range(20)]
        media = np.mean(filas, axis=0)
        print(f"{nombre:10} {media[0]:8.2f}", *(f"{v:11.7f}" for v in media[1:]))
        if nombre == "sombra":
            assert media[0] < TOPE / 2 and media[1] < 0.8 * media[3]
            assert abs(media[4]) < 0.001
        if nombre == "lisa":
            assert media[0] == 64 and media[1] == 0
        if nombre == "extendido":
            assert media[0] == TOPE
        if nombre == "tapada":
            assert media[1] == media[2]
        if nombre in ("suave", "sin pista"):
            assert media[1] > media[2]
    print("* Al mismo gasto medio redondeado. Promedio de 20 semillas, escala 0 a 1.")
    racha = np.full(FORMA, 2)
    racha[0, 0] = 1
    assert (vecinas(racha) < 2).sum() == 4
    _, mapa, memoria = simular(*casos["sombra"], 17)
    assert np.array_equal(mapa, simular(*casos["sombra"], 17)[1])
    assert np.all(simular(*casos["sombra"], 17, memoria)[1] >= mapa)
    # Plano quieto junto al límite, con semillas distintas entre cuadros.
    historial = None
    serie = []
    for i in range(12):
        p = 0.4 + X * 0.0
        _, solo, _ = simular(p, 0.12, i)
        _, con, historial = simular(p, 0.12, i, historial)
        serie.append([solo, con])
    salto = np.abs(np.diff(serie, axis=0)).mean(axis=(0, 2, 3))
    gasto = np.mean(serie, axis=(0, 2, 3))
    print("Salto medio sin y con memoria", salto, "muestras medias", gasto)
    assert salto[1] < salto[0] and gasto[1] < 1.1 * gasto[0]
    assert 3.6 < 17.94 * (512 - 408) / 512 < 3.7


if __name__ == "__main__":
    probar()
