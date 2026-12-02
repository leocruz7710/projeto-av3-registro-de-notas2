/* ============================================================================
 * 1. CABEÇALHO DE IDENTIFICAÇÃO
 * ----------------------------------------------------------------------------
 * Autores : Leonardo Cruz Santos Conceição
 *           Yan Andrade Carvalho
 *           Nathan do Nascimento Almeida
 *           Alan Lima Oliveira
 *           Gabriel Nobre de Santos Gertrudes
 *           João Gabriel Menezes de Andrade
 * Curso   : Engenharia de Software - UNIJORGE
 * Disciplina: Lógica de Programação II (Programação em Linguagem C)
 * Data    : 02/12/2026
 * Programa: Gerenciador de Registros de Notas (Projeto AV3)
 *           CRUD de alunos com vetor dinâmico (malloc/realloc), persistência
 *           em arquivo binário, relatório em texto e regra de negócio
 *           (média e situação acadêmica). Desafios opcionais: ordenação
 *           com ponteiros para funções e busca binária por matrícula.
 * Compilar: gcc -Wall -Wextra -o programa main.c
 * ========================================================================== */

/* ============================================================================
 * 2. BIBLIOTECAS E CONSTANTES
 * ========================================================================== */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

#ifdef _WIN32
#include <windows.h>                    /* só para acentuação no console      */
#endif

#define ARQUIVO_DADOS        "alunos.dat"
#define ARQUIVO_RELATORIO    "relatorio.txt"
#define CAPACIDADE_INICIAL   2          /* pequena de propósito: força realloc */
#define TAM_NOME             60
#define TAM_CURSO            40
#define TAM_OBS              256        /* limite do texto digitado (buffer)   */
#define TAM_LINHA            256
#define NUM_NOTAS            3
#define NOTA_MIN             0.0
#define NOTA_MAX             10.0
#define MEDIA_APROVACAO      7.0f       /* média >= 7,0  -> Aprovado           */
#define MEDIA_RECUPERACAO    4.0f       /* 4,0 <= média < 7,0 -> Recuperação   */
#define MAX_OBS_ARQUIVO      100000u    /* sanidade ao ler texto do arquivo    */
#define MATRICULA_MAX        999999999
#define OPCAO_MAX            11         /* maior opção do menu principal       */
#define LARG_NOME_REL        30         /* larguras das colunas do relatório   */
#define LARG_CURSO_REL       24

/* ============================================================================
 * 3. DEFINIÇÃO DOS TIPOS
 * ========================================================================== */
typedef enum {
    SIT_APROVADO = 0,
    SIT_RECUPERACAO = 1,
    SIT_REPROVADO = 2
} Situacao;

typedef enum {
    ARQ_OK = 0,
    ARQ_NAO_EXISTE = 1,
    ARQ_ERRO = -1
} ResultadoArquivo;

/* Parte "fixa" do aluno: não contém ponteiros, por isso pode ser gravada
 * diretamente no arquivo binário com fwrite. */
typedef struct {
    int   matricula;               /* chave de identificação (única)          */
    char  nome[TAM_NOME];
    char  curso[TAM_CURSO];
    float notas[NUM_NOTAS];
    float media;
    int   situacao;                /* valor de Situacao                       */
} DadosAluno;

/* Registro completo em memória: parte fixa + texto de tamanho variável. */
typedef struct {
    DadosAluno dados;
    char      *observacoes;        /* alocado dinamicamente                   */
} Aluno;

/* Vetor dinâmico: quantidade e capacidade controladas separadamente. */
typedef struct {
    Aluno  *itens;
    size_t  quantidade;
    size_t  capacidade;
} Turma;

/* Tipo do comparador usado na ordenação (ponteiro para função). */
typedef int (*Comparador)(const void *, const void *);

/* ============================================================================
 * 4. PROTÓTIPOS DAS FUNÇÕES
 * ========================================================================== */
/* Entrada de dados */
int  ler_linha(const char *prompt, char *destino, size_t tamanho);
int  ler_inteiro(const char *prompt, int minimo, int maximo, int *saida);
int  ler_real(const char *prompt, double minimo, double maximo, float *saida);
int  ler_texto_obrigatorio(const char *prompt, char *destino, size_t tamanho);
int  ler_notas(float *notas);
int  ler_confirmacao(const char *pergunta);

/* Utilidades */
char *copiar_texto(const char *origem);
int   contem_ignorando_caixa(const char *texto, const char *trecho);
int   comparar_texto_ignorando_caixa(const char *a, const char *b);
const char *nome_situacao(int situacao);
size_t largura_exibicao(const char *texto);
void  escrever_coluna(FILE *saida, const char *texto, size_t largura);
void  configurar_console(void);

/* Gerenciamento de memória */
int  inicializar_turma(Turma *turma);
int  garantir_capacidade(Turma *turma);
void limpar_registros(Turma *turma);
void liberar_turma(Turma *turma);

/* Regra de negócio */
void calcular_media_e_situacao(DadosAluno *dados);
float calcular_media_turma(const Turma *turma);

/* Operações de cadastro (CRUD) */
Aluno *buscar_por_matricula(Turma *turma, int matricula);
int    cadastrar_aluno(Turma *turma);
int    editar_aluno(Aluno *aluno);
int    remover_aluno(Turma *turma, int matricula);
void   buscar_por_nome(const Turma *turma, const char *trecho);
void   exibir_aluno(const Aluno *aluno);
void   listar_alunos(const Turma *turma);

/* Ordenação com ponteiros para funções */
int  comparar_por_matricula(const void *a, const void *b);
int  comparar_por_nome(const void *a, const void *b);
int  comparar_por_media_decrescente(const void *a, const void *b);
void ordenar_turma(Turma *turma, Comparador comparador);
Aluno *busca_binaria_matricula(Aluno *inicio, size_t quantidade, int matricula);

/* Arquivos */
int gravar_aluno(FILE *arquivo, const Aluno *aluno);
int ler_aluno_do_arquivo(FILE *arquivo, Aluno *aluno);
int salvar_turma(const Turma *turma, const char *caminho);
ResultadoArquivo carregar_turma(Turma *turma, const char *caminho);
void consultar_no_arquivo(const char *caminho, int matricula);

/* Relatório */
int gerar_relatorio(const Turma *turma, const char *caminho);

/* Menus */
void exibir_menu(void);
void menu_ordenacao(Turma *turma);
void tratar_opcao(Turma *turma, int opcao, int *alterado);

/* ============================================================================
 * 5. FUNÇÃO PRINCIPAL
 * ========================================================================== */
int main(void)
{
    Turma turma;
    int opcao = -1;
    int alterado = 0;               /* há mudanças ainda não salvas?          */
    ResultadoArquivo resultado;

    configurar_console();
    if (!inicializar_turma(&turma)) {
        fprintf(stderr, "Erro: falha ao alocar memória inicial.\n");
        return EXIT_FAILURE;
    }

    resultado = carregar_turma(&turma, ARQUIVO_DADOS);
    if (resultado == ARQ_NAO_EXISTE) {
        printf("Primeira execução: arquivo '%s' ainda não existe. "
               "Iniciando com a turma vazia.\n", ARQUIVO_DADOS);
    } else if (resultado == ARQ_ERRO) {
        printf("Aviso: não foi possível carregar '%s'. "
               "Iniciando com a turma vazia.\n", ARQUIVO_DADOS);
    } else {
        printf("%lu registro(s) carregado(s) de '%s'.\n",
               (unsigned long)turma.quantidade, ARQUIVO_DADOS);
    }

    do {
        exibir_menu();
        if (!ler_inteiro("Opção: ", 0, OPCAO_MAX, &opcao)) {
            opcao = 0;              /* fim da entrada (EOF): encerra          */
            alterado = 0;
        }
        tratar_opcao(&turma, opcao, &alterado);

        if (opcao == 0 && alterado &&
            ler_confirmacao("Há alterações não salvas. Salvar antes de sair?")) {
            if (salvar_turma(&turma, ARQUIVO_DADOS)) {
                printf("Dados salvos em '%s'.\n", ARQUIVO_DADOS);
            }
        }
    } while (opcao != 0);

    liberar_turma(&turma);
    printf("Programa encerrado.\n");
    return EXIT_SUCCESS;
}

/* ============================================================================
 * 6. IMPLEMENTAÇÃO DAS FUNÇÕES
 * ========================================================================== */

/* ---------------------------------------------------------------------------
 * 6.1 Entrada de dados (robusta: nunca confia no que foi digitado)
 * ------------------------------------------------------------------------ */

/* Lê uma linha inteira, remove o '\n' e descarta o excesso que não coube no
 * buffer. Retorna 0 se a entrada acabou (EOF). */
int ler_linha(const char *prompt, char *destino, size_t tamanho)
{
    size_t len;
    int c;

    if (destino == NULL || tamanho == 0) {
        return 0;
    }
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(destino, (int)tamanho, stdin) == NULL) {
        destino[0] = '\0';
        return 0;
    }
    len = strlen(destino);
    if (len > 0 && destino[len - 1] == '\n') {
        destino[len - 1] = '\0';
    } else {
        while ((c = getchar()) != '\n' && c != EOF) {
            /* descarta o restante da linha longa */
        }
    }
    return 1;
}

/* Repete até o usuário digitar um inteiro válido dentro do intervalo. */
int ler_inteiro(const char *prompt, int minimo, int maximo, int *saida)
{
    char buffer[TAM_LINHA];
    char *fim;
    long valor;

    if (saida == NULL) {
        return 0;
    }
    for (;;) {
        if (!ler_linha(prompt, buffer, sizeof(buffer))) {
            return 0;
        }
        errno = 0;
        valor = strtol(buffer, &fim, 10);
        while (isspace((unsigned char)*fim)) {
            fim++;
        }
        if (fim == buffer || *fim != '\0' || errno != 0 ||
            valor < minimo || valor > maximo) {
            printf("Entrada inválida. Digite um número inteiro entre %d e %d.\n",
                   minimo, maximo);
            continue;
        }
        *saida = (int)valor;
        return 1;
    }
}

/* Aceita vírgula ou ponto como separador decimal. */
int ler_real(const char *prompt, double minimo, double maximo, float *saida)
{
    char buffer[TAM_LINHA];
    char *fim;
    char *p;
    double valor;

    if (saida == NULL) {
        return 0;
    }
    for (;;) {
        if (!ler_linha(prompt, buffer, sizeof(buffer))) {
            return 0;
        }
        for (p = buffer; *p != '\0'; p++) {
            if (*p == ',') {
                *p = '.';
            }
        }
        errno = 0;
        valor = strtod(buffer, &fim);
        while (isspace((unsigned char)*fim)) {
            fim++;
        }
        /* a comparação negada também rejeita NaN */
        if (fim == buffer || *fim != '\0' || errno != 0 ||
            !(valor >= minimo && valor <= maximo)) {
            printf("Entrada inválida. Digite um número entre %.1f e %.1f.\n",
                   minimo, maximo);
            continue;
        }
        *saida = (float)valor;
        return 1;
    }
}

/* Não aceita texto vazio ou só com espaços. */
int ler_texto_obrigatorio(const char *prompt, char *destino, size_t tamanho)
{
    const char *p;
    int so_espacos;

    for (;;) {
        if (!ler_linha(prompt, destino, tamanho)) {
            return 0;
        }
        so_espacos = 1;
        for (p = destino; *p != '\0'; p++) {
            if (!isspace((unsigned char)*p)) {
                so_espacos = 0;
                break;
            }
        }
        if (so_espacos) {
            printf("Este campo é obrigatório e não pode ficar vazio.\n");
            continue;
        }
        return 1;
    }
}

/* Lê as NUM_NOTAS notas usando aritmética de ponteiros (notas + i). */
int ler_notas(float *notas)
{
    char prompt[48];
    int i;

    if (notas == NULL) {
        return 0;
    }
    for (i = 0; i < NUM_NOTAS; i++) {
        snprintf(prompt, sizeof(prompt), "Nota %d (%.0f a %.0f): ",
                 i + 1, NOTA_MIN, NOTA_MAX);
        if (!ler_real(prompt, NOTA_MIN, NOTA_MAX, notas + i)) {
            return 0;
        }
    }
    return 1;
}

int ler_confirmacao(const char *pergunta)
{
    char buffer[TAM_LINHA];
    char prompt[TAM_LINHA];

    snprintf(prompt, sizeof(prompt), "%s (s/n): ", pergunta);
    for (;;) {
        if (!ler_linha(prompt, buffer, sizeof(buffer))) {
            return 0;
        }
        if (buffer[0] == 's' || buffer[0] == 'S') {
            return 1;
        }
        if (buffer[0] == 'n' || buffer[0] == 'N') {
            return 0;
        }
        printf("Responda com 's' ou 'n'.\n");
    }
}

/* ---------------------------------------------------------------------------
 * 6.2 Utilidades
 * ------------------------------------------------------------------------ */

/* Duplica um texto com exatamente o tamanho necessário (malloc). */
char *copiar_texto(const char *origem)
{
    size_t tamanho;
    char *copia;

    if (origem == NULL) {
        return NULL;
    }
    tamanho = strlen(origem) + 1;
    copia = malloc(tamanho);
    if (copia == NULL) {
        return NULL;
    }
    memcpy(copia, origem, tamanho);
    return copia;
}

int contem_ignorando_caixa(const char *texto, const char *trecho)
{
    size_t i, j;
    size_t tam_texto, tam_trecho;

    if (texto == NULL || trecho == NULL) {
        return 0;
    }
    tam_texto = strlen(texto);
    tam_trecho = strlen(trecho);
    if (tam_trecho == 0) {
        return 1;
    }
    for (i = 0; i + tam_trecho <= tam_texto; i++) {
        for (j = 0; j < tam_trecho; j++) {
            if (tolower((unsigned char)texto[i + j]) !=
                tolower((unsigned char)trecho[j])) {
                break;
            }
        }
        if (j == tam_trecho) {
            return 1;
        }
    }
    return 0;
}

int comparar_texto_ignorando_caixa(const char *a, const char *b)
{
    if (a == NULL || b == NULL) {
        return (a != NULL) - (b != NULL);
    }
    while (*a != '\0' && *b != '\0') {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) {
            return ca - cb;
        }
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

const char *nome_situacao(int situacao)
{
    switch (situacao) {
        case SIT_APROVADO:    return "Aprovado";
        case SIT_RECUPERACAO: return "Em recuperação";
        case SIT_REPROVADO:   return "Reprovado";
        default:              return "Indefinida";
    }
}

/* Conta caracteres visíveis de um texto UTF-8 (cada letra acentuada ocupa
 * 2 bytes, mas 1 coluna). Usado para alinhar as colunas do relatório. */
size_t largura_exibicao(const char *texto)
{
    const unsigned char *p;
    size_t largura = 0;

    if (texto == NULL) {
        return 0;
    }
    for (p = (const unsigned char *)texto; *p != '\0'; p++) {
        if ((*p & 0xC0) != 0x80) {          /* ignora bytes de continuação    */
            largura++;
        }
    }
    return largura;
}

/* Escreve o texto e completa com espaços até a largura pedida. */
void escrever_coluna(FILE *saida, const char *texto, size_t largura)
{
    size_t usada;

    if (saida == NULL || texto == NULL) {
        return;
    }
    usada = largura_exibicao(texto);
    fputs(texto, saida);
    while (usada < largura) {
        fputc(' ', saida);
        usada++;
    }
}

/* No Windows, faz o console usar UTF-8 para exibir os acentos corretamente.
 * Em Linux/macOS não é necessário e a função não faz nada. */
void configurar_console(void)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
}

/* ---------------------------------------------------------------------------
 * 6.3 Gerenciamento de memória
 * ------------------------------------------------------------------------ */

int inicializar_turma(Turma *turma)
{
    if (turma == NULL) {
        return 0;
    }
    turma->quantidade = 0;
    turma->capacidade = 0;
    turma->itens = calloc(CAPACIDADE_INICIAL, sizeof(Aluno));
    if (turma->itens == NULL) {
        return 0;
    }
    turma->capacidade = CAPACIDADE_INICIAL;
    return 1;
}

/* Dobra a capacidade quando o vetor está cheio. Se o realloc falhar, o
 * ponteiro original e os dados existentes são preservados. */
int garantir_capacidade(Turma *turma)
{
    size_t nova_capacidade;
    Aluno *novo;

    if (turma == NULL) {
        return 0;
    }
    if (turma->quantidade < turma->capacidade) {
        return 1;
    }
    nova_capacidade = (turma->capacidade == 0) ? CAPACIDADE_INICIAL
                                               : turma->capacidade * 2;
    novo = realloc(turma->itens, nova_capacidade * sizeof(Aluno));
    if (novo == NULL) {
        return 0;                   /* turma->itens continua válido           */
    }
    turma->itens = novo;
    turma->capacidade = nova_capacidade;
    printf("[memória] capacidade ampliada para %lu registro(s).\n",
           (unsigned long)nova_capacidade);
    return 1;
}

/* Libera os campos dinâmicos de todos os registros e esvazia o vetor,
 * mantendo o vetor alocado. */
void limpar_registros(Turma *turma)
{
    Aluno *p;
    Aluno *fim;

    if (turma == NULL || turma->itens == NULL) {
        return;
    }
    fim = turma->itens + turma->quantidade;
    for (p = turma->itens; p < fim; p++) {
        free(p->observacoes);
        p->observacoes = NULL;
    }
    turma->quantidade = 0;
}

/* Liberação total, chamada ao encerrar o programa. */
void liberar_turma(Turma *turma)
{
    if (turma == NULL) {
        return;
    }
    limpar_registros(turma);
    free(turma->itens);
    turma->itens = NULL;
    turma->capacidade = 0;
}

/* ---------------------------------------------------------------------------
 * 6.4 Regra de negócio: média e situação acadêmica
 * ------------------------------------------------------------------------ */

void calcular_media_e_situacao(DadosAluno *dados)
{
    float soma = 0.0f;
    int i;

    if (dados == NULL) {
        return;
    }
    for (i = 0; i < NUM_NOTAS; i++) {
        soma += *(dados->notas + i);        /* aritmética de ponteiros        */
    }
    dados->media = soma / NUM_NOTAS;

    if (dados->media >= MEDIA_APROVACAO) {
        dados->situacao = SIT_APROVADO;
    } else if (dados->media >= MEDIA_RECUPERACAO) {
        dados->situacao = SIT_RECUPERACAO;
    } else {
        dados->situacao = SIT_REPROVADO;
    }
}

float calcular_media_turma(const Turma *turma)
{
    const Aluno *p;
    float soma = 0.0f;

    if (turma == NULL || turma->itens == NULL || turma->quantidade == 0) {
        return 0.0f;
    }
    for (p = turma->itens; p < turma->itens + turma->quantidade; p++) {
        soma += p->dados.media;
    }
    return soma / (float)turma->quantidade;
}

/* ---------------------------------------------------------------------------
 * 6.5 Operações de cadastro (CRUD)
 * ------------------------------------------------------------------------ */

/* Retorna ponteiro para o registro ou NULL se não existir. */
Aluno *buscar_por_matricula(Turma *turma, int matricula)
{
    Aluno *p;
    Aluno *fim;

    if (turma == NULL || turma->itens == NULL) {
        return NULL;
    }
    fim = turma->itens + turma->quantidade;
    for (p = turma->itens; p < fim; p++) {
        if (p->dados.matricula == matricula) {
            return p;
        }
    }
    return NULL;
}

/* Valida tudo antes de inserir; retorna 1 se cadastrou. */
int cadastrar_aluno(Turma *turma)
{
    Aluno novo;
    char texto[TAM_OBS];
    int matricula;

    if (turma == NULL) {
        return 0;
    }
    memset(&novo, 0, sizeof(novo));

    if (!ler_inteiro("Matrícula (número positivo): ", 1, MATRICULA_MAX, &matricula)) {
        return 0;
    }
    if (buscar_por_matricula(turma, matricula) != NULL) {
        printf("Erro: já existe um aluno com a matrícula %d.\n", matricula);
        return 0;
    }
    novo.dados.matricula = matricula;

    if (!ler_texto_obrigatorio("Nome: ", novo.dados.nome, sizeof(novo.dados.nome)) ||
        !ler_texto_obrigatorio("Curso: ", novo.dados.curso, sizeof(novo.dados.curso)) ||
        !ler_notas(novo.dados.notas) ||
        !ler_linha("Observações (opcional): ", texto, sizeof(texto))) {
        return 0;
    }

    novo.observacoes = copiar_texto(texto);
    if (novo.observacoes == NULL) {
        printf("Erro: memória insuficiente para as observações.\n");
        return 0;
    }
    if (!garantir_capacidade(turma)) {
        printf("Erro: memória insuficiente para novo registro.\n");
        free(novo.observacoes);
        return 0;
    }

    calcular_media_e_situacao(&novo.dados);
    *(turma->itens + turma->quantidade) = novo;
    turma->quantidade++;
    printf("Aluno cadastrado: média %.2f - %s.\n",
           novo.dados.media, nome_situacao(novo.dados.situacao));
    return 1;
}

/* A matrícula é a chave e não pode ser alterada. Retorna 1 se houve mudança. */
int editar_aluno(Aluno *aluno)
{
    char texto[TAM_OBS];
    float notas[NUM_NOTAS];
    char *nova_obs;
    int campo;
    int i;

    if (aluno == NULL) {
        return 0;
    }
    exibir_aluno(aluno);
    printf("Campos: 1-Nome  2-Curso  3-Notas  4-Observações  0-Cancelar\n");
    if (!ler_inteiro("Qual campo editar? ", 0, 4, &campo) || campo == 0) {
        return 0;
    }

    switch (campo) {
        case 1:
            if (!ler_texto_obrigatorio("Novo nome: ", texto, sizeof(aluno->dados.nome))) {
                return 0;
            }
            strcpy(aluno->dados.nome, texto);
            break;
        case 2:
            if (!ler_texto_obrigatorio("Novo curso: ", texto, sizeof(aluno->dados.curso))) {
                return 0;
            }
            strcpy(aluno->dados.curso, texto);
            break;
        case 3:
            if (!ler_notas(notas)) {
                return 0;
            }
            for (i = 0; i < NUM_NOTAS; i++) {
                aluno->dados.notas[i] = notas[i];
            }
            calcular_media_e_situacao(&aluno->dados);
            break;
        case 4:
            if (!ler_linha("Novas observações: ", texto, sizeof(texto))) {
                return 0;
            }
            nova_obs = copiar_texto(texto);
            if (nova_obs == NULL) {
                printf("Erro: memória insuficiente.\n");
                return 0;
            }
            free(aluno->observacoes);       /* só libera a antiga após sucesso */
            aluno->observacoes = nova_obs;
            break;
        default:
            return 0;
    }
    printf("Registro atualizado.\n");
    return 1;
}

/* Remove com compactação: os registros seguintes sobem uma posição. */
int remover_aluno(Turma *turma, int matricula)
{
    Aluno *alvo;
    size_t indice;

    if (turma == NULL) {
        return 0;
    }
    alvo = buscar_por_matricula(turma, matricula);
    if (alvo == NULL) {
        printf("Aluno com matrícula %d não encontrado.\n", matricula);
        return 0;
    }
    indice = (size_t)(alvo - turma->itens);
    free(alvo->observacoes);                /* libera o campo dinâmico        */
    memmove(alvo, alvo + 1, (turma->quantidade - indice - 1) * sizeof(Aluno));
    turma->quantidade--;
    return 1;
}

void buscar_por_nome(const Turma *turma, const char *trecho)
{
    const Aluno *p;
    size_t encontrados = 0;

    if (turma == NULL || turma->itens == NULL || trecho == NULL) {
        return;
    }
    for (p = turma->itens; p < turma->itens + turma->quantidade; p++) {
        if (contem_ignorando_caixa(p->dados.nome, trecho)) {
            exibir_aluno(p);
            encontrados++;
        }
    }
    if (encontrados == 0) {
        printf("Nenhum aluno encontrado com \"%s\" no nome.\n", trecho);
    } else {
        printf("%lu aluno(s) encontrado(s).\n", (unsigned long)encontrados);
    }
}

void exibir_aluno(const Aluno *aluno)
{
    int i;

    if (aluno == NULL) {
        return;
    }
    printf("----------------------------------------\n");
    printf("Matrícula: %d | Nome: %s\n", aluno->dados.matricula, aluno->dados.nome);
    printf("Curso: %s\n", aluno->dados.curso);
    printf("Notas:");
    for (i = 0; i < NUM_NOTAS; i++) {
        printf(" %.1f", *(aluno->dados.notas + i));
    }
    printf(" | Média: %.2f | Situação: %s\n",
           aluno->dados.media, nome_situacao(aluno->dados.situacao));
    if (aluno->observacoes != NULL && aluno->observacoes[0] != '\0') {
        printf("Obs.: %s\n", aluno->observacoes);
    }
}

void listar_alunos(const Turma *turma)
{
    const Aluno *p;

    if (turma == NULL || turma->itens == NULL || turma->quantidade == 0) {
        printf("Nenhum aluno cadastrado.\n");
        return;
    }
    printf("=== Alunos cadastrados (%lu) ===\n", (unsigned long)turma->quantidade);
    for (p = turma->itens; p < turma->itens + turma->quantidade; p++) {
        exibir_aluno(p);
    }
    printf("----------------------------------------\n");
}

/* ---------------------------------------------------------------------------
 * 6.6 Ordenação com ponteiros para funções
 * ------------------------------------------------------------------------ */

int comparar_por_matricula(const void *a, const void *b)
{
    const Aluno *x = a;
    const Aluno *y = b;

    return (x->dados.matricula > y->dados.matricula) -
           (x->dados.matricula < y->dados.matricula);
}

int comparar_por_nome(const void *a, const void *b)
{
    const Aluno *x = a;
    const Aluno *y = b;

    return comparar_texto_ignorando_caixa(x->dados.nome, y->dados.nome);
}

int comparar_por_media_decrescente(const void *a, const void *b)
{
    const Aluno *x = a;
    const Aluno *y = b;

    return (y->dados.media > x->dados.media) - (y->dados.media < x->dados.media);
}

/* O critério chega como ponteiro para função. */
void ordenar_turma(Turma *turma, Comparador comparador)
{
    if (turma == NULL || turma->itens == NULL || comparador == NULL ||
        turma->quantidade < 2) {
        return;
    }
    qsort(turma->itens, turma->quantidade, sizeof(Aluno), comparador);
}

/* Busca binária (desafio opcional). Exige o vetor ordenado por matrícula.
 * Trabalha só com ponteiros: 'inicio' e 'fim' delimitam a faixa ainda não
 * examinada, e o meio é obtido por aritmética de ponteiros. */
Aluno *busca_binaria_matricula(Aluno *inicio, size_t quantidade, int matricula)
{
    Aluno *fim;
    Aluno *meio;

    if (inicio == NULL) {
        return NULL;
    }
    fim = inicio + quantidade;              /* uma posição após o último      */
    while (inicio < fim) {
        meio = inicio + (fim - inicio) / 2;
        if (meio->dados.matricula == matricula) {
            return meio;
        }
        if (meio->dados.matricula < matricula) {
            inicio = meio + 1;              /* procura na metade direita      */
        } else {
            fim = meio;                     /* procura na metade esquerda     */
        }
    }
    return NULL;
}

/* ---------------------------------------------------------------------------
 * 6.7 Arquivos binários
 *
 * Formato do arquivo:
 *   [unsigned int quantidade]
 *   para cada aluno:
 *     [DadosAluno (sem ponteiros)] [unsigned int tamanho_obs] [obs, sem '\0']
 * Como cada registro tem tamanho variável, a consulta direta usa leitura dos
 * comprimentos + fseek para pular o texto dos registros que não interessam.
 * ------------------------------------------------------------------------ */

int gravar_aluno(FILE *arquivo, const Aluno *aluno)
{
    unsigned int tamanho = 0;

    if (arquivo == NULL || aluno == NULL) {
        return 0;
    }
    if (aluno->observacoes != NULL) {
        tamanho = (unsigned int)strlen(aluno->observacoes);
    }
    if (fwrite(&aluno->dados, sizeof(DadosAluno), 1, arquivo) != 1 ||
        fwrite(&tamanho, sizeof(tamanho), 1, arquivo) != 1) {
        return 0;
    }
    if (tamanho > 0 &&
        fwrite(aluno->observacoes, 1, tamanho, arquivo) != tamanho) {
        return 0;
    }
    return 1;
}

/* Lê um registro; aloca as observações e garante o '\0' final. */
int ler_aluno_do_arquivo(FILE *arquivo, Aluno *aluno)
{
    unsigned int tamanho;

    if (arquivo == NULL || aluno == NULL) {
        return 0;
    }
    aluno->observacoes = NULL;
    if (fread(&aluno->dados, sizeof(DadosAluno), 1, arquivo) != 1 ||
        fread(&tamanho, sizeof(tamanho), 1, arquivo) != 1) {
        return 0;
    }
    if (tamanho > MAX_OBS_ARQUIVO) {
        return 0;                           /* arquivo corrompido             */
    }
    aluno->dados.nome[TAM_NOME - 1] = '\0';
    aluno->dados.curso[TAM_CURSO - 1] = '\0';

    aluno->observacoes = malloc((size_t)tamanho + 1);
    if (aluno->observacoes == NULL) {
        return 0;
    }
    if (tamanho > 0 &&
        fread(aluno->observacoes, 1, tamanho, arquivo) != tamanho) {
        free(aluno->observacoes);
        aluno->observacoes = NULL;
        return 0;
    }
    aluno->observacoes[tamanho] = '\0';
    return 1;
}

/* Grava em arquivo temporário e só então substitui o original, para não
 * perder dados se a escrita falhar no meio. */
int salvar_turma(const Turma *turma, const char *caminho)
{
    char temporario[256];
    FILE *arquivo;
    const Aluno *p;
    unsigned int quantidade;
    int ok = 1;

    if (turma == NULL || turma->itens == NULL || caminho == NULL) {
        return 0;
    }
    snprintf(temporario, sizeof(temporario), "%s.tmp", caminho);
    arquivo = fopen(temporario, "wb");
    if (arquivo == NULL) {
        printf("Erro ao abrir '%s' para escrita: %s\n", temporario, strerror(errno));
        return 0;
    }

    quantidade = (unsigned int)turma->quantidade;
    if (fwrite(&quantidade, sizeof(quantidade), 1, arquivo) != 1) {
        ok = 0;
    }
    for (p = turma->itens; ok && p < turma->itens + turma->quantidade; p++) {
        ok = gravar_aluno(arquivo, p);
    }
    if (fclose(arquivo) != 0) {             /* fclose sempre executa          */
        ok = 0;
    }

    if (ok && rename(temporario, caminho) != 0) {
        ok = 0;
    }
    if (!ok) {
        printf("Erro ao gravar os dados no arquivo.\n");
        remove(temporario);
    }
    return ok;
}

ResultadoArquivo carregar_turma(Turma *turma, const char *caminho)
{
    FILE *arquivo;
    unsigned int quantidade;
    unsigned int i;
    Aluno lido;

    if (turma == NULL || caminho == NULL) {
        return ARQ_ERRO;
    }
    arquivo = fopen(caminho, "rb");
    if (arquivo == NULL) {
        return (errno == ENOENT) ? ARQ_NAO_EXISTE : ARQ_ERRO;
    }
    if (fread(&quantidade, sizeof(quantidade), 1, arquivo) != 1) {
        fclose(arquivo);
        return ARQ_ERRO;
    }

    for (i = 0; i < quantidade; i++) {
        if (!ler_aluno_do_arquivo(arquivo, &lido)) {
            limpar_registros(turma);        /* descarta o que já foi lido     */
            fclose(arquivo);
            return ARQ_ERRO;
        }
        if (!garantir_capacidade(turma)) {
            free(lido.observacoes);
            limpar_registros(turma);
            fclose(arquivo);
            return ARQ_ERRO;
        }
        *(turma->itens + turma->quantidade) = lido;
        turma->quantidade++;
    }
    fclose(arquivo);
    return ARQ_OK;
}

/* Consulta um aluno diretamente no arquivo, SEM carregar a turma inteira:
 * lê só os comprimentos e usa fseek para pular as observações dos demais. */
void consultar_no_arquivo(const char *caminho, int matricula)
{
    FILE *arquivo;
    unsigned int quantidade;
    unsigned int tamanho;
    unsigned int i;
    long posicao;
    DadosAluno dados;
    Aluno encontrado;
    int achou = 0;
    int erro = 0;

    if (caminho == NULL) {
        return;
    }
    arquivo = fopen(caminho, "rb");
    if (arquivo == NULL) {
        printf("Não foi possível abrir '%s' (salve os dados primeiro): %s\n",
               caminho, strerror(errno));
        return;
    }
    if (fread(&quantidade, sizeof(quantidade), 1, arquivo) != 1) {
        printf("Erro ao ler o cabeçalho do arquivo.\n");
        fclose(arquivo);
        return;
    }

    for (i = 0; i < quantidade && !achou && !erro; i++) {
        posicao = ftell(arquivo);
        if (posicao == -1L ||
            fread(&dados, sizeof(DadosAluno), 1, arquivo) != 1 ||
            fread(&tamanho, sizeof(tamanho), 1, arquivo) != 1) {
            erro = 1;
        } else if (dados.matricula == matricula) {
            encontrado.dados = dados;
            encontrado.dados.nome[TAM_NOME - 1] = '\0';
            encontrado.dados.curso[TAM_CURSO - 1] = '\0';
            encontrado.observacoes = NULL;
            if (tamanho <= MAX_OBS_ARQUIVO &&
                (encontrado.observacoes = malloc((size_t)tamanho + 1)) != NULL) {
                if (tamanho == 0 ||
                    fread(encontrado.observacoes, 1, tamanho, arquivo) == tamanho) {
                    encontrado.observacoes[tamanho] = '\0';
                    printf("Registro #%u encontrado no arquivo (deslocamento %ld bytes):\n",
                           i + 1, posicao);
                    exibir_aluno(&encontrado);
                    achou = 1;
                } else {
                    erro = 1;
                }
                free(encontrado.observacoes);
            } else {
                erro = 1;
            }
        } else if (fseek(arquivo, (long)tamanho, SEEK_CUR) != 0) {
            erro = 1;                       /* pula as observações            */
        }
    }

    if (erro) {
        printf("Erro de leitura ou arquivo corrompido.\n");
    } else if (!achou) {
        printf("Matrícula %d não encontrada no arquivo.\n", matricula);
    }
    fclose(arquivo);
}

/* ---------------------------------------------------------------------------
 * 6.8 Relatório em arquivo texto
 * ------------------------------------------------------------------------ */

int gerar_relatorio(const Turma *turma, const char *caminho)
{
    FILE *arquivo;
    const Aluno *p;
    const Aluno *melhor = NULL;
    const Aluno *pior = NULL;
    size_t aprovados = 0, recuperacao = 0, reprovados = 0;
    int ok = 1;

    if (turma == NULL || turma->itens == NULL || caminho == NULL) {
        return 0;
    }
    arquivo = fopen(caminho, "w");
    if (arquivo == NULL) {
        printf("Erro ao abrir '%s' para escrita: %s\n", caminho, strerror(errno));
        return 0;
    }

    fprintf(arquivo, "RELATÓRIO DE NOTAS\n");
    fprintf(arquivo, "Critérios: Aprovado >= %.1f | Recuperação >= %.1f | "
                     "Reprovado < %.1f\n\n",
            MEDIA_APROVACAO, MEDIA_RECUPERACAO, MEDIA_RECUPERACAO);
    /* As colunas de texto são completadas com escrever_coluna, que conta
     * caracteres e não bytes; assim os acentos não desalinham a tabela. */
    escrever_coluna(arquivo, "MATRÍCULA", 11);
    escrever_coluna(arquivo, "NOME", LARG_NOME_REL + 1);
    escrever_coluna(arquivo, "CURSO", LARG_CURSO_REL + 1);
    fprintf(arquivo, "%6s  %s\n", "MÉDIA", "SITUAÇÃO");
    fprintf(arquivo, "------------------------------------------------------------"
                     "------------------------------------\n");

    for (p = turma->itens; p < turma->itens + turma->quantidade; p++) {
        fprintf(arquivo, "%-10d ", p->dados.matricula);
        escrever_coluna(arquivo, p->dados.nome, LARG_NOME_REL + 1);
        escrever_coluna(arquivo, p->dados.curso, LARG_CURSO_REL + 1);
        fprintf(arquivo, "%6.2f  %s\n",
                p->dados.media, nome_situacao(p->dados.situacao));

        if (p->dados.situacao == SIT_APROVADO) {
            aprovados++;
        } else if (p->dados.situacao == SIT_RECUPERACAO) {
            recuperacao++;
        } else {
            reprovados++;
        }
        if (melhor == NULL || p->dados.media > melhor->dados.media) {
            melhor = p;
        }
        if (pior == NULL || p->dados.media < pior->dados.media) {
            pior = p;
        }
    }

    fprintf(arquivo, "\nTOTAIS\n");
    fprintf(arquivo, "Total de alunos : %lu\n", (unsigned long)turma->quantidade);
    fprintf(arquivo, "Aprovados       : %lu\n", (unsigned long)aprovados);
    fprintf(arquivo, "Em recuperação  : %lu\n", (unsigned long)recuperacao);
    fprintf(arquivo, "Reprovados      : %lu\n", (unsigned long)reprovados);
    fprintf(arquivo, "Média da turma  : %.2f\n", calcular_media_turma(turma));
    if (melhor != NULL && pior != NULL) {
        fprintf(arquivo, "Maior média     : %.2f (%s)\n",
                melhor->dados.media, melhor->dados.nome);
        fprintf(arquivo, "Menor média     : %.2f (%s)\n",
                pior->dados.media, pior->dados.nome);
    }

    if (ferror(arquivo)) {
        ok = 0;
    }
    if (fclose(arquivo) != 0) {
        ok = 0;
    }
    if (!ok) {
        printf("Erro ao escrever o relatório.\n");
    }
    return ok;
}

/* ---------------------------------------------------------------------------
 * 6.9 Menus
 * ------------------------------------------------------------------------ */

void exibir_menu(void)
{
    printf("\n===== GERENCIADOR DE NOTAS =====\n");
    printf(" 1 - Cadastrar aluno\n");
    printf(" 2 - Listar alunos\n");
    printf(" 3 - Buscar por matrícula\n");
    printf(" 4 - Buscar por nome (parcial)\n");
    printf(" 5 - Editar aluno\n");
    printf(" 6 - Remover aluno\n");
    printf(" 7 - Listar ordenado\n");
    printf(" 8 - Consultar aluno direto no arquivo\n");
    printf(" 9 - Salvar dados\n");
    printf("10 - Gerar relatório (%s)\n", ARQUIVO_RELATORIO);
    printf("11 - Buscar por matrícula (busca binária)\n");
    printf(" 0 - Sair\n");
}

void menu_ordenacao(Turma *turma)
{
    Comparador comparador = NULL;           /* ponteiro para função           */
    int criterio;

    printf("Ordenar por: 1-Matrícula  2-Nome  3-Maior média  0-Cancelar\n");
    if (!ler_inteiro("Critério: ", 0, 3, &criterio) || criterio == 0) {
        return;
    }
    if (criterio == 1) {
        comparador = comparar_por_matricula;
    } else if (criterio == 2) {
        comparador = comparar_por_nome;
    } else {
        comparador = comparar_por_media_decrescente;
    }
    ordenar_turma(turma, comparador);
    listar_alunos(turma);
}

void tratar_opcao(Turma *turma, int opcao, int *alterado)
{
    char texto[TAM_NOME];
    Aluno *aluno;
    int matricula;

    if (turma == NULL || alterado == NULL) {
        return;
    }

    switch (opcao) {
        case 1:
            if (cadastrar_aluno(turma)) {
                *alterado = 1;
            }
            break;
        case 2:
            listar_alunos(turma);
            break;
        case 3:
            if (ler_inteiro("Matrícula: ", 1, MATRICULA_MAX, &matricula)) {
                aluno = buscar_por_matricula(turma, matricula);
                if (aluno != NULL) {
                    exibir_aluno(aluno);
                } else {
                    printf("Aluno não encontrado.\n");
                }
            }
            break;
        case 4:
            if (ler_texto_obrigatorio("Trecho do nome: ", texto, sizeof(texto))) {
                buscar_por_nome(turma, texto);
            }
            break;
        case 5:
            if (ler_inteiro("Matrícula do aluno: ", 1, MATRICULA_MAX, &matricula)) {
                aluno = buscar_por_matricula(turma, matricula);
                if (aluno == NULL) {
                    printf("Aluno não encontrado.\n");
                } else if (editar_aluno(aluno)) {
                    *alterado = 1;
                }
            }
            break;
        case 6:
            if (ler_inteiro("Matrícula do aluno: ", 1, MATRICULA_MAX, &matricula)) {
                aluno = buscar_por_matricula(turma, matricula);
                if (aluno == NULL) {
                    printf("Aluno não encontrado.\n");
                } else {
                    exibir_aluno(aluno);
                    if (ler_confirmacao("Confirmar remoção?") &&
                        remover_aluno(turma, matricula)) {
                        printf("Aluno removido.\n");
                        *alterado = 1;
                    }
                }
            }
            break;
        case 7:
            menu_ordenacao(turma);
            break;
        case 8:
            if (ler_inteiro("Matrícula a consultar no arquivo: ", 1, MATRICULA_MAX,
                            &matricula)) {
                consultar_no_arquivo(ARQUIVO_DADOS, matricula);
            }
            break;
        case 9:
            if (salvar_turma(turma, ARQUIVO_DADOS)) {
                printf("Dados salvos em '%s'.\n", ARQUIVO_DADOS);
                *alterado = 0;
            }
            break;
        case 10:
            if (gerar_relatorio(turma, ARQUIVO_RELATORIO)) {
                printf("Relatório gerado em '%s'.\n", ARQUIVO_RELATORIO);
            }
            break;
        case 11:
            if (ler_inteiro("Matrícula: ", 1, MATRICULA_MAX, &matricula)) {
                /* a busca binária só funciona com o vetor ordenado */
                ordenar_turma(turma, comparar_por_matricula);
                aluno = busca_binaria_matricula(turma->itens, turma->quantidade,
                                                matricula);
                if (aluno != NULL) {
                    printf("Encontrado por busca binária (posição %lu do vetor "
                           "ordenado):\n",
                           (unsigned long)(aluno - turma->itens) + 1);
                    exibir_aluno(aluno);
                } else {
                    printf("Aluno não encontrado.\n");
                }
            }
            break;
        default:
            break;
    }
}
