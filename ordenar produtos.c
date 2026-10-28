#include <stdio.h>
#include <stdlib.h>

#define TAM_BLOCO 100000

typedef struct{
    long long product_id;
    long long category_id;
    double price;
} Produto;


int compararProdutoId(const void *a, const void *b)//basicamente fala que nao sabe agora qual variavel é, int,char,etc a e b ponteiro generico
{
const Produto *p1 = (const Produto*) a;
const Produto *p2 = (const Produto*) b;

if (p1 -> product_id < p2 ->product_id){
    return -1; // p1 deve ir antes que o p2
}

if (p1 -> product_id > p2 ->product_id){
    return 1; //p1 deve ir depois de p2
}

return 0; // se forem iguais
} 


void salvarBloco(Produto bloco[],int quantidade, int numBloco){ //basicamente salvar o arquivo em varios blocos ordenados

    char nomeArquivo[50];

    sprintf(nomeArquivo, "Bloco_%d.tmp",numBloco); //cria uma string para salvar o nome do arquivo

    FILE *arquivo = fopen(nomeArquivo, "wb"); //em binario
    if (arquivo == NULL) {
        printf("Erro ao criar %s\n", nomeArquivo);
        return;
    }

    fwrite(bloco, sizeof(Produto), quantidade, arquivo); //parte que grava os produtos no arquivo do bloco

    fclose(arquivo);
}





int main(){

    FILE *arquivo; //variavel do csv

    Produto *bloco = malloc(TAM_BLOCO * sizeof(Produto)); //tam do blovo por vez, salva na memoria, reserva espaço pois é mt grande

    int quantidade = 0; //quantidade ja armazenada
    int numBloco = 0; //dar nome ao bloco e numeralos

    char linha[300]; //linha do csv

    arquivo = fopen("produtos_limpo.csv", "r"); //abertura para ler

    if(arquivo == NULL){
        printf("erro na abertura do arquivo"); //verifica se esta ok
        return 1;
    }

    fgets(linha,sizeof(linha),arquivo); //le a primeira linha do cabeçalho e a pula

    while(fgets(linha, sizeof(linha),arquivo)!= NULL){  //le o arquivo inteiro

        if (sscanf(linha,"%lld,%lld,%lf",&bloco[quantidade].product_id,&bloco[quantidade].category_id,&bloco[quantidade].price) == 3){
            quantidade ++; //separa os 3 valores pela virgul, se ler corretamente retorn 3
        }

    

        if (quantidade == TAM_BLOCO){ //quando enche o bloco
            qsort (bloco,quantidade, sizeof(Produto), compararProdutoId); // ordenamos quando enche o bloco

            salvarBloco(bloco,quantidade,numBloco);

            numBloco ++;

            quantidade = 0;


    }
}

if (quantidade > 0) { //trata blocos que nao estao no seu maximo

    qsort(bloco,
          quantidade,
          sizeof(Produto),
          compararProdutoId);

    salvarBloco(bloco, quantidade, numBloco);

    numBloco++;
}


    fclose(arquivo);

    printf("Quantidade de blocos criados: %d\n", numBloco);

    free(bloco);

return 0;
}