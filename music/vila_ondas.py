"""Vila-arena: MIDI metal no clima de FPS 90s. Riffs originais."""

import pretty_midi

from engine.musica import (
    adicionar_acorde,
    exportar_ogg,
    segundos_por_beat,
    segundos_por_compasso,
)

BPM = 210
BEAT = segundos_por_beat(BPM)
COMPASSO = segundos_por_compasso(BPM)
C = BEAT / 2
S = BEAT / 4
T = BEAT / 8

KICK, SNARE, HH, HH_OPEN, CRASH, RIDE, TOM, FLOOR = 36, 38, 42, 46, 49, 51, 45, 41

E2, G2, A2, Bb2, B2, C3, D3 = 40, 43, 45, 46, 47, 48, 50
E3, G3, A3, Bb3, C4, D4, E4 = 52, 55, 57, 58, 60, 62, 64


def n(inst, pitch, inicio, duracao, velocity=90):
    inst.notes.append(
        pretty_midi.Note(
            velocity=max(1, min(127, velocity)),
            pitch=pitch,
            start=inicio,
            end=inicio + duracao * 0.82,
        )
    )


def groove(bateria, inicio, denso=False):
    hat = RIDE if denso else HH
    for i in range(8):
        n(bateria, hat, inicio + i * C, T, velocity=(84 if denso else 70) if i % 2 == 0 else 50)
    n(bateria, KICK, inicio, S, velocity=120)
    n(bateria, KICK, inicio + S, T, velocity=96)
    n(bateria, KICK, inicio + C, S, velocity=108)
    n(bateria, SNARE, inicio + BEAT, C, velocity=116)
    n(bateria, KICK, inicio + BEAT * 2, S, velocity=118)
    n(bateria, KICK, inicio + BEAT * 2 + S, T, velocity=90)
    n(bateria, KICK, inicio + BEAT * 2.5, S, velocity=100)
    n(bateria, SNARE, inicio + BEAT * 3, C, velocity=114)
    if denso:
        n(bateria, SNARE, inicio + BEAT * 1.75, T, velocity=72)
        n(bateria, SNARE, inicio + BEAT * 3.75, T, velocity=78)


def groove_break(bateria, inicio):
    n(bateria, KICK, inicio, C, velocity=118)
    n(bateria, KICK, inicio + C, S, velocity=92)
    n(bateria, SNARE, inicio + BEAT, C, velocity=110)
    n(bateria, KICK, inicio + BEAT * 2, C, velocity=114)
    n(bateria, SNARE, inicio + BEAT * 3, C, velocity=108)
    n(bateria, HH_OPEN, inicio + BEAT * 3.5, C, velocity=70)


def fill(bateria, inicio):
    for i, p in enumerate((FLOOR, FLOOR, TOM, TOM, SNARE, SNARE, SNARE, CRASH)):
        n(bateria, p, inicio + i * S, S, velocity=80 + i * 5)
    n(bateria, KICK, inicio + BEAT * 2, C, velocity=122)


def baixo_galope(bass, root, inicio, extra=False):
    hits = [
        (0, S, 114),
        (S, T, 96),
        (C, S, 108),
        (BEAT, C, 100),
        (BEAT * 2, S, 112),
        (BEAT * 2 + S, T, 92),
        (BEAT * 2.5, S, 104),
        (BEAT * 3, C, 108),
    ]
    for off, dur, vel in hits:
        pitch = root + 7 if extra and off >= BEAT * 3 else root
        n(bass, pitch, inicio + off, dur, velocity=vel)


def guitar_mute(gtr, root, inicio):
    seq = (
        (0, 0, S),
        (0, S, T),
        (0, C, S),
        (3, BEAT, S),
        (0, BEAT + C, S),
        (0, BEAT * 2, S),
        (0, BEAT * 2 + S, T),
        (5, BEAT * 2.5, S),
        (3, BEAT * 3, S),
        (0, BEAT * 3.5, S),
    )
    for rel, off, dur in seq:
        pitch = root + 12 + rel
        adicionar_acorde(gtr, [pitch, pitch + 7], inicio + off, dur * 0.7, velocity=98 if off == 0 else 84)


def guitar_open(gtr, root, inicio):
    adicionar_acorde(gtr, [root + 12, root + 19], inicio, BEAT * 1.6, velocity=108)
    adicionar_acorde(gtr, [root + 15, root + 22], inicio + BEAT * 2, C, velocity=96)
    adicionar_acorde(gtr, [root + 12, root + 19], inicio + BEAT * 2.5, C, velocity=100)
    adicionar_acorde(gtr, [root + 10, root + 17], inicio + BEAT * 3, BEAT, velocity=104)


def riff_principal(gtr, inicio, oitava=0):
    pitches = [
        E3, E3, G3, E3, A3, G3, E3, D3,
        E3, E3, G3, A3, Bb3, A3, G3, E3,
    ]
    t = inicio
    for i, p in enumerate(pitches):
        n(gtr, p + oitava, t, S if i % 4 != 3 else C * 0.7, velocity=102 if i % 4 == 0 else 86)
        t += S


def riff_subida(gtr, inicio, bar):
    frases = [
        [G3, G3, A3, G3, Bb3, A3, G3, E3, A3, A3, C4, A3, D4, C4, A3, G3],
        [E3, E3, G3, A3, Bb3, C4, Bb3, A3, E3, G3, A3, G3, E3, D3, C3, D3],
    ]
    pitches = frases[bar % 2]
    t = inicio
    for i, p in enumerate(pitches):
        n(gtr, p, t, S * 0.85, velocity=104 if i % 8 == 0 else 88)
        t += S


def lead_frase(lead, inicio, qual, bar):
    frases = {
        "corte": [
            [76, None, 79, 76, 81, None, 79, 76],
            [74, 76, 79, None, 76, None, None, None],
            [81, 79, 76, 74, 76, 79, None, None],
            [71, None, 74, None, 76, None, 67, None],
        ],
        "grito": [
            [88, 86, 83, 81, 79, 76, 74, 76],
            [81, None, 83, 86, 88, None, 86, None],
            [91, 88, 86, 83, 81, 79, 76, 74],
            [76, 79, 81, 83, 86, 83, 81, 76],
            [88, 88, 86, 83, 81, None, 79, None],
            [76, 74, 71, 74, 76, 79, 81, 83],
            [86, 83, 81, 79, 76, 74, 71, 67],
            [64, None, 67, None, 71, None, 76, None],
        ],
        "ponte": [
            [79, 81, 83, 86, 83, 81, 79, 76],
            [74, None, 76, None, 79, 81, None, None],
            [83, 86, 88, 86, 83, 81, 79, 76],
            [71, 74, 76, 79, 76, 74, 71, 67],
        ],
    }
    seq = frases[qual]
    linha = seq[bar % len(seq)]
    vel = {"corte": 100, "grito": 114, "ponte": 104}[qual]
    for i, pitch in enumerate(linha):
        if pitch is None:
            continue
        n(lead, pitch, inicio + i * C, C * 0.9, velocity=vel)


def secao(insts, t, compassos, nome):
    dist, over, bass, lead, strings, bateria = insts
    for i in range(compassos):
        root = E2
        if nome == "ponte":
            root = [C3, G2, D3, E2, C3, A2, B2, E2][i % 8]
        elif nome == "break":
            root = E2 if i % 2 == 0 else D3 - 12

        if nome == "break":
            groove_break(bateria, t)
            if i == 0:
                n(bateria, CRASH, t, BEAT, velocity=108)
        else:
            groove(bateria, t, denso=nome in ("grito", "final"))
            if i == 0:
                n(bateria, CRASH, t, BEAT, velocity=118)

        baixo_galope(bass, root, t, extra=nome in ("grito", "final"))

        if nome == "intro":
            guitar_mute(dist, root, t)
        elif nome == "corte":
            guitar_mute(dist, root, t)
            riff_principal(over, t)
        elif nome == "grito":
            guitar_open(dist, root, t)
            riff_principal(over, t, oitava=12)
            lead_frase(lead, t, "grito", i)
            adicionar_acorde(strings, [root + 12, root + 19, root + 24], t, COMPASSO * 0.95, velocity=28)
        elif nome == "ponte":
            guitar_mute(dist, root, t)
            riff_subida(over, t, i)
            lead_frase(lead, t, "ponte", i)
        elif nome == "break":
            guitar_mute(dist, root, t)
        elif nome == "final":
            guitar_open(dist, root, t)
            riff_principal(over, t, oitava=12)
            lead_frase(lead, t, "grito", i)
            adicionar_acorde(strings, [root + 12, root + 19, root + 24], t, COMPASSO * 0.95, velocity=34)
            if i == compassos - 1:
                fill(bateria, t)

        if nome == "corte":
            lead_frase(lead, t, "corte", i)

        t += COMPASSO
    return t


def gerar():
    midi = pretty_midi.PrettyMIDI(initial_tempo=BPM)
    dist = pretty_midi.Instrument(program=30)
    over = pretty_midi.Instrument(program=29)
    bass = pretty_midi.Instrument(program=34)
    lead = pretty_midi.Instrument(program=80)
    strings = pretty_midi.Instrument(program=48)
    bateria = pretty_midi.Instrument(program=0, is_drum=True)
    insts = (dist, over, bass, lead, strings, bateria)

    t = 0.0
    t = secao(insts, t, 4, "intro")
    t = secao(insts, t, 8, "corte")
    t = secao(insts, t, 8, "grito")
    t = secao(insts, t, 8, "ponte")
    t = secao(insts, t, 4, "break")
    t = secao(insts, t, 8, "final")

    n(bateria, CRASH, t - C, BEAT, velocity=110)

    midi.instruments.extend([dist, over, bass, lead, strings, bateria])
    exportar_ogg(midi, "vila_ondas.ogg")


if __name__ == "__main__":
    gerar()
