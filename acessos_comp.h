#ifndef ACESSOS_COMP_H
#define ACESSOS_COMP_H


#include "acessos.h"
#include <windows.h>

#define ARQ_CMP_PADRAO "acessos.cmp"
#define ARQ_CAU_PADRAO "acessos.cau"
#define ARQ_DEL_PADRAO "acessos.del"

#define BLOCO_REGISTROS   1000
#define TAM_REG_CMP       33
#define BLOCO_BYTES       (BLOCO_REGISTROS * TAM_REG_CMP)
#define CMP_MAGIC         0x504D4341u   /* "ACMP" */
#define CMP_VERSAO        1u
#define CMP_TAM_CABECALHO 16
#define CMP_TAM_CAB_BLOCO 8

/* o deslocamento do LZSS tem 16 bits: o bloco precisa caber em 64 KB */
typedef char verifica_tamanho_do_bloco[(BLOCO_BYTES <= 65536) ? 1 : -1];

/* posicoes dos campos dentro do registro compactado */
#define CMP_OFF_ID      0
#define CMP_OFF_TEMPO   4
#define CMP_OFF_EVENTO  8
#define CMP_OFF_PRODUTO 9
#define CMP_OFF_USUARIO 13
#define CMP_OFF_SESSAO  17

/* nomes dos arquivos (trocados temporariamente no teste automatico) */
char caminhoCmp[260] = ARQ_CMP_PADRAO;
char caminhoCau[260] = ARQ_CAU_PADRAO;
char caminhoDel[260] = ARQ_DEL_PADRAO;

typedef struct {
    uint32_t id_inicial;
    uint32_t tam_comp;
    uint64_t offset;
} BlocoCmp;

BlocoCmp *dirBlocos = NULL;
uint64_t qtdBlocos = 0;
uint64_t capBlocos = 0;

uint8_t cauda[BLOCO_BYTES];
uint32_t qtdCauda = 0;

uint32_t *removidosCmp = NULL;
uint64_t qtdRemovidos = 0;
uint64_t capRemovidos = 0;

uint64_t ultimoIdCmp = 0;
int cmpExiste = 0;

/* estatisticas da ultima operacao (para os experimentos) */
uint64_t blocosDescomprimidos = 0;
uint64_t registrosComparadosCmp = 0;

const char *motivoErroCmp = "";

static const char *NOMES_EVENTO[4] = {"view", "cart", "remove_from_cart", "purchase"};

/* ---------------------------------------------------------------------- */
/* utilitarios                                                             */
/* ---------------------------------------------------------------------- */

double agoraMs(void) {
    LARGE_INTEGER freq, cont;

    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&cont);
    return 1000.0 * (double)cont.QuadPart / (double)freq.QuadPart;
}

long long tamanhoDoArquivo(const char *nome) {
    FILE *f = fopen(nome, "rb");
    long long tam;

    if (f == NULL) {
        return -1;
    }
    tam = tamanhoArquivo(f);
    fclose(f);
    return tam;
}

void gravar32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

uint32_t ler32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* ---------------------------------------------------------------------- */
/* camada 1: registro compactado                                           */
/* ---------------------------------------------------------------------- */

int diasNoMes(int ano, int mes) {
    static const int dias[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int bissexto = (ano % 4 == 0 && ano % 100 != 0) || (ano % 400 == 0);

    if (mes == 2 && bissexto) {
        return 29;
    }
    return dias[mes - 1];
}

/* dias desde 1970-01-01 (algoritmo "days from civil") */
int64_t diasDesdeEpoca(int ano, int mes, int dia) {
    int64_t era;
    unsigned anoEra, diaAno, diaEra;

    ano -= (mes <= 2);
    era = (ano >= 0 ? ano : ano - 399) / 400;
    anoEra = (unsigned)(ano - era * 400);
    diaAno = (unsigned)((153 * (mes + (mes > 2 ? -3 : 9)) + 2) / 5 + dia - 1);
    diaEra = anoEra * 365 + anoEra / 4 - anoEra / 100 + diaAno;
    return era * 146097 + (int64_t)diaEra - 719468;
}

void dataDeDias(int64_t z, int *ano, int *mes, int *dia) {
    int64_t era;
    unsigned diaEra, anoEra, diaAno, mp;
    int64_t y;

    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    diaEra = (unsigned)(z - era * 146097);
    anoEra = (diaEra - diaEra / 1460 + diaEra / 36524 - diaEra / 146096) / 365;
    y = (int64_t)anoEra + era * 400;
    diaAno = diaEra - (365 * anoEra + anoEra / 4 - anoEra / 100);
    mp = (5 * diaAno + 2) / 153;
    *dia = (int)(diaAno - (153 * mp + 2) / 5 + 1);
    *mes = (int)(mp < 10 ? mp + 3 : mp - 9);
    *ano = (int)(y + (*mes <= 2));
}

static int doisDigitos(const char *s) {
    if (s[0] < '0' || s[0] > '9' || s[1] < '0' || s[1] > '9') {
        return -1;
    }
    return (s[0] - '0') * 10 + (s[1] - '0');
}

/* "AAAA-MM-DD HH:MM:SS" -> segundos desde 1970 */
int dataParaTempo(const char *t, uint32_t *tempo) {
    int ano, mes, dia, h, mi, s, c1, c2;
    int64_t seg;

    if (strlen(t) < 19 || t[4] != '-' || t[7] != '-' || t[10] != ' ' ||
        t[13] != ':' || t[16] != ':') {
        return 0;
    }
    c1 = doisDigitos(t);
    c2 = doisDigitos(t + 2);
    mes = doisDigitos(t + 5);
    dia = doisDigitos(t + 8);
    h = doisDigitos(t + 11);
    mi = doisDigitos(t + 14);
    s = doisDigitos(t + 17);

    if (c1 < 0 || c2 < 0 || mes < 1 || mes > 12 || dia < 1 || h < 0 || h > 23 ||
        mi < 0 || mi > 59 || s < 0 || s > 59) {
        return 0;
    }
    ano = c1 * 100 + c2;
    if (ano < 1970 || ano > 2105 || dia > diasNoMes(ano, mes)) {
        return 0;
    }

    seg = diasDesdeEpoca(ano, mes, dia) * 86400 + h * 3600 + mi * 60 + s;
    if (seg < 0 || seg > 0xFFFFFFFFLL) {
        return 0;
    }
    *tempo = (uint32_t)seg;
    return 1;
}

void tempoParaData(uint32_t tempo, char *saida) {
    int ano, mes, dia;
    uint32_t resto = tempo % 86400;

    dataDeDias((int64_t)(tempo / 86400), &ano, &mes, &dia);
    sprintf(saida, "%04d-%02d-%02d %02d:%02d:%02d", ano, mes, dia,
            (int)(resto / 3600), (int)((resto % 3600) / 60), (int)(resto % 60));
}

static int valorHex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* UUID de 36 caracteres -> 16 bytes. Texto vazio vira 16 bytes zero. */
int uuidParaBytes(const char *s, uint8_t *saida) {
    int i = 0, j = 0, alto, baixo;

    if (s[0] == '\0') {
        memset(saida, 0, 16);
        return 1;
    }
    if (strlen(s) != 36) {
        return 0;
    }
    while (i < 36) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (s[i] != '-') {
                return 0;
            }
            i++;
            continue;
        }
        alto = valorHex(s[i]);
        baixo = valorHex(s[i + 1]);
        if (alto < 0 || baixo < 0) {
            return 0;
        }
        saida[j++] = (uint8_t)(alto * 16 + baixo);
        i += 2;
    }
    return 1;
}

void bytesParaUuid(const uint8_t *b, char *saida) {
    static const char hex[] = "0123456789abcdef";
    int i, j = 0, zero = 1;

    for (i = 0; i < 16; i++) {
        if (b[i] != 0) zero = 0;
    }
    if (zero) {
        saida[0] = '\0';
        return;
    }
    for (i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10) {
            saida[j++] = '-';
        }
        saida[j++] = hex[b[i] >> 4];
        saida[j++] = hex[b[i] & 15];
    }
    saida[j] = '\0';
}

/* Acesso (113 bytes) -> registro compactado de 33 bytes. Retorna 0 se o
   registro nao cabe no formato (o motivo fica em motivoErroCmp). */
int empacotarAcesso(const Acesso *a, uint8_t *saida) {
    char dh[24], sess[48];
    uint32_t tempo;
    int ev = -1, i;

    if (a->id_acesso > 0xFFFFFFFFULL || a->id_produto > 0xFFFFFFFFULL ||
        a->id_usuario > 0xFFFFFFFFULL) {
        motivoErroCmp = "id maior que 32 bits";
        return 0;
    }

    strncpy(dh, a->data_hora, 19);
    dh[19] = '\0';
    tirarEspacosFinais(dh);
    if (!dataParaTempo(dh, &tempo)) {
        motivoErroCmp = "data/hora invalida (use AAAA-MM-DD HH:MM:SS)";
        return 0;
    }

    strncpy(sess, a->sessao, 39);
    sess[39] = '\0';
    tirarEspacosFinais(sess);
    if (!uuidParaBytes(sess, saida + CMP_OFF_SESSAO)) {
        motivoErroCmp = "sessao nao e um UUID (36 caracteres) nem vazia";
        return 0;
    }

    for (i = 0; i < 4; i++) {
        if (tipoEventoIgual(a, NOMES_EVENTO[i])) {
            ev = i;
            break;
        }
    }
    if (ev < 0) {
        motivoErroCmp = "tipo de evento desconhecido";
        return 0;
    }

    gravar32(saida + CMP_OFF_ID, (uint32_t)a->id_acesso);
    gravar32(saida + CMP_OFF_TEMPO, tempo);
    saida[CMP_OFF_EVENTO] = (uint8_t)ev;
    gravar32(saida + CMP_OFF_PRODUTO, (uint32_t)a->id_produto);
    gravar32(saida + CMP_OFF_USUARIO, (uint32_t)a->id_usuario);
    return 1;
}

void desempacotarAcesso(const uint8_t *r, Acesso *a) {
    char texto[48];
    int ev = r[CMP_OFF_EVENTO];

    memset(a, 0, sizeof(Acesso));
    a->id_acesso = ler32(r + CMP_OFF_ID);

    tempoParaData(ler32(r + CMP_OFF_TEMPO), texto);
    copiarTexto(a->data_hora, texto, sizeof(a->data_hora));

    copiarTexto(a->tipo_evento, ev < 4 ? NOMES_EVENTO[ev] : "?", sizeof(a->tipo_evento));
    a->id_produto = ler32(r + CMP_OFF_PRODUTO);
    a->id_usuario = ler32(r + CMP_OFF_USUARIO);

    bytesParaUuid(r + CMP_OFF_SESSAO, texto);
    copiarTexto(a->sessao, texto, sizeof(a->sessao));
    a->removido = '0';
}

/* ---------------------------------------------------------------------- */
/* camada 2: LZSS                                                          */
/*                                                                         */
/* Fluxo de bits. Cada item e:                                             */
/*   0 + byte (8 bits)                       -> literal                    */
/*   1 + deslocamento-1 (16) + tamanho-4 (8) -> copia de ate 259 bytes que */
/*                                              ja apareceram antes        */
/* ---------------------------------------------------------------------- */

#define LZ_MIN          4
#define LZ_MAX          (LZ_MIN + 255)
#define LZ_HASH_BITS    15
#define LZ_PROFUNDIDADE 32

static int32_t lzHead[1 << LZ_HASH_BITS];
static int32_t lzPrev[BLOCO_BYTES];

typedef struct {
    uint8_t *buf;
    size_t pos;
    uint64_t acc;
    int nb;
} BitEscritor;

typedef struct {
    const uint8_t *buf;
    size_t tam;
    size_t pos;
    uint64_t acc;
    int nb;
} BitLeitor;

static void bitsEscrever(BitEscritor *w, uint32_t valor, int n) {
    w->acc = (w->acc << n) | (valor & ((1u << n) - 1));
    w->nb += n;
    while (w->nb >= 8) {
        w->nb -= 8;
        w->buf[w->pos++] = (uint8_t)(w->acc >> w->nb);
    }
}

static uint32_t bitsLer(BitLeitor *r, int n) {
    while (r->nb < n) {
        r->acc = (r->acc << 8) | (r->pos < r->tam ? r->buf[r->pos] : 0);
        r->pos++;
        r->nb += 8;
    }
    r->nb -= n;
    return (uint32_t)((r->acc >> r->nb) & ((1u << n) - 1));
}

static uint32_t lzHash(const uint8_t *p) {
    uint32_t v = (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                 ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    return (v * 2654435761u) >> (32 - LZ_HASH_BITS);
}

/* comprime n bytes (n <= BLOCO_BYTES). A saida pode chegar a n*9/8 + 2 bytes. */
size_t lzComprimir(const uint8_t *in, size_t n, uint8_t *out) {
    BitEscritor w;
    size_t i = 0, k, passo, melhorLen, melhorOff, maxLen, len;
    int32_t cand;
    int prof;
    uint32_t h;

    w.buf = out;
    w.pos = 0;
    w.acc = 0;
    w.nb = 0;
    memset(lzHead, 0xFF, sizeof(lzHead));

    while (i < n) {
        melhorLen = 0;
        melhorOff = 0;

        if (i + LZ_MIN <= n) {
            maxLen = n - i;
            if (maxLen > LZ_MAX) {
                maxLen = LZ_MAX;
            }
            cand = lzHead[lzHash(in + i)];
            prof = 0;

            while (cand >= 0 && prof < LZ_PROFUNDIDADE) {
                len = 0;
                while (len < maxLen && in[cand + len] == in[i + len]) {
                    len++;
                }
                if (len > melhorLen) {
                    melhorLen = len;
                    melhorOff = i - (size_t)cand;
                    if (len == maxLen) {
                        break;
                    }
                }
                cand = lzPrev[cand];
                prof++;
            }
        }

        if (melhorLen >= LZ_MIN) {
            bitsEscrever(&w, 1, 1);
            bitsEscrever(&w, (uint32_t)(melhorOff - 1), 16);
            bitsEscrever(&w, (uint32_t)(melhorLen - LZ_MIN), 8);
            passo = melhorLen;
        } else {
            bitsEscrever(&w, 0, 1);
            bitsEscrever(&w, in[i], 8);
            passo = 1;
        }

        for (k = 0; k < passo; k++) {
            if (i + k + LZ_MIN <= n) {
                h = lzHash(in + i + k);
                lzPrev[i + k] = lzHead[h];
                lzHead[h] = (int32_t)(i + k);
            }
        }
        i += passo;
    }

    if (w.nb > 0) {
        w.buf[w.pos++] = (uint8_t)(w.acc << (8 - w.nb));
    }
    return w.pos;
}

/* descomprime ate preencher nOut bytes. Retorna 0 se os dados estiverem corrompidos. */
int lzDescomprimir(const uint8_t *in, size_t tam, uint8_t *out, size_t nOut) {
    BitLeitor r;
    size_t o = 0, k, desloc, len;

    r.buf = in;
    r.tam = tam;
    r.pos = 0;
    r.acc = 0;
    r.nb = 0;

    while (o < nOut) {
        if (r.pos > tam + 4) {
            return 0;
        }
        if (bitsLer(&r, 1) == 0) {
            out[o++] = (uint8_t)bitsLer(&r, 8);
        } else {
            desloc = (size_t)bitsLer(&r, 16) + 1;
            len = (size_t)bitsLer(&r, 8) + LZ_MIN;
            if (desloc > o || o + len > nOut) {
                return 0;
            }
            for (k = 0; k < len; k++) {
                out[o + k] = out[o + k - desloc];
            }
            o += len;
        }
    }
    return 1;
}

/* ---------------------------------------------------------------------- */
/* blocos no arquivo                                                       */
/* ---------------------------------------------------------------------- */

static uint8_t bufComp[2 * BLOCO_BYTES + 16];
static uint8_t cacheRaw[BLOCO_BYTES];
static uint64_t cacheBloco = UINT64_MAX;

void invalidarCacheCmp(void) {
    cacheBloco = UINT64_MAX;
}

/* comprime e grava um bloco (BLOCO_REGISTROS registros) na posicao atual de f.
   Se a compressao nao compensar, grava o bloco puro (tam_comp == BLOCO_BYTES).
   Retorna o total de bytes gravados, ou 0 em caso de erro. */
uint64_t escreverBlocoCmp(FILE *f, const uint8_t *raw) {
    uint8_t cab[CMP_TAM_CAB_BLOCO];
    size_t tc = lzComprimir(raw, BLOCO_BYTES, bufComp);
    const uint8_t *dados = bufComp;

    if (tc >= BLOCO_BYTES) {
        tc = BLOCO_BYTES;
        dados = raw;
    }
    gravar32(cab, (uint32_t)tc);
    gravar32(cab + 4, ler32(raw + CMP_OFF_ID));

    if (fwrite(cab, 1, CMP_TAM_CAB_BLOCO, f) != CMP_TAM_CAB_BLOCO ||
        fwrite(dados, 1, tc, f) != tc) {
        return 0;
    }
    return CMP_TAM_CAB_BLOCO + tc;
}

/* le e descomprime o bloco b para raw (BLOCO_BYTES) */
int lerBlocoCmp(FILE *f, uint64_t b, uint8_t *raw) {
    BlocoCmp *d = &dirBlocos[b];

    if (f == NULL) {
        return 0;
    }
    irParaByte(f, (long long)(d->offset + CMP_TAM_CAB_BLOCO));

    if (d->tam_comp == BLOCO_BYTES) {
        if (fread(raw, 1, BLOCO_BYTES, f) != BLOCO_BYTES) {
            return 0;
        }
    } else {
        if (fread(bufComp, 1, d->tam_comp, f) != d->tam_comp ||
            !lzDescomprimir(bufComp, d->tam_comp, raw, BLOCO_BYTES)) {
            return 0;
        }
    }
    blocosDescomprimidos++;
    return 1;
}

/* bloco b descomprimido, reaproveitando o ultimo bloco lido */
const uint8_t *blocoCacheado(FILE *f, uint64_t b) {
    if (cacheBloco == b) {
        return cacheRaw;
    }
    if (!lerBlocoCmp(f, b, cacheRaw)) {
        return NULL;
    }
    cacheBloco = b;
    return cacheRaw;
}

uint64_t totalRegistrosCmp(void) {
    return qtdBlocos * BLOCO_REGISTROS + qtdCauda;
}

int adicionarBlocoDir(uint32_t idInicial, uint64_t offset, uint32_t tamComp) {
    if (qtdBlocos == capBlocos) {
        uint64_t novaCap = capBlocos == 0 ? 1024 : capBlocos * 2;
        BlocoCmp *novo = realloc(dirBlocos, novaCap * sizeof(BlocoCmp));

        if (novo == NULL) {
            return 0;
        }
        dirBlocos = novo;
        capBlocos = novaCap;
    }
    dirBlocos[qtdBlocos].id_inicial = idInicial;
    dirBlocos[qtdBlocos].offset = offset;
    dirBlocos[qtdBlocos].tam_comp = tamComp;
    qtdBlocos++;
    return 1;
}

/* ---------------------------------------------------------------------- */
/* removidos (acessos.del)                                                 */
/* ---------------------------------------------------------------------- */

int estaRemovidoCmp(uint64_t id) {
    uint64_t ini = 0, fim = qtdRemovidos, meio;

    while (ini < fim) {
        meio = (ini + fim) / 2;
        if (removidosCmp[meio] < id) {
            ini = meio + 1;
        } else {
            fim = meio;
        }
    }
    return ini < qtdRemovidos && removidosCmp[ini] == id;
}

int registrarRemocao(uint32_t id) {
    uint64_t ini = 0, fim = qtdRemovidos, meio;
    FILE *f;
    uint8_t b[4];

    while (ini < fim) {
        meio = (ini + fim) / 2;
        if (removidosCmp[meio] < id) {
            ini = meio + 1;
        } else {
            fim = meio;
        }
    }

    if (qtdRemovidos == capRemovidos) {
        uint64_t novaCap = capRemovidos == 0 ? 256 : capRemovidos * 2;
        uint32_t *novo = realloc(removidosCmp, novaCap * sizeof(uint32_t));

        if (novo == NULL) {
            return 0;
        }
        removidosCmp = novo;
        capRemovidos = novaCap;
    }

    f = fopen(caminhoDel, "ab");
    if (f == NULL) {
        return 0;
    }
    gravar32(b, id);
    fwrite(b, 1, 4, f);
    fclose(f);

    memmove(removidosCmp + ini + 1, removidosCmp + ini,
            (size_t)(qtdRemovidos - ini) * sizeof(uint32_t));
    removidosCmp[ini] = id;
    qtdRemovidos++;
    return 1;
}

static int comparar32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;

    return (x > y) - (x < y);
}

/* ---------------------------------------------------------------------- */
/* carregar / criar                                                        */
/* ---------------------------------------------------------------------- */

int descarregarCauda(void);

void carregarCmp(int silencioso) {
    FILE *f;
    uint8_t cab[CMP_TAM_CABECALHO];
    long long tam;
    uint64_t off;
    uint64_t i, n;

    free(dirBlocos);
    dirBlocos = NULL;
    qtdBlocos = capBlocos = 0;
    qtdCauda = 0;
    free(removidosCmp);
    removidosCmp = NULL;
    qtdRemovidos = capRemovidos = 0;
    ultimoIdCmp = 0;
    cmpExiste = 0;
    invalidarCacheCmp();

    f = fopen(caminhoCmp, "rb");
    if (f == NULL) {
        if (!silencioso) {
            printf("Arquivo compactado %s ainda nao existe (use a opcao 10).\n", caminhoCmp);
        }
        return;
    }

    if (fread(cab, 1, CMP_TAM_CABECALHO, f) != CMP_TAM_CABECALHO ||
        ler32(cab) != CMP_MAGIC || ler32(cab + 4) != CMP_VERSAO ||
        ler32(cab + 8) != TAM_REG_CMP || ler32(cab + 12) != BLOCO_REGISTROS) {
        printf("%s nao e um arquivo compactado valido (ou foi gerado com outra configuracao).\n", caminhoCmp);
        fclose(f);
        return;
    }

    tam = tamanhoArquivo(f);
    off = CMP_TAM_CABECALHO;

    /* percorre so os cabecalhos dos blocos: monta o indice parcial em memoria */
    while ((long long)(off + CMP_TAM_CAB_BLOCO) <= tam) {
        uint8_t cb[CMP_TAM_CAB_BLOCO];
        uint32_t tc, idIni;

        irParaByte(f, (long long)off);
        if (fread(cb, 1, CMP_TAM_CAB_BLOCO, f) != CMP_TAM_CAB_BLOCO) {
            break;
        }
        tc = ler32(cb);
        idIni = ler32(cb + 4);

        if (tc == 0 || tc > BLOCO_BYTES || (long long)(off + CMP_TAM_CAB_BLOCO + tc) > tam) {
            printf("Aviso: bloco incompleto no fim de %s foi ignorado.\n", caminhoCmp);
            break;
        }
        if (!adicionarBlocoDir(idIni, off, tc)) {
            printf("Erro de memoria ao carregar o indice de blocos.\n");
            break;
        }
        off += CMP_TAM_CAB_BLOCO + tc;
    }
    fclose(f);
    cmpExiste = 1;

    f = fopen(caminhoCau, "rb");
    if (f != NULL) {
        qtdCauda = (uint32_t)fread(cauda, TAM_REG_CMP, BLOCO_REGISTROS, f);
        fclose(f);
    }
    if (qtdCauda >= BLOCO_REGISTROS) {
        descarregarCauda();
    }

    f = fopen(caminhoDel, "rb");
    if (f != NULL) {
        tam = tamanhoArquivo(f);
        n = (uint64_t)tam / 4;
        if (n > 0) {
            uint8_t *tmp = malloc((size_t)n * 4);

            removidosCmp = malloc((size_t)n * sizeof(uint32_t));
            if (tmp != NULL && removidosCmp != NULL &&
                fread(tmp, 4, (size_t)n, f) == (size_t)n) {
                for (i = 0; i < n; i++) {
                    removidosCmp[i] = ler32(tmp + 4 * i);
                }
                qsort(removidosCmp, (size_t)n, sizeof(uint32_t), comparar32);
                qtdRemovidos = capRemovidos = n;
            } else {
                free(removidosCmp);
                removidosCmp = NULL;
            }
            free(tmp);
        }
        fclose(f);
    }

    if (qtdCauda > 0) {
        ultimoIdCmp = ler32(cauda + (qtdCauda - 1) * TAM_REG_CMP + CMP_OFF_ID);
    } else if (qtdBlocos > 0) {
        FILE *g = fopen(caminhoCmp, "rb");
        const uint8_t *raw = blocoCacheado(g, qtdBlocos - 1);

        if (raw != NULL) {
            ultimoIdCmp = ler32(raw + (BLOCO_REGISTROS - 1) * TAM_REG_CMP + CMP_OFF_ID);
        }
        if (g != NULL) {
            fclose(g);
        }
    }

    if (!silencioso) {
        printf("Arquivo compactado carregado: %" PRIu64 " blocos de %d registros + %u na cauda = %" PRIu64 " registros (%" PRIu64 " removidos).\n",
               qtdBlocos, BLOCO_REGISTROS, qtdCauda, totalRegistrosCmp(), qtdRemovidos);
    }
}

/* cria acessos.cmp vazio (so com o cabecalho) se ele ainda nao existir */
int garantirCmp(void) {
    FILE *f;
    uint8_t cab[CMP_TAM_CABECALHO];

    if (cmpExiste) {
        return 1;
    }
    f = fopen(caminhoCmp, "wb");
    if (f == NULL) {
        printf("Erro ao criar %s\n", caminhoCmp);
        return 0;
    }
    gravar32(cab, CMP_MAGIC);
    gravar32(cab + 4, CMP_VERSAO);
    gravar32(cab + 8, TAM_REG_CMP);
    gravar32(cab + 12, BLOCO_REGISTROS);
    fwrite(cab, 1, CMP_TAM_CABECALHO, f);
    fclose(f);

    f = fopen(caminhoCau, "wb");
    if (f != NULL) {
        fclose(f);
    }
    remove(caminhoDel);

    cmpExiste = 1;
    qtdCauda = 0;
    return 1;
}

/* ---------------------------------------------------------------------- */
/* compactar acessos.bin -> acessos.cmp                                    */
/* ---------------------------------------------------------------------- */

void compactarArquivoAcessos(void) {
    FILE *bin = fopen(ARQ_ACESSOS, "rb");
    FILE *cmp, *cau;
    static uint8_t buf[BLOCO_BYTES];
    uint8_t cab[CMP_TAM_CABECALHO];
    Acesso a;
    uint32_t n = 0;
    uint64_t lidos = 0, gravados = 0, removidos = 0, recusados = 0, foraDeOrdem = 0;
    uint64_t ultimoId = 0, w;
    long long tamBin, tamCmp, tamCau;
    double t0, ms;

    if (bin == NULL) {
        printf("Arquivo %s nao encontrado (crie com a opcao 1).\n", ARQ_ACESSOS);
        return;
    }
    cmp = fopen(caminhoCmp, "wb");
    if (cmp == NULL) {
        printf("Erro ao criar %s\n", caminhoCmp);
        fclose(bin);
        return;
    }

    t0 = agoraMs();
    gravar32(cab, CMP_MAGIC);
    gravar32(cab + 4, CMP_VERSAO);
    gravar32(cab + 8, TAM_REG_CMP);
    gravar32(cab + 12, BLOCO_REGISTROS);
    fwrite(cab, 1, CMP_TAM_CABECALHO, cmp);

    while (lerRegistroAcesso(bin, &a)) {
        lidos++;

        if (a.removido == '1') {
            removidos++;
            continue;
        }
        if (a.id_acesso <= ultimoId) {
            foraDeOrdem++;
            continue;
        }
        if (!empacotarAcesso(&a, buf + (size_t)n * TAM_REG_CMP)) {
            recusados++;
            if (recusados <= 5) {
                printf("  registro id %" PRIu64 " ignorado: %s\n", a.id_acesso, motivoErroCmp);
            }
            continue;
        }

        ultimoId = a.id_acesso;
        n++;
        gravados++;

        if (n == BLOCO_REGISTROS) {
            w = escreverBlocoCmp(cmp, buf);
            if (w == 0) {
                printf("Erro de escrita em %s\n", caminhoCmp);
                break;
            }
            n = 0;
        }
        if (lidos % 1000000 == 0) {
            printf("%" PRIu64 " registros processados...\n", lidos);
        }
    }

    /* o que sobrou (menos de 1 bloco) fica na cauda, sem comprimir */
    cau = fopen(caminhoCau, "wb");
    if (cau != NULL) {
        if (n > 0) {
            fwrite(buf, TAM_REG_CMP, n, cau);
        }
        fclose(cau);
    }
    fclose(cmp);
    fclose(bin);
    remove(caminhoDel);
    ms = agoraMs() - t0;

    tamBin = tamanhoDoArquivo(ARQ_ACESSOS);
    tamCmp = tamanhoDoArquivo(caminhoCmp);
    tamCau = tamanhoDoArquivo(caminhoCau);
    if (tamCau < 0) tamCau = 0;

    printf("\n=== Compactacao concluida em %.1f ms ===\n", ms);
    printf("Registros lidos: %" PRIu64 " | gravados: %" PRIu64 " | removidos (descartados): %" PRIu64
           " | recusados: %" PRIu64 " | fora de ordem: %" PRIu64 "\n",
           lidos, gravados, removidos, recusados, foraDeOrdem);
    printf("%s: %lld bytes\n", ARQ_ACESSOS, tamBin);
    printf("%s + %s: %lld bytes\n", caminhoCmp, caminhoCau, tamCmp + tamCau);
    if (tamCmp + tamCau > 0) {
        printf("Razao de compactacao: %.2fx (economia de %.1f%%)\n",
               (double)tamBin / (double)(tamCmp + tamCau),
               100.0 * (1.0 - (double)(tamCmp + tamCau) / (double)tamBin));
    }

    carregarCmp(0);
}

/* ---------------------------------------------------------------------- */
/* leitura e busca                                                         */
/* ---------------------------------------------------------------------- */

/* registro (33 bytes) na posicao logica pos; f = acessos.cmp aberto */
int lerRegistroPosCmp(FILE *f, uint64_t pos, uint8_t *reg) {
    uint64_t b = pos / BLOCO_REGISTROS;
    const uint8_t *raw;

    if (b < qtdBlocos) {
        raw = blocoCacheado(f, b);
        if (raw == NULL) {
            return 0;
        }
        memcpy(reg, raw + (size_t)(pos % BLOCO_REGISTROS) * TAM_REG_CMP, TAM_REG_CMP);
        return 1;
    }
    pos -= qtdBlocos * BLOCO_REGISTROS;
    if (pos >= qtdCauda) {
        return 0;
    }
    memcpy(reg, cauda + (size_t)pos * TAM_REG_CMP, TAM_REG_CMP);
    return 1;
}

/* busca binaria por id dentro de n registros compactados; -1 se nao achar */
static long long buscaBinariaNoBloco(const uint8_t *arr, uint64_t n, uint64_t id) {
    long long ini = 0, fim = (long long)n - 1, meio;
    uint64_t v;

    while (ini <= fim) {
        meio = (ini + fim) / 2;
        v = ler32(arr + (size_t)meio * TAM_REG_CMP + CMP_OFF_ID);
        registrosComparadosCmp++;
        if (v == id) {
            return meio;
        }
        if (v < id) {
            ini = meio + 1;
        } else {
            fim = meio - 1;
        }
    }
    return -1;
}

/* localiza id: cauda -> indice de blocos -> bloco. Nao olha a lista de removidos. */
int localizarIdCmp(FILE *f, uint64_t id, uint8_t *reg, uint64_t *pos) {
    long long ini, fim, meio, achou = -1, idx;
    const uint8_t *raw;

    if (qtdCauda > 0 && id >= ler32(cauda + CMP_OFF_ID)) {
        idx = buscaBinariaNoBloco(cauda, qtdCauda, id);
        if (idx < 0) {
            return 0;
        }
        memcpy(reg, cauda + (size_t)idx * TAM_REG_CMP, TAM_REG_CMP);
        *pos = qtdBlocos * BLOCO_REGISTROS + (uint64_t)idx;
        return 1;
    }

    ini = 0;
    fim = (long long)qtdBlocos - 1;
    while (ini <= fim) {
        meio = (ini + fim) / 2;
        registrosComparadosCmp++;
        if (dirBlocos[meio].id_inicial <= id) {
            achou = meio;
            ini = meio + 1;
        } else {
            fim = meio - 1;
        }
    }
    if (achou < 0) {
        return 0;
    }

    raw = blocoCacheado(f, (uint64_t)achou);
    if (raw == NULL) {
        return 0;
    }
    idx = buscaBinariaNoBloco(raw, BLOCO_REGISTROS, id);
    if (idx < 0) {
        return 0;
    }
    memcpy(reg, raw + (size_t)idx * TAM_REG_CMP, TAM_REG_CMP);
    *pos = (uint64_t)achou * BLOCO_REGISTROS + (uint64_t)idx;
    return 1;
}

int buscarAcessoCmp(uint64_t id, Acesso *resultado, uint64_t *pos) {
    FILE *f = fopen(caminhoCmp, "rb");
    uint8_t reg[TAM_REG_CMP];
    uint64_t p;
    int achou;

    blocosDescomprimidos = 0;
    registrosComparadosCmp = 0;

    achou = localizarIdCmp(f, id, reg, &p);
    if (f != NULL) {
        fclose(f);
    }
    if (!achou || estaRemovidoCmp(id)) {
        return 0;
    }
    desempacotarAcesso(reg, resultado);
    if (pos != NULL) {
        *pos = p;
    }
    return 1;
}

/* ---------------------------------------------------------------------- */
/* inclusao e remocao                                                      */
/* ---------------------------------------------------------------------- */

/* a cauda encheu: comprime e acrescenta como um novo bloco no fim do arquivo */
int descarregarCauda(void) {
    FILE *f = fopen(caminhoCmp, "ab");
    uint64_t off, w;

    if (f == NULL) {
        return 0;
    }
    off = (uint64_t)tamanhoArquivo(f);
    w = escreverBlocoCmp(f, cauda);
    fclose(f);
    if (w == 0) {
        return 0;
    }
    if (!adicionarBlocoDir(ler32(cauda + CMP_OFF_ID), off, (uint32_t)(w - CMP_TAM_CAB_BLOCO))) {
        return 0;
    }
    qtdCauda = 0;

    f = fopen(caminhoCau, "wb");
    if (f != NULL) {
        fclose(f);
    }
    return 1;
}

/* insere no fim (id = ultimo + 1). Devolve o id, ou 0 se falhar. */
uint64_t inserirAcessoCmp(Acesso novo, uint64_t *posNova) {
    uint8_t reg[TAM_REG_CMP];
    FILE *f;

    if (!garantirCmp()) {
        return 0;
    }
    novo.id_acesso = ultimoIdCmp + 1;
    novo.removido = '0';

    if (!empacotarAcesso(&novo, reg)) {
        printf("Registro recusado: %s\n", motivoErroCmp);
        return 0;
    }

    f = fopen(caminhoCau, "ab");
    if (f == NULL) {
        printf("Erro ao abrir %s\n", caminhoCau);
        return 0;
    }
    fwrite(reg, 1, TAM_REG_CMP, f);
    fclose(f);

    memcpy(cauda + (size_t)qtdCauda * TAM_REG_CMP, reg, TAM_REG_CMP);
    qtdCauda++;
    ultimoIdCmp = novo.id_acesso;
    if (posNova != NULL) {
        *posNova = totalRegistrosCmp() - 1;
    }

    if (qtdCauda >= BLOCO_REGISTROS) {
        if (!descarregarCauda()) {
            printf("Erro ao gravar o novo bloco em %s\n", caminhoCmp);
        }
    }
    return novo.id_acesso;
}

/* remocao logica: o id entra em acessos.del */
int removerAcessoCmp(uint64_t id, uint64_t *pos, uint64_t *usuario) {
    FILE *f = fopen(caminhoCmp, "rb");
    uint8_t reg[TAM_REG_CMP];
    int achou;

    achou = localizarIdCmp(f, id, reg, pos);
    if (f != NULL) {
        fclose(f);
    }
    if (!achou || estaRemovidoCmp(id)) {
        return 0;
    }
    *usuario = ler32(reg + CMP_OFF_USUARIO);
    return registrarRemocao((uint32_t)id);
}

#endif
