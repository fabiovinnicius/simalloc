#include "encadeada.h"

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

static int indice_do_arquivo(const Encadeada *m, const char *nome) {
    int k;

    for (k = 0; k < m->num_arquivos; k++)
        if (strcmp(m->arquivos[k].nome, nome) == 0)
            return k;
    return -1;
}

static int garantir_capacidade(Encadeada *m) {
    ArquivoEncadeado *novo;
    int nova_cap;

    if (m->num_arquivos < m->cap_arquivos)
        return 0;
    nova_cap = m->cap_arquivos * 2;
    novo = realloc(m->arquivos, sizeof(ArquivoEncadeado) * (size_t)nova_cap);
    if (novo == NULL)
        return -1;
    m->arquivos = novo;
    m->cap_arquivos = nova_cap;
    return 0;
}

/* Escreve a cadeia como trechos, na ordem da cadeia: "3-7,10". Se não couber
 * em `tam` bytes, corta e termina em ",..." (sempre há espaço reservado para isso). */
static void descrever_cadeia(const Encadeada *m, int primeiro, char *buf, size_t tam) {
    char pedaco[32];
    size_t usado = 0, n;
    int b = primeiro;

    buf[0] = '\0';
    while (b != ENC_FIM) {
        int inicio = b, fim = b;

        while (m->prox[fim] == fim + 1)               /* estende o trecho contíguo */
            fim = m->prox[fim];
        b = m->prox[fim];
        if (inicio == fim)
            snprintf(pedaco, sizeof pedaco, "%s%d", usado ? "," : "", inicio);
        else
            snprintf(pedaco, sizeof pedaco, "%s%d-%d", usado ? "," : "", inicio, fim);
        n = strlen(pedaco);
        if (usado + n + 5 > tam) {                    /* 4 de ",..." + '\0' */
            strcpy(buf + usado, ",...");
            return;
        }
        strcpy(buf + usado, pedaco);
        usado += n;
    }
}

/* ---------------------------------------------------------------- ciclo de vida */
Encadeada *encadeada_nova(Disco *disco) {
    Encadeada *m;
    int i;

    if (disco == NULL || disco->tam_bloco <= disco->tam_ponteiro)
        return NULL;
    m = calloc(1, sizeof *m);
    if (m == NULL)
        return NULL;
    m->disco = disco;
    m->cap_arquivos = 16;
    m->arquivos = malloc(sizeof(ArquivoEncadeado) * (size_t)m->cap_arquivos);
    m->prox = malloc(sizeof(int) * (size_t)disco->num_blocos);
    if (m->arquivos == NULL || m->prox == NULL) {
        encadeada_destruir(m);
        return NULL;
    }
    for (i = 0; i < disco->num_blocos; i++)
        m->prox[i] = ENC_FIM;
    return m;
}

void encadeada_destruir(Encadeada *m) {
    if (m == NULL)
        return;
    free(m->arquivos);
    free(m->prox);
    free(m);
}

int encadeada_util_por_bloco(const Encadeada *m) {
    return m->disco->tam_bloco - m->disco->tam_ponteiro;
}

/* ---------------------------------------------------------------- comandos */
Resultado encadeada_criar(Encadeada *m, const char *nome, long tamanho) {
    Resultado r;
    char blocos[160];
    long util = encadeada_util_por_bloco(m), n_longo;
    int livres, n, k, atual, anterior = ENC_FIM, primeiro = ENC_FIM;
    ArquivoEncadeado *novo;

    if (nome == NULL || nome[0] == '\0' || strlen(nome) >= TAM_NOME) {
        r = novo_resultado(0, MOTIVO_NOME_INVALIDO);
        snprintf(r.mensagem, MAX_MSG, "erro: nome invalido (de 1 a %d caracteres)", TAM_NOME - 1);
        return r;
    }
    if (indice_do_arquivo(m, nome) >= 0) {
        r = novo_resultado(0, MOTIVO_NOME_EXISTENTE);
        snprintf(r.mensagem, MAX_MSG, "erro: o arquivo %s ja existe", nome);
        return r;
    }
    if (tamanho <= 0) {
        r = novo_resultado(0, MOTIVO_TAMANHO_INVALIDO);
        snprintf(r.mensagem, MAX_MSG, "erro: o tamanho deve ser maior que zero");
        return r;
    }

    n_longo = tamanho / util + (tamanho % util != 0);                 /* ceil(T / (B - p)) */
    livres = disco_total_livres(m->disco);
    if (n_longo > livres) {                    /* checado ANTES de tocar no disco: criar e atomico */
        m->falhas_falta_espaco++;
        r = novo_resultado(0, MOTIVO_FALTA_ESPACO);
        snprintf(r.mensagem, MAX_MSG, "falha por falta de espaco (%d livres, precisa de %ld)", livres, n_longo);
        return r;
    }
    if (garantir_capacidade(m) != 0) {
        r = novo_resultado(0, MOTIVO_MEMORIA);
        snprintf(r.mensagem, MAX_MSG, "erro: sem memoria para registrar o arquivo");
        return r;
    }
    n = (int)n_longo;

    /* Menor bloco livre, um por vez. Depois de ocupar o bloco x, todos os blocos
     * abaixo de x estao ocupados, entao o proximo menor livre esta acima de x:
     * basta continuar a varredura dali (mesmo resultado que chamar
     * disco_menor_livre n vezes, sem recomecar do zero). */
    atual = disco_menor_livre(m->disco);
    for (k = 0; k < n; k++) {
        while (!disco_esta_livre(m->disco, atual))
            atual++;
        disco_ocupar(m->disco, atual, nome, BLOCO_DADOS);
        m->prox[atual] = ENC_FIM;                                     /* grava o ponteiro no bloco */
        if (anterior == ENC_FIM)
            primeiro = atual;
        else
            m->prox[anterior] = atual;
        anterior = atual;
    }

    novo = &m->arquivos[m->num_arquivos];
    memset(novo, 0, sizeof *novo);
    strcpy(novo->nome, nome);                                         /* cabe: strlen < TAM_NOME */
    novo->tamanho = tamanho;
    novo->primeiro = primeiro;
    novo->n_blocos = n;
    m->num_arquivos++;
    m->criacoes_ok++;

    descrever_cadeia(m, primeiro, blocos, sizeof blocos);
    r = novo_resultado(1, MOTIVO_NENHUM);
    snprintf(r.mensagem, MAX_MSG, "%s: blocos %s (%d blocos)", nome, blocos, n);
    return r;
}

Resultado encadeada_remover(Encadeada *m, const char *nome) {
    Resultado r;
    char blocos[160];
    int k, b, seguinte;

    k = (nome == NULL) ? -1 : indice_do_arquivo(m, nome);
    if (k < 0) {
        r = novo_resultado(0, MOTIVO_INEXISTENTE);
        snprintf(r.mensagem, MAX_MSG, "erro: o arquivo %s nao existe", nome == NULL ? "" : nome);
        return r;
    }
    descrever_cadeia(m, m->arquivos[k].primeiro, blocos, sizeof blocos);
    r = novo_resultado(1, MOTIVO_NENHUM);
    snprintf(r.mensagem, MAX_MSG, "%s removido: blocos %s liberados", m->arquivos[k].nome, blocos);

    /* Para achar o bloco seguinte e preciso ler o ponteiro do bloco atual no
     * disco: n - 1 leituras (o ultimo nao precisa ser lido). */
    for (b = m->arquivos[k].primeiro; b != ENC_FIM; b = seguinte) {
        seguinte = m->prox[b];
        m->prox[b] = ENC_FIM;
        disco_liberar(m->disco, b);
    }
    m->leituras_remocao += m->arquivos[k].n_blocos - 1;
    m->remocoes++;
    m->arquivos[k] = m->arquivos[m->num_arquivos - 1];                /* tira da lista */
    m->num_arquivos--;
    return r;
}

Resultado encadeada_ler(Encadeada *m, const char *nome, long offset) {
    Resultado r;
    const ArquivoEncadeado *a;
    long alvo, passo;
    int b;

    a = (nome == NULL) ? NULL : encadeada_buscar(m, nome);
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
    /* Percorre a cadeia de verdade: cada bloco visitado e uma leitura de disco
     * (e ao ler o bloco que se descobre o ponteiro para o proximo). */
    alvo = offset / encadeada_util_por_bloco(m);
    b = a->primeiro;
    for (passo = 0; passo < alvo; passo++)
        b = m->prox[b];

    r = novo_resultado(1, MOTIVO_NENHUM);
    r.bloco = b;
    r.leituras = (int)alvo + 1;
    disco_registrar_leitura(m->disco, r.leituras);
    m->acessos++;
    snprintf(r.mensagem, MAX_MSG, "%s, byte %ld: bloco %d, %d leitura%s", nome, offset, b, r.leituras,
             r.leituras == 1 ? "" : "s");
    return r;
}

void encadeada_mapa(const Encadeada *m, char *saida) {
    disco_mapa(m->disco, saida);
}

int encadeada_blocos(const Encadeada *m, const char *nome, int *blocos, char *indireto, int cap) {
    const ArquivoEncadeado *a = (nome == NULL) ? NULL : encadeada_buscar(m, nome);
    int b, k = 0;

    if (a == NULL)
        return 0;
    for (b = a->primeiro; b != ENC_FIM; b = m->prox[b], k++)
        if (k < cap) {
            blocos[k] = b;
            indireto[k] = 0;
        }
    return k;
}

/* ---------------------------------------------------------------- consultas e métricas */
const ArquivoEncadeado *encadeada_buscar(const Encadeada *m, const char *nome) {
    int k = indice_do_arquivo(m, nome);

    return k < 0 ? NULL : &m->arquivos[k];
}

int encadeada_num_arquivos(const Encadeada *m) {
    return m->num_arquivos;
}

const ArquivoEncadeado *encadeada_arquivo(const Encadeada *m, int indice) {
    if (indice < 0 || indice >= m->num_arquivos)
        return NULL;
    return &m->arquivos[indice];
}

long encadeada_fragmentacao_interna(const Encadeada *m) {
    long total = 0, util = encadeada_util_por_bloco(m);
    int k;

    for (k = 0; k < m->num_arquivos; k++)
        total += (long)m->arquivos[k].n_blocos * util - m->arquivos[k].tamanho;
    return total;
}

void encadeada_estatisticas(const Encadeada *m, Estatisticas *e) {
    int livres, buracos, maior, ocupados, k, b, trechos, soma_trechos = 0;
    long blocos_dados = 0;
    double bytes = 0;

    memset(e, 0, sizeof *e);
    disco_resumo_livres(m->disco, &livres, &buracos, &maior);
    ocupados = m->disco->num_blocos - livres;
    for (k = 0; k < m->num_arquivos; k++) {
        const ArquivoEncadeado *a = &m->arquivos[k];

        bytes += (double)a->tamanho;
        blocos_dados += a->n_blocos;
        trechos = 1;                                  /* novo trecho a cada salto na cadeia */
        for (b = a->primeiro; m->prox[b] != ENC_FIM; b = m->prox[b])
            if (m->prox[b] != b + 1)
                trechos++;
        soma_trechos += trechos;
        if (trechos > e->espalhamento_max)
            e->espalhamento_max = trechos;
    }

    e->ocupacao = (double)ocupados / m->disco->num_blocos;
    e->blocos_ocupados = ocupados;
    e->blocos_livres = livres;
    e->criacoes_ok = m->criacoes_ok;
    e->falhas_falta_espaco = m->falhas_falta_espaco;
    e->falhas_frag_externa = 0;                                       /* nunca acontece */
    e->buracos = buracos;
    e->maior_buraco = maior;
    e->frag_interna_bytes = encadeada_fragmentacao_interna(m);
    e->disco_localizar_bytes = blocos_dados * m->disco->tam_ponteiro; /* 1 ponteiro por bloco */
    e->memoria_localizar_bytes = 0;
    e->espalhamento_medio = m->num_arquivos > 0 ? (double)soma_trechos / m->num_arquivos : 0.0;
    e->blocos_movidos = 0;
    e->compactacoes = 0;
    e->leituras_por_acesso = m->acessos > 0 ? (double)m->disco->leituras / (double)m->acessos : 0.0;
    e->eficiencia = ocupados > 0 ? bytes / ((double)ocupados * m->disco->tam_bloco) : 0.0;
}
