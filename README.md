# LastroLang

Compilador da linguagem **Lastro**, desenvolvido na disciplina DIM0548 – Engenharia de Linguagens (UFRN/DIMAp). O compilador lê um programa Lastro e o traduz para C, o `gcc` transforma esse C em executável.

Lastro é uma linguagem imperativa voltada a sistemas financeiros com alto volume de entrada e
saída, como bancos, corretoras e bolsas. Os critérios que guiaram o projeto, em ordem de prioridade, são confiabilidade, legibilidade, velocidade e custo [Sebesta 2016]. Por isso a linguagem
tem tipagem estática obrigatória, exige que toda variável seja inicializada na declaração, usa escopo estático com blocos delimitados por chaves e não faz nenhuma conversão de tipo que possa
perder informação: a única coerção implícita é de int para float. Valores monetários são representados como inteiros (centavos ou pontos-base), e o float fica para cálculos auxiliares.

**Grupo 2:** Caio Daniel, Flawbert Costa, Murilo Costa e Rodrigo Ferreira.

## A linguagem

Lastro é uma linguagem imperativa, com tipagem estática e subprogramas com passagem de parâmetro por valor ou por referência (`ref`).

```
const int MAX := 1000;

func juros(int principal, int taxa_bp, int dias) -> int {
    return (principal * taxa_bp * dias) / (10000 * 360);
}

proc main() {
    int[MAX] v := [0; MAX];
    int total := 0;
    for (int i := 0 to MAX - 1) {
        total := total + juros(100000, 250, i);
    }
    escrever(total);
}
```

- **Tipos:** `int`, `bool`, `float`, registros, arrays de tamanho fixo (`int[MAX]`) e ponteiros para registros (`^No`).
- **Constantes globais:** `const int MAX := 1000;`
- **Subprogramas:** `proc` (sem retorno) e `func ... -> tipo`. Parâmetros `ref` são passados por referência (alteram a variável do chamador) e marcados também na chamada: `ler(ref n)`.
- **Comandos:** declaração com inicialização obrigatória, atribuição, chamada, `if` / `else if` / `else`, `while`, `for (int i := a to b)`, `break`, `continue` e `return`.
- **Comentários:** `//` até o fim da linha.

## Uso

Requisitos: `gcc`, `flex` (chamado como `lex`), `bison` (chamado como `yacc`) e `make`. Para o `make doc`, `pdflatex` e `bibtex` com os pacotes `ebgaramond` e `tikz` (TeX Live completo).

```sh
make                                  # gera build/compilador (as três etapas abaixo)
make parser                           # bison: parser.y -> build/y.tab.c e build/y.tab.h
make lexer                            # flex: lexer.l -> build/lex.yy.c (depois do parser, usa o y.tab.h)
make compilador                       # gcc: liga parser, léxico, semântico e geração em build/compilador

mkdir -p build                        # os mesmos três passos, sem o make
yacc -d -v -t -o build/y.tab.c src/parser/parser.y
lex -o build/lex.yy.c src/lexer/lexer.l
gcc -Wall -Isrc -Ibuild -o build/compilador build/y.tab.c build/lex.yy.c src/semantic/*.c src/gen/*.c

./build/compilador < programa.txt > programa.c   # traduz para C simplificado
gcc -Wall -Werror -o programa programa.c && ./programa  # compila o C gerado e executa
./build/compilador -t < programa.txt  # traduz exibindo o trace da derivação (shift/reduce) em stderr
./build/compilador -s < programa.txt  # imprime as tabelas de tipos, subprogramas e símbolos no lugar do C
make run P=tests/valido/03_funcao_juros.txt  # traduz, compila com gcc -Wall -Werror e executa

make test                             # tabelas e tipos; válidos e programas/ passam pelo gcc e a saída é comparada com o .out; inválidos têm de dar erro
make test-tabelas / make test-tipos   # testes em C das tabelas, escopos e tipos, sem o parser
make conflitos                        # resume os conflitos do autômato LALR (build/y.output)
make test-conflitos                   # associatividade, precedência, if aninhado e dangling else (docs/conflitos.md)
make test-parametros                  # parâmetros por valor e ref, conferidos executando o binário
make test-coercoes                    # coerções int -> float: confere os casts no .c e a saída do binário

make doc                              # gera RELATORIO.pdf a partir de relatorio/ (LaTeX, modelo SBC)
make clean                            # remove build/
```

Erros são reportados com a linha e o token onde foram detectados, por exemplo `linha 2: syntax error perto de '='`. O código de saída é 0 quando o programa é aceito e 1 quando há erro.

O C só é escrito em stdout quando o programa é aceito; erros e o ACEITO/REJEITADO vão para stderr. Erros léxicos e sintáticos param no primeiro; os semânticos (`linha 4: erro semântico: ...`) são todos listados.

O programa gerado também sai com código 1 quando um índice calculado sai da faixa (`linha 4: erro em tempo de execução: índice 5 fora da faixa [0, 1]`) ou quando `ler` não encontra um número na entrada.

### Registros

```lastro
type rational_t {
    int numerador;
    int denominador;
};

proc main() {
    rational_t r := {1, 2};
    escrever(r.numerador);
}
```

Declare tipos e constantes no nível global, antes dos subprogramas. Cada campo usa um tipo disponível no momento da declaração e aparece uma vez por nome no registro. O inicializador recebe um valor por campo, na ordem da declaração. Arrays usam `[valor; tamanho]` e podem ser copiados para campos de mesmo tipo. Registros do mesmo tipo podem ser copiados, passados por valor ou com `ref` e retornados por funções. Use `.` para acessar campos, inclusive em elementos de arrays como `v[i].numerador`.

### Ponteiros

```lastro
type No {
    int chave;
    ^No esq;
    ^No dir;
};

proc insere(ref ^No raiz, int chave) {
    if (raiz = nulo) {
        raiz := novo No;
        raiz.chave := chave;
    } else if (chave < raiz.chave) {
        insere(ref raiz.esq, chave);
    } else {
        insere(ref raiz.dir, chave);
    }
}
```

`^T` é o endereço de um `T`. `nulo` não aponta para nada e cabe em qualquer `^T`; `novo No` cria um `No` zerado (campos `0`, ponteiros `nulo`) e devolve o seu endereço. `p.campo` desreferencia sozinho, como o `p->campo` do C. Ponteiros só se comparam com `=` e `!=`. Um registro pode conter a si mesmo apenas por ponteiro: `No esq;` dentro de `type No` seria um tipo de tamanho infinito e é recusado. Para isso o nome do tipo entra na tabela antes do `{`, e dentro dos campos o léxico já o reconhece como tipo. A memória de `novo` não é liberada, e acessar um campo de `nulo` encerra o programa em tempo de execução, como no C.

### Decisões de projeto

- **Atribuição é `:=`** e só existe como comando, nunca dentro de expressão; `=` é a igualdade.
- **Chaves obrigatórias** em `if`, `while` e `for`, o que elimina o *dangling else* por construção.
- **Precedência por níveis da gramática**, sem `%left`/`%right`: os operadores binários associam à esquerda (menos `**`, que associa à direita) e os relacionais não se encadeiam.

| Precedência (menor → maior) | Operadores |
|---|---|
| 1 | `\|\|` |
| 2 | `&&` |
| 3 | `=` `!=` `<` `<=` `>` `>=` |
| 4 | `+` `-` |
| 5 | `*` `/` |
| 6 | `**` (expoente `int`) |
| 7 | `-` unário, `!` |

## Como o compilador funciona

```
programa.lastro → analisador léxico → analisador sintático → análise semântica → geração de C → gcc → executável
                  (flex: lexer.l)     (bison: parser.y)       (src/semantic)      (src/gen)
```

1. **Análise léxica (lexical analysis):** `src/lexer/lexer.l` vira a função `yylex()`, que transforma caracteres em tokens.
2. **Análise sintática (parsing):** `src/parser/parser.y` vira a função `yyparse()`, um parser LALR(1) que pede um token por vez ao léxico e confere a estrutura do programa contra a gramática.
3. **Análise semântica (semantic analysis) e geração de código (code generation):** acontecem nas ações semânticas do `parser.y`, numa única passada. Elas usam a tabela de símbolos e a pilha de escopos de `src/semantic/` e montam o código C em `src/gen/`.
4. **gcc:** compila o C gerado em executável.

### C simplificado

O C gerado não usa `while`, `for` nem `else`: todo controle de fluxo vira `if (!cond) goto _Ln;` e rótulos `_Ln: ;`. `break` e `continue` são `goto` para os rótulos do laço mais interno. Rótulos `_Ln` e temporários `_tN` são numerados a partir de 1 em cada função, na ordem em que aparecem. Os demais pontos da tradução:

| Lastro | C gerado |
|---|---|
| `const int MAX := 1000;` | `static const int MAX = 1000;` (não `#define`, para uma variável local poder esconder o nome) |
| nome repetido num escopo de dentro (shadowing) | o mesmo nome no bloco C correspondente; o inicializador só passa antes por um temporário `_tN` quando usa o próprio nome (`int x := x + 1`) |
| `bool`, `true`, `false` | `int`, `1`, `0` |
| `float` | `double`; a coerção de `int` aparece como `((double)x)` |
| `:=` / `=` | `=` / `==`, com parênteses em toda operação |
| `proc main()` | `int main(void)`, terminando em `return 0;` |
| `ref int x` | `int *x`, usado como `(*x)` e passado como `&x` |
| `int[N] v` sem `ref` | cópia local com `memcpy`, então o chamador não muda |
| `v[e]` | `v[e]` se `e` é literal/`const` dentro de `[0, N-1]` (fora dá erro em compilação); `v[_indice(e, N, linha)]` se `e` é calculado (encerra com mensagem se sair da faixa) |
| `[e; n]` | laço de preenchimento com `goto`; `e` vai direto no laço, ou para um temporário `_tN` calculado uma vez quando chama função ou usa o nome do array |
| `for (int i := a to b)` | bloco com `int i = a;` e `if (i > b) goto`; `b` vai para um temporário `_tN` só quando pode mudar no corpo (chamada, ponteiro, `ref`, índice ou variável que o corpo usa), e o rótulo do `continue` só aparece quando o corpo tem `continue` |
| `ler(ref x)`, `escrever(e)` | funções embutidas no topo do C, uma por tipo (`ler_int`, `escrever_float`...), sobre `scanf`/`printf` |
| `escrever(b)` com `bool` / `escrever("texto")` | imprime `true`/`false` / o texto; texto só existe como argumento de `escrever` |

## Estrutura

| Caminho | Conteúdo |
|---|---|
| `src/lexer/` | especificação léxica (flex) |
| `src/parser/` | gramática e ações semânticas (bison) |
| `src/semantic/` | tabela de símbolos e pilha de escopos |
| `tests/valido/`, `tests/invalido/` | programas de teste |
| `docs/` | gramática, documentação e enunciados dos problemas da disciplina |
| `build/` | arquivos gerados pelo `make` (ignorado pelo git) |
| `TASKS.md` | tarefas do compilador, ligadas às issues do repositório |
