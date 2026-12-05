/*
 * Etapa 1 - Recuperacao do video guardado na arvore B+.
 *
 * Busca as chaves 0, 1, 2, ... na arvore e concatena os bytes de cada
 * item, em ordem, num arquivo .yuv de saida.
 *
 * Uso: ./recuperar <arquivo.dat> <raizABM.dat> <saida.yuv>
 */
#include "bmais.h"

#include <stdio.h>

/* Tamanho de um frame yuv420p 3840x2160: Y (w*h) + U (w*h/4) + V (w*h/4). */
#define LARGURA 3840
#define ALTURA 2160
#define TAMANHO_FRAME ((long long)LARGURA * ALTURA * 3 / 2)

/*
 * Abre a arvore SOMENTE PARA LEITURA.
 * Nao usamos bmais_abrir porque ela abre em "r+b" (permite escrita) e, se
 * falhar, em "w+b" (que apaga o arquivo). Com "rb" o sistema operacional
 * impede qualquer escrita. bmais_buscar so faz fseek/fread, entao funciona.
 */
static bool abrir_somente_leitura(BMais *arvore, const char *dados,
                                  const char *raiz)
{
    arvore->dados = fopen(dados, "rb");
    if (!arvore->dados)
        return false;

    /* raizABM.dat guarda um unico int: o numero do no raiz. */
    FILE *arquivo_raiz = fopen(raiz, "rb");
    if (!arquivo_raiz) {
        fclose(arvore->dados);
        return false;
    }
    bool leu = fread(&arvore->raiz, sizeof arvore->raiz, 1, arquivo_raiz) == 1;
    fclose(arquivo_raiz);
    if (!leu) {
        fclose(arvore->dados);
        return false;
    }

    /* Nao precisamos manter o arquivo da raiz aberto: so lemos uma vez. */
    arvore->arquivo_raiz = NULL;
    arvore->nome_dados[0] = '\0';
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 4) {
        fprintf(stderr, "Uso: %s <arquivo.dat> <raizABM.dat> <saida.yuv>\n",
                argv[0]);
        return 1;
    }

    BMais arvore;
    if (!abrir_somente_leitura(&arvore, argv[1], argv[2])) {
        fprintf(stderr, "Erro ao abrir a arvore (%s, %s)\n", argv[1], argv[2]);
        return 1;
    }
    printf("Arvore aberta. No raiz: %d\n", arvore.raiz);

    FILE *saida = fopen(argv[3], "wb");
    if (!saida) {
        fprintf(stderr, "Erro ao criar %s\n", argv[3]);
        bmais_fechar(&arvore);
        return 1;
    }

    tItem item;
    int chave = 0;
    long long total_bytes = 0;

    /* Chaves sao sequenciais: a primeira que nao existe marca o fim. */
    while (bmais_buscar(&arvore, chave, &item)) {
        /* Grava so os bytes validos do pedaco, nao os 1024 sempre. */
        if (fwrite(item.dados, 1, item.tamanhoDados, saida)
            != (size_t)item.tamanhoDados) {
            fprintf(stderr, "Erro ao escrever a chave %d\n", chave);
            fclose(saida);
            bmais_fechar(&arvore);
            return 1;
        }
        total_bytes += item.tamanhoDados;
        chave++;

        if (chave % 100000 == 0)
            printf("  %d chaves recuperadas (%.1f frames)\n", chave,
                   (double)total_bytes / TAMANHO_FRAME);
    }

    fclose(saida);
    bmais_fechar(&arvore);

    /* Resumo e conferencia: o video deve ter um numero inteiro de frames. */
    printf("\nFim: primeira chave ausente = %d\n", chave);
    printf("Chaves recuperadas: %d\n", chave);
    printf("Bytes gravados:     %lld\n", total_bytes);
    printf("Frames:             %lld (sobra %lld bytes)\n",
           total_bytes / TAMANHO_FRAME, total_bytes % TAMANHO_FRAME);

    if (total_bytes == 0 || total_bytes % TAMANHO_FRAME != 0) {
        fprintf(stderr, "AVISO: o total nao fecha em frames inteiros.\n");
        return 2;
    }
    return 0;
}
