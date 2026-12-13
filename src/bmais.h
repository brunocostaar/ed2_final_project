#ifndef BMAIS_SEM_CABECALHO_H
#define BMAIS_SEM_CABECALHO_H

#include <stdbool.h>
#include <stdio.h>

#define BMAIS_MAX 100

typedef struct {
    int chave;
    unsigned char dados[1024];
    int tamanhoDados;
} tItem;

typedef struct {
    FILE *dados;
    FILE *arquivo_raiz;
    char nome_dados[260];
    int raiz;
} BMais;

bool bmais_abrir(BMais *arvore, const char *dados, const char *raiz);
/* Acrescentado: abre so para leitura ("rb"), sem risco de alterar a arvore. */
bool bmais_abrir_leitura(BMais *arvore, const char *dados, const char *raiz);
void bmais_fechar(BMais *arvore);
bool bmais_limpar(BMais *arvore);

bool bmais_inserir(BMais *arvore, tItem item);
bool bmais_remover(BMais *arvore, int chave);
bool bmais_buscar(BMais *arvore, int chave, tItem *item);

/*
 * Acrescentado para o player (nao faz parte do codigo original).
 * Os itens de uma folha da arvore. Como as chaves do video sao
 * sequenciais, varias buscas seguidas caem na mesma folha: guardando-a,
 * o player evita descer a arvore de novo para cada chave.
 */
typedef struct {
    int n;
    tItem itens[BMAIS_MAX];
} tFolha;

/*
 * Como bmais_buscar, mas devolve a folha inteira onde a chave esta.
 * Guarda os nos internos lidos numa tabela de dispersao (so leitura:
 * use apenas com a arvore aberta por bmais_abrir_leitura).
 */
bool bmais_buscar_folha(BMais *arvore, int chave, tFolha *folha);
/* Libera a memoria da tabela de dispersao de nos internos. */
void bmais_liberar_tabela(void);

#endif
