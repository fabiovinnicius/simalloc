/*
 * sim_api.h - CONTRATO entre a minha parte (carga, metricas, estat,
 * experimentos) e o resto do simulador (disco, mecanismos, setup).
 *
 * Quem implementa o disco/mecanismos (Fabio, Samir, Joao Felipe) deve
 * oferecer exatamente estas funcoes. Se os nomes forem outros, basta
 * ajustar aqui ou escrever um adaptador fino.
 */
#ifndef SIM_API_H
#define SIM_API_H

typedef enum { M_CONTIGUA, M_ENCADEADA, M_FAT, M_INODE } Metodo;
typedef enum { POL_FIRST, POL_BEST, POL_WORST } PoliticaSim;
typedef enum { DIST_UNIFORME, DIST_PEQUENOS } Distribuicao;

/* Um campo por chave da secao 4 do enunciado. */
typedef struct {
    int blocos;                 /* blocos            */
    int tam_bloco;              /* tam_bloco         */
    int tam_ponteiro;           /* tam_ponteiro      */
    PoliticaSim politica;       /* politica          */
    int compactacao;            /* compactacao: 0/1  */
    int diretos;                /* diretos (D)       */
    int arquivos;               /* tentativas da carga automatica */
    long tam_min, tam_max;      /* tam_min, tam_max  */
    Distribuicao distribuicao;  /* distribuicao      */
    double prob_remocao;        /* prob_remocao      */
    unsigned long long semente; /* semente           */
} Config;

/* Codigos de retorno de criar/remover/ler */
enum {
    SIM_OK = 0,
    SIM_ERR_ESPACO = 1,    /* falta de espaco                    */
    SIM_ERR_FRAG = 2,      /* fragmentacao externa (so contigua) */
    SIM_ERR_EXISTE = 3,    /* criar: nome ja existe              */
    SIM_ERR_INEXISTE = 4,  /* remover/ler: arquivo nao existe    */
    SIM_ERR_OFFSET = 5,    /* ler: offset alem do fim            */
    SIM_ERR_INVALIDO = 6   /* nome/tamanho invalido              */
};

typedef struct { const char *nome; long tam; } ArquivoInfo;

/* Fotografia somente-leitura do disco (ponteiros validos ate a proxima
 * operacao que altere o disco). */
typedef struct {
    int blocos;                /* N                                        */
    const int *dono;           /* dono[i] = indice do arquivo em arqs[],
                                  ou -1 se o bloco i esta livre            */
    const char *indireto;      /* indireto[i] = 1 se o bloco i e indireto
                                  de i-node (0 caso contrario)             */
    int n_arq;                 /* arquivos existentes                      */
    const ArquivoInfo *arqs;   /* em ORDEM DE CRIACAO (remover tira da fila,
                                  os demais mantem a ordem relativa)       */
} VisaoDisco;

/* Contadores que o simulador mantem; metricas.c so le/escreve aqui. */
typedef struct {
    long tentativas, criados;
    long falhas_espaco, falhas_frag;
    long blocos_movidos;        /* a compactacao soma aqui         */
    double ocup_1a_frag;        /* ocupacao na 1a falha por frag.  (-1 = nunca) */
    double ocup_1a_espaco;      /* idem, para falta de espaco      (-1 = nunca) */
} Contadores;

typedef struct Sim Sim;

Sim *sim_novo(const Config *cfg, Metodo m);   /* disco vazio */
void sim_liberar(Sim *s);

/* Ao final de sim_criar, chamar: contadores_registrar_criacao(&s->k, rc);
 * (sem contar rc == SIM_ERR_EXISTE; a funcao ja ignora). */
int sim_criar(Sim *s, const char *nome, long tam);
int sim_remover(Sim *s, const char *nome);
int sim_ler(Sim *s, const char *nome, long offset, int *leituras); /* nao altera o disco */

/* Mapa em uma linha (num_blocos + 1 bytes em saida), formato da secao 4. */
void sim_mapa(const Sim *s, char *saida);

void sim_visao(const Sim *s, VisaoDisco *v);
Contadores *sim_contadores(Sim *s);

/* Listagem barata (O(1)): arquivos existentes em ordem de criacao. Usada pela
 * carga automatica para escolher quem remover sem montar a visao inteira. */
int sim_n_arquivos(const Sim *s);
const char *sim_nome_arquivo(const Sim *s, int idx);

/* 1 se o mecanismo foi compilado (sim_novo nao devolve NULL por falta dele). */
int sim_disponivel(Metodo m);
/* "real" (src/) ou "provisorio" (provisorio/): vai para a coluna impl do CSV. */
const char *sim_origem(Metodo m);

#endif
