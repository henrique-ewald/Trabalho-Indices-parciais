#include <stdio.h>
#include <stdlib.h>

#define TAM_HASH 5000003

typedef struct {
    long long product_id;
    long long category_id;
    double price;
} Produto;

/* Guarda os IDs que já apareceram */
long long *ids;

/* Calcula onde procurar o ID na tabela */
unsigned long posicaoHash(long long id) {
    return (unsigned long)(id % TAM_HASH);
}

/* Retorna 1 se já existe e 0 se ainda não existe */
int produtoRepetido(long long id) {

    unsigned long posicao = posicaoHash(id);

    while (ids[posicao] != 0) {

        if (ids[posicao] == id) {
            return 1;
        }

        posicao++;

        if (posicao == TAM_HASH) {
            posicao = 0;
        }
    }

    ids[posicao] = id;

    return 0;
}

int main() {

    FILE *entrada;
    FILE *saida;

    Produto produto;

    char linha[300];

    long long total = 0;
    long long unicos = 0;
    long long repetidos = 0;

    entrada = fopen("produtos.csv", "r");

    if (entrada == NULL) {
        printf("Erro ao abrir produtos.csv\n");
        return 1;
    }

    saida = fopen("produtos_limpo.csv", "w");

    if (saida == NULL) {
        printf("Erro ao criar produtos_limpo.csv\n");
        fclose(entrada);
        return 1;
    }

    ids = calloc(TAM_HASH, sizeof(long long));

    if (ids == NULL) {
        printf("Erro ao reservar memoria.\n");
        fclose(entrada);
        fclose(saida);
        return 1;
    }

    /* Ignora o cabeçalho do produtos.csv */
    fgets(linha, sizeof(linha), entrada);

    /* Cria o cabeçalho do arquivo novo */
    fprintf(saida, "product_id,category_id,price\n");

    while (fgets(linha, sizeof(linha), entrada) != NULL) {

        if (sscanf(linha,
                   "%lld,%lld,%lf",
                   &produto.product_id,
                   &produto.category_id,
                   &produto.price) == 3) {

            total++;

            if (produtoRepetido(produto.product_id)) {

                repetidos++;

            } else {

                fprintf(saida,
                        "%lld,%lld,%.2f\n",
                        produto.product_id,
                        produto.category_id,
                        produto.price);

                unicos++;
            }
        }
    }

    fclose(entrada);
    fclose(saida);

    free(ids);

    printf("\nLimpeza concluida!\n");
    printf("Registros lidos: %lld\n", total);
    printf("Produtos unicos: %lld\n", unicos);
    printf("Produtos repetidos removidos: %lld\n", repetidos);

    return 0;
}