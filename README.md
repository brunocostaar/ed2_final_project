<h1 align="center">🎞️ Recuperação de Vídeo em Árvore B+</h1>

<p align="center">
  Trabalho final de <b>Estrutura de Dados e Algoritmos II</b><br>
  Recuperar e reproduzir um vídeo 4K sem compressão armazenado dentro de uma árvore B+ em disco.
</p>

<p align="center">
  <b>Grupo:</b> Bruno Costa, Jorge Alberto, Maria Eduarda Tavares e Caio César
</p>

<p align="center">
  <img alt="C" src="https://img.shields.io/badge/linguagem-C-00599C?logo=c&logoColor=white">
  <img alt="SDL2" src="https://img.shields.io/badge/SDL-2-1E90FF">
  <img alt="Formato" src="https://img.shields.io/badge/v%C3%ADdeo-yuv420p%204K%20%40%2030fps-8A2BE2">
  <img alt="Status: concluído" src="https://img.shields.io/badge/status-conclu%C3%ADdo-brightgreen">
</p>

---

## 📌 Sobre o projeto

O arquivo `arquivo.dat` contém uma **árvore B+ gravada em disco**. O que ela guarda é um
vídeo **yuv420p** sem compressão, em **3840 × 2160** e **30 fps**, picado em
pedaços de até 1024 bytes. Cada pedaço é um item da árvore, e as chaves são sequenciais:
`0, 1, 2, …`.

O objetivo é **recuperar** esse vídeo e **reproduzi-lo**, lendo os bytes pela
função de busca da árvore B+.

## ✅ Progresso

| Etapa | Descrição | Status |
|:-----:|-----------|:------:|
| 0 | Ambiente: SDL2 instalado e player de exemplo funcionando | ✅ |
| 1 | **Recuperação**: reconstruir o `.yuv` a partir das chaves da árvore | ✅ |
| 2 | **Player SDL** lendo os frames direto da árvore B+, a 30 fps | ✅ |
| 3 | **Extras**: tabela de dispersão, retroceder, sentido inverso, fps, espelhar, filtros | ✅ |
| 4 | [Makefile](Makefile), [texto descritivo](TEXTO.md) e vídeo de demonstração | ✅ |

## 🌳 Como o vídeo está guardado

```
 vídeo .yuv original (bytes crus, frames colados)
 ┌───────────────┬───────────────┬───────────────┬─────
 │   1024 bytes  │   1024 bytes  │   1024 bytes  │ ...
 └───────┬───────┴───────┬───────┴───────┬───────┴─────
         ▼               ▼               ▼
     chave 0         chave 1         chave 2      ...   ← cada pedaço vira um tItem
                                                          { chave, dados[1024], tamanhoDados }
         └───────────────┴───────┬───────┘
                                 ▼
               ┌─────────── Árvore B+ (arquivo.dat) ───────────┐
               │   nós internos: chaves separadoras + filhos   │
               │   folhas: os itens com os bytes do vídeo      │
               └───────────────────────────────────────────────┘
                  raizABM.dat → número do nó raiz
```

O `arquivo.dat` é uma sequência de nós (`tNo`) de **tamanho fixo**. O nó de número `n`
começa no byte `n × sizeof(tNo)`, então a árvore consegue pular direto para qualquer
nó com `fseek`.

| Informação | Valor |
|---|---|
| Ordem da árvore (`BMAIS_MAX`) | 100 |
| Tamanho de um nó | 104.016 bytes |
| Nós no arquivo | 72.899 |
| Nó raiz | 5306 |
| Bytes por frame (3840 × 2160 × 1,5) | 12.441.600 |
| Chaves por frame (12.441.600 ÷ 1024) | 12.150 |

## 🔁 Etapa 1: recuperação

O programa `recuperar` faz o caminho de volta: **busca as chaves em ordem e concatena os
bytes** num `.yuv`.

```
para chave = 0, 1, 2, ...
    se bmais_buscar(chave) falhar → acabou
    grava item.dados (tamanhoDados bytes) no fim da saída
```

**Decisões de implementação**

- **Condição de parada**: as chaves são sequenciais, então a primeira chave inexistente
  marca o fim. No final o programa confere se o total de bytes fecha em frames inteiros.
- **`tamanhoDados`**: grava apenas os bytes válidos de cada item, e não sempre 1024.
- **Somente leitura**: a árvore é aberta com `fopen(..., "rb")` pela função acrescentada
  `bmais_abrir_leitura`, e não por `bmais_abrir`, que abre em `"r+b"` e pode criar ou zerar
  o arquivo com `"w+b"`.
  Assim, nenhum erro de código consegue alterar o `arquivo.dat`.

**Resultado**

```
Chaves recuperadas: 3.645.000
Bytes gravados:     3.732.480.000
Frames:             300 (sobra 0 bytes)
Tempo:              ~1m45s
```

## ▶️ Etapa 2: player lendo direto da árvore

O player (`src/player.c`) é o player de exemplo com uma troca: no lugar do `fread` no
`.yuv`, cada frame é **montado por buscas na árvore**.

```
frame N → chaves N×12150 … N×12150 + 12149
para i de 0 até 12149:
    item = busca(N×12150 + i)
    copia item.dados para frame + i×1024
```

**O problema da velocidade.** Cada busca desce 4 níveis (raiz → interno → interno → folha)
e lê um nó **inteiro** de 104 KB em cada um. São cerca de 5 GB copiados por frame, e um
frame levava **~300 ms** (~3 fps). Para 30 fps, o limite é 33 ms.

**Solução em duas partes:**

1. **Última folha guardada.** Chaves consecutivas ficam na mesma folha (~51 por folha).
   `bmais_buscar_folha` devolve a folha inteira. O player guarda essa folha e só desce a
   árvore de novo quando a chave sai dela: **238 descidas por frame em vez de 12.150**.
2. **Tabela de dispersão de nós internos.** Mesmo assim, cada descida relia a raiz e os
   nós internos. Uma tabela de dispersão guarda esses nós em memória:
   - chave = número do nó no arquivo; função de dispersão = `número % 2053` (primo);
   - colisões resolvidas por **encadeamento separado** (lista ligada em cada posição);
   - só os **1.429 nós internos** (~149 MB) são guardados. As 71.470 folhas ocupariam ~7,4 GB;
   - a tabela devolve um **ponteiro** para o nó, e não uma cópia de 104 KB.

| | só `bmais_buscar` | + última folha | + tabela de dispersão |
|---|---|---|---|
| montar um frame | ~300 ms | ~35–44 ms | **~15–18 ms** |
| fps | ~3 | ~18–27 | **30** |

O fim do vídeo é detectado com a ideia da Etapa 1: o frame N existe se a sua última chave
existe. O player conta os frames ao abrir (300) e dá a volta nas duas pontas.

Conferência: os frames montados pelo player são idênticos byte a byte aos do
`recuperado.yuv`.

## ✨ Etapa 3: funcionalidades extras

| Tecla | Ação |
|:-----:|------|
| `Espaço` | pausa / continua |
| `←` `→` | volta / avança 1 segundo (30 frames) |
| `,` `.` | volta / avança 1 frame (útil com o vídeo pausado) |
| `R` | reproduz de trás para frente (liga/desliga) |
| `↑` `↓` | aumenta / diminui a taxa de quadros, de 5 em 5 (1 a 60 fps) |
| `V` `H` | inverte a imagem na vertical / espelha na horizontal |
| `F` | troca o filtro: nenhum → cinza → negativo → sépia |
| `Esc` `Q` | sai |

O título da janela mostra o frame atual, o fps, o sentido e o filtro. Os filtros mexem
direto nos planos do yuv420p: **cinza** põe U = V = 128 (sem cor), **negativo** faz
`255 − x` em todos os bytes e **sépia** mantém o brilho (Y) com uma cor fixa.

A tabela de dispersão da Etapa 2 também conta como extra.

## 🛠️ Como compilar e rodar

**Dependências** (Fedora):

```bash
sudo dnf install gcc sdl2-compat-devel
```

Os arquivos `arquivo.dat` e `raizABM.dat` não estão no repositório porque são grandes
demais. Coloque-os na raiz do projeto.

```bash
make run            # compila e toca o vídeo direto da árvore (30 fps)
make run FPS=15     # ... começando em outra taxa de quadros
make recuperado     # Etapa 1: gera recuperado.yuv a partir da árvore
make                # só compila (recuperar e player)
```

Player de exemplo do professor, para comparar com o `.yuv` recuperado:

```bash
make referencia
./player_referencia recuperado.yuv 3840 2160 30
```

## 📁 Estrutura

```
.
├── src/
│   ├── recuperar.c        # Etapa 1: recupera o vídeo da árvore
│   ├── player.c           # Etapas 2 e 3: player SDL lendo da árvore + extras
│   ├── bmais.c / bmais.h  # Árvore B+ em disco (do professor) + funções acrescentadas
│   └── pilha.c / pilha.h  # Pilha usada pela B+ (fornecida pelo professor)
├── referencia/
│   └── yuv420p_player_sdl.c  # Player yuv420p de exemplo (fornecido pelo professor)
├── Makefile
├── TEXTO.md               # Texto descritivo da entrega
└── README.md
```

## 🙏 Créditos

A implementação da árvore B+ (`bmais.c`, `pilha.c`) e o player de exemplo foram
fornecidos pelo professor da disciplina como material do trabalho. As funções originais da
B+ não foram alteradas. Foram acrescentadas `bmais_abrir_leitura`, `bmais_buscar_folha`,
`bmais_liberar_tabela` e a tabela de dispersão, todas marcadas no código como "Acrescentado".
