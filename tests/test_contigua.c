/* Testes do modelo do disco e da alocação contígua.
 *
 * Compilar e executar na raiz do repositório (Linux ou MinGW):
 *   gcc -std=c99 -Wall -Wextra -pedantic -o tests/test_contigua tests/test_contigua.c src/disco.c src/contigua.c
 *   ./tests/test_contigua
 * No PowerShell: troque / por \ e use test_contigua.exe.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/contigua.h"
#include "../src/disco.h"

static int total = 0, falhas = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        total++;                                                             \
        if (!(cond)) {                                                       \
            falhas++;                                                        \
            printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                    \
    } while (0)

#define CHECK_MAPA(c, esperado)                                              \
    do {                                                                     \
        char m_[256];                                                        \
        contigua_mapa((c), m_);                                              \
        total++;                                                             \
        if (strcmp(m_, (esperado)) != 0) {                                   \
            falhas++;                                                        \
            printf("FALHOU %s:%d: mapa \"%s\", esperado \"%s\"\n", __FILE__, __LINE__, m_, (esperado)); \
        }                                                                    \
    } while (0)

static Contigua *nova(int blocos, int tam_bloco, Politica p, int compactacao) {
    Disco *d = disco_novo(blocos, tam_bloco, 4);
    Contigua *c = contigua_nova(d, p, compactacao);

    if (d == NULL || c == NULL) {
        printf("sem memoria nos testes\n");
        exit(2);
    }
    return c;
}

static void liberar(Contigua *c) {
    Disco *d = c->disco;

    contigua_destruir(c);
    disco_destruir(d);
}

/* verifica se o arquivo ocupa exatamente os blocos inicio .. inicio + n - 1 */
static int ocupa(const Contigua *c, const char *nome, int inicio, int n) {
    const Arquivo *a = contigua_buscar(c, nome);

    return a != NULL && a->inicio == inicio && a->n_blocos == n;
}

/* ------------------------------------------------------------------ disco */
static void test_disco(void) {
    Disco *d = disco_novo(6, 512, 4);
    char mapa[16];
    Buraco b[8];
    int total_livres, qtd, maior;

    disco_ocupar(d, 0, "arq", BLOCO_DADOS);
    disco_ocupar(d, 1, "dir", BLOCO_INDIRETO);
    disco_ocupar(d, 3, "zeta", BLOCO_DADOS);
    disco_mapa(d, mapa);
    CHECK(strcmp(mapa, "Ad.Z..") == 0);                     /* maiuscula, minuscula e ponto */
    CHECK(disco_ocupar(d, 0, "x", BLOCO_DADOS) == -1);      /* ja ocupado */
    CHECK(disco_liberar(d, 2) == -1);                       /* ja livre */
    CHECK(disco_ocupar(d, 6, "x", BLOCO_DADOS) == -1);      /* fora do disco */
    CHECK(disco_menor_livre(d) == 2);
    CHECK(disco_total_livres(d) == 3);
    disco_destruir(d);

    d = disco_novo(10, 512, 4);
    disco_ocupar(d, 0, "x", BLOCO_DADOS);
    disco_ocupar(d, 1, "x", BLOCO_DADOS);
    disco_ocupar(d, 5, "x", BLOCO_DADOS);
    qtd = disco_buracos(d, b, 8);
    CHECK(qtd == 2 && b[0].inicio == 2 && b[0].tamanho == 3 && b[1].inicio == 6 && b[1].tamanho == 4);
    disco_resumo_livres(d, &total_livres, &qtd, &maior);
    CHECK(total_livres == 7 && qtd == 2 && maior == 4);
    disco_destruir(d);

    d = disco_novo(2, 512, 4);                              /* disco cheio */
    disco_ocupar(d, 0, "a", BLOCO_DADOS);
    disco_ocupar(d, 1, "a", BLOCO_DADOS);
    CHECK(disco_menor_livre(d) == -1);
    disco_resumo_livres(d, &total_livres, &qtd, &maior);
    CHECK(total_livres == 0 && qtd == 0 && maior == 0);
    disco_destruir(d);

    CHECK(disco_novo(0, 512, 4) == NULL);
    CHECK(disco_novo(16, 0, 4) == NULL);
    CHECK(disco_novo(16, 512, 0) == NULL);

    d = disco_novo(20, 512, 4);                             /* mapa de bits com varios bytes */
    disco_ocupar(d, 7, "a", BLOCO_DADOS);
    disco_ocupar(d, 8, "a", BLOCO_DADOS);
    disco_ocupar(d, 19, "a", BLOCO_DADOS);
    CHECK(!disco_esta_livre(d, 7) && !disco_esta_livre(d, 8) && !disco_esta_livre(d, 19));
    CHECK(disco_esta_livre(d, 0) && disco_esta_livre(d, 9) && disco_esta_livre(d, 18));
    disco_destruir(d);
}

/* ------------------------------------------------------------------ caso do enunciado */
static void caso_enunciado(int compactacao) {
    Contigua *c = nova(16, 512, POLITICA_FIRST, compactacao);
    Resultado rA = contigua_criar(c, "A", 1500);
    Resultado rB = contigua_criar(c, "B", 2048);
    Resultado rC = contigua_criar(c, "C", 1000);
    Resultado rD, rE, rL;
    Estatisticas e;

    CHECK(rA.ok && rB.ok && rC.ok);
    CHECK(ocupa(c, "A", 0, 3) && ocupa(c, "B", 3, 4) && ocupa(c, "C", 7, 2));
    CHECK(contigua_remover(c, "B").ok);
    rD = contigua_criar(c, "D", 3000);
    CHECK(rD.ok && ocupa(c, "D", 9, 6));
    rE = contigua_criar(c, "E", 2500);
    rL = contigua_ler(c, "D", 2600);
    CHECK(rL.ok && rL.leituras == 1);
    contigua_estatisticas(c, &e);

    if (!compactacao) {
        CHECK(!rE.ok && rE.motivo == MOTIVO_FRAG_EXTERNA);
        CHECK(strstr(rE.mensagem, "5 livres") != NULL);
        CHECK(strstr(rE.mensagem, "maior buraco com 4") != NULL);
        CHECK(rL.bloco == 14);
        CHECK_MAPA(c, "AAA....CCDDDDDD.");
        CHECK(e.falhas_frag_externa == 1 && e.blocos_movidos == 0);
    } else {
        CHECK(rE.ok && ocupa(c, "E", 11, 5));
        CHECK(strstr(rE.mensagem, "moveu 8 blocos") != NULL);
        CHECK(c->blocos_movidos == 8);                      /* C (2) + D (6); A nao muda de posicao */
        CHECK(rL.bloco == 10);                              /* a compactacao levou D para os blocos 5-10 */
        CHECK_MAPA(c, "AAACCDDDDDDEEEEE");
        CHECK(e.falhas_frag_externa == 0);
    }
    liberar(c);
}

/* ------------------------------------------------------------------ politicas */
static Contigua *buracos_diferentes(Politica p) {
    /* buracos livres: (1,5), (7,3), (11,7) e (19,1), num disco de 20 blocos de 100 bytes */
    Contigua *c = nova(20, 100, p, 0);

    contigua_criar(c, "A", 100);
    contigua_criar(c, "P1", 500);
    contigua_criar(c, "Q", 100);
    contigua_criar(c, "P2", 300);
    contigua_criar(c, "R", 100);
    contigua_criar(c, "P3", 700);
    contigua_criar(c, "S", 100);
    contigua_remover(c, "P1");
    contigua_remover(c, "P2");
    contigua_remover(c, "P3");
    return c;
}

static void test_politicas(void) {
    const Politica pol[3] = {POLITICA_FIRST, POLITICA_BEST, POLITICA_WORST};
    const int esperado[3] = {1, 7, 11};
    int k;

    for (k = 0; k < 3; k++) {
        Contigua *c = buracos_diferentes(pol[k]);
        Buraco b[10];
        int qtd = disco_buracos(c->disco, b, 10);
        Resultado r;

        CHECK(qtd == 4 && b[0].inicio == 1 && b[0].tamanho == 5 && b[1].inicio == 7 && b[1].tamanho == 3);
        CHECK(b[2].inicio == 11 && b[2].tamanho == 7 && b[3].inicio == 19 && b[3].tamanho == 1);
        r = contigua_criar(c, "X", 300);                    /* 3 blocos */
        CHECK(r.ok && ocupa(c, "X", esperado[k], 3));
        liberar(c);
    }

    /* empate: dois buracos de 4 blocos, arquivo de 3 -> vence o menor endereco */
    for (k = 1; k <= 2; k++) {
        Contigua *c = nova(10, 100, pol[k], 0);

        contigua_criar(c, "A", 100);
        contigua_criar(c, "P1", 400);
        contigua_criar(c, "B", 100);
        contigua_criar(c, "P2", 400);
        contigua_remover(c, "P1");
        contigua_remover(c, "P2");
        CHECK(contigua_criar(c, "X", 300).ok && ocupa(c, "X", 1, 3));
        liberar(c);
    }
}

/* ------------------------------------------------------------------ falhas */
static void test_falhas(void) {
    Contigua *c;
    Resultado r;
    char antes[64], depois[64];
    Estatisticas e;
    int comp, k;

    c = nova(4, 100, POLITICA_FIRST, 0);                    /* falta de espaco */
    contigua_criar(c, "A", 300);
    r = contigua_criar(c, "B", 200);                        /* precisa de 2, ha 1 */
    CHECK(!r.ok && r.motivo == MOTIVO_FALTA_ESPACO);
    contigua_estatisticas(c, &e);
    CHECK(e.falhas_falta_espaco == 1 && e.falhas_frag_externa == 0);
    liberar(c);

    /* buracos (1,1) e (4,2): 3 livres. 300 -> frag. externa; 400 -> falta de espaco */
    for (comp = 0; comp <= 1; comp++) {
        const long tam[2] = {300, 400};

        for (k = 0; k < 2; k++) {
            int deve_falhar = (tam[k] == 400) || !comp;

            c = nova(6, 100, POLITICA_FIRST, comp);
            contigua_criar(c, "A", 100);
            contigua_criar(c, "B", 100);
            contigua_criar(c, "C", 100);
            contigua_criar(c, "D", 100);
            contigua_remover(c, "B");
            contigua_mapa(c, antes);
            r = contigua_criar(c, "X", tam[k]);
            CHECK(r.ok == !deve_falhar);
            if (deve_falhar) {                              /* falha nao altera o disco */
                contigua_mapa(c, depois);
                CHECK(strcmp(antes, depois) == 0);
                CHECK(contigua_buscar(c, "X") == NULL && contigua_num_arquivos(c) == 3);
            }
            liberar(c);
        }
    }

    c = nova(6, 100, POLITICA_FIRST, 1);                    /* compactacao nao dispara por falta de espaco */
    contigua_criar(c, "A", 100);
    contigua_criar(c, "B", 100);
    contigua_criar(c, "C", 100);
    contigua_criar(c, "D", 100);
    contigua_remover(c, "B");
    r = contigua_criar(c, "X", 400);                        /* precisa de 4, ha 3 */
    CHECK(!r.ok && r.motivo == MOTIVO_FALTA_ESPACO);
    CHECK(c->blocos_movidos == 0 && c->compactacoes == 0);
    CHECK_MAPA(c, "A.CD..");
    liberar(c);

    c = nova(8, 100, POLITICA_FIRST, 1);                    /* compactacao mantem a ordem */
    contigua_criar(c, "A", 100);
    contigua_criar(c, "B", 100);
    contigua_criar(c, "C", 100);
    contigua_criar(c, "D", 100);
    contigua_remover(c, "A");
    contigua_remover(c, "C");                               /* buracos (0,1), (2,1) e (4,4) */
    r = contigua_criar(c, "E", 500);                        /* 5 > maior buraco (4); livres = 6 */
    CHECK(r.ok && c->blocos_movidos == 2);                  /* B e D, 1 bloco cada */
    CHECK_MAPA(c, "BDEEEEE.");
    liberar(c);
}

/* ------------------------------------------------------------------ erros e leitura */
static void test_erros_e_leitura(void) {
    Contigua *c = nova(16, 512, POLITICA_FIRST, 0);
    char antes[32], depois[32];
    long leituras;
    char nome_longo[TAM_NOME + 8];

    contigua_criar(c, "A", 1500);                           /* blocos 0-2 */
    contigua_mapa(c, antes);
    CHECK(contigua_criar(c, "A", 100).motivo == MOTIVO_NOME_EXISTENTE);
    CHECK(contigua_criar(c, "", 100).motivo == MOTIVO_NOME_INVALIDO);
    CHECK(contigua_criar(c, NULL, 100).motivo == MOTIVO_NOME_INVALIDO);
    memset(nome_longo, 'x', sizeof nome_longo - 1);
    nome_longo[sizeof nome_longo - 1] = '\0';
    CHECK(contigua_criar(c, nome_longo, 100).motivo == MOTIVO_NOME_INVALIDO);
    CHECK(contigua_criar(c, "Z", 0).motivo == MOTIVO_TAMANHO_INVALIDO);
    CHECK(contigua_criar(c, "Z", -5).motivo == MOTIVO_TAMANHO_INVALIDO);
    contigua_mapa(c, depois);
    CHECK(strcmp(antes, depois) == 0);

    CHECK(contigua_remover(c, "Z").motivo == MOTIVO_INEXISTENTE);
    CHECK(contigua_ler(c, "Z", 0).motivo == MOTIVO_INEXISTENTE);

    leituras = c->disco->leituras;
    CHECK(contigua_ler(c, "A", 1500).motivo == MOTIVO_OFFSET_INVALIDO);   /* offset == tamanho */
    CHECK(contigua_ler(c, "A", -1).motivo == MOTIVO_OFFSET_INVALIDO);
    CHECK(c->disco->leituras == leituras);                  /* erro nao conta leitura */

    CHECK(contigua_ler(c, "A", 0).bloco == 0);
    CHECK(contigua_ler(c, "A", 511).bloco == 0);
    CHECK(contigua_ler(c, "A", 512).bloco == 1);
    CHECK(contigua_ler(c, "A", 1499).bloco == 2);

    {
        Resultado r = contigua_remover(c, "A");

        CHECK(r.ok && strstr(r.mensagem, "0-2") != NULL);
    }
    CHECK_MAPA(c, "................");
    liberar(c);
}

/* ------------------------------------------------------------------ metricas */
static void test_metricas(void) {
    Contigua *c = nova(16, 512, POLITICA_FIRST, 0);
    Estatisticas e;

    contigua_criar(c, "A", 1500);                           /* 3 blocos: sobram 36 bytes */
    contigua_criar(c, "B", 2048);                           /* 4 blocos: sobram 0 */
    contigua_ler(c, "A", 0);
    contigua_ler(c, "B", 2047);
    contigua_estatisticas(c, &e);
    CHECK(e.frag_interna_bytes == 36);
    CHECK(e.blocos_ocupados == 7 && e.blocos_livres == 9);
    CHECK(e.ocupacao > 7.0 / 16 - 1e-9 && e.ocupacao < 7.0 / 16 + 1e-9);
    CHECK(e.leituras_por_acesso > 0.999 && e.leituras_por_acesso < 1.001);
    CHECK(e.buracos == 1 && e.maior_buraco == 9);
    CHECK(e.espalhamento_max == 1 && e.disco_localizar_bytes == 0 && e.memoria_localizar_bytes == 0);
    CHECK(e.eficiencia > (3548.0 / 3584) - 1e-9 && e.eficiencia < (3548.0 / 3584) + 1e-9);
    liberar(c);
}

/* ------------------------------------------------------------------ estresse com invariantes */
static unsigned long long semente_rand;

static unsigned long long proximo_rand(void) {                   /* gerador simples e deterministico */
    semente_rand = semente_rand * 6364136223846793005ULL + 1442695040888963407ULL;
    return semente_rand >> 33;
}

static void verifica_invariantes(const Contigua *c) {
    int n_arq = contigua_num_arquivos(c), k, b, ocupados = 0;
    char *mapa = malloc((size_t)c->disco->num_blocos + 1);
    unsigned char *usado = calloc((size_t)c->disco->num_blocos, 1);

    for (k = 0; k < n_arq; k++) {
        const Arquivo *a = contigua_arquivo(c, k);

        CHECK(a->inicio >= 0 && a->inicio + a->n_blocos <= c->disco->num_blocos);
        for (b = 0; b < a->n_blocos; b++) {
            int i = a->inicio + b;

            CHECK(!usado[i]);                               /* nenhum bloco em dois arquivos */
            usado[i] = 1;
            CHECK(!disco_esta_livre(c->disco, i));
            CHECK(disco_tipo(c->disco, i) == BLOCO_DADOS);
            ocupados++;
        }
    }
    CHECK(disco_total_livres(c->disco) == c->disco->num_blocos - ocupados);
    contigua_mapa(c, mapa);
    for (k = 0; k < c->disco->num_blocos; k++)
        CHECK((mapa[k] == '.') == (usado[k] == 0));
    free(mapa);
    free(usado);
}

static void test_estresse(void) {
    int pol, comp, semente, passo;

    for (pol = 0; pol < 3; pol++)
        for (comp = 0; comp <= 1; comp++)
            for (semente = 0; semente < 10; semente++) {
                Contigua *c = nova(64, 512, (Politica)pol, comp);
                Estatisticas e;

                semente_rand = (unsigned long long)(semente + 1);
                for (passo = 0; passo < 200; passo++) {
                    char nome[16];
                    int n = contigua_num_arquivos(c);

                    sprintf(nome, "f%d", passo);
                    contigua_criar(c, nome, 1 + (long)(proximo_rand() % 8000));
                    if (proximo_rand() % 10 < 4 && n > 0)
                        contigua_remover(c, contigua_arquivo(c, (int)(proximo_rand() % (unsigned long long)n))->nome);
                    verifica_invariantes(c);
                }
                contigua_estatisticas(c, &e);
                if (comp)
                    CHECK(e.falhas_frag_externa == 0);
                liberar(c);
            }
}

int main(void) {
    test_disco();
    caso_enunciado(0);
    caso_enunciado(1);
    test_politicas();
    test_falhas();
    test_erros_e_leitura();
    test_metricas();
    test_estresse();

    printf("%d verificacoes, %d falhas\n", total, falhas);
    return falhas == 0 ? 0 : 1;
}
