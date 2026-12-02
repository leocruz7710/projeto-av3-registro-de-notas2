# Gerenciador de Registros de Notas — Projeto AV3

Aplicação em linguagem C, com menu interativo no terminal, para cadastrar alunos, calcular médias e situação acadêmica, salvar os dados em arquivo binário e gerar relatório em texto.

- **Tema escolhido:** Registro de notas (entidade principal: `Aluno`)
- **Instituição:** Centro Universitário Jorge Amado — UNIJORGE
- **Curso:** Engenharia de Software
- **Disciplina:** Lógica de Programação II (Programação em Linguagem C)
- **Data:** 02/12/2026

## Equipe

| Integrante | Responsabilidade principal |
|---|---|
| Leonardo Cruz Santos Conceição | Coordenação, organização do arquivo único (seções, protótipos), menu principal e integração |
| Yan Andrade Carvalho | Alocação dinâmica: vetor com `calloc`/`realloc`, compactação na remoção e liberação da memória |
| Nathan do Nascimento Almeida | Persistência: gravação e carga do arquivo binário e consulta direta com `fseek`/`ftell` |
| Alan Lima Oliveira | Entrada robusta e validações (números, textos obrigatórios, chave duplicada, faixa das notas) |
| Gabriel Nobre de Santos Gertrudes | CRUD com ponteiros, buscas, ordenação com ponteiros para funções e busca binária |
| João Gabriel Menezes de Andrade | Regra de negócio, relatório em texto, testes com Valgrind/AddressSanitizer e capturas de tela |

## Compilação e execução

```bash
gcc -Wall -Wextra -o programa main.c
./programa
```

No Windows (MinGW), o mesmo comando gera o executável; rode com `programa.exe`. O programa ajusta o console para UTF-8 sozinho, para os acentos aparecerem corretamente.

- Todo o código está em **um único arquivo** (`main.c`), sem arquivos `.h` próprios.
- Compila **sem nenhum aviso** com `-Wall -Wextra` (testado também com `-pedantic -std=c99`).
- Na primeira execução, `alunos.dat` ainda não existe: o programa avisa e começa com a turma vazia.

Para repetir os testes usados nas evidências:

```bash
./programa < entrada_teste.txt      # 1ª execução (apague alunos.dat antes)
./programa < entrada_teste_2.txt    # 2ª execução (carrega alunos.dat)
```

## Menu e funcionalidades

| Opção | Função |
|---|---|
| 1 | Cadastrar aluno (impede matrícula duplicada, texto obrigatório vazio e nota fora de 0 a 10) |
| 2 | Listar todos os alunos |
| 3 | Buscar por matrícula (retorna ponteiro para o registro ou `NULL`) |
| 4 | Buscar por nome — correspondência parcial, sem diferenciar maiúsculas e minúsculas |
| 5 | Editar aluno: nome, curso, notas ou observações, com as mesmas validações |
| 6 | Remover aluno (pede confirmação e compacta o vetor) |
| 7 | Listar ordenado por matrícula, nome ou maior média (ponteiros para funções) |
| 8 | Consultar um aluno direto no arquivo, sem carregar todos os registros |
| 9 | Salvar dados em `alunos.dat` |
| 10 | Gerar relatório em `relatorio.txt` |
| 11 | Buscar por matrícula com **busca binária** (desafio opcional) |
| 0 | Sair (pergunta se deseja salvar alterações pendentes) |

## Entidade principal

| Campo | Tipo | Observação |
|---|---|---|
| `matricula` | `int` | Chave única, não pode ser alterada na edição |
| `nome` | `char[60]` | Obrigatório |
| `curso` | `char[40]` | Obrigatório |
| `notas` | `float[3]` | Cada nota entre 0 e 10 (aceita vírgula ou ponto) |
| `media` | `float` | Calculada automaticamente |
| `situacao` | `int` | Aprovado, Em recuperação ou Reprovado |
| `observacoes` | `char *` | **Alocado dinamicamente** com o tamanho exato do texto (opcional) |

O `Aluno` é dividido em duas partes: `DadosAluno` (campos de tamanho fixo, sem ponteiros) e o ponteiro `observacoes`. Assim a parte fixa pode ser gravada diretamente com `fwrite`, e nenhum endereço de memória vai para o arquivo.

## Regra de negócio e parâmetros adotados

Média = média aritmética das 3 notas.

| Média | Situação |
|---|---|
| ≥ 7,0 | Aprovado |
| ≥ 4,0 e < 7,0 | Em recuperação |
| < 4,0 | Reprovado |

Os limites estão em `#define MEDIA_APROVACAO 7.0f` e `#define MEDIA_RECUPERACAO 4.0f`. O relatório traz a listagem formatada e os totais: quantidade de alunos, aprovados, em recuperação, reprovados, média da turma, maior e menor média.

## Decisões técnicas

### Ponteiros
- Todas as estruturas são passadas às funções por ponteiro (`Turma *`, `Aluno *`, `DadosAluno *`).
- `buscar_por_matricula` e `busca_binaria_matricula` retornam `Aluno *` ou `NULL`.
- Aritmética de ponteiros: `*(turma->itens + turma->quantidade)`, `*(dados->notas + i)`, laços com `p++` até `fim`, e o meio da busca binária calculado como `inicio + (fim - inicio) / 2`.
- `const` em todos os parâmetros somente leitura (`const Turma *`, `const Aluno *`, `const char *`).
- Toda função verifica `NULL` antes de usar um ponteiro.
- **Ponteiros para funções:** o tipo `Comparador` escolhe o critério de ordenação usado pelo `qsort`.

### Alocação dinâmica
- `Turma` guarda `itens`, `quantidade` e `capacidade` separadamente. O vetor começa com `calloc` e capacidade 2 (`CAPACIDADE_INICIAL`) e dobra com `realloc` quando enche (2 → 4 → 8...). Não há limite fixo de registros.
- Se o `realloc` falhar, o resultado vai para um ponteiro temporário, e o vetor original e os dados continuam válidos.
- **Remoção:** libera as observações do aluno removido e compacta o vetor com `memmove`, mantendo os registros em posições consecutivas.
- **Edição das observações:** o texto novo é alocado antes, e o antigo só é liberado depois que a alocação dá certo.
- `liberar_turma` libera todos os campos dinâmicos e o vetor ao encerrar o programa.

### Arquivos
Formato de `alunos.dat`:

```
[unsigned int quantidade]
para cada aluno: [DadosAluno][unsigned int tamanho_obs][texto das observações, sem '\0']
```

- Gravação com `fwrite` em um arquivo temporário (`alunos.dat.tmp`), que só substitui o original com `rename` se tudo deu certo. Uma falha no meio não destrói os dados antigos.
- Carga com `fread` na inicialização. Para cada aluno, o programa reserva `tamanho + 1` bytes, lê o texto e coloca o `'\0'` final.
- **Consulta direta (opção 8):** como os registros têm tamanho variável, o deslocamento não é `índice × sizeof`. A função lê a parte fixa e o tamanho do texto de cada registro, usa `ftell` para saber a posição e `fseek` para pular as observações dos registros que não interessam. Só o registro procurado é carregado em memória.
- Todos os retornos de `fopen`, `fread`, `fwrite` e `fclose` são verificados, e o arquivo é fechado também nos caminhos de erro.
- O relatório é gerado com `fprintf`. As colunas são alinhadas contando caracteres, e não bytes, para que nomes acentuados não desalinhem a tabela.

### Entrada robusta
Toda leitura usa `fgets` + `strtol`/`strtod`. Letras em campos numéricos, valores fora da faixa e textos vazios mostram uma mensagem e pedem de novo, sem travar o programa. Linhas longas demais são descartadas, e o fim da entrada (EOF) encerra o programa com segurança.

### Sem variáveis globais
Só constantes com `#define`. Os dados vivem na variável `turma` dentro de `main` e são passados por ponteiro.

## Organização do `main.c`

1. Cabeçalho de identificação (autores, curso, data e descrição)
2. Bibliotecas e constantes (`#include` e `#define`)
3. Definição dos tipos (`struct`, `typedef`, `enum`)
4. Protótipos de todas as funções
5. Função principal (inicialização, carga do arquivo, menu em laço)
6. Implementação, agrupada por responsabilidade:
   6.1 Entrada de dados · 6.2 Utilidades · 6.3 Gerenciamento de memória · 6.4 Regra de negócio · 6.5 CRUD · 6.6 Ordenação e busca binária · 6.7 Arquivos · 6.8 Relatório · 6.9 Menus

## Capturas de tela

**1. Compilação sem avisos, primeira execução e cadastro (com entrada inválida no menu e na matrícula)**

![Primeira execução](capturas/01_primeira_execucao_e_cadastro.png)

**2. Validações: matrícula duplicada, nome vazio e notas inválidas (11, -2 e "abc")**

![Validações](capturas/02_validacao_de_entradas.png)

**3. Vetor ampliado com `realloc` (capacidade 2 → 4)**

![realloc](capturas/03_ampliacao_com_realloc.png)

**4. Listagem**

![Listagem](capturas/04_listagem.png)

**5. Busca por matrícula e busca parcial por nome**

![Buscas](capturas/05_busca_matricula_e_nome.png)

**6. Edição das notas (recalcula média e situação) e remoção com confirmação**

![Edição e remoção](capturas/06_edicao_e_remocao.png)

**7. Ordenação por maior média (ponteiros para funções) e busca binária**

![Ordenação e busca binária](capturas/07_ordenacao_e_busca_binaria.png)

**8. Salvar, gerar relatório e consultar direto no arquivo (`fseek`/`ftell`)**

![Arquivos](capturas/08_salvar_relatorio_consulta_arquivo.png)

**9. Segunda execução: dados recuperados de `alunos.dat`**

![Segunda execução](capturas/09_segunda_execucao_carrega_arquivo.png)

**10. Relatório gerado (`relatorio.txt`)**

![Relatório](capturas/10_relatorio_txt.png)

## Análise de memória

O programa foi testado com **Valgrind** e com **AddressSanitizer + LeakSanitizer**, nos dois cenários de teste (`entrada_teste.txt` e `entrada_teste_2.txt`).

```bash
# Valgrind
gcc -Wall -Wextra -g -o programa_vg main.c
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./programa_vg < entrada_teste.txt

# AddressSanitizer + LeakSanitizer
gcc -Wall -Wextra -g -fsanitize=address -fno-omit-frame-pointer -o programa_asan main.c
ASAN_OPTIONS=detect_leaks=1 ./programa_asan < entrada_teste.txt
```

**Resultado:** `All heap blocks were freed -- no leaks are possible` e `ERROR SUMMARY: 0 errors` nas duas execuções. O ASan também não acusou nenhum erro. Para confirmar que a detecção de vazamentos estava ativa, rodamos um programa de teste com um vazamento proposital, e o LeakSanitizer o detectou. O log completo está em `evidencia_memoria.txt`.

![Valgrind](capturas/11_valgrind_sem_vazamentos.png)

![AddressSanitizer](capturas/12_asan_sem_erros.png)

## Arquivos da entrega

| Arquivo | Conteúdo |
|---|---|
| `main.c` | Código-fonte completo (arquivo único) |
| `README.md` | Esta documentação |
| `alunos.dat` | Arquivo binário gerado pela aplicação |
| `relatorio.txt` | Relatório gerado pela aplicação |
| `evidencia_memoria.txt` | Logs do Valgrind e do AddressSanitizer |
| `entrada_teste.txt`, `entrada_teste_2.txt` | Entradas usadas nos testes |
| `capturas/` | Capturas de tela do funcionamento e da análise de memória |

## Desafios opcionais implementados

- **Ordenação por diferentes critérios usando ponteiros para funções** (matrícula, nome e maior média — opção 7).
- **Busca binária em vetor previamente ordenado** (opção 11): o vetor é ordenado por matrícula e a busca usa somente ponteiros (`inicio`, `fim`, `meio`).
