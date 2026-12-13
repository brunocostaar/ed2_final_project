/*
 * Etapa 2 - Player SDL que le o video direto da arvore B+.
 *
 * Baseado no player de exemplo (referencia/yuv420p_player_sdl.c). A unica
 * diferenca de fundo: em vez de fread num .yuv, cada frame e montado
 * buscando as suas chaves na arvore.
 *
 * Uso: ./player <arquivo.dat> <raizABM.dat> [fps]
 * Teclas: ESPACO pausa, ESC ou q sai.
 */
#include "bmais.h"

#include <SDL2/SDL.h>

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Formato do video guardado na arvore: yuv420p 3840x2160. */
#define LARGURA 3840
#define ALTURA 2160
#define TAMANHO_Y ((size_t)LARGURA * ALTURA)
#define TAMANHO_UV (TAMANHO_Y / 4)
#define TAMANHO_FRAME (TAMANHO_Y + 2 * TAMANHO_UV) /* 12.441.600 bytes */

/* Cada chave guarda um pedaco de 1024 bytes: 12.441.600 / 1024 = 12.150. */
#define TAMANHO_PEDACO 1024
#define CHAVES_POR_FRAME ((int)(TAMANHO_FRAME / TAMANHO_PEDACO))

static int ler_inteiro_positivo(const char *texto, const char *nome)
{
    char *fim = NULL;
    errno = 0;
    long valor = strtol(texto, &fim, 10);

    if (errno != 0 || fim == texto || *fim != '\0' || valor <= 0 || valor > 1000) {
        fprintf(stderr, "%s invalido: %s\n", nome, texto);
        return -1;
    }
    return (int)valor;
}

/* Procura a chave entre os itens da folha guardada. NULL se nao estiver. */
static const tItem *procurar_na_folha(const tFolha *folha, int chave)
{
    for (int i = 0; i < folha->n; i++)
        if (folha->itens[i].chave == chave)
            return &folha->itens[i];
    return NULL;
}

/*
 * Monta o frame n no buffer, buscando as chaves n*12150 ... n*12150+12149.
 *
 * "folha" e a ultima folha lida da arvore. Se a chave estiver nela, o item
 * sai dali, sem ler nada do disco. Se nao estiver, desce a arvore de novo
 * (bmais_buscar_folha) e guarda a folha nova. Assim a arvore so e
 * percorrida uma vez a cada folha (~51 chaves), e nao uma vez por chave.
 *
 * Devolve false se alguma chave nao existir: o video acabou.
 */
static bool montar_frame(BMais *arvore, tFolha *folha, int n, uint8_t *frame)
{
    int primeira = n * CHAVES_POR_FRAME;

    for (int i = 0; i < CHAVES_POR_FRAME; i++) {
        int chave = primeira + i;

        const tItem *item = procurar_na_folha(folha, chave);
        if (!item) {
            if (!bmais_buscar_folha(arvore, chave, folha))
                return false;
            item = procurar_na_folha(folha, chave);
        }

        /* Todo pedaco do video tem 1024 bytes; se nao, a conta i*1024 quebra. */
        if (item->tamanhoDados != TAMANHO_PEDACO) {
            fprintf(stderr, "Chave %d com %d bytes (esperado %d)\n", chave,
                    item->tamanhoDados, TAMANHO_PEDACO);
            return false;
        }
        memcpy(frame + (size_t)i * TAMANHO_PEDACO, item->dados, TAMANHO_PEDACO);
    }
    return true;
}

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4) {
        fprintf(stderr, "Uso: %s <arquivo.dat> <raizABM.dat> [fps]\n", argv[0]);
        return 1;
    }

    int fps = argc == 4 ? ler_inteiro_positivo(argv[3], "fps") : 30;
    if (fps <= 0)
        return 1;

    BMais arvore;
    if (!bmais_abrir_leitura(&arvore, argv[1], argv[2])) {
        fprintf(stderr, "Erro ao abrir a arvore (%s, %s)\n", argv[1], argv[2]);
        return 1;
    }

    uint8_t *frame = malloc(TAMANHO_FRAME);
    /* static: tFolha tem ~100 KB, grande demais para deixar na pilha. */
    static tFolha folha = {.n = 0}; /* comeca vazia: a 1a busca desce a arvore */
    if (!frame) {
        fprintf(stderr, "Falha ao alocar o frame.\n");
        bmais_fechar(&arvore);
        return 1;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError());
        free(frame);
        bmais_fechar(&arvore);
        return 1;
    }

    SDL_Window *window = SDL_CreateWindow("Player B+ (ED2)",
                                          SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED,
                                          LARGURA, ALTURA,
                                          SDL_WINDOW_RESIZABLE);
    SDL_Renderer *renderer =
        window ? SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED) : NULL;
    SDL_Texture *texture =
        renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_IYUV,
                                     SDL_TEXTUREACCESS_STREAMING, LARGURA, ALTURA)
                 : NULL;
    if (!texture) {
        fprintf(stderr, "Falha ao iniciar o video SDL: %s\n", SDL_GetError());
        if (renderer)
            SDL_DestroyRenderer(renderer);
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
        free(frame);
        bmais_fechar(&arvore);
        return 1;
    }

    const uint32_t frame_delay_ms = 1000u / (uint32_t)fps;
    int running = 1;
    int paused = 0;
    int n = 0; /* numero do proximo frame a mostrar */

    /* Para medir o desempenho: a cada 30 frames mostra a media. */
    uint32_t medida_inicio = SDL_GetTicks();
    uint32_t medida_montagem = 0;
    int medida_frames = 0;

    while (running) {
        uint32_t started_ms = SDL_GetTicks();

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = 0;
            } else if (event.type == SDL_KEYDOWN) {
                if (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_q) {
                    running = 0;
                } else if (event.key.keysym.sym == SDLK_SPACE) {
                    paused = !paused;
                }
            }
        }

        if (!running)
            break;

        if (!paused) {
            /* Aqui o player de exemplo fazia fread; nos buscamos na arvore. */
            uint32_t t0 = SDL_GetTicks();
            if (!montar_frame(&arvore, &folha, n, frame)) {
                /* A chave n*12150 nao existe: o video acabou. Volta ao 0. */
                if (n == 0) {
                    fprintf(stderr, "Nao foi possivel montar o frame 0.\n");
                    break;
                }
                n = 0;
                if (!montar_frame(&arvore, &folha, n, frame)) {
                    fprintf(stderr, "Nao foi possivel montar o frame 0.\n");
                    break;
                }
            }
            medida_montagem += SDL_GetTicks() - t0;
            n++;

            const uint8_t *y_plane = frame;
            const uint8_t *u_plane = frame + TAMANHO_Y;
            const uint8_t *v_plane = frame + TAMANHO_Y + TAMANHO_UV;

            if (SDL_UpdateYUVTexture(texture, NULL,
                                     y_plane, LARGURA,
                                     u_plane, LARGURA / 2,
                                     v_plane, LARGURA / 2) != 0) {
                fprintf(stderr, "SDL_UpdateYUVTexture falhou: %s\n", SDL_GetError());
                break;
            }

            if (++medida_frames == 30) {
                uint32_t decorrido = SDL_GetTicks() - medida_inicio;
                printf("frame %4d | montar: %5.1f ms/frame | exibindo a %4.1f fps\n",
                       n - 1, medida_montagem / 30.0,
                       decorrido ? 30000.0 / decorrido : 0.0);
                fflush(stdout);
                medida_inicio = SDL_GetTicks();
                medida_montagem = 0;
                medida_frames = 0;
            }
        }

        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);

        uint32_t elapsed_ms = SDL_GetTicks() - started_ms;
        if (elapsed_ms < frame_delay_ms)
            SDL_Delay(frame_delay_ms - elapsed_ms);
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    free(frame);
    bmais_liberar_tabela();
    bmais_fechar(&arvore);
    return 0;
}
