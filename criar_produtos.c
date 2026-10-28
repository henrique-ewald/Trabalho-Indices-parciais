#include <stdio.h>
#include <string.h>

int main() {

    FILE *entrada;
    FILE *saida;

    char linha[2000];
    char copia[2000];

    entrada = fopen("2019-Nov.csv", "r");
    saida = fopen("produtos.csv", "w");

    if (entrada == NULL || saida == NULL) {
        printf("Erro ao abrir os arquivos.\n");
        return 1;
    }

    /* pula o cabeçalho */
    fgets(linha, sizeof(linha), entrada);

    /* cria o novo cabeçalho */
    fprintf(saida, "product_id,category_id,price\n");

    while (fgets(linha, sizeof(linha), entrada) != NULL) {

        strcpy(copia, linha);

        char *inicio = copia;
        char *fim;

        char *product_id = NULL;
        char *category_id = NULL;
        char *price = NULL;

        int coluna = 1;

        while (coluna <= 7) {

            fim = strchr(inicio, ',');

            if (fim != NULL) {
                *fim = '\0';
            }

            if (coluna == 3) {
                product_id = inicio;
            }

            if (coluna == 4) {
                category_id = inicio;
            }

            if (coluna == 7) {
                price = inicio;
            }

            if (fim == NULL) {
                break;
            }

            inicio = fim + 1;
            coluna++;
        }

        if (product_id != NULL &&
            category_id != NULL &&
            price != NULL) {

            fprintf(saida, "%s,%s,%s\n",
                    product_id,
                    category_id,
                    price);
        }
    }

    fclose(entrada);
    fclose(saida);

    printf("Arquivo produtos.csv criado.\n");

    return 0;
}