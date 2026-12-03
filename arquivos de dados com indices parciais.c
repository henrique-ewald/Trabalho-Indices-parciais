#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>


#define INTERVALO 1000

typedef struct
{
    long long product_id; // long long é um int maior

    long long category_id;
    double price;
} Produto;

typedef struct
{
    long long product_id; // chave geral
    long posicao;
} IndiceProduto;

int produtoRemovido(long long idProcurado);
int existeNaExtensao(long long idProcurado); // add esses 3 pois avisa a existencia da funcao
int pesquisarNaExtensao(long long idProcurado, Produto *produtoEncontrado);
void reativarProduto(long long idProcurado);

void mostrarProdutos()
{ // mostra todos, ate na extensao

    FILE *arquivo;
    Produto produto;

    arquivo = fopen("produtos.bin", "rb");

    if (arquivo == NULL)
    {
        printf("Erro ao abrir produtos.bin\n");
        return;
    }

    while (fread(&produto, sizeof(Produto), 1, arquivo) == 1)
    {

        if (!produtoRemovido(produto.product_id))
        {

            printf("ID: %lld | Categoria: %lld | Preco: %.2f\n",
                   produto.product_id,
                   produto.category_id,
                   produto.price);
        }
    }

    fclose(arquivo);

    arquivo = fopen("produtos_extensao.bin", "rb");

    if (arquivo == NULL)
    {
        return;
    }

    while (fread(&produto, sizeof(Produto), 1, arquivo) == 1)
    {

        if (!produtoRemovido(produto.product_id))
        {

            printf("ID: %lld | Categoria: %lld | Preco: %.2f\n",
                   produto.product_id,
                   produto.category_id,
                   produto.price);
        }
    }

    fclose(arquivo);
}

long quantidadeProdutos(FILE *arquivo)
{ // criado somente para ver o tamanho do bin

    fseek(arquivo, 0, SEEK_END); // manda o ponteiro opara o final do arquivo

    long tamanhoArquivo = ftell(arquivo);

    long quantidade = tamanhoArquivo / sizeof(Produto);

    rewind(arquivo);

    return quantidade;
}

int pesquisaBinariaProduto(FILE *arquivo, long long idProcurado, Produto *produtoEncontrado)
{ // recebe o arquivo aberto , o id que quero achar e onde vamos guardar

    long quantidade = quantidadeProdutos(arquivo); // quantidade é o tam do arquivo

    long inicio = 0;           // começo
    long fim = quantidade - 1; // fim

    while (inicio <= fim)
    {                                   // enquanto estiver pesquisando ainda
        long meio = (inicio + fim) / 2; // descobre o meio

        fseek(arquivo, meio * sizeof(Produto), SEEK_SET); // vai para o registro do meio

        fread(produtoEncontrado, sizeof(Produto), 1, arquivo); // le o meio

        if (produtoEncontrado->product_id == idProcurado)
        {

            if (produtoRemovido(idProcurado))
            { // se tiver removido retorna 0
                return 0;
            }

            return 1;
        }
        if (idProcurado < produtoEncontrado->product_id)
        { // se for menor volta na metade esquerda
            fim = meio - 1;
        }
        else
        {
            inicio = meio + 1; // metade direita
        }
    }

    return 0;
}

void criarIndiceProdutos()
{

    FILE *dados;
    FILE *indice;

    Produto produtos;
    IndiceProduto itemIndice;

    long posicao = 0;

    dados = fopen("produtos.bin", "rb");         // abre os dados
    indice = fopen("indice_produtos.bin", "wb"); // abre ou cria os indice

    if (dados == NULL || indice == NULL)
    { // se abre
        printf("Erro ao abrir os arquivos.\n");
        return;
    }

    while (fread(&produtos, sizeof(Produto), 1, dados) == 1)
    { // se existe continua

        if (posicao % INTERVALO == 0)
        { // resto da divisao

            itemIndice.product_id = produtos.product_id;
            itemIndice.posicao = posicao;

            fwrite(&itemIndice, sizeof(IndiceProduto), 1, indice); // grava no indice
        }

        posicao++;
    }

    fclose(dados);
    fclose(indice);

    printf("Indice criado com sucesso.\n");
}

long pesquisarIndice(FILE *indice, long long idProcurado)
{ // recebe o arquivo e o id para procurar

    long quantidade;

    fseek(indice, 0, SEEK_END); // final do arquivo

    quantidade = ftell(indice) / sizeof(IndiceProduto); // descobre tam total do indice e divide pelo tam de cada regsitro de indice

    long inicio = 0;           // inicio bin
    long fim = quantidade - 1; // fim bin

    long posicaoEncontrada = 0;

    IndiceProduto item;

    while (inicio <= fim)
    {
        long meio = (inicio + fim) / 2;

        fseek(indice, meio * sizeof(IndiceProduto), SEEK_SET);

        fread(&item, sizeof(IndiceProduto), 1, indice);

        if (item.product_id <= idProcurado)
        {

            posicaoEncontrada = item.posicao; // direita se for menor
            inicio = meio + 1;                // esquerda se for maior
        }
        else
        {
            fim = meio - 1;
        }
    }
    return posicaoEncontrada;
}

int pesquisarNaExtensao(long long idProcurado, Produto *produtoEncontrado)
{ // verifica se esta na extensao

    FILE *arquivo;

    arquivo = fopen("produtos_extensao.bin", "rb"); // abre e le

    if (arquivo == NULL)
    {
        return 0;
    }

    while (fread(produtoEncontrado, sizeof(Produto), 1, arquivo) == 1)
    { // procura o id 1 por vez

        if (produtoEncontrado->product_id == idProcurado)
        { // se achou

            if (produtoRemovido(idProcurado))
            { // se for removido 0
                fclose(arquivo);
                return 0;
            }

            fclose(arquivo);
            return 1;
        }
    }

    fclose(arquivo);

    return 0;
}

int consultarPorIndice(FILE *indice, FILE *dados, long long idProcurado, Produto *produtoEncontrado)
{

    long posicaoInicial = pesquisarIndice(indice, idProcurado);

    long posicaoFinal = posicaoInicial + INTERVALO;

    long quantidade = quantidadeProdutos(dados);

    if (posicaoFinal > quantidade)
    {
        posicaoFinal = quantidade;
    }

    for (long i = posicaoInicial; i < posicaoFinal; i++)
    {
        fseek(dados, i * sizeof(Produto), SEEK_SET);

        fread(produtoEncontrado, sizeof(Produto), 1, dados);

        if (produtoEncontrado->product_id == idProcurado)
        { // verifica se esta removido

            if (produtoRemovido(idProcurado))
            {
                return 0;
            }

            return 1;
        }
        if (produtoEncontrado->product_id > idProcurado)
        { // nao achou no bin sai
            break;
        }
    }

    if (pesquisarNaExtensao(idProcurado, produtoEncontrado))
    { // procura na extensao
        return 1;
    }

    return 0;
}

void reativarProduto(long long idProcurado)
{ // reativa se quiser

    FILE *arquivo = fopen("produtos_removidos.bin", "rb");
    FILE *temp = fopen("temp_removidos.bin", "wb");

    long long id;

    if (arquivo == NULL)
    {
        if (temp != NULL)
        {
            fclose(temp);
            remove("temp_removidos.bin");
        }
        return;
    }

    if (temp == NULL)
    {
        fclose(arquivo);
        return;
    }

    while (fread(&id, sizeof(long long), 1, arquivo) == 1)
    {

        if (id != idProcurado)
        {
            fwrite(&id, sizeof(long long), 1, temp);
        }
    }

    fclose(arquivo);
    fclose(temp);

    remove("produtos_removidos.bin");
    rename("temp_removidos.bin", "produtos_removidos.bin");
}

void inserir()
{

    FILE *arquivo;
    FILE *dados;

    Produto novoProduto;
    Produto encontrado;

    dados = fopen("produtos.bin", "rb"); // abre o de dados

    if (dados == NULL)
    {
        printf("Erro ao abrir produtos.bin\n");
        return;
    }

    printf("Digite o ID do produto: ");
    scanf("%lld", &novoProduto.product_id);

    if (produtoRemovido(novoProduto.product_id))
    { // ve se o produto estava removido

        reativarProduto(novoProduto.product_id); // tira ele da lista dos removidos

        printf("Produto reativado com sucesso.\n");

        fclose(dados);

        return;
    }

    if (pesquisaBinariaProduto(dados, novoProduto.product_id, &encontrado))
    { // ve se o produto ja existe

        printf("Esse produto ja existe.\n");

        fclose(dados);

        return;
    }

    if (existeNaExtensao(novoProduto.product_id))
    { // verifica se existe na estensao

        printf("Esse produto ja existe na extensao.\n");

        fclose(dados);

        return;
    }

    arquivo = fopen("produtos_extensao.bin", "ab"); // abre a extensao, escreve no final

    if (arquivo == NULL)
    {

        printf("Erro ao abrir arquivo de extensao.\n");

        fclose(dados);

        return;
    }

    printf("Digite o ID da categoria: ");
    scanf("%lld", &novoProduto.category_id);

    printf("Digite o preco: ");
    scanf("%lf", &novoProduto.price);

    fwrite(&novoProduto, sizeof(Produto), 1, arquivo); // escreve no arquivo

    fclose(arquivo);
    fclose(dados);

    printf("Produto inserido na area de extensao.\n");
}

int existeNaExtensao(long long idProcurado)
{
    FILE *arquivo;
    Produto produto;

    arquivo = fopen("produtos_extensao.bin", "rb");

    if (arquivo == NULL)
    {
        return 0;
    }

    while (fread(&produto, sizeof(Produto), 1, arquivo) == 1)
    { // se existir na extensao retorna 1

        if (produto.product_id == idProcurado)
        {
            fclose(arquivo);
            return 1;
        }
    }

    fclose(arquivo);

    return 0;
}

void removerProduto()
{

    FILE *dados;
    FILE *removidos;

    Produto produto;

    long long id;

    dados = fopen("produtos.bin", "rb");

    if (dados == NULL)
    {
        printf("Erro ao abrir produtos.bin\n");
        return;
    }

    printf("Digite o ID do produto que deseja remover: ");
    scanf("%lld", &id);

    if (produtoRemovido(id))
    { // verifica primeiro se ja esta removido

        printf("Produto ja esta removido.\n");

        fclose(dados);
        return;
    }

    if (!pesquisaBinariaProduto(dados, id, &produto))
    {

        if (!pesquisarNaExtensao(id, &produto))
        {

            printf("Produto nao encontrado.\n");

            fclose(dados);
            return;
        }
    }

    removidos = fopen("produtos_removidos.bin", "ab");

    if (removidos == NULL)
    {

        printf("Erro ao abrir arquivo de removidos.\n");

        fclose(dados);
        return;
    }

    fwrite(&id, sizeof(long long), 1, removidos);

    fclose(dados);
    fclose(removidos);

    printf("Produto removido logicamente.\n");
}

int produtoRemovido(long long idProcurado)
{ // chat criou para nao perder os removidos

    FILE *arquivo;
    long long id;

    arquivo = fopen("produtos_removidos.bin", "rb");

    if (arquivo == NULL)
    {
        return 0;
    }

    while (fread(&id, sizeof(long long), 1, arquivo) == 1)
    {

        if (id == idProcurado)
        {
            fclose(arquivo);
            return 1;
        }
    }

    fclose(arquivo);

    return 0;
}

// PERGUNTAS

void consultarPreco(FILE *indice, FILE *dados)
{ // consulta somente o preço

    Produto produto;
    long long id;

    printf("Digite o ID do produto: ");
    scanf("%lld", &id);

    if (consultarPorIndice(indice, dados, id, &produto))
    { // pesquisa o indice

        printf("Preco do produto: %.2f\n", produto.price);
    }
    else
    {

        printf("Produto nao encontrado.\n");
    }
}

void consultarCategoria(FILE *indice, FILE *dados)
{ // consulta somente pelo id a categoria

    Produto produto;
    long long id;

    printf("Digite o ID do produto: ");
    scanf("%lld", &id);

    if (consultarPorIndice(indice, dados, id, &produto))
    {

        printf("Categoria do produto: %lld\n", produto.category_id);
    }
    else
    {

        printf("Produto nao encontrado.\n");
    }
}

int main()
{

    FILE *dados;
    FILE *indice;
    Produto produto;

    long long id;

    int opcao;

    dados = fopen("produtos.bin", "rb");
    indice = fopen("indice_produtos.bin", "rb"); // abre os arquivos principais

    if (dados == NULL || indice == NULL)
    {
        printf("Erro ao abrir produtos.bin ou indice_produtos.bin\n"); // verifica
        return 1;
    }

    do
    {

        printf("\n===== MENU =====\n"); // menu
        printf("1 - Mostrar produtos\n");
        printf("2 - Pesquisa binaria direta\n");
        printf("3 - Consultar produto pelo indice\n");
        printf("4 - Inserir produto\n");
        printf("5 - Remover produto\n");
        printf("6 - Consultar preco pelo ID\n");
        printf("7 - Consultar categoria pelo ID\n");
        printf("0 - Sair\n");

        printf("Escolha uma opcao: ");
        scanf("%d", &opcao);

        switch (opcao)
        {

        case 1:

            mostrarProdutos();

            break;

        case 2:

            printf("Digite o ID do produto: ");
            scanf("%lld", &id);

            if (pesquisaBinariaProduto(dados, id, &produto))
            { // pesquisa normal

                printf("Produto encontrado!\n");
                printf("ID: %lld\n", produto.product_id);
                printf("Categoria: %lld\n", produto.category_id);
                printf("Preco: %.2f\n", produto.price);
            }
            else
            {

                if (pesquisarNaExtensao(id, &produto))
                { // e na extensao

                    printf("Produto encontrado na extensao!\n");
                    printf("ID: %lld\n", produto.product_id);
                    printf("Categoria: %lld\n", produto.category_id);
                    printf("Preco: %.2f\n", produto.price);
                }
                else
                {

                    printf("Produto nao encontrado.\n");
                }
            }

            break;

        case 3:

    printf("Digite o ID do produto: ");

    if (scanf("%lld", &id) != 1)
    {
        printf("Erro ao ler o ID.\n");
        opcao = 0;
        break;
    }

    LARGE_INTEGER frequencia;
    LARGE_INTEGER inicio;
    LARGE_INTEGER fim;

    QueryPerformanceFrequency(&frequencia);

    int encontrouIndice = 0;
    int repeticoes = 50;

    QueryPerformanceCounter(&inicio);

    for (int i = 0; i < repeticoes; i++)
    {
        encontrouIndice =
            consultarPorIndice(indice, dados, id, &produto);
    }

    QueryPerformanceCounter(&fim);

    double tempoTotal =
        (double)(fim.QuadPart - inicio.QuadPart) /
        frequencia.QuadPart;

    double tempoMedio =
        tempoTotal / repeticoes;

    if (encontrouIndice)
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

    printf("Tempo medio pelo indice parcial: %.9f segundos\n",
           tempoMedio);

    break;

        case 4:

            inserir(); // insere

            break;

        case 5:

            removerProduto(); // remove

            break;

        case 6:

            consultarPreco(indice, dados);

            break;

        case 7:

            consultarCategoria(indice, dados);

            break;

        case 0:

            printf("Encerrando programa...\n"); // sai

            break;

        default:

            printf("Opcao invalida.\n");
        }

    } while (opcao != 0);

    fclose(dados);
    fclose(indice);

    return 0;
}





// 1003461  -> 0.000746526 segundos
// 5000088  -> 0.000238158 segundos
// 17302664 -> 0.000227632 segundos
// 3601530  -> 0.002569406 segundos
// 1004775  -> 0.002735272 segundos

