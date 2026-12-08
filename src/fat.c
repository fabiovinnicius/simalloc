#include "fat.h"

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

static int indice_do_arquivo(const Fat *m, const char *nome) {
    int k;

    for (k = 0; k < m->num_arquivos; k++)
        if (strcmp(m->arquivos[k].nome, nome) == 0)
            return k;
    return -1;
}

static int garantir_capacidade(Fat *m) {
    ArquivoFat *novo;
    int nova_cap;

    if (m->num_arquivos < m->cap_arquivos)
        return 0;
    nova_cap = m->cap_arquivos * 2;
    novo = realloc(m->arquivos, sizeof(ArquivoFat) * (size_t)nova_cap);
    if (novo == NULL)
        return -1;
    m->arquivos = novo;
    m->cap_arquivos = nova_cap;
    return 0;
}

/* Escreve a cadeia como trechos, na ordem da cadeia: "3-6,9-10". Se não couber
 * em `tam` bytes, corta e termina em ",...". */
static void descrever_cadeia(const Fat *m, int primeiro, char *buf, size_t tam) {
    char pedaco[32];
    size_t usado = 0, n;
    int b = primeiro;

    buf[0] = '\0';
    while (b != FAT_FIM) {
        int inicio = b, fim = b;

        while (m->tabela[fim] == fim + 1)             /* estende o trecho contíguo */
            fim = m->tabela[fim];
        b = m->tabela[fim];
        if (inicio == fim)
            snprintf(pedaco, sizeof pedaco, "%s%d", usado ? "," : "", inicio);
        else
            snprintf(pedaco, sizeof pedaco, "%s%d-%d", usado ? "," : "", inicio, fim);
        n = strlen(pedaco);
        if (usado + n + 5 > tam) {
            strcpy(buf + usado, ",...");
            return;
        }
        strcpy(buf + usado, pedaco);
        usado += n;
    }
}

/* ---------------------------------------------------------------- ciclo de vida */
Fat *fat_nova(Disco *disco) {
    Fat *m;
    int i;

    if (disco == NULL)
        return NULL;
    m = calloc(1, sizeof *m);
    if (m == NULL)
        return NULL;
    m->disco = disco;
    m->cap_arquivos = 16;
    m->arquivos = malloc(sizeof(ArquivoFat) * (size_t)m->cap_arquivos);
    m->tabela = malloc(sizeof(int) * (size_t)disco->num_blocos);
    if (m->arquivos == NULL || m->tabela == NULL) {
        fat_destruir(m);
        return NULL;
    }
    for (i = 0; i < disco->num_blocos; i++)
        m->tabela[i] = FAT_LIVRE;
    return m;
}

void fat_destruir(Fat *m) {
    if (m == NULL)
        return;
    free(m->arquivos);
    free(m->tabela);
    free(m);
}

long fat_memoria_bytes(const Fat *m) {
    return (long)m->disco->num_blocos * m->disco->tam_ponteiro;      /* uma entrada por bloco */
}

/* ---------------------------------------------------------------- comandos */
Resultado fat_criar(Fat *m, const char *nome, long tamanho) {
    Resultado r;
    char blocos[160];
    long bloco_bytes = m->disco->tam_bloco, n_longo;
    int livres, n, k, atual, anterior = FAT_FIM, primeiro = FAT_FIM;
    ArquivoFat *novo;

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

    n_longo = tamanho / bloco_bytes + (tamanho % bloco_bytes != 0); /* ceil(T / B) */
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

    /* Menor bloco livre, um por vez (mesma varredura incremental da encadeada:
     * apos ocupar x, nao ha livre abaixo de x). A cadeia e gravada na tabela. */
    atual = disco_menor_livre(m->disco);
    for (k = 0; k < n; k++) {
        while (!disco_esta_livre(m->disco, atual))
            atual++;
        disco_ocupar(m->disco, atual, nome, BLOCO_DADOS);
        m->tabela[atual] = FAT_FIM;
        if (anterior == FAT_FIM)
            primeiro = atual;
        else
            m->tabela[anterior] = atual;
        anterior = atual;
    }

    novo = &m->arquivos[m->num_arquivos];
    memset(novo, 0, sizeof *novo);
    strcpy(novo->nome, nome);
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

Resultado fat_remover(Fat *m, const char *nome) {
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

    for (b = m->arquivos[k].primeiro; b != FAT_FIM; b = seguinte) {   /* so memoria: 0 leituras */
        seguinte = m->tabela[b];
        m->tabela[b] = FAT_LIVRE;
        disco_liberar(m->disco, b);
    }
    m->remocoes++;
    m->arquivos[k] = m->arquivos[m->num_arquivos - 1];
    m->num_arquivos--;
    return r;
}

Resultado fat_ler(Fat *m, const char *nome, long offset) {
    Resultado r;
    const ArquivoFat *a;
    long alvo, passo;
    int b;

    a = (nome == NULL) ? NULL : fat_buscar(m, nome);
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
    /* A cadeia e percorrida na tabela (memoria); so o bloco de dados e lido do disco. */
    alvo = offset / m->disco->tam_bloco;
    b = a->primeiro;
    for (passo = 0; passo < alvo; passo++)
        b = m->tabela[b];

    r = novo_resultado(1, MOTIVO_NENHUM);
    r.bloco = b;
    r.leituras = 1;
    disco_registrar_leitura(m->disco, 1);
    m->acessos++;
    snprintf(r.mensagem, MAX_MSG, "%s, byte %ld: bloco %d, 1 leitura", nome, offset, b);
    return r;
}

void fat_mapa(const Fat *m, char *saida) {
    disco_mapa(m->disco, saida);
}

int fat_blocos(const Fat *m, const char *nome, int *blocos, char *indireto, int cap) {
    const ArquivoFat *a = (nome == NULL) ? NULL : fat_buscar(m, nome);
    int b, k = 0;

    if (a == NULL)
        return 0;
    for (b = a->primeiro; b != FAT_FIM; b = m->tabela[b], k++)
        if (k < cap) {
            blocos[k] = b;
            indireto[k] = 0;
        }
    return k;
}

/* ---------------------------------------------------------------- consultas e métricas */
const ArquivoFat *fat_buscar(const Fat *m, const char *nome) {
    int k = indice_do_arquivo(m, nome);

    return k < 0 ? NULL : &m->arquivos[k];
}

int fat_num_arquivos(const Fat *m) {
    return m->num_arquivos;
}

const ArquivoFat *fat_arquivo(const Fat *m, int indice) {
    if (indice < 0 || indice >= m->num_arquivos)
        return NULL;
    return &m->arquivos[indice];
}

long fat_fragmentacao_interna(const Fat *m) {
    long total = 0;
    int k;

    for (k = 0; k < m->num_arquivos; k++)
        total += (long)m->arquivos[k].n_blocos * m->disco->tam_bloco - m->arquivos[k].tamanho;
    return total;
}

void fat_estatisticas(const Fat *m, Estatisticas *e) {
    int livres, buracos, maior, ocupados, k, b, trechos, soma_trechos = 0;
    double bytes = 0;

    memset(e, 0, sizeof *e);
    disco_resumo_livres(m->disco, &livres, &buracos, &maior);
    ocupados = m->disco->num_blocos - livres;
    for (k = 0; k < m->num_arquivos; k++) {
        const ArquivoFat *a = &m->arquivos[k];

        bytes += (double)a->tamanho;
        trechos = 1;
        for (b = a->primeiro; m->tabela[b] != FAT_FIM; b = m->tabela[b])
            if (m->tabela[b] != b + 1)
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
    e->falhas_frag_externa = 0;
    e->buracos = buracos;
    e->maior_buraco = maior;
    e->frag_interna_bytes = fat_fragmentacao_interna(m);
    e->disco_localizar_bytes = 0;                                     /* ponteiros fora do disco */
    e->memoria_localizar_bytes = fat_memoria_bytes(m);                /* a tabela inteira */
    e->espalhamento_medio = m->num_arquivos > 0 ? (double)soma_trechos / m->num_arquivos : 0.0;
    e->leituras_por_acesso = m->acessos > 0 ? (double)m->disco->leituras / (double)m->acessos : 0.0;
    e->eficiencia = ocupados > 0 ? bytes / ((double)ocupados * m->disco->tam_bloco) : 0.0;
}
