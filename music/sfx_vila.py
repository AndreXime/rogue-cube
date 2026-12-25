"""SFXs da vila-arena: tiro, golpe, dano, compra, espada."""

from engine.sfx import (
    dente_de_serra,
    envelope_adsr,
    exportar_ogg,
    misturar,
    quadrada,
    rampa_frequencia,
    ruido_branco,
    seno,
)


def _atrasar(audio, segundos):
    silencio = ruido_branco(segundos, amplitude=0.0)
    return misturar(silencio, audio, pico=0.95)


def shot():
    bang = ruido_branco(0.09, amplitude=0.8)
    bang = envelope_adsr(bang, attack=0.001, decay=0.02, sustain=0.18, release=0.05)
    body = seno(rampa_frequencia(280, 70, 0.12), 0.12, amplitude=0.5)
    body = envelope_adsr(body, attack=0.001, decay=0.03, sustain=0.25, release=0.07)
    shell = quadrada(rampa_frequencia(1800, 400, 0.05), 0.05, amplitude=0.18)
    shell = envelope_adsr(shell, attack=0.001, decay=0.012, sustain=0.15, release=0.03)
    shell = _atrasar(shell, 0.03)
    return misturar(bang, body, shell)


def hit():
    body = seno(rampa_frequencia(180, 55, 0.12), 0.12, amplitude=0.55)
    body = envelope_adsr(body, attack=0.002, decay=0.04, sustain=0.25, release=0.07)
    crack = ruido_branco(0.06, amplitude=0.85)
    crack = envelope_adsr(crack, attack=0.001, decay=0.02, sustain=0.15, release=0.03)
    thud = dente_de_serra(rampa_frequencia(90, 40, 0.1), 0.1, amplitude=0.28)
    thud = envelope_adsr(thud, attack=0.001, decay=0.03, sustain=0.2, release=0.05)
    return misturar(body, crack, thud)


def hurt():
    grit = seno(rampa_frequencia(320, 140, 0.18), 0.18, amplitude=0.4)
    grit = envelope_adsr(grit, attack=0.005, decay=0.05, sustain=0.4, release=0.1)
    noise = ruido_branco(0.14, amplitude=0.35)
    noise = envelope_adsr(noise, attack=0.002, decay=0.04, sustain=0.3, release=0.08)
    return misturar(grit, noise)


def buy():
    a = seno(880, 0.08, amplitude=0.35)
    a = envelope_adsr(a, attack=0.002, decay=0.02, sustain=0.4, release=0.05)
    b = seno(1320, 0.12, amplitude=0.28)
    b = envelope_adsr(b, attack=0.002, decay=0.03, sustain=0.35, release=0.07)
    b = _atrasar(b, 0.07)
    c = quadrada(1760, 0.08, amplitude=0.12)
    c = envelope_adsr(c, attack=0.001, decay=0.02, sustain=0.2, release=0.04)
    c = _atrasar(c, 0.12)
    return misturar(a, b, c)


def swing():
    whoosh = ruido_branco(0.22, amplitude=0.7)
    whoosh = envelope_adsr(whoosh, attack=0.03, decay=0.05, sustain=0.45, release=0.12)
    corte = seno(rampa_frequencia(1400, 200, 0.18), 0.18, amplitude=0.3)
    corte = envelope_adsr(corte, attack=0.012, decay=0.04, sustain=0.28, release=0.1)
    return misturar(whoosh, corte)


def gerar():
    exportar_ogg(shot(), "shot.ogg")
    exportar_ogg(hit(), "hit.ogg")
    exportar_ogg(hurt(), "hurt.ogg")
    exportar_ogg(buy(), "buy.ogg")
    exportar_ogg(swing(), "swing.ogg")


if __name__ == "__main__":
    gerar()
