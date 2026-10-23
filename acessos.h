#ifndef ACESSOS_H
#define ACESSOS_H

#include <stdlib.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>

typedef struct {
    uint64_t id_acesso;
    char data_hora[20];
    char tipo_evento[20];
    uint64_t id_produto;
    uint64_t id_usuario;
    char sessao[40];
} Acesso;

typedef struct {
    uint64_t id_acesso;
    uint64_t posicao;
} IndiceAcesso;

void criarArquivoAcessos(const char *arquivoCSV){
    FILE *csv = fopen(arquivoCSV, "r");
    FILE *bin = fopen("acessos.bin", "wb");
    
    Acesso mockAcesso[1];

    if (csv == NULL || bin == NULL){
        printf("Erro ao abrir um dos arquivos!\n");
    }
    int i=0;
    while(fscanf(csv, "%40s %15s % %*d %*s %*s %*f %", mockAcesso[i].data_hora, mockAcesso[i].tipo_evento, SCNu64, &mockAcesso[i].id_produto,  )

    if(csv != NULL) fclose(csv);
    if(bin != NULL) fclose(bin);
}
void exibirAcessos(void);
int buscarAcesso(uint64_t id);
void inserirAcesso(Acesso novo);
int removerAcesso(uint64_t id);
void carregarIndiceAcessos(void);
void salvarIndiceAcessos(void);
void reconstruirIndiceAcessos(void);


  // Tá cheio de coisa pra fazer, não tive muito tempo de começar a fazer agora
  // gastei muito tempo baixando as coisas pra começar a programar aqui no pc da ucs





#endif
