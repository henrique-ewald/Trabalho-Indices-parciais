#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <windows.h>

#define TAM_PAGINA 4096

#define ORDEM 204 // max 203 da pra dividir e estar dentro
#define MAX_CHAVES (ORDEM - 1)
#define MIN_GRAU (ORDEM / 2)

typedef struct
{
    long long product_id;
    long long category_id;
    double price;
} Produto;

typedef struct
{
    long long chave;
    long posicao;
} ElementoIndice;

typedef struct NoB
{

    int quantidade; // quantidade de chaves usadas no no

    ElementoIndice elementos[MAX_CHAVES]; // chaves + posicoes

    struct NoB *filhos[ORDEM]; // ponteiros para os filhos

    int folha; // 1 se for folha, 0 se nao for

} NoB;

NoB *criarNo(int folha)
{ // cria o no 1 folha 0 no interno

    NoB *novoNo; // ponteiro do no

    novoNo = (NoB *)malloc(sizeof(NoB)); // alocagem

    if (novoNo == NULL)
    { // null nao coube
        printf("Erro ao alocar memoria para o no.\n");
        return NULL;
    }

    novoNo->quantidade = 0; // no recxem crado
    novoNo->folha = folha;  // a folha é folha

    for (int i = 0; i < ORDEM; i++)
    { // acabou de nascer nao aponta pra nenhum filho
        novoNo->filhos[i] = NULL;
    }

    return novoNo;
}

typedef struct
{ // estrutura da la raiz

    NoB *raiz;

} ArvoreB;

ArvoreB *criarArvore()
{ // criar

    ArvoreB *arvore; // cria uma arvore

    arvore = (ArvoreB *)malloc(sizeof(ArvoreB)); // preserva memoria opara a arvore

    if (arvore == NULL)
    { // verifica
        printf("Erro ao alocar memoria para a arvore.\n");
        return NULL;
    }

    arvore->raiz = criarNo(1); // cria a raiz, é o no  primordial/ começa como folha 

    return arvore;
}

void dividirFilho(NoB *pai, int indice)
{ // fivisao de la filhos

    NoB *cheio = pai->filhos[indice];  // guarda o esndereço do no cheio
    NoB *novo = criarNo(cheio->folha); // cria novo no,se no antigo folha novo folha

    novo->quantidade = MIN_GRAU - 1; //dividi as chaves 

    for (int j = 0; j < MIN_GRAU - 1; j++)
    { // copia metade direita para o novo no
        novo->elementos[j] = cheio->elementos[j + MIN_GRAU];
    }

    if (!cheio->folha)
    { // se o no cheio nao for folha

        for (int j = 0; j < MIN_GRAU; j++)
        { // move os filhos tambem 
            novo->filhos[j] = cheio->filhos[j + MIN_GRAU];
        }
    }

    cheio->quantidade = MIN_GRAU - 1; // reduz io no antigo

    for (int j = pai->quantidade; j >= indice + 1; j--)
    { // desloca os filhos pra direita
        pai->filhos[j + 1] = pai->filhos[j];
    }

    pai->filhos[indice + 1] = novo; // coloca o novo no ao lado do antigo

    for (int j = pai->quantidade - 1; j >= indice; j--)
    {                                              // coloca as chaves centrais, abre espaço
        pai->elementos[j + 1] = pai->elementos[j]; // coloca a chave central
    }

    pai->elementos[indice] = cheio->elementos[MIN_GRAU - 1]; // pos 101 sobe como pai

    pai->quantidade++; // pai recebe uma chave nova
}

void inserirNaoCheio(NoB *no, ElementoIndice elemento)
{ // recebe os parametros

    int i = no->quantidade - 1; // começa pela ultima chave no no

    if (no->folha)
    { // verifica se é fiolha

        while (i >= 0 && elemento.chave < no->elementos[i].chave)
        { // verifica onde a nova chave entra no no

            no->elementos[i + 1] = no->elementos[i]; // move para a direita o antigo se o novo for menor

            i--; // olha o proximo
        }

        no->elementos[i + 1] = elemento;

        no->quantidade++;
    }

    else
    {

        while (i >= 0 && elemento.chave < no->elementos[i].chave)
        { // se o no nao for folha ve em qual filho continua
            i--;
        }

        i++; // i é o filho correto

        if (no->filhos[i]->quantidade == MAX_CHAVES)
        { // verifica se o filho esta chrio

            dividirFilho(no, i); // se estiver

            if (elemento.chave > no->elementos[i].chave)
            { // se for maior qie a chave que acabopui de subir vai para a direita
                i++;
            }
        }

        inserirNaoCheio(no->filhos[i], elemento); // chama novamente mas no filho certo agr
    }
}

void inserirArvore(ArvoreB *arvore, ElementoIndice elemento)
{ // recebe a arvore e o elemento para inserir

    NoB *raiz = arvore->raiz; // pega a raiz atual

    if (raiz->quantidade == MAX_CHAVES)
    { // verifica se esta com max de filhos

        NoB *novaRaiz = criarNo(0); // cria nopvo no sem folha

        novaRaiz->filhos[0] = raiz; // raiz antiga vira primeiro foilho

        dividirFilho(novaRaiz, 0); // dividi a antiga raiz cheia

        int i = 0; // vai para o filho esq

        if (elemento.chave > novaRaiz->elementos[0].chave)
        {        // se a nova for maior doq a que subiu  vaioi para o filho 1
            i++; // se nao vai pro filho 0
        }

        inserirNaoCheio(novaRaiz->filhos[i], elemento); // insere no filho correto

        arvore->raiz = novaRaiz; // atualiza a raiz oficial
    }
    else
    { // se nao estiver cheia coloca normal

        inserirNaoCheio(raiz, elemento);
    }
}

void construirArvore(FILE *arquivo, ArvoreB *arvore)
{ // recebe a arvore vazia  e o produto.bin

    Produto produto;
    ElementoIndice elemento;

    long posicao = 0; // qual lugarb estamos

    rewind(arquivo); // volta para o começo

    while (fread(&produto, sizeof(Produto), 1, arquivo) == 1)
    { // le u m por vez

        elemento.chave = produto.product_id;
        elemento.posicao = posicao;

        inserirArvore(arvore, elemento); // insere o elemento na arvore basico e bem feito -_-

        posicao++;
    }
}

long pesquisarArvore(NoB *no, long long chave)
{

    int i = 0; // precorre a chave pela primeira

    while (i < no->quantidade && chave > no->elementos[i].chave)
    { // onmde pode estar a chave
        i++;
    }

    if (i < no->quantidade && chave == no->elementos[i].chave)
    {                                    // se a chave for igual fechou
        return no->elementos[i].posicao; // retorna  o product
    }

    if (no->folha)
    { // se estamos em uma folha e nao achou acabou a pesquisa
        return -1;
    }

    return pesquisarArvore(no->filhos[i], chave); // se nao for folha desce pro filho
}

int consultarProdutoArvore(FILE *arquivo, ArvoreB *arvore, long long idProcurado, Produto *produtoEncontrado)
{ // pega a de pesquisa

    long posicao = pesquisarArvore(arvore->raiz, idProcurado); // rretorna a posiçao

    if (posicao == -1)
    { // se for -1 quie nmaop esta regiostradon acaba
        return 0;
    }

    fseek(arquivo, posicao * sizeof(Produto), SEEK_SET); // acessa o arquivo na posição desejada

    if (fread(produtoEncontrado, sizeof(Produto), 1, arquivo) != 1)
    { // le io arquivos
        return 0;
    }

    return 1; // eureka
}

int main()
{

    FILE *arquivo;

    arquivo = fopen("produtos.bin", "rb"); // abre o arquivop

    if (arquivo == NULL)
    {
        printf("Erro ao abrir produtos.bin\n");
        return 1;
    }

    ArvoreB *arvore = criarArvore(); // cria a arvore

    if (arvore == NULL)
    {
        fclose(arquivo);
        return 1;
    }

    clock_t inicioCriacao; // inicio
    clock_t fimCriacao;    // fim

    inicioCriacao = clock(); // inicio

    construirArvore(arquivo, arvore); // constroi a arovre

    fimCriacao = clock(); // final

    double tempoCriacao = // calcula o tempo
        (double)(fimCriacao - inicioCriacao) / CLOCKS_PER_SEC;

    printf("Tempo para criar a Arvore B: %.6f segundos\n", tempoCriacao);

    int opcao;
    long long id;
    Produto produto;

    do
    {

        printf("\n===== MENU ARVORE B =====\n");
        printf("1 - Consultar produto pela Arvore B\n");
        printf("2 - Mostrar informacoes da arvore\n");
        printf("3 - Testar insercao na Arvore B\n");
        printf("0 - Sair\n");

        printf("Escolha uma opcao: ");

        if (scanf("%d", &opcao) != 1)
        {
            printf("Erro ao ler opcao.\n");
            break;
        }

        switch (opcao)
        {

        case 1:

            printf("Digite o ID do produto: ");
            scanf("%lld", &id);

            LARGE_INTEGER frequencia;
            LARGE_INTEGER inicio;
            LARGE_INTEGER fim;

            QueryPerformanceFrequency(&frequencia);

            int encontrouArvore = 0;
            int repeticoes = 100;

            QueryPerformanceCounter(&inicio);

            for (int i = 0; i < repeticoes; i++)
            {

                encontrouArvore =
                    consultarProdutoArvore(arquivo, arvore, id, &produto);
            }

            QueryPerformanceCounter(&fim);

            double tempoTotal =
                (double)(fim.QuadPart - inicio.QuadPart) / frequencia.QuadPart;

            double tempoMedio =
                tempoTotal / repeticoes;

            if (encontrouArvore)
            {

                printf("Produto encontrado!\n");
                printf("ID: %lld\n", produto.product_id);
                printf("Categoria: %lld\n", produto.category_id);
                printf("Preco: %.2f\n", produto.price);
            }
            else
            {

                printf("Produto nao encontrado.\n");
            }

            printf("Tempo medio pela Arvore B: %.9f segundos\n",
                   tempoMedio);

            break;

        case 2:

            printf("\nTamanho da pagina: %d bytes\n", TAM_PAGINA);
            printf("Ordem da arvore: %d\n", ORDEM);
            printf("Maximo de chaves por no: %d\n", MAX_CHAVES);
            printf("Grau minimo: %d\n", MIN_GRAU);

            break;

        case 3:
        {
            ElementoIndice novoElemento;

            printf("Digite o novo ID do produto: ");
            scanf("%lld", &novoElemento.chave);

            printf("Digite a posicao do produto: ");
            scanf("%ld", &novoElemento.posicao);

            LARGE_INTEGER frequenciaInsercao;
            LARGE_INTEGER inicioInsercao;
            LARGE_INTEGER fimInsercao;

            QueryPerformanceFrequency(&frequenciaInsercao);

            QueryPerformanceCounter(&inicioInsercao);

            inserirArvore(arvore, novoElemento);

            QueryPerformanceCounter(&fimInsercao);

            double tempoInsercao =
                (double)(fimInsercao.QuadPart - inicioInsercao.QuadPart) /
                frequenciaInsercao.QuadPart;

            printf("Elemento inserido na Arvore B.\n");
            printf("Tempo para modificar a Arvore B: %.9f segundos\n",
                   tempoInsercao);

            long posicaoTeste =
                pesquisarArvore(arvore->raiz, novoElemento.chave);

            if (posicaoTeste != -1)
            {
                printf("ID encontrado na Arvore B apos a insercao.\n");
                printf("Posicao armazenada: %ld\n", posicaoTeste);
            }
            else
            {
                printf("Erro: ID nao foi encontrado apos a insercao.\n");
            }

            break;
        }

        case 0:

            printf("Encerrando programa...\n");

            break;

        default:

            printf("Opcao invalida.\n");
        }

    } while (opcao != 0);

    fclose(arquivo);

    return 0;
}

// 1003461  -> 0.000003942 segundos
// 5000088  -> 0.000003984 segundos
// 17302664 -> 0.000003657 segundos
// 3601530  -> 0.000003511 segundos
// 1004775  -> 0.000003772 segundos