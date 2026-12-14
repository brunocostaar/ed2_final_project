# Trabalho ED2 - recuperacao de video em arvore B+
#   make            compila recuperar e player
#   make run        compila e toca o video direto da arvore (FPS=15 muda a taxa)
#   make recuperado compila e gera recuperado.yuv a partir da arvore
#   make referencia compila o player de exemplo do professor
#   make clean      apaga os executaveis

CC      = gcc
CFLAGS  = -Wall -Wextra -O2
SDL     = $(shell pkg-config --cflags --libs sdl2)
ARVORE  = src/bmais.c src/pilha.c
HEADERS = src/bmais.h src/pilha.h

# Arquivos da arvore (podem ser trocados: make run DADOS=outro.dat RAIZ=outra.dat)
DADOS   = arquivo.dat
RAIZ    = raizABM.dat
FPS     = 30

all: recuperar player

recuperar: src/recuperar.c $(ARVORE) $(HEADERS)
	$(CC) $(CFLAGS) src/recuperar.c $(ARVORE) -o $@

player: src/player.c $(ARVORE) $(HEADERS)
	$(CC) $(CFLAGS) src/player.c $(ARVORE) -o $@ $(SDL)

run: player
	./player $(DADOS) $(RAIZ) $(FPS)

recuperado: recuperar
	./recuperar $(DADOS) $(RAIZ) recuperado.yuv

referencia: referencia/yuv420p_player_sdl.c
	$(CC) $(CFLAGS) $< -o player_referencia $(SDL)

clean:
	rm -f recuperar player player_referencia

.PHONY: all run recuperado referencia clean
