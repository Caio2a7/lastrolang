# Gramática BNF de Lastro

Gerada a partir de `src/parser/parser.y`. Terminais entre aspas são palavras reservadas e símbolos; `ID`, `TYPE_ID`, `LITERAL_INT`, `LITERAL_FLOAT` e `LITERAL_TEXTO` vêm do léxico. A explicação está na seção 2.2 do `RELATORIO.pdf`.

```
<programa>     ::= <globais> <subprogs> | <subprogs>
<globais>      ::= <global> | <global> <globais>
<global>       ::= <decl_const> | <decl_type>
<decl_const>   ::= "const" <tipo_prim> ID ":=" <literal> ";"
<decl_type>    ::= "type" <name> "{" <fields> "}" ";"
<name>         ::= ID | TYPE_ID
<fields>       ::= <field> | <field> <fields>
<field>        ::= <tipo> <name> ";"

<subprogs>     ::= <subprog> | <subprog> <subprogs>
<subprog>      ::= "proc" <assinatura> <corpo>
                 | "func" <assinatura> "->" <tipo> <corpo>
<assinatura>   ::= ID "(" ")" | ID "(" <params> ")"
<params>       ::= <param> | <param> "," <params>
<param>        ::= <tipo> ID | "ref" <tipo> ID

<tipo>         ::= <tipo_base> | <tipo> "[" <tamanho> "]"
<tipo_base>    ::= <tipo_prim> | TYPE_ID | "^" <tipo_base>
<tipo_prim>    ::= "int" | "float" | "bool"
<tamanho>      ::= ID | LITERAL_INT
<tamanhos>     ::= <tamanho> | <tamanhos> "," <tamanho>

<corpo>        ::= "{" "}" | "{" <cmds> "}"
<bloco>        ::= "{" "}" | "{" <cmds> "}"
<cmds>         ::= <cmd> | <cmd> <cmds>
<cmd>          ::= <decl_var> | <atrib> | <chamada> ";"
                 | <if_stmt> | <while_stmt> | <for_stmt>
                 | "break" ";" | "continue" ";"
                 | "return" ";" | "return" <expr> ";"
<decl_var>     ::= <tipo> ID ":=" <expr> ";"
                 | <tipo> ID ":=" "[" <expr> ";" <tamanhos> "]" ";"
                 | <tipo> ID ":=" "{" <record_values> "}" ";"
<record_values>::= <expr> | <expr> "," <record_values>
<atrib>        ::= <alvo> ":=" <expr> ";"
<alvo>         ::= ID | <alvo> "[" <expr> "]" | <alvo> "." <name>
<chamada>      ::= ID "(" ")" | ID "(" <args> ")"
<args>         ::= <arg> | <arg> "," <args>
<arg>          ::= <expr> | LITERAL_TEXTO | "ref" <alvo>

<cond>         ::= "(" <expr> ")"
<if_stmt>      ::= "if" <cond> <bloco>
                 | "if" <cond> <bloco> "else" <if_stmt>
                 | "if" <cond> <bloco> "else" <bloco>
<while_stmt>   ::= "while" <cond> <bloco>
<for_stmt>     ::= "for" "(" "int" ID ":=" <expr> "to" <expr> ")" <corpo>

<expr>         ::= <expr> "||" <conj> | <conj>
<conj>         ::= <conj> "&&" <rel> | <rel>
<rel>          ::= <soma> <op_rel> <soma> | <soma>
<op_rel>       ::= "=" | "!=" | "<" | "<=" | ">" | ">="
<soma>         ::= <soma> "+" <termo> | <soma> "-" <termo> | <termo>
<termo>        ::= <termo> "*" <pot> | <termo> "/" <pot> | <pot>
<pot>          ::= <fator> "**" <pot> | <fator>
<fator>        ::= <literal> | <alvo> | <chamada> | "(" <expr> ")"
                 | "-" <fator> | "!" <fator> | "nulo" | "novo" TYPE_ID
<literal>      ::= LITERAL_INT | LITERAL_FLOAT | "true" | "false"
```
