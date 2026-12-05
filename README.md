<h1 align="center">🎞️ Recuperação de Vídeo em Árvore B+</h1>

<p align="center">
  Trabalho final de <b>Estrutura de Dados e Algoritmos II</b><br>
  Recuperar e reproduzir um vídeo 4K sem compressão armazenado dentro de uma árvore B+ em disco.
</p>

<p align="center">
  <img alt="C" src="https://img.shields.io/badge/linguagem-C-00599C?logo=c&logoColor=white">
  <img alt="SDL2" src="https://img.shields.io/badge/SDL-2-1E90FF">
  <img alt="Formato" src="https://img.shields.io/badge/v%C3%ADdeo-yuv420p%204K%20%40%2030fps-8A2BE2">
  <img alt="Status" src="https://img.shields.io/badge/status-em%20andamento-orange">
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
| 2 | **Player SDL** lendo os frames direto da árvore B+ | ⏳ |
| 3 | **Funcionalidades extras** no player | ⏳ |
| 4 | Texto descritivo e vídeo de demonstração | ⏳ |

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
- **Somente leitura**: a árvore é aberta com `fopen(..., "rb")` por uma função própria,
  sem usar `bmais_abrir`, que abre em `"r+b"` e pode criar ou zerar o arquivo com `"w+b"`.
  Assim, nenhum erro de código consegue alterar o `arquivo.dat`.

**Resultado**

```
Chaves recuperadas: 3.645.000
Bytes gravados:     3.732.480.000
Frames:             300 (sobra 0 bytes)
Tempo:              ~1m45s
```

## 🛠️ Como compilar e rodar

**Dependências** (Fedora):

```bash
sudo dnf install gcc sdl2-compat-devel
```

Os arquivos `arquivo.dat` e `raizABM.dat` não estão no repositório porque são grandes
demais. Coloque-os na raiz do projeto.

**Recuperar o vídeo**

```bash
gcc -Wall -Wextra -O2 src/recuperar.c src/bmais.c src/pilha.c -o recuperar
./recuperar arquivo.dat raizABM.dat recuperado.yuv
```

**Assistir com o player de referência**

```bash
gcc referencia/yuv420p_player_sdl.c -o player $(pkg-config --cflags --libs sdl2)
./player recuperado.yuv 3840 2160 30
```

Controles: `Espaço` pausa, `Esc` ou `Q` sai.

## 📁 Estrutura

```
.
├── src/
│   ├── recuperar.c        # Etapa 1: recupera o vídeo da árvore
│   ├── bmais.c / bmais.h  # Árvore B+ em disco (fornecida pelo professor)
│   └── pilha.c / pilha.h  # Pilha usada pela B+ (fornecida pelo professor)
├── referencia/
│   └── yuv420p_player_sdl.c  # Player yuv420p de exemplo (fornecido pelo professor)
└── README.md
```

## 🙏 Créditos

A implementação da árvore B+ (`bmais.c`, `pilha.c`) e o player de exemplo foram
fornecidos pelo professor da disciplina como material do trabalho.
