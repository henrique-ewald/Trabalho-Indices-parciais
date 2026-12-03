#include "acessos.h"
#include "acessos_comp.h"
#include "acessos_hash.h"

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
    /* Caminhos completos do Windows podem ser maiores que 200 caracteres. */
    char nomeCSV[1024];
    uint64_t limite;

    lerTexto("Nome do CSV (ex: 2019-Nov.csv): ", nomeCSV, sizeof(nomeCSV));
    /* Permite colar caminhos no formato: "C:\\pasta\\arquivo.csv" */
    {
        size_t n = strlen(nomeCSV);
        if (n >= 2 && nomeCSV[0] == '"' && nomeCSV[n - 1] == '"') {
            memmove(nomeCSV, nomeCSV + 1, n - 2);
            nomeCSV[n - 2] = '\0';
        }
    }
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

void menuBuscarCmp(void) {
    uint64_t id = lerNumero("id_acesso: ");
    uint64_t pos;
    Acesso a;

    if (!cmpExiste) {
        printf("Arquivo compactado inexistente: use a opcao 10.\n");
        return;
    }
    if (buscarAcessoCmp(id, &a, &pos)) {
        printf("Registro encontrado na posicao %" PRIu64 " (%" PRIu64 " bloco(s) descomprimido(s), %" PRIu64 " comparacoes):\n",
               pos, blocosDescomprimidos, registrosComparadosCmp);
        mostrarAcesso(a);
    } else {
        printf("Acesso %" PRIu64 " nao encontrado (%" PRIu64 " bloco(s) descomprimido(s)).\n",
               id, blocosDescomprimidos);
    }
}

void menuInserirCmp(void) {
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

    lerTexto("Sessao (UUID de 36 caracteres, ou vazio): ", sessao, sizeof(sessao));
    copiarTexto(novo.sessao, sessao, sizeof(novo.sessao));

    id = inserirAcessoIndexado(novo);

    if (id > 0) {
        printf("Acesso inserido no arquivo compactado com id_acesso = %" PRIu64 "\n", id);
    }
}

void menuRemoverCmp(void) {
    uint64_t id = lerNumero("id_acesso a remover (arquivo compactado): ");

    if (removerAcessoIndexado(id)) {
        printf("Acesso %" PRIu64 " removido.\n", id);
    } else {
        printf("Acesso %" PRIu64 " nao encontrado.\n", id);
    }
}

void menuConsultaUsuario(void) {
    consultaUsuarioComparativa(lerNumero("id_usuario: "));
}

void menuTesteAtualizacoes(void) {
    testeAtualizacoes(lerNumero("Quantos acessos incluir/remover no teste? (0 = 100): "));
}

int main() {
    int opcao;

    carregarIndiceAcessos();
    carregarCmp(0);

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
        printf("--- Trabalho II: compactacao e indice hash ---\n");
        printf("10 - Compactar acessos.bin em acessos.cmp\n");
        printf("11 - Buscar id_acesso no arquivo compactado (indice de blocos)\n");
        printf("12 - Inserir acesso no arquivo compactado (atualiza o hash)\n");
        printf("13 - Remover acesso do arquivo compactado (atualiza o hash)\n");
        printf("14 - Construir/recriar o indice hash por id_usuario\n");
        printf("15 - Consulta por usuario: exaustiva x hash\n");
        printf("16 - Estatisticas (arquivo compactado e hash)\n");
        printf("17 - Relatorio de desempenho (tabelas de tempo)\n");
        printf("18 - Teste de inclusao/remocao: modificar x recriar o hash\n");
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
        } else if (opcao == 10) {
            compactarArquivoAcessos();
            hashConstruido = 0;
        } else if (opcao == 11) {
            menuBuscarCmp();
        } else if (opcao == 12) {
            menuInserirCmp();
        } else if (opcao == 13) {
            menuRemoverCmp();
        } else if (opcao == 14) {
            menuConstruirHash();
        } else if (opcao == 15) {
            menuConsultaUsuario();
        } else if (opcao == 16) {
            mostrarEstatisticas();
        } else if (opcao == 17) {
            relatorioDesempenho();
        } else if (opcao == 18) {
            menuTesteAtualizacoes();
        } else if (opcao != 0) {
            printf("Opcao invalida!\n");
        }

    } while (opcao != 0);

    if (alteracoesPendentes > 0) {
        reconstruirIndiceAcessos();
    }
    salvarIndiceAcessos();

    free(indiceAcessos);
    hashLiberar(&hashUsuarios);
    free(dirBlocos);
    free(removidosCmp);

    printf("Indice salvo em %s. Ate mais!\n", ARQ_INDICE_ACESSOS);

    return 0;
}
