#include "contigua.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- utilitários */
static Resultado novo_resultado(int ok, Motivo motivo) {
    Resultado r;

    memset(&r, 0, sizeof r);
    r.ok = ok;
    r.motivo = motivo;
    r.bloco = -1;
    return r;
}

/* "0-2" para uma faixa de blocos, "7" para um bloco só. */
static void faixa(char *buf, size_t tam, int inicio, int n) {
    if (n <= 0)
        snprintf(buf, tam, "nenhum");
    else if (n == 1)
        snprintf(buf, tam, "%d", inicio);
    else
        snprintf(buf, tam, "%d-%d", inicio, inicio + n - 1);
}

static int indice_do_arquivo(const Contigua *c, const char *nome) {
    int k;

    for (k = 0; k < c->num_arquivos; k++)
        if (strcmp(c->arquivos[k].nome, nome) == 0)
            return k;
    return -1;
}

static int garantir_capacidade(Contigua *c) {
    Arquivo *novo;
    int nova_cap;

    if (c->num_arquivos < c->cap_arquivos)
        return 0;
    nova_cap = c->cap_arquivos * 2;
    novo = realloc(c->arquivos, sizeof(Arquivo) * (size_t)nova_cap);
    if (novo == NULL)
        return -1;
    c->arquivos = novo;
    c->cap_arquivos = nova_cap;
    return 0;
}

/* ---------------------------------------------------------------- ciclo de vida */
Contigua *contigua_nova(Disco *disco, Politica politica, int compactacao) {
    Contigua *c;

    if (disco == NULL)
        return NULL;
    c = calloc(1, sizeof *c);
    if (c == NULL)
        return NULL;
    c->disco = disco;
    c->politica = politica;
    c->compactacao = compactacao != 0;
    c->cap_arquivos = 16;
    c->arquivos = malloc(sizeof(Arquivo) * (size_t)c->cap_arquivos);
    c->buracos = malloc(sizeof(Buraco) * (size_t)DISCO_MAX_BURACOS(disco));
    if (c->arquivos == NULL || c->buracos == NULL) {
        contigua_destruir(c);
        return NULL;
    }
    return c;
}

void contigua_destruir(Contigua *c) {
    if (c == NULL)
        return;
    free(c->arquivos);
    free(c->buracos);
    free(c);
}

/* ---------------------------------------------------------------- política (slide 5) */
/* Escolhe, entre os buracos que comportam n blocos, o indicado pela política.
 * `buracos` vem em ordem de endereço e só trocamos de escolha quando o novo candidato
 * é estritamente melhor, então no empate vence o menor endereço.
 * Devolve o índice em `buracos`, ou -1 se nenhum buraco comporta n blocos. */
static int escolher_buraco(const Contigua *c, const Buraco *buracos, int qtd, int n) {
    int k, escolhido = -1;

    for (k = 0; k < qtd; k++) {
        if (buracos[k].tamanho < n)
            continue;
        if (escolhido < 0) {
            escolhido = k;
            if (c->politica == POLITICA_FIRST)
                break;                                    /* first fit: o primeiro que cabe */
        } else if (c->politica == POLITICA_BEST && buracos[k].tamanho < buracos[escolhido].tamanho) {
            escolhido = k;                                /* best fit: o menor que cabe */
        } else if (c->politica == POLITICA_WORST && buracos[k].tamanho > buracos[escolhido].tamanho) {
            escolhido = k;                                /* worst fit: o maior de todos */
        }
    }
    return escolhido;
}

/* ---------------------------------------------------------------- compactação (slide 5) */
static int comparar_inicio(const void *a, const void *b) {
    const Arquivo *x = (const Arquivo *)a;
    const Arquivo *y = (const Arquivo *)b;

    return (x->inicio > y->inicio) - (x->inicio < y->inicio);
}

long contigua_compactar(Contigua *c) {
    long movidos = 0;
    int proximo = 0, k, b;

    qsort(c->arquivos, (size_t)c->num_arquivos, sizeof(Arquivo), comparar_inicio);
    for (k = 0; k < c->num_arquivos; k++) {
        Arquivo *a = &c->arquivos[k];

        if (a->inicio != proximo) {                       /* o arquivo muda de posição */
            for (b = 0; b < a->n_blocos; b++)
                disco_liberar(c->disco, a->inicio + b);
            a->inicio = proximo;
            for (b = 0; b < a->n_blocos; b++)
                disco_ocupar(c->disco, a->inicio + b, a->nome, BLOCO_DADOS);
            movidos += a->n_blocos;                       /* conta todos os blocos dele */
        }
        proximo += a->n_blocos;
    }
    c->blocos_movidos += movidos;
    c->compactacoes++;
    return movidos;
}

/* ---------------------------------------------------------------- comandos (slide 4) */
Resultado contigua_criar(Contigua *c, const char *nome, long tamanho) {
    Resultado r;
    char extra[64] = "";
    char blocos[32];
    long n_longo, bloco_bytes = c->disco->tam_bloco;
    int livres, maior, qtd, escolhido, n, b;
    Arquivo *novo;

    if (nome == NULL || nome[0] == '\0' || strlen(nome) >= TAM_NOME) {
        r = novo_resultado(0, MOTIVO_NOME_INVALIDO);
        snprintf(r.mensagem, MAX_MSG, "erro: nome invalido (de 1 a %d caracteres)", TAM_NOME - 1);
        return r;
    }
    if (indice_do_arquivo(c, nome) >= 0) {
        r = novo_resultado(0, MOTIVO_NOME_EXISTENTE);
        snprintf(r.mensagem, MAX_MSG, "erro: o arquivo %s ja existe", nome);
        return r;
    }
    if (tamanho <= 0) {
        r = novo_resultado(0, MOTIVO_TAMANHO_INVALIDO);
        snprintf(r.mensagem, MAX_MSG, "erro: o tamanho deve ser maior que zero");
        return r;
    }

    n_longo = tamanho / bloco_bytes + (tamanho % bloco_bytes != 0);   /* ceil(tamanho / B) */
    disco_resumo_livres(c->disco, &livres, NULL, &maior);

    if (n_longo > livres) {                                           /* falta de espaco */
        c->falhas_falta_espaco++;
        r = novo_resultado(0, MOTIVO_FALTA_ESPACO);
        snprintf(r.mensagem, MAX_MSG, "falha por falta de espaco (%d livres, precisa de %ld)", livres, n_longo);
        return r;
    }
    n = (int)n_longo;

    if (garantir_capacidade(c) != 0) {
        r = novo_resultado(0, MOTIVO_MEMORIA);
        snprintf(r.mensagem, MAX_MSG, "erro: sem memoria para registrar o arquivo");
        return r;
    }

    qtd = disco_buracos(c->disco, c->buracos, DISCO_MAX_BURACOS(c->disco));
    escolhido = escolher_buraco(c, c->buracos, qtd, n);
    if (escolhido < 0) {                                              /* fragmentacao externa */
        long movidos;

        if (!c->compactacao) {
            c->falhas_frag_externa++;
            r = novo_resultado(0, MOTIVO_FRAG_EXTERNA);
            snprintf(r.mensagem, MAX_MSG, "falha por fragmentacao externa (%d livres, maior buraco com %d)",
                     livres, maior);
            return r;
        }
        movidos = contigua_compactar(c);
        snprintf(extra, sizeof extra, " [compactacao moveu %ld blocos]", movidos);
        qtd = disco_buracos(c->disco, c->buracos, DISCO_MAX_BURACOS(c->disco));
        escolhido = escolher_buraco(c, c->buracos, qtd, n);
        if (escolhido < 0) {                                          /* nao deveria acontecer */
            r = novo_resultado(0, MOTIVO_FRAG_EXTERNA);
            snprintf(r.mensagem, MAX_MSG, "erro interno: nenhum buraco apos a compactacao");
            return r;
        }
    }

    novo = &c->arquivos[c->num_arquivos];
    memset(novo, 0, sizeof *novo);
    strcpy(novo->nome, nome);                                         /* cabe: strlen < TAM_NOME */
    novo->tamanho = tamanho;
    novo->inicio = c->buracos[escolhido].inicio;                      /* ocupa o inicio do trecho */
    novo->n_blocos = n;
    for (b = 0; b < n; b++)
        disco_ocupar(c->disco, novo->inicio + b, nome, BLOCO_DADOS);
    c->num_arquivos++;
    c->criacoes_ok++;

    faixa(blocos, sizeof blocos, novo->inicio, n);
    r = novo_resultado(1, MOTIVO_NENHUM);
    snprintf(r.mensagem, MAX_MSG, "%s: blocos %s (%d blocos)%s", nome, blocos, n, extra);
    return r;
}

Resultado contigua_remover(Contigua *c, const char *nome) {
    Resultado r;
    char blocos[32];
    int k, b;

    k = (nome == NULL) ? -1 : indice_do_arquivo(c, nome);
    if (k < 0) {
        r = novo_resultado(0, MOTIVO_INEXISTENTE);
        snprintf(r.mensagem, MAX_MSG, "erro: o arquivo %s nao existe", nome == NULL ? "" : nome);
        return r;
    }
    faixa(blocos, sizeof blocos, c->arquivos[k].inicio, c->arquivos[k].n_blocos);
    r = novo_resultado(1, MOTIVO_NENHUM);
    snprintf(r.mensagem, MAX_MSG, "%s removido: blocos %s liberados", c->arquivos[k].nome, blocos);
    for (b = 0; b < c->arquivos[k].n_blocos; b++)
        disco_liberar(c->disco, c->arquivos[k].inicio + b);
    c->arquivos[k] = c->arquivos[c->num_arquivos - 1];                /* tira da lista */
    c->num_arquivos--;
    return r;
}

Resultado contigua_ler(Contigua *c, const char *nome, long offset) {
    Resultado r;
    const Arquivo *a;

    a = (nome == NULL) ? NULL : contigua_buscar(c, nome);
    if (a == NULL) {
        r = novo_resultado(0, MOTIVO_INEXISTENTE);
        snprintf(r.mensagem, MAX_MSG, "erro: o arquivo %s nao existe", nome == NULL ? "" : nome);
        return r;
    }
    if (offset < 0 || offset >= a->tamanho) {
        r = novo_resultado(0, MOTIVO_OFFSET_INVALIDO);
        snprintf(r.mensagem, MAX_MSG, "erro: offset %ld alem do fim do arquivo (%ld bytes)", offset, a->tamanho);
        return r;
    }
    r = novo_resultado(1, MOTIVO_NENHUM);
    r.bloco = a->inicio + (int)(offset / c->disco->tam_bloco);
    r.leituras = 1;                                                   /* contigua: sempre 1 leitura */
    disco_registrar_leitura(c->disco, 1);
    c->acessos++;
    snprintf(r.mensagem, MAX_MSG, "%s, byte %ld: bloco %d, 1 leitura", nome, offset, r.bloco);
    return r;
}

void contigua_mapa(const Contigua *c, char *saida) {
    disco_mapa(c->disco, saida);
}

/* ---------------------------------------------------------------- consultas e métricas */
const Arquivo *contigua_buscar(const Contigua *c, const char *nome) {
    int k = indice_do_arquivo(c, nome);

    return k < 0 ? NULL : &c->arquivos[k];
}

int contigua_num_arquivos(const Contigua *c) {
    return c->num_arquivos;
}

const Arquivo *contigua_arquivo(const Contigua *c, int indice) {
    if (indice < 0 || indice >= c->num_arquivos)
        return NULL;
    return &c->arquivos[indice];
}

long contigua_fragmentacao_interna(const Contigua *c) {
    long total = 0;
    int k;

    for (k = 0; k < c->num_arquivos; k++)
        total += (long)c->arquivos[k].n_blocos * c->disco->tam_bloco - c->arquivos[k].tamanho;
    return total;
}

void contigua_estatisticas(const Contigua *c, Estatisticas *e) {
    int livres, buracos, maior, ocupados, k;
    double bytes = 0;

    memset(e, 0, sizeof *e);
    disco_resumo_livres(c->disco, &livres, &buracos, &maior);
    ocupados = c->disco->num_blocos - livres;
    for (k = 0; k < c->num_arquivos; k++)
        bytes += (double)c->arquivos[k].tamanho;

    e->ocupacao = (double)ocupados / c->disco->num_blocos;
    e->blocos_ocupados = ocupados;
    e->blocos_livres = livres;
    e->criacoes_ok = c->criacoes_ok;
    e->falhas_falta_espaco = c->falhas_falta_espaco;
    e->falhas_frag_externa = c->falhas_frag_externa;
    e->buracos = buracos;
    e->maior_buraco = maior;
    e->frag_interna_bytes = contigua_fragmentacao_interna(c);
    e->disco_localizar_bytes = 0;                                     /* sem ponteiros no disco */
    e->memoria_localizar_bytes = 0;                                   /* nem na memoria */
    e->espalhamento_medio = c->num_arquivos > 0 ? 1.0 : 0.0;          /* cada arquivo e 1 trecho */
    e->espalhamento_max = c->num_arquivos > 0 ? 1 : 0;
    e->blocos_movidos = c->blocos_movidos;
    e->compactacoes = c->compactacoes;
    e->leituras_por_acesso = c->acessos > 0 ? (double)c->disco->leituras / (double)c->acessos : 0.0;
    e->eficiencia = ocupados > 0 ? bytes / ((double)ocupados * c->disco->tam_bloco) : 0.0;
}
