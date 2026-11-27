#ifndef ACESSOS_HASH_H
#define ACESSOS_HASH_H

/*
 * INDICE EM MEMORIA: TABELA HASH POR id_usuario
 *
 * id_usuario NAO e a chave de ordenacao do arquivo (que e id_acesso), e um
 * usuario aparece em varios acessos. Por isso cada chave guarda uma LISTA de
 * posicoes (numero do registro no arquivo), em ordem crescente.
 *
 * Resolucao de colisoes: ENCADEAMENTO SEPARADO. Cada balde e uma lista ligada
 * de nos; cada no e um usuario distinto e carrega o vetor de posicoes dele.
 *
 * Funcao hash: misturador de 64 bits (splitmix64) seguido de "mod m", com m
 * primo. Quando o fator de carga (usuarios / baldes) passa de 0,75 a tabela
 * dobra de tamanho (rehash).
 *
 * O hash guarda a posicao LOGICA do registro, entao nao depende de como o
 * arquivo esta armazenado (compactado ou nao).
 */

#include "acessos_comp.h"

#define HASH_M_INICIAL 1009
#define HASH_FATOR_MAX 0.75

typedef struct NoUsuario {
    uint64_t id_usuario;
    uint32_t *pos;
    uint32_t qtd;
    uint32_t cap;
    struct NoUsuario *prox;
} NoUsuario;

typedef struct {
    NoUsuario **baldes;
    uint64_t m;
    uint64_t nUsuarios;
    uint64_t nPosicoes;
    uint64_t rehashes;
} TabelaHash;

TabelaHash hashUsuarios;
int hashConstruido = 0;

/* ---------------------------------------------------------------------- */
/* tabela hash                                                             */
/* ---------------------------------------------------------------------- */

uint64_t funcaoHash(uint64_t x) {
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x;
}

uint64_t proximoPrimo(uint64_t n) {
    uint64_t d;
    int primo;

    if (n < 2) n = 2;
    for (;; n++) {
        primo = 1;
        for (d = 2; d * d <= n; d++) {
            if (n % d == 0) {
                primo = 0;
                break;
            }
        }
        if (primo) return n;
    }
}

int hashIniciar(TabelaHash *t, uint64_t m) {
    t->baldes = calloc((size_t)m, sizeof(NoUsuario *));
    t->m = t->baldes != NULL ? m : 0;
    t->nUsuarios = 0;
    t->nPosicoes = 0;
    t->rehashes = 0;
    return t->baldes != NULL;
}

void hashLiberar(TabelaHash *t) {
    uint64_t i;
    NoUsuario *no, *prox;

    for (i = 0; i < t->m; i++) {
        for (no = t->baldes[i]; no != NULL; no = prox) {
            prox = no->prox;
            free(no->pos);
            free(no);
        }
    }
    free(t->baldes);
    t->baldes = NULL;
    t->m = 0;
    t->nUsuarios = 0;
    t->nPosicoes = 0;
    t->rehashes = 0;
}

NoUsuario *hashBuscar(const TabelaHash *t, uint64_t id, uint64_t *comparacoes) {
    NoUsuario *no;
    uint64_t c = 0;

    if (t->m == 0) {
        if (comparacoes != NULL) *comparacoes = 0;
        return NULL;
    }
    for (no = t->baldes[funcaoHash(id) % t->m]; no != NULL; no = no->prox) {
        c++;
        if (no->id_usuario == id) {
            break;
        }
    }
    if (comparacoes != NULL) *comparacoes = c;
    return no;
}

void hashRehash(TabelaHash *t) {
    uint64_t novoM = proximoPrimo(t->m * 2 + 1), i, idx;
    NoUsuario **novos = calloc((size_t)novoM, sizeof(NoUsuario *));
    NoUsuario *no, *prox;

    if (novos == NULL) {
        return;
    }
    for (i = 0; i < t->m; i++) {
        for (no = t->baldes[i]; no != NULL; no = prox) {
            prox = no->prox;
            idx = funcaoHash(no->id_usuario) % novoM;
            no->prox = novos[idx];
            novos[idx] = no;
        }
    }
    free(t->baldes);
    t->baldes = novos;
    t->m = novoM;
    t->rehashes++;
}

/* registra que o usuario id aparece na posicao pos (posicoes sempre crescentes) */
int hashInserir(TabelaHash *t, uint64_t id, uint64_t pos) {
    NoUsuario *no;
    uint64_t idx;

    if (pos > 0xFFFFFFFFULL) {
        return 0;
    }
    if (t->m == 0 && !hashIniciar(t, HASH_M_INICIAL)) {
        return 0;
    }

    no = hashBuscar(t, id, NULL);

    if (no == NULL) {
        if ((double)(t->nUsuarios + 1) > HASH_FATOR_MAX * (double)t->m) {
            hashRehash(t);
        }
        no = malloc(sizeof(NoUsuario));
        if (no == NULL) {
            return 0;
        }
        no->id_usuario = id;
        no->cap = 4;
        no->qtd = 0;
        no->pos = malloc(no->cap * sizeof(uint32_t));
        if (no->pos == NULL) {
            free(no);
            return 0;
        }
        idx = funcaoHash(id) % t->m;
        no->prox = t->baldes[idx];
        t->baldes[idx] = no;
        t->nUsuarios++;
    }

    if (no->qtd == no->cap) {
        uint32_t *novo = realloc(no->pos, (size_t)no->cap * 2 * sizeof(uint32_t));

        if (novo == NULL) {
            return 0;
        }
        no->pos = novo;
        no->cap *= 2;
    }
    no->pos[no->qtd++] = (uint32_t)pos;
    t->nPosicoes++;
    return 1;
}

int hashRemover(TabelaHash *t, uint64_t id, uint64_t pos) {
    NoUsuario *no = hashBuscar(t, id, NULL), *p;
    uint32_t ini = 0, fim, meio;
    uint64_t idx;

    if (no == NULL) {
        return 0;
    }
    fim = no->qtd;
    while (ini < fim) {
        meio = (ini + fim) / 2;
        if (no->pos[meio] < pos) {
            ini = meio + 1;
        } else {
            fim = meio;
        }
    }
    if (ini >= no->qtd || no->pos[ini] != pos) {
        return 0;
    }

    memmove(no->pos + ini, no->pos + ini + 1, (size_t)(no->qtd - ini - 1) * sizeof(uint32_t));
    no->qtd--;
    t->nPosicoes--;

    if (no->qtd == 0) {
        idx = funcaoHash(id) % t->m;
        if (t->baldes[idx] == no) {
            t->baldes[idx] = no->prox;
        } else {
            for (p = t->baldes[idx]; p->prox != no; p = p->prox) {
            }
            p->prox = no->prox;
        }
        free(no->pos);
        free(no);
        t->nUsuarios--;
    }
    return 1;
}

int hashIguais(const TabelaHash *a, const TabelaHash *b) {
    uint64_t i, c;
    NoUsuario *no, *o;

    if (a->nUsuarios != b->nUsuarios || a->nPosicoes != b->nPosicoes) {
        return 0;
    }
    for (i = 0; i < a->m; i++) {
        for (no = a->baldes[i]; no != NULL; no = no->prox) {
            o = hashBuscar(b, no->id_usuario, &c);
            if (o == NULL || o->qtd != no->qtd ||
                memcmp(o->pos, no->pos, (size_t)no->qtd * sizeof(uint32_t)) != 0) {
                return 0;
            }
        }
    }
    return 1;
}

void hashEstatisticas(const TabelaHash *t) {
    uint64_t i, ocupados = 0, maior = 0, tam, bytes, capTotal = 0;
    NoUsuario *no;

    for (i = 0; i < t->m; i++) {
        tam = 0;
        for (no = t->baldes[i]; no != NULL; no = no->prox) {
            tam++;
            capTotal += no->cap;
        }
        if (tam > 0) ocupados++;
        if (tam > maior) maior = tam;
    }
    bytes = t->m * sizeof(NoUsuario *) + t->nUsuarios * sizeof(NoUsuario) + capTotal * sizeof(uint32_t);

    printf("  Baldes (m, primo):         %" PRIu64 "\n", t->m);
    printf("  Usuarios distintos:        %" PRIu64 "\n", t->nUsuarios);
    printf("  Posicoes indexadas:        %" PRIu64 "\n", t->nPosicoes);
    printf("  Fator de carga:            %.3f (limite %.2f)\n",
           t->m ? (double)t->nUsuarios / (double)t->m : 0.0, HASH_FATOR_MAX);
    printf("  Baldes ocupados:           %" PRIu64 " (%.1f%%)\n", ocupados,
           t->m ? 100.0 * (double)ocupados / (double)t->m : 0.0);
    printf("  Colisoes (usuarios alem do 1o em cada balde): %" PRIu64 "\n", t->nUsuarios - ocupados);
    printf("  Maior cadeia:              %" PRIu64 "\n", maior);
    printf("  Cadeia media (ocupados):   %.2f\n", ocupados ? (double)t->nUsuarios / (double)ocupados : 0.0);
    printf("  Rehashes realizados:       %" PRIu64 "\n", t->rehashes);
    printf("  Memoria aproximada:        %.2f MB\n", (double)bytes / (1024.0 * 1024.0));
}

/* ---------------------------------------------------------------------- */
/* construcao do indice a partir do arquivo compactado                     */
/* ---------------------------------------------------------------------- */

static uint8_t bufVarredura[BLOCO_BYTES];

/* le o arquivo compactado do comeco ao fim (um bloco por vez) e indexa cada
   acesso ativo por id_usuario. Devolve o tempo gasto em *tempoMs. */
int construirHashUsuarios(TabelaHash *t, double *tempoMs) {
    FILE *f = NULL;
    uint64_t b, i, pos;
    const uint8_t *reg;
    double t0;
    int ok = 1;

    hashLiberar(t);
    if (!hashIniciar(t, HASH_M_INICIAL)) {
        return 0;
    }

    t0 = agoraMs();

    if (qtdBlocos > 0) {
        f = fopen(caminhoCmp, "rb");
        if (f == NULL) {
            return 0;
        }
    }

    for (b = 0; b < qtdBlocos && ok; b++) {
        if (!lerBlocoCmp(f, b, bufVarredura)) {
            ok = 0;
            break;
        }
        for (i = 0; i < BLOCO_REGISTROS; i++) {
            reg = bufVarredura + (size_t)i * TAM_REG_CMP;
            if (qtdRemovidos > 0 && estaRemovidoCmp(ler32(reg + CMP_OFF_ID))) {
                continue;
            }
            pos = b * BLOCO_REGISTROS + i;
            if (!hashInserir(t, ler32(reg + CMP_OFF_USUARIO), pos)) {
                ok = 0;
                break;
            }
        }
    }
    if (f != NULL) {
        fclose(f);
    }

    for (i = 0; i < qtdCauda && ok; i++) {
        reg = cauda + (size_t)i * TAM_REG_CMP;
        if (qtdRemovidos > 0 && estaRemovidoCmp(ler32(reg + CMP_OFF_ID))) {
            continue;
        }
        ok = hashInserir(t, ler32(reg + CMP_OFF_USUARIO), qtdBlocos * BLOCO_REGISTROS + i);
    }

    *tempoMs = agoraMs() - t0;
    return ok;
}

/* ---------------------------------------------------------------------- */
/* consultas por id_usuario                                                */
/* ---------------------------------------------------------------------- */

/* busca exaustiva no arquivo original (le registro por registro) */
uint64_t contarUsuarioBin(uint64_t uid, uint64_t *lidos) {
    FILE *f = fopen(ARQ_ACESSOS, "rb");
    Acesso a;
    uint64_t achados = 0;

    *lidos = 0;
    if (f == NULL) {
        return 0;
    }
    while (fread(&a, sizeof(Acesso), 1, f) == 1) {
        fgetc(f);
        (*lidos)++;
        if (a.removido != '1' && a.id_usuario == uid) {
            achados++;
        }
    }
    fclose(f);
    return achados;
}

/* busca exaustiva no arquivo compactado (descomprime bloco por bloco) */
uint64_t contarUsuarioCmp(uint64_t uid, uint64_t *blocos) {
    FILE *f = NULL;
    uint64_t b, i, achados = 0;
    const uint8_t *reg;

    blocosDescomprimidos = 0;
    if (qtdBlocos > 0) {
        f = fopen(caminhoCmp, "rb");
        if (f == NULL) {
            *blocos = 0;
            return 0;
        }
    }
    for (b = 0; b < qtdBlocos; b++) {
        if (!lerBlocoCmp(f, b, bufVarredura)) {
            break;
        }
        for (i = 0; i < BLOCO_REGISTROS; i++) {
            reg = bufVarredura + (size_t)i * TAM_REG_CMP;
            if (ler32(reg + CMP_OFF_USUARIO) == uid &&
                !(qtdRemovidos > 0 && estaRemovidoCmp(ler32(reg + CMP_OFF_ID)))) {
                achados++;
            }
        }
    }
    if (f != NULL) {
        fclose(f);
    }
    for (i = 0; i < qtdCauda; i++) {
        reg = cauda + (size_t)i * TAM_REG_CMP;
        if (ler32(reg + CMP_OFF_USUARIO) == uid &&
            !(qtdRemovidos > 0 && estaRemovidoCmp(ler32(reg + CMP_OFF_ID)))) {
            achados++;
        }
    }
    *blocos = blocosDescomprimidos;
    return achados;
}

/* consulta pelo hash: acha as posicoes e le so os registros do usuario.
   Se maxMostrar > 0, imprime ate esse numero de acessos. */
uint64_t consultarUsuarioHash(const TabelaHash *t, uint64_t uid, int maxMostrar,
                              uint64_t *blocos, uint64_t *comparacoes) {
    FILE *f = NULL;
    NoUsuario *no = hashBuscar(t, uid, comparacoes);
    uint8_t reg[TAM_REG_CMP];
    Acesso a;
    uint32_t i;
    uint64_t achados = 0;

    blocosDescomprimidos = 0;
    *blocos = 0;
    if (no == NULL) {
        return 0;
    }
    if (qtdBlocos > 0) {
        f = fopen(caminhoCmp, "rb");
    }

    if (maxMostrar > 0) {
        printf("\n%-10s %-19s %-17s %-10s %-10s\n",
               "ID", "DATA/HORA", "EVENTO", "PRODUTO", "USUARIO");
    }

    for (i = 0; i < no->qtd; i++) {
        if (!lerRegistroPosCmp(f, no->pos[i], reg)) {
            continue;
        }
        achados++;
        if (maxMostrar > 0 && achados <= (uint64_t)maxMostrar) {
            desempacotarAcesso(reg, &a);
            tirarEspacosFinais(a.data_hora);
            tirarEspacosFinais(a.tipo_evento);
            printf("%-10" PRIu64 " %-19s %-17s %-10" PRIu64 " %-10" PRIu64 "\n",
                   a.id_acesso, a.data_hora, a.tipo_evento, a.id_produto, a.id_usuario);
        }
    }
    if (f != NULL) {
        fclose(f);
    }
    *blocos = blocosDescomprimidos;
    return achados;
}

/* ---------------------------------------------------------------------- */
/* operacoes medidas (para as tabelas de tempo)                            */
/* ---------------------------------------------------------------------- */

typedef uint64_t (*OperacaoMedida)(uint64_t arg, uint64_t *info);

/* Executa a operacao uma vez (guardando o resultado) e, se for rapida, repete
   ate somar ~50 ms para obter uma media confiavel. Devolve ms por execucao. */
double medirOperacao(OperacaoMedida op, uint64_t arg, uint64_t *resultado, uint64_t *info) {
    double t0, t;
    uint64_t reps, i;

    invalidarCacheCmp();
    t0 = agoraMs();
    *resultado = op(arg, info);
    t = agoraMs() - t0;

    if (t >= 20.0) {
        return t;
    }
    reps = t > 0.0 ? (uint64_t)(50.0 / t) : 5000;
    if (reps > 5000) reps = 5000;
    if (reps < 2) reps = 2;

    t0 = agoraMs();
    for (i = 0; i < reps; i++) {
        invalidarCacheCmp();
        op(arg, info);
    }
    return (agoraMs() - t0) / (double)reps;
}

uint64_t opIdBinario(uint64_t id, uint64_t *info) {
    Acesso a;
    int r = buscarAcessoBinario(id, &a);

    *info = leiturasUltimaBusca;
    return (uint64_t)r;
}

uint64_t opIdParcial(uint64_t id, uint64_t *info) {
    Acesso a;
    int r = buscarAcesso(id, &a);

    *info = leiturasUltimaBusca;
    return (uint64_t)r;
}

uint64_t opIdCmp(uint64_t id, uint64_t *info) {
    Acesso a;
    int r = buscarAcessoCmp(id, &a, NULL);

    *info = blocosDescomprimidos;
    return (uint64_t)r;
}

uint64_t opUsuarioBin(uint64_t uid, uint64_t *info) {
    return contarUsuarioBin(uid, info);
}

uint64_t opUsuarioCmp(uint64_t uid, uint64_t *info) {
    return contarUsuarioCmp(uid, info);
}

uint64_t opUsuarioHashLocalizar(uint64_t uid, uint64_t *info) {
    NoUsuario *no = hashBuscar(&hashUsuarios, uid, info);

    return no != NULL ? no->qtd : 0;
}

uint64_t opUsuarioHashLer(uint64_t uid, uint64_t *info) {
    uint64_t blocos, comp, r;

    r = consultarUsuarioHash(&hashUsuarios, uid, 0, &blocos, &comp);
    *info = blocos;
    return r;
}

/* garante que o hash existe (constroi se preciso) */
int garantirHash(void) {
    double ms;

    if (hashConstruido) {
        return 1;
    }
    if (!cmpExiste) {
        printf("Arquivo compactado inexistente: use a opcao 10 antes.\n");
        return 0;
    }
    if (!construirHashUsuarios(&hashUsuarios, &ms)) {
        printf("Erro ao construir o hash.\n");
        return 0;
    }
    hashConstruido = 1;
    printf("Hash construido em %.3f ms.\n", ms);
    return 1;
}

void menuConstruirHash(void) {
    double ms;

    if (!cmpExiste) {
        printf("Arquivo compactado inexistente: use a opcao 10 antes.\n");
        return;
    }
    if (!construirHashUsuarios(&hashUsuarios, &ms)) {
        printf("Erro ao construir o hash.\n");
        hashConstruido = 0;
        return;
    }
    hashConstruido = 1;
    printf("Hash por id_usuario construido a partir de %" PRIu64 " registros em %.3f ms.\n",
           totalRegistrosCmp(), ms);
    hashEstatisticas(&hashUsuarios);
}

/* ---------------------------------------------------------------------- */
/* inclusao / remocao mantendo o hash atualizado                           */
/* ---------------------------------------------------------------------- */

uint64_t inserirAcessoIndexado(Acesso novo) {
    uint64_t id, pos;
    double t0, t1, t2;

    t0 = agoraMs();
    id = inserirAcessoCmp(novo, &pos);
    t1 = agoraMs();
    if (id == 0) {
        return 0;
    }
    if (hashConstruido && !hashInserir(&hashUsuarios, novo.id_usuario, pos)) {
        printf("Erro ao atualizar o hash!\n");
    }
    t2 = agoraMs();

    printf("Tempo: arquivo compactado %.3f ms", t1 - t0);
    if (hashConstruido) {
        printf(" | atualizacao incremental do hash %.3f ms\n", t2 - t1);
    } else {
        printf(" | hash ainda nao construido (opcao 14)\n");
    }
    return id;
}

int removerAcessoIndexado(uint64_t id) {
    uint64_t pos, usuario;
    double t0, t1, t2;

    t0 = agoraMs();
    if (!removerAcessoCmp(id, &pos, &usuario)) {
        return 0;
    }
    t1 = agoraMs();
    if (hashConstruido) {
        hashRemover(&hashUsuarios, usuario, pos);
    }
    t2 = agoraMs();

    printf("Tempo: arquivo compactado %.3f ms", t1 - t0);
    if (hashConstruido) {
        printf(" | atualizacao incremental do hash %.3f ms\n", t2 - t1);
    } else {
        printf(" | hash ainda nao construido (opcao 14)\n");
    }
    return 1;
}

/* ---------------------------------------------------------------------- */
/* consulta comparativa por usuario                                        */
/* ---------------------------------------------------------------------- */

void consultaUsuarioComparativa(uint64_t uid) {
    uint64_t r1 = 0, i1 = 0, r2 = 0, i2 = 0, r3 = 0, i3 = 0, r4 = 0, i4 = 0, blocos, comp;
    double t1 = -1, t2, t3, t4;
    int temBin = tamanhoDoArquivo(ARQ_ACESSOS) >= 0;

    if (!garantirHash()) {
        return;
    }

    if (temBin) {
        t1 = medirOperacao(opUsuarioBin, uid, &r1, &i1);
    }
    t2 = medirOperacao(opUsuarioCmp, uid, &r2, &i2);
    t3 = medirOperacao(opUsuarioHashLocalizar, uid, &r3, &i3);
    t4 = medirOperacao(opUsuarioHashLer, uid, &r4, &i4);

    printf("\nUsuario %" PRIu64 " - tempos medios por consulta\n", uid);
    printf("%-40s %-10s %-14s %-12s\n", "Metodo", "Achados", "Leituras", "Tempo (ms)");
    if (temBin) {
        printf("%-40s %-10" PRIu64 " %-14" PRIu64 " %-12.5f\n", "Exaustiva em acessos.bin", r1, i1, t1);
    }
    printf("%-40s %-10" PRIu64 " %-14" PRIu64 " %-12.5f\n", "Exaustiva em acessos.cmp (descomprime)", r2, i2, t2);
    printf("%-40s %-10" PRIu64 " %-14" PRIu64 " %-12.5f\n", "Hash: so localizar (nos visitados)", r3, i3, t3);
    printf("%-40s %-10" PRIu64 " %-14" PRIu64 " %-12.5f\n", "Hash: localizar + ler os registros", r4, i4, t4);
    printf("(Leituras = registros lidos no .bin, blocos descomprimidos no .cmp, ou nos da cadeia no hash)\n");

    if (temBin && r1 != r2) {
        printf("Obs.: contagens do .bin e do .cmp diferem (inclusoes/remocoes feitas so no arquivo compactado).\n");
    }
    if (r2 != r4) {
        printf("ATENCAO: o hash retornou %" PRIu64 " e a busca exaustiva %" PRIu64 " - indice desatualizado? (use a opcao 14)\n", r4, r2);
    }

    consultarUsuarioHash(&hashUsuarios, uid, 20, &blocos, &comp);
    if (r4 > 20) {
        printf("... (mostrando 20 de %" PRIu64 ")\n", r4);
    }
    printf("Total de acessos do usuario %" PRIu64 ": %" PRIu64 "\n", uid, r4);
}

/* ---------------------------------------------------------------------- */
/* estatisticas                                                            */
/* ---------------------------------------------------------------------- */

void mostrarEstatisticas(void) {
    long long tb = tamanhoDoArquivo(ARQ_ACESSOS), tc = tamanhoDoArquivo(caminhoCmp);
    long long tu = tamanhoDoArquivo(caminhoCau), td = tamanhoDoArquivo(caminhoDel);

    printf("\n--- Arquivo compactado ---\n");
    if (!cmpExiste) {
        printf("  (nao existe; use a opcao 10)\n");
    } else {
        printf("  Registros: %" PRIu64 " (%" PRIu64 " blocos de %d + %u na cauda), removidos: %" PRIu64 "\n",
               totalRegistrosCmp(), qtdBlocos, BLOCO_REGISTROS, qtdCauda, qtdRemovidos);
        if (tb >= 0) printf("  acessos.bin: %lld bytes\n", tb);
        printf("  %s: %lld bytes | %s: %lld bytes | %s: %lld bytes\n",
               caminhoCmp, tc, caminhoCau, tu < 0 ? 0 : tu, caminhoDel, td < 0 ? 0 : td);
        if (tb > 0 && tc > 0) {
            printf("  Razao de compactacao: %.2fx\n", (double)tb / (double)(tc + (tu < 0 ? 0 : tu)));
        }
        printf("  Indice de blocos em memoria: %" PRIu64 " entradas (%.1f KB)\n",
               qtdBlocos, (double)(qtdBlocos * sizeof(BlocoCmp)) / 1024.0);
    }

    printf("\n--- Hash por id_usuario ---\n");
    if (!hashConstruido) {
        printf("  (nao construido; use a opcao 14)\n");
    } else {
        hashEstatisticas(&hashUsuarios);
    }
}

/* ---------------------------------------------------------------------- */
/* relatorio de desempenho (tabelas do trabalho)                           */
/* ---------------------------------------------------------------------- */

void relatorioDesempenho(void) {
    uint64_t total = totalRegistrosCmp(), ids[5], users[5], pos, r[4], inf[4], k;
    int pct[4] = {3, 35, 65, 97};
    long long tb = tamanhoDoArquivo(ARQ_ACESSOS), tc, tu;
    double ms, t[4];
    FILE *f = NULL;
    uint8_t reg[TAM_REG_CMP];
    int temBin = tb >= 0;

    if (!cmpExiste || total == 0) {
        printf("Compacte o arquivo primeiro (opcao 10).\n");
        return;
    }
    printf("\n(Os tempos de busca exaustiva em arquivos grandes podem demorar.)\n");

    /* 1) tamanhos e criacao do indice */
    tc = tamanhoDoArquivo(caminhoCmp);
    tu = tamanhoDoArquivo(caminhoCau);
    if (tu < 0) tu = 0;

    printf("\n=== TABELA 1: armazenamento e criacao do indice hash ===\n");
    printf("Registros: %" PRIu64 "\n", total);
    if (temBin) printf("acessos.bin (original):  %lld bytes\n", tb);
    printf("acessos.cmp + cauda:     %lld bytes\n", tc + tu);
    if (temBin && tc + tu > 0) {
        printf("Razao de compactacao:    %.2fx\n", (double)tb / (double)(tc + tu));
    }
    if (!construirHashUsuarios(&hashUsuarios, &ms)) {
        printf("Erro ao construir o hash.\n");
        return;
    }
    hashConstruido = 1;
    printf("Criacao do hash por id_usuario: %.3f ms\n", ms);
    hashEstatisticas(&hashUsuarios);

    /* amostras: 4 registros existentes (em pontos diferentes do arquivo) + 1 inexistente */
    if (qtdBlocos > 0) f = fopen(caminhoCmp, "rb");
    for (k = 0; k < 4; k++) {
        pos = total * (uint64_t)pct[k] / 100;
        if (!lerRegistroPosCmp(f, pos, reg)) {
            memset(reg, 0, sizeof(reg));
        }
        ids[k] = ler32(reg + CMP_OFF_ID);
        users[k] = ler32(reg + CMP_OFF_USUARIO);
    }
    if (f != NULL) fclose(f);
    ids[4] = ultimoIdCmp + 1000;
    users[4] = 0xFFFFFFFFULL;

    /* 2) busca por id_acesso (chave de ordenacao) */
    printf("\n=== TABELA 2: busca por id_acesso (tempo medio em ms / leituras) ===\n");
    printf("%-11s %-6s %-22s %-22s %-22s\n", "id_acesso", "achou",
           ".bin binaria", ".bin indice parcial", ".cmp indice de blocos");
    for (k = 0; k < 5; k++) {
        char c1[40] = "-", c2[40] = "-", c3[40];

        r[0] = r[1] = r[2] = 0;
        if (temBin) {
            t[0] = medirOperacao(opIdBinario, ids[k], &r[0], &inf[0]);
            t[1] = medirOperacao(opIdParcial, ids[k], &r[1], &inf[1]);
            sprintf(c1, "%.5f / %" PRIu64 " reg", t[0], inf[0]);
            sprintf(c2, "%.5f / %" PRIu64 " reg", t[1], inf[1]);
        }
        t[2] = medirOperacao(opIdCmp, ids[k], &r[2], &inf[2]);
        sprintf(c3, "%.5f / %" PRIu64 " bloco", t[2], inf[2]);
        printf("%-11" PRIu64 " %-6s %-22s %-22s %-22s\n", ids[k], r[2] ? "sim" : "nao", c1, c2, c3);
    }

    /* 3) busca por id_usuario (coluna sem ordenacao) */
    printf("\n=== TABELA 3: busca por id_usuario (tempo medio em ms) ===\n");
    printf("%-11s %-9s %-14s %-14s %-14s %-14s\n", "id_usuario", "achados",
           "exaust. .bin", "exaust. .cmp", "hash localiza", "hash + leitura");
    for (k = 0; k < 5; k++) {
        char c1[24] = "-";
        uint64_t achados;

        r[0] = 0;
        if (temBin) {
            t[0] = medirOperacao(opUsuarioBin, users[k], &r[0], &inf[0]);
            sprintf(c1, "%.5f", t[0]);
        }
        t[1] = medirOperacao(opUsuarioCmp, users[k], &r[1], &inf[1]);
        t[2] = medirOperacao(opUsuarioHashLocalizar, users[k], &r[2], &inf[2]);
        t[3] = medirOperacao(opUsuarioHashLer, users[k], &r[3], &inf[3]);
        achados = r[3];
        printf("%-11" PRIu64 " %-9" PRIu64 " %-14s %-14.5f %-14.5f %-14.5f%s\n", users[k], achados,
               c1, t[1], t[2], t[3], r[1] == r[3] ? "" : "  <-- DIVERGE");
    }
    printf("\n'hash localiza' = achar a lista de posicoes; 'hash + leitura' = tambem ler/descomprimir\n");
    printf("os registros do usuario (mesmo trabalho que a busca exaustiva entrega).\n");
}

/* ---------------------------------------------------------------------- */
/* teste automatico: inclusao/remocao x recriar o hash                     */
/*                                                                         */
/* Trabalha numa COPIA dos arquivos (acessos_teste.*), entao nao altera    */
/* os dados reais nem o hash em uso.                                       */
/* ---------------------------------------------------------------------- */

int copiarArquivo(const char *origem, const char *destino) {
    FILE *a = fopen(origem, "rb"), *b;
    static char buf[1 << 16];
    size_t n;

    remove(destino);
    if (a == NULL) {
        return 0;
    }
    b = fopen(destino, "wb");
    if (b == NULL) {
        fclose(a);
        return 0;
    }
    while ((n = fread(buf, 1, sizeof(buf), a)) > 0) {
        fwrite(buf, 1, n, b);
    }
    fclose(a);
    fclose(b);
    return 1;
}

void testeAtualizacoes(uint64_t n) {
    char cmp0[260], cau0[260], del0[260];
    TabelaHash th, th2;
    Acesso *fontes;
    uint64_t *ids, *pos, *usr;
    uint64_t total, i, p, id, u;
    double t0, tCriar, tIns = 0, tInsHash = 0, tRec1, tRem = 0, tRemHash = 0, tRec2;
    int ok1, ok2;
    uint8_t reg[TAM_REG_CMP];
    FILE *f;

    if (!cmpExiste || totalRegistrosCmp() == 0) {
        printf("Compacte o arquivo primeiro (opcao 10).\n");
        return;
    }
    if (n == 0) n = 100;

    strcpy(cmp0, caminhoCmp);
    strcpy(cau0, caminhoCau);
    strcpy(del0, caminhoDel);

    fontes = malloc(n * sizeof(Acesso));
    ids = malloc(n * sizeof(uint64_t));
    pos = malloc(n * sizeof(uint64_t));
    usr = malloc(n * sizeof(uint64_t));
    if (fontes == NULL || ids == NULL || pos == NULL || usr == NULL) {
        printf("Memoria insuficiente.\n");
        free(fontes); free(ids); free(pos); free(usr);
        return;
    }

    /* acessos-modelo: copias de registros existentes (usuarios reais) */
    total = totalRegistrosCmp();
    f = qtdBlocos > 0 ? fopen(caminhoCmp, "rb") : NULL;
    srand(12345);
    for (i = 0; i < n; i++) {
        p = (((uint64_t)rand() << 15) ^ (uint64_t)rand()) % total;
        if (!lerRegistroPosCmp(f, p, reg)) {
            memset(reg, 0, sizeof(reg));
        }
        desempacotarAcesso(reg, &fontes[i]);
    }
    if (f != NULL) fclose(f);

    printf("\nCopiando arquivos para o teste...\n");
    if (!copiarArquivo(cmp0, "acessos_teste.cmp")) {
        printf("Erro ao copiar %s\n", cmp0);
        free(fontes); free(ids); free(pos); free(usr);
        return;
    }
    copiarArquivo(cau0, "acessos_teste.cau");
    copiarArquivo(del0, "acessos_teste.del");

    strcpy(caminhoCmp, "acessos_teste.cmp");
    strcpy(caminhoCau, "acessos_teste.cau");
    strcpy(caminhoDel, "acessos_teste.del");
    carregarCmp(1);

    memset(&th, 0, sizeof(th));
    memset(&th2, 0, sizeof(th2));
    construirHashUsuarios(&th, &tCriar);

    /* inclusoes: arquivo + hash incremental */
    for (i = 0; i < n; i++) {
        t0 = agoraMs();
        id = inserirAcessoCmp(fontes[i], &pos[i]);
        tIns += agoraMs() - t0;
        ids[i] = id;
        usr[i] = fontes[i].id_usuario;
        t0 = agoraMs();
        if (id != 0) hashInserir(&th, usr[i], pos[i]);
        tInsHash += agoraMs() - t0;
    }
    construirHashUsuarios(&th2, &tRec1);
    ok1 = hashIguais(&th, &th2);

    /* remocoes dos mesmos acessos */
    for (i = 0; i < n; i++) {
        if (ids[i] == 0) continue;
        t0 = agoraMs();
        removerAcessoCmp(ids[i], &p, &u);
        tRem += agoraMs() - t0;
        t0 = agoraMs();
        hashRemover(&th, usr[i], pos[i]);
        tRemHash += agoraMs() - t0;
    }
    construirHashUsuarios(&th2, &tRec2);
    ok2 = hashIguais(&th, &th2);

    printf("\n=== TABELA 4: inclusao/remocao de %" PRIu64 " acessos (copia dos arquivos) ===\n", n);
    printf("%-52s %12s %14s\n", "Operacao", "Total (ms)", "Por acesso (ms)");
    printf("%-52s %12.3f %14s\n", "Criar o hash do zero (arquivo original)", tCriar, "-");
    printf("%-52s %12.3f %14.5f\n", "Incluir no arquivo compactado", tIns, tIns / (double)n);
    printf("%-52s %12.3f %14.5f\n", "MODIFICAR o hash (inclusoes incrementais)", tInsHash, tInsHash / (double)n);
    printf("%-52s %12.3f %14s\n", "RECRIAR o hash do zero apos as inclusoes", tRec1, "-");
    printf("%-52s %12.3f %14.5f\n", "Remover do arquivo compactado (lista de removidos)", tRem, tRem / (double)n);
    printf("%-52s %12.3f %14.5f\n", "MODIFICAR o hash (remocoes incrementais)", tRemHash, tRemHash / (double)n);
    printf("%-52s %12.3f %14s\n", "RECRIAR o hash do zero apos as remocoes", tRec2, "-");
    printf("Verificacao (hash incremental == hash recriado): inclusoes %s | remocoes %s\n",
           ok1 ? "OK" : "FALHOU", ok2 ? "OK" : "FALHOU");
    if (tInsHash + tRemHash > 0) {
        printf("Recriar o hash custou %.0fx o tempo de atualiza-lo de forma incremental (inclusoes).\n",
               tRec1 / (tInsHash > 0 ? tInsHash : 0.001));
    }

    hashLiberar(&th);
    hashLiberar(&th2);
    free(fontes); free(ids); free(pos); free(usr);

    remove("acessos_teste.cmp");
    remove("acessos_teste.cau");
    remove("acessos_teste.del");

    strcpy(caminhoCmp, cmp0);
    strcpy(caminhoCau, cau0);
    strcpy(caminhoDel, del0);
    carregarCmp(1);
}

#endif
