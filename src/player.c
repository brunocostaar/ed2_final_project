/*
 * Etapa 2 - Player SDL que le o video direto da arvore B+.
 *
 * Baseado no player de exemplo (referencia/yuv420p_player_sdl.c). A unica
 * diferenca de fundo: em vez de fread num .yuv, cada frame e montado
 * buscando as suas chaves na arvore.
 *
 * Uso: ./player <arquivo.dat> <raizABM.dat> [fps]
 *
 * Extras (Etapa 3) - teclas:
 *   ESPACO        pausa / continua
 *   <- / ->       volta / avanca 1 segundo (30 frames)
 *   , / .         volta / avanca 1 frame (bom com o video pausado)
 *   r             toca de tras para frente (liga/desliga)
 *   cima / baixo  aumenta / diminui a taxa de quadros (de 5 em 5)
 *   v / h         inverte a imagem na vertical / horizontal
 *   f             troca o filtro: nenhum, cinza, negativo, sepia
 *   ESC ou q      sai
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

#define FPS_MAXIMO 60
#define PULO_FRAMES 30 /* setas pulam 1 segundo do video original */

typedef enum {
    FILTRO_NENHUM,
    FILTRO_CINZA,
    FILTRO_NEGATIVO,
    FILTRO_SEPIA,
    NUM_FILTROS
} Filtro;

static const char *NOME_FILTRO[NUM_FILTROS] = {"nenhum", "cinza", "negativo", "sepia"};

static int ler_inteiro_positivo(const char *texto, const char *nome)
{
    char *fim = NULL;
    errno = 0;
    long valor = strtol(texto, &fim, 10);

    if (errno != 0 || fim == texto || *fim != '\0' || valor <= 0 || valor > FPS_MAXIMO) {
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

/*
 * Conta quantos frames o video tem, usando a mesma ideia da Etapa 1: as
 * chaves sao sequenciais, entao o frame n existe se a sua ULTIMA chave
 * (n*12150 + 12149) existe. A primeira busca que falha marca o fim.
 * Saber o total permite andar para tras e dar a volta nos dois sentidos.
 */
static int contar_frames(BMais *arvore)
{
    int n = 0;
    while (bmais_buscar(arvore, n * CHAVES_POR_FRAME + CHAVES_POR_FRAME - 1, NULL))
        n++;
    return n;
}

/* Soma "passo" ao frame e da a volta (no fim volta ao 0, antes do 0 vai ao fim). */
static int andar(int atual, int passo, int total)
{
    return ((atual + passo) % total + total) % total;
}

/*
 * Filtros aplicados direto nos bytes yuv420p do frame:
 *   Y = brilho (TAMANHO_Y bytes); U e V = cor (TAMANHO_UV bytes cada).
 *   Em U e V, o valor 128 significa "sem cor".
 */
static void aplicar_filtro(uint8_t *frame, Filtro filtro)
{
    uint8_t *u = frame + TAMANHO_Y;
    uint8_t *v = u + TAMANHO_UV;

    switch (filtro) {
    case FILTRO_CINZA: /* tira a cor: mantem so o brilho */
        memset(u, 128, TAMANHO_UV);
        memset(v, 128, TAMANHO_UV);
        break;
    case FILTRO_NEGATIVO: /* inverte brilho e cor */
        for (size_t i = 0; i < TAMANHO_FRAME; i++)
            frame[i] = (uint8_t)(255 - frame[i]);
        break;
    case FILTRO_SEPIA: /* brilho original com uma cor fixa amarronzada */
        memset(u, 108, TAMANHO_UV);
        memset(v, 148, TAMANHO_UV);
        break;
    default:
        break;
    }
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

    int total = contar_frames(&arvore);
    if (total == 0) {
        fprintf(stderr, "A arvore nao tem nenhum frame completo.\n");
        bmais_fechar(&arvore);
        return 1;
    }
    printf("Video na arvore: %d frames (%d chaves)\n", total, total * CHAVES_POR_FRAME);
    printf("Teclas: ESPACO pausa | <- -> 1 s | , . 1 frame | r inverte sentido\n"
           "        cima/baixo fps | v h espelha | f filtro | ESC/q sai\n");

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

    /* Estado do player */
    int running = 1;
    int paused = 0;
    int atual = 0;           /* proximo frame a montar */
    int mostrado = 0;        /* frame que esta na tela */
    int direcao = 1;         /* +1 para frente, -1 de tras para frente */
    Filtro filtro = FILTRO_NENHUM;
    int espelho_v = 0, espelho_h = 0;
    int precisa_montar = 1;  /* pausado, so remonta se algo mudar */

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
                switch (event.key.keysym.sym) {
                case SDLK_ESCAPE:
                case SDLK_q:
                    running = 0;
                    break;
                case SDLK_SPACE:
                    paused = !paused;
                    break;
                case SDLK_LEFT: /* volta 1 segundo a partir do que esta na tela */
                    atual = andar(mostrado, -PULO_FRAMES, total);
                    precisa_montar = 1;
                    break;
                case SDLK_RIGHT:
                    atual = andar(mostrado, PULO_FRAMES, total);
                    precisa_montar = 1;
                    break;
                case SDLK_COMMA:
                    atual = andar(mostrado, -1, total);
                    precisa_montar = 1;
                    break;
                case SDLK_PERIOD:
                    atual = andar(mostrado, 1, total);
                    precisa_montar = 1;
                    break;
                case SDLK_r:
                    direcao = -direcao;
                    /* o proximo frame passa a ser o vizinho do outro lado */
                    atual = andar(mostrado, direcao, total);
                    break;
                case SDLK_UP:
                    fps = fps + 5 > FPS_MAXIMO ? FPS_MAXIMO : fps + 5;
                    break;
                case SDLK_DOWN:
                    fps = fps - 5 < 1 ? 1 : fps - 5;
                    break;
                case SDLK_v:
                    espelho_v = !espelho_v;
                    break;
                case SDLK_h:
                    espelho_h = !espelho_h;
                    break;
                case SDLK_f:
                    filtro = (Filtro)((filtro + 1) % NUM_FILTROS);
                    atual = mostrado; /* remonta o mesmo frame com o filtro novo */
                    precisa_montar = 1;
                    break;
                default:
                    break;
                }
            }
        }

        if (!running)
            break;

        if (!paused || precisa_montar) {
            /* Aqui o player de exemplo fazia fread; nos buscamos na arvore. */
            uint32_t t0 = SDL_GetTicks();
            if (!montar_frame(&arvore, &folha, atual, frame)) {
                fprintf(stderr, "Nao foi possivel montar o frame %d.\n", atual);
                break;
            }
            medida_montagem += SDL_GetTicks() - t0;
            aplicar_filtro(frame, filtro);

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

            mostrado = atual;
            if (!paused)
                atual = andar(atual, direcao, total); /* da a volta nas pontas */
            precisa_montar = 0;

            if (!paused && ++medida_frames == 30) {
                uint32_t decorrido = SDL_GetTicks() - medida_inicio;
                printf("frame %4d | montar: %5.1f ms/frame | exibindo a %4.1f fps (alvo %d)\n",
                       mostrado, medida_montagem / 30.0,
                       decorrido ? 30000.0 / decorrido : 0.0, fps);
                fflush(stdout);
                medida_inicio = SDL_GetTicks();
                medida_montagem = 0;
                medida_frames = 0;
            }
        }

        /* Estado atual no titulo da janela. */
        char titulo[160];
        snprintf(titulo, sizeof titulo,
                 "Player B+ | frame %d/%d | %d fps | %s%s | filtro: %s%s%s",
                 mostrado, total - 1, fps,
                 direcao > 0 ? "para frente" : "de tras para frente",
                 paused ? " (pausado)" : "", NOME_FILTRO[filtro],
                 espelho_v ? " | invertido V" : "", espelho_h ? " | espelhado H" : "");
        SDL_SetWindowTitle(window, titulo);

        /* Inverter a imagem: o SDL desenha a textura espelhada. */
        int flip = SDL_FLIP_NONE;
        if (espelho_v)
            flip |= SDL_FLIP_VERTICAL;
        if (espelho_h)
            flip |= SDL_FLIP_HORIZONTAL;

        SDL_RenderClear(renderer);
        SDL_RenderCopyEx(renderer, texture, NULL, NULL, 0.0, NULL, (SDL_RendererFlip)flip);
        SDL_RenderPresent(renderer);

        /* fps pode mudar durante a execucao, entao o atraso e calculado aqui. */
        uint32_t frame_delay_ms = 1000u / (uint32_t)fps;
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
