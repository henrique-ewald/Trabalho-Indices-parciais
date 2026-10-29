#include "acessos.h"

uint64_t lerNumero(const char *mensagem) {
    char linha[64];

    printf("%s", mensagem);

    if (fgets(linha, sizeof(linha), stdin) == NULL) {
        return 0;
    }
    return strtoull(linha, NULL, 10);
}

void lerTexto(const char *mensagem, char *destino, int tam) {
    printf("%s", mensagem);

    if (fgets(destino, tam, stdin) == NULL) {
        destino[0] = '\0';
        return;
    }
    destino[strcspn(destino, "\r\n")] = '\0';
}

void mostrarAcesso(Acesso a) {
    tirarEspacosFinais(a.data_hora);
    tirarEspacosFinais(a.tipo_evento);
    tirarEspacosFinais(a.sessao);

    printf("  id_acesso:   %" PRIu64 "\n", a.id_acesso);
    printf("  data_hora:   %s\n", a.data_hora);
    printf("  tipo_evento: %s\n", a.tipo_evento);
    printf("  id_produto:  %" PRIu64 "\n", a.id_produto);
    printf("  id_usuario:  %" PRIu64 "\n", a.id_usuario);
    printf("  sessao:      %s\n", a.sessao);
}

void menuCriar(void) {
    char nomeCSV[200];
    uint64_t limite;

    lerTexto("Nome do CSV (ex: 2019-Nov.csv): ", nomeCSV, sizeof(nomeCSV));
    limite = lerNumero("Quantos registros importar? (0 = todos): ");

    criarArquivoAcessos(nomeCSV, limite);
}

void menuExibir(void) {
    uint64_t inicio, quantidade;

    inicio = lerNumero("Mostrar a partir de qual registro? (0 = primeiro): ");
    quantidade = lerNumero("Quantos registros? (0 = ate o fim): ");

    exibirAcessos(inicio, quantidade);
}

void menuBuscar(int tipo) {
    uint64_t id = lerNumero("id_acesso: ");
    Acesso a;
    int achou;

    if (tipo == 1) {
        achou = buscarAcessoBinario(id, &a);
    } else {
        achou = buscarAcesso(id, &a);
    }

    if (achou) {
        printf("Registro encontrado (%" PRIu64 " registros lidos do arquivo de dados):\n",
               leiturasUltimaBusca);
        mostrarAcesso(a);
    } else {
        printf("Acesso %" PRIu64 " nao encontrado (%" PRIu64 " registros lidos).\n",
               id, leiturasUltimaBusca);
    }
}

void menuInserir(void) {
    Acesso novo;
    char dia[20], hora[20], sessao[80];
    char texto[120];
    int tipo;
    uint64_t id;

    memset(&novo, 0, sizeof(Acesso));

    lerTexto("Data (AAAA-MM-DD): ", dia, sizeof(dia));
    lerTexto("Hora (HH:MM:SS): ", hora, sizeof(hora));
    sprintf(texto, "%.10s %.8s", dia, hora);
    copiarTexto(novo.data_hora, texto, sizeof(novo.data_hora));

    printf("Tipo do evento: 1-view  2-cart  3-remove_from_cart  4-purchase\n");
    tipo = (int)lerNumero("Escolha: ");

    if (tipo == 2) {
        copiarTexto(novo.tipo_evento, "cart", sizeof(novo.tipo_evento));
    } else if (tipo == 3) {
        copiarTexto(novo.tipo_evento, "remove_from_cart", sizeof(novo.tipo_evento));
    } else if (tipo == 4) {
        copiarTexto(novo.tipo_evento, "purchase", sizeof(novo.tipo_evento));
    } else {
        copiarTexto(novo.tipo_evento, "view", sizeof(novo.tipo_evento));
    }

    novo.id_produto = lerNumero("id_produto: ");
    novo.id_usuario = lerNumero("id_usuario: ");

    lerTexto("Sessao: ", sessao, sizeof(sessao));
    copiarTexto(novo.sessao, sessao, sizeof(novo.sessao));

    id = inserirAcesso(novo);

    if (id > 0) {
        printf("Acesso inserido com id_acesso = %" PRIu64 "\n", id);
        printf("Alteracoes pendentes para reconstruir o indice: %d de %d\n",
               alteracoesPendentes, LIMITE_ALTERACOES);
    }
}

void menuRemover(void) {
    uint64_t id = lerNumero("id_acesso a remover: ");

    if (removerAcesso(id)) {
        printf("Acesso %" PRIu64 " removido.\n", id);
        printf("Alteracoes pendentes para reconstruir o indice: %d de %d\n",
               alteracoesPendentes, LIMITE_ALTERACOES);
    } else {
        printf("Acesso %" PRIu64 " nao encontrado.\n", id);
    }
}

int main() {
    int opcao;

    carregarIndiceAcessos();

    do {
        printf("\n===== ACESSOS - E-COMMERCE =====\n");
        printf("1 - Criar arquivo de acessos a partir do CSV\n");
        printf("2 - Exibir acessos (parcial ou total)\n");
        printf("3 - Buscar por pesquisa binaria direta no arquivo\n");
        printf("4 - Buscar usando o indice parcial\n");
        printf("5 - Inserir acesso\n");
        printf("6 - Remover acesso\n");
        printf("7 - Reconstruir indice\n");
        printf("8 - Consulta: quantidade de acessos por tipo de evento\n");
        printf("9 - Consulta: acessos de um usuario\n");
        printf("0 - Sair\n");

        opcao = (int)lerNumero("Opcao: ");

        if (opcao == 1) {
            menuCriar();
        } else if (opcao == 2) {
            menuExibir();
        } else if (opcao == 3) {
            menuBuscar(1);
        } else if (opcao == 4) {
            menuBuscar(2);
        } else if (opcao == 5) {
            menuInserir();
        } else if (opcao == 6) {
            menuRemover();
        } else if (opcao == 7) {
            reconstruirIndiceAcessos();
        } else if (opcao == 8) {
            contarEventosAcessos();
        } else if (opcao == 9) {
            acessosDoUsuario(lerNumero("id_usuario: "), 20);
        } else if (opcao != 0) {
            printf("Opcao invalida!\n");
        }

    } while (opcao != 0);

    if (alteracoesPendentes > 0) {
        reconstruirIndiceAcessos();
    }
    salvarIndiceAcessos();

    free(indiceAcessos);

    printf("Indice salvo em %s. Ate mais!\n", ARQ_INDICE_ACESSOS);

    return 0;
}
