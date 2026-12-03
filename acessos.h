#ifndef ACESSOS_H
#define ACESSOS_H

#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <io.h>
#include <windows.h>

void irParaByte(FILE *f, long long byte) {
    fpos_t p = (fpos_t)byte;
    fsetpos(f, &p);
}

long long tamanhoArquivo(FILE *f) {
    return (long long)_filelengthi64(_fileno(f));
}

#define ARQ_ACESSOS "acessos.bin"
#define ARQ_INDICE_ACESSOS "acessos.idx"
#define INTERVALO_INDICE   1000
#define LIMITE_ALTERACOES  5

typedef struct {
    uint64_t id_acesso;
    char data_hora[20];
    char tipo_evento[20];
    uint64_t id_produto;
    uint64_t id_usuario;
    char sessao[40];
    char removido;
} Acesso;

typedef struct {
    uint64_t id_acesso;
    uint64_t posicao;
} IndiceAcesso;

#define TAM_REG_ACESSO ((long long)(sizeof(Acesso) + 1))

IndiceAcesso *indiceAcessos = NULL;
uint64_t qtdIndiceAcessos = 0;

int alteracoesPendentes = 0;

uint64_t leiturasUltimaBusca = 0;

void criarArquivoAcessos(const char *arquivoCSV, uint64_t limite);
void exibirAcessos(uint64_t inicio, uint64_t quantidade);
long long buscaBinariaAcessos(uint64_t id, Acesso *resultado);
int buscarAcessoBinario(uint64_t id, Acesso *resultado);
int buscarAcesso(uint64_t id, Acesso *resultado);
uint64_t inserirAcesso(Acesso novo);
int removerAcesso(uint64_t id);
void carregarIndiceAcessos(void);
void salvarIndiceAcessos(void);
void reconstruirIndiceAcessos(void);
void contarEventosAcessos(void);
void acessosDoUsuario(uint64_t idUsuario, int maxMostrar);

void copiarTexto(char *destino, const char *origem, int tam) {
    int n = (int)strlen(origem);

    memset(destino, ' ', tam);

    if (n > tam - 1) {
        n = tam - 1;
    }
    memcpy(destino, origem, n);
    destino[tam - 1] = '\0';
}

void tirarEspacosFinais(char *texto) {
    int n = (int)strlen(texto);

    while (n > 0 && texto[n - 1] == ' ') {
        n--;
        texto[n] = '\0';
    }
}

int tipoEventoIgual(const Acesso *a, const char *nome) {
    int n = (int)strlen(nome);

    if (strncmp(a->tipo_evento, nome, n) == 0 &&
        (a->tipo_evento[n] == ' ' || a->tipo_evento[n] == '\0')) {
        return 1;
    }
    return 0;
}

void gravarRegistroAcesso(FILE *f, const Acesso *a) {
    fwrite(a, sizeof(Acesso), 1, f);
    fputc('\n', f);
}

int lerRegistroAcesso(FILE *f, Acesso *a) {
    if (fread(a, sizeof(Acesso), 1, f) != 1) {
        return 0;
    }
    fgetc(f);
    leiturasUltimaBusca++;
    return 1;
}

int lerRegistroNaPosicao(FILE *f, uint64_t pos, Acesso *a) {
    irParaByte(f, (long long)pos * TAM_REG_ACESSO);
    return lerRegistroAcesso(f, a);
}

uint64_t totalRegistrosAcessos(FILE *f) {
    return (uint64_t)(tamanhoArquivo(f) / TAM_REG_ACESSO);
}

uint64_t contarRegistrosAcessos(void) {
    FILE *f = fopen(ARQ_ACESSOS, "rb");
    uint64_t total;

    if (f == NULL) {
        return 0;
    }
    total = totalRegistrosAcessos(f);
    fclose(f);
    return total;
}

int separarCampos(char *linha, char *campos[], int maxCampos) {
    int n = 0;
    char *inicio = linha;
    char *virgula;

    while (n < maxCampos) {
        campos[n] = inicio;
        n++;

        virgula = strchr(inicio, ',');
        if (virgula == NULL) {
            break;
        }
        *virgula = '\0';
        inicio = virgula + 1;
    }
    return n;
}

/* fopen com char* usa a pagina de codigo ANSI do Windows. Convertemos o
   caminho digitado para UTF-16, aceitando entrada UTF-8 ou ANSI. */
FILE *abrirCSV(const char *caminho) {
    wchar_t caminhoWide[32768];
    UINT paginas[3];
    int i, n;

    paginas[0] = GetConsoleCP();
    paginas[1] = CP_UTF8;
    paginas[2] = CP_ACP;

    for (i = 0; i < 3; i++) {
        if (paginas[i] == 0 || (i > 0 && paginas[i] == paginas[i - 1])) {
            continue;
        }
        n = MultiByteToWideChar(paginas[i],
                                paginas[i] == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0,
                                caminho, -1, caminhoWide,
                                (int)(sizeof(caminhoWide) / sizeof(caminhoWide[0])));
        if (n > 0) {
            FILE *f = _wfopen(caminhoWide, L"r");
            if (f != NULL) {
                return f;
            }
        }
    }
    return NULL;
}

void criarArquivoAcessos(const char *arquivoCSV, uint64_t limite) {
    FILE *csv = abrirCSV(arquivoCSV);
    FILE *bin;
    char linha[2000];
    char *campos[9];
    Acesso a;
    uint64_t id = 0;

    if (csv == NULL) {
        printf("Erro ao abrir o CSV \"%s\" (erro %d; confira o caminho e a codificacao do nome).\n",
               arquivoCSV, errno);
        return;
    }

    bin = fopen(ARQ_ACESSOS, "wb");
    if (bin == NULL) {
        fclose(csv);
        printf("Erro ao criar %s (sem permissao de escrita nesta pasta?).\n", ARQ_ACESSOS);
        return;
    }

    fgets(linha, sizeof(linha), csv);

    while ((limite == 0 || id < limite) &&
           fgets(linha, sizeof(linha), csv) != NULL) {

        linha[strcspn(linha, "\r\n")] = '\0';

        if (separarCampos(linha, campos, 9) < 9) {
            continue;
        }

        id++;

        memset(&a, 0, sizeof(Acesso));
        a.id_acesso = id;
        copiarTexto(a.data_hora, campos[0], sizeof(a.data_hora));
        copiarTexto(a.tipo_evento, campos[1], sizeof(a.tipo_evento));
        a.id_produto = strtoull(campos[2], NULL, 10);
        a.id_usuario = strtoull(campos[7], NULL, 10);
        copiarTexto(a.sessao, campos[8], sizeof(a.sessao));
        a.removido = '0';

        gravarRegistroAcesso(bin, &a);

        if (id % 1000000 == 0) {
            printf("%" PRIu64 " registros gravados...\n", id);
        }
    }

    fclose(csv);
    fclose(bin);

    printf("Arquivo %s criado com %" PRIu64 " registros.\n", ARQ_ACESSOS, id);

    reconstruirIndiceAcessos();
}

void exibirAcessos(uint64_t inicio, uint64_t quantidade) {
    FILE *f = fopen(ARQ_ACESSOS, "rb");
    Acesso a;
    uint64_t total, pos, lidos = 0;

    if (f == NULL) {
        printf("Arquivo %s nao encontrado.\n", ARQ_ACESSOS);
        return;
    }

    total = totalRegistrosAcessos(f);

    if (inicio >= total) {
        printf("O arquivo tem apenas %" PRIu64 " registros.\n", total);
        fclose(f);
        return;
    }

    printf("\n%-10s %-19s %-17s %-10s %-10s %-36s\n",
           "ID", "DATA/HORA", "EVENTO", "PRODUTO", "USUARIO", "SESSAO");

    irParaByte(f, (long long)inicio * TAM_REG_ACESSO);
    pos = inicio;

    while (pos < total && (quantidade == 0 || lidos < quantidade) &&
           lerRegistroAcesso(f, &a)) {

        pos++;
        lidos++;

        if (a.removido == '1') {
            continue;
        }

        tirarEspacosFinais(a.data_hora);
        tirarEspacosFinais(a.tipo_evento);
        tirarEspacosFinais(a.sessao);

        printf("%-10" PRIu64 " %-19s %-17s %-10" PRIu64 " %-10" PRIu64 " %-36s\n",
               a.id_acesso, a.data_hora, a.tipo_evento,
               a.id_produto, a.id_usuario, a.sessao);
    }

    fclose(f);
}

long long buscaBinariaAcessos(uint64_t id, Acesso *resultado) {
    FILE *f = fopen(ARQ_ACESSOS, "rb");
    long long inicio, fim, meio;
    Acesso a;

    leiturasUltimaBusca = 0;

    if (f == NULL) {
        return -1;
    }

    inicio = 0;
    fim = (long long)totalRegistrosAcessos(f) - 1;

    while (inicio <= fim) {
        meio = (inicio + fim) / 2;

        if (!lerRegistroNaPosicao(f, (uint64_t)meio, &a)) {
            break;
        }

        if (a.id_acesso == id) {
            *resultado = a;
            fclose(f);
            return meio;
        }

        if (a.id_acesso < id) {
            inicio = meio + 1;
        } else {
            fim = meio - 1;
        }
    }

    fclose(f);
    return -1;
}

int buscarAcessoBinario(uint64_t id, Acesso *resultado) {
    long long pos = buscaBinariaAcessos(id, resultado);

    if (pos < 0 || resultado->removido == '1') {
        return 0;
    }
    return 1;
}

long long posicaoPeloIndice(uint64_t id, Acesso *resultado) {
    FILE *f;
    long long inicio, fim, meio, achou = -1;
    uint64_t pos, total;
    Acesso a;

    leiturasUltimaBusca = 0;

    if (qtdIndiceAcessos == 0) {
        return -1;
    }

    inicio = 0;
    fim = (long long)qtdIndiceAcessos - 1;

    while (inicio <= fim) {
        meio = (inicio + fim) / 2;

        if (indiceAcessos[meio].id_acesso <= id) {
            achou = meio;
            inicio = meio + 1;
        } else {
            fim = meio - 1;
        }
    }

    if (achou == -1) {
        return -1;
    }

    f = fopen(ARQ_ACESSOS, "rb");
    if (f == NULL) {
        return -1;
    }

    total = totalRegistrosAcessos(f);
    pos = indiceAcessos[achou].posicao;

    irParaByte(f, (long long)pos * TAM_REG_ACESSO);

    while (pos < total && lerRegistroAcesso(f, &a)) {

        if (a.id_acesso == id) {
            *resultado = a;
            fclose(f);
            return (long long)pos;
        }

        if (a.id_acesso > id) {
            break;
        }

        pos++;
    }

    fclose(f);
    return -1;
}

int buscarAcesso(uint64_t id, Acesso *resultado) {
    long long pos = posicaoPeloIndice(id, resultado);

    if (pos < 0 || resultado->removido == '1') {
        return 0;
    }
    return 1;
}

uint64_t inserirAcesso(Acesso novo) {
    FILE *f = fopen(ARQ_ACESSOS, "rb+");
    uint64_t total, ultimoId = 0;
    Acesso ultimo;

    if (f == NULL) {
        f = fopen(ARQ_ACESSOS, "wb+");
        if (f == NULL) {
            printf("Erro ao abrir %s\n", ARQ_ACESSOS);
            return 0;
        }
    }

    total = totalRegistrosAcessos(f);

    if (total > 0) {
        lerRegistroNaPosicao(f, total - 1, &ultimo);
        ultimoId = ultimo.id_acesso;
    }

    novo.id_acesso = ultimoId + 1;
    novo.removido = '0';

    irParaByte(f, (long long)total * TAM_REG_ACESSO);
    gravarRegistroAcesso(f, &novo);
    fclose(f);

    alteracoesPendentes++;
    if (alteracoesPendentes >= LIMITE_ALTERACOES) {
        reconstruirIndiceAcessos();
    }

    return novo.id_acesso;
}

int removerAcesso(uint64_t id) {
    FILE *f;
    Acesso a;
    long long pos = posicaoPeloIndice(id, &a);

    if (pos < 0 || a.removido == '1') {
        return 0;
    }

    f = fopen(ARQ_ACESSOS, "rb+");
    if (f == NULL) {
        return 0;
    }

    a.removido = '1';
    irParaByte(f, (long long)pos * TAM_REG_ACESSO);
    gravarRegistroAcesso(f, &a);
    fclose(f);

    alteracoesPendentes++;
    if (alteracoesPendentes >= LIMITE_ALTERACOES) {
        reconstruirIndiceAcessos();
    }

    return 1;
}

void carregarIndiceAcessos(void) {
    FILE *f;
    uint64_t esperado;

    free(indiceAcessos);
    indiceAcessos = NULL;
    qtdIndiceAcessos = 0;

    f = fopen(ARQ_INDICE_ACESSOS, "rb");

    if (f != NULL) {
        if (fread(&qtdIndiceAcessos, sizeof(uint64_t), 1, f) == 1 && qtdIndiceAcessos > 0) {

            indiceAcessos = malloc(qtdIndiceAcessos * sizeof(IndiceAcesso));

            if (indiceAcessos == NULL ||
                fread(indiceAcessos, sizeof(IndiceAcesso), qtdIndiceAcessos, f) != qtdIndiceAcessos) {
                free(indiceAcessos);
                indiceAcessos = NULL;
                qtdIndiceAcessos = 0;
            }
        } else {
            qtdIndiceAcessos = 0;
        }
        fclose(f);
    }

    esperado = (contarRegistrosAcessos() + INTERVALO_INDICE - 1) / INTERVALO_INDICE;

    if (qtdIndiceAcessos != esperado) {
        printf("Indice inexistente ou desatualizado. Reconstruindo...\n");
        reconstruirIndiceAcessos();
    } else {
        printf("Indice carregado: %" PRIu64 " entradas.\n", qtdIndiceAcessos);
    }
}

void salvarIndiceAcessos(void) {
    FILE *f = fopen(ARQ_INDICE_ACESSOS, "wb");

    if (f == NULL) {
        printf("Erro ao salvar o indice!\n");
        return;
    }

    fwrite(&qtdIndiceAcessos, sizeof(uint64_t), 1, f);

    if (qtdIndiceAcessos > 0) {
        fwrite(indiceAcessos, sizeof(IndiceAcesso), qtdIndiceAcessos, f);
    }

    fclose(f);
}

void reconstruirIndiceAcessos(void) {
    FILE *f = fopen(ARQ_ACESSOS, "rb");
    uint64_t total, i, pos;
    Acesso a;

    free(indiceAcessos);
    indiceAcessos = NULL;
    qtdIndiceAcessos = 0;
    alteracoesPendentes = 0;

    if (f != NULL) {
        total = totalRegistrosAcessos(f);

        if (total > 0) {
            qtdIndiceAcessos = (total + INTERVALO_INDICE - 1) / INTERVALO_INDICE;
            indiceAcessos = malloc(qtdIndiceAcessos * sizeof(IndiceAcesso));

            if (indiceAcessos == NULL) {
                printf("Erro de memoria ao criar o indice!\n");
                qtdIndiceAcessos = 0;
            }

            for (i = 0; i < qtdIndiceAcessos; i++) {
                pos = i * INTERVALO_INDICE;
                lerRegistroNaPosicao(f, pos, &a);
                indiceAcessos[i].id_acesso = a.id_acesso;
                indiceAcessos[i].posicao = pos;
            }
        }
        fclose(f);
    }

    salvarIndiceAcessos();
    printf("Indice reconstruido: %" PRIu64 " entradas (1 a cada %d registros).\n",
           qtdIndiceAcessos, INTERVALO_INDICE);
}

void contarEventosAcessos(void) {
    FILE *f = fopen(ARQ_ACESSOS, "rb");
    Acesso a;
    uint64_t views = 0, carts = 0, removes = 0, purchases = 0, outros = 0, total = 0;

    if (f == NULL) {
        printf("Arquivo %s nao encontrado.\n", ARQ_ACESSOS);
        return;
    }

    while (lerRegistroAcesso(f, &a)) {

        if (a.removido == '1') {
            continue;
        }

        total++;

        if (tipoEventoIgual(&a, "view")) {
            views++;
        } else if (tipoEventoIgual(&a, "cart")) {
            carts++;
        } else if (tipoEventoIgual(&a, "remove_from_cart")) {
            removes++;
        } else if (tipoEventoIgual(&a, "purchase")) {
            purchases++;
        } else {
            outros++;
        }
    }

    fclose(f);

    printf("\nTotal de acessos ativos: %" PRIu64 "\n", total);
    printf("view:             %" PRIu64 "\n", views);
    printf("cart:             %" PRIu64 "\n", carts);
    printf("remove_from_cart: %" PRIu64 "\n", removes);
    printf("purchase:         %" PRIu64 "\n", purchases);
    if (outros > 0) {
        printf("outros:           %" PRIu64 "\n", outros);
    }
    if (views > 0) {
        printf("Taxa de compra (purchase / view): %.2f%%\n",
               100.0 * (double)purchases / (double)views);
    }
}

void acessosDoUsuario(uint64_t idUsuario, int maxMostrar) {
    FILE *f = fopen(ARQ_ACESSOS, "rb");
    Acesso a;
    uint64_t achados = 0;

    if (f == NULL) {
        printf("Arquivo %s nao encontrado.\n", ARQ_ACESSOS);
        return;
    }

    printf("\n%-10s %-19s %-17s %-10s %-10s\n",
           "ID", "DATA/HORA", "EVENTO", "PRODUTO", "USUARIO");

    while (lerRegistroAcesso(f, &a)) {

        if (a.removido == '1' || a.id_usuario != idUsuario) {
            continue;
        }

        achados++;

        if (achados <= (uint64_t)maxMostrar) {
            tirarEspacosFinais(a.data_hora);
            tirarEspacosFinais(a.tipo_evento);

            printf("%-10" PRIu64 " %-19s %-17s %-10" PRIu64 " %-10" PRIu64 "\n",
                   a.id_acesso, a.data_hora, a.tipo_evento,
                   a.id_produto, a.id_usuario);
        }
    }

    fclose(f);

    printf("Total de acessos do usuario %" PRIu64 ": %" PRIu64 "\n", idUsuario, achados);
}

#endif
