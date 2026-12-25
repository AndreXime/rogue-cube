# RogueCube

FPS de sobrevivência em ondas, numa vila feita de blocos. O jogador anda em primeira pessoa, mata zumbis, junta moedas e gasta na loja entre as ondas. Morrer reinicia a run.

[Screenshots](screenshots/README.md)

## Requisitos

- Linux com servidor X11 (XWayland também serve)
- Compilador C++17 (`g++`)
- Vulkan e X11
- Áudio: `pw-play`, `paplay` ou `aplay`
- Rede na primeira compilação, para baixar o `glslang` se ainda não estiver em `tools/bin/`

## Compilar e jogar

```bash
make
./mine
```

Para compilar e abrir direto:

```bash
make run
```

Testes da lógica:

```bash
make test
```

## Controles

| Ação | Tecla |
| --- | --- |
| Andar | WASD |
| Olhar | Mouse |
| Pular | Espaço |
| Correr | Ctrl esquerdo |
| Atacar / atirar | Clique esquerdo |
| Recarregar | R |
| Trocar item | 1 a 7 ou scroll |
| Pausar | Esc |

Na loja, `W`/`S` escolhe o item, `Enter` compra ou segue para a próxima onda.

A pistola fica no 1 e a espada no 2. Escopeta, lança, bomba, martelo e besta entram no hotbar depois da compra.

## Partida

Cada onda solta zumbis pelos portões da arena. O ciclo do dia muda o céu: nascer do sol, meio-dia, fim de tarde, noite e madrugada. A cada cinco ondas aparece um chefe.

Tipos de zumbi entram aos poucos: corredor, bruto, cuspidor, bomba, escudo, salto, armadura, divisão, curandeiro, piscar, agarrar e rastejante.

Entre as ondas a loja vende armas, upgrades e perks. A fogueira no centro cura quem fica perto.

Áudio em uso: arquivos WAV PCM 16-bit mono em `assets/audio/`.

## Estrutura

- `src/` código do jogo
- `shaders/` shaders Vulkan
- `assets/audio/` efeitos e música
- `tests/` testes da lógica
- `music/` scripts que geram a trilha e os efeitos
- `screenshots/` capturas do jogo, listadas em [screenshots/README.md](screenshots/README.md)
