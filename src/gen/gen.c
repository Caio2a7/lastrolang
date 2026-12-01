#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gen.h"

const char *gen_prologo =
    "#include <stdio.h>\n"
    "#include <stdlib.h>\n"
    "#include <string.h>\n"
    "\n"
    "/* Lastro aceita variável não lida. */\n"
    "#pragma GCC diagnostic ignored \"-Wunused-variable\"\n"
    "#pragma GCC diagnostic ignored \"-Wunused-but-set-variable\"\n"
    "#pragma GCC diagnostic ignored \"-Wunused-const-variable\"\n"
    "\n"
    "/* Embutidos: um por tipo, porque C não tem sobrecarga. float é double no C. */\n"
    "static inline void ler_int(int *x) { if (scanf(\"%d\", x) != 1) exit(1); }\n"
    "static inline void ler_float(double *x) { if (scanf(\"%lf\", x) != 1) exit(1); }\n"
    "static inline void escrever_int(int x) { printf(\"%d\\n\", x); }\n"
    "static inline void escrever_float(double x) { printf(\"%g\\n\", x); }\n"
    "static inline void escrever_bool(int x) { puts(x ? \"true\" : \"false\"); }\n"
    "static inline void escrever_texto(const char *s) { puts(s); }\n"
    "\n"
    "/* Potência (**): multiplica a base e vezes; expoente negativo é 1 / b^-e. */\n"
    "static inline int pot_int(int b, int e) {\n"
    "    if (e < 0) return 1 / pot_int(b, -e);\n"
    "    int r = 1;\n"
    "    for (int i = 0; i < e; i++) r = r * b;\n"
    "    return r;\n"
    "}\n"
    "static inline double pot_float(double b, int e) {\n"
    "    if (e < 0) return 1 / pot_float(b, -e);\n"
    "    double r = 1;\n"
    "    for (int i = 0; i < e; i++) r = r * b;\n"
    "    return r;\n"
    "}\n"
    "\n"
    "/* Verificação de faixa de índice em tempo de execução. */\n"
    "static inline int _indice(int i, int tam, int linha) {\n"
    "    if (i < 0 || i >= tam) {\n"
    "        fprintf(stderr, \"linha %d: erro em tempo de execução: índice %d fora da faixa [0, %d]\\n\",\n"
    "                linha, i, tam - 1);\n"
    "        exit(1);\n"
    "    }\n"
    "    return i;\n"
    "}\n"
    "\n";

/* Número novo e único no programa: nomeia rótulos (_L3) e temporários (_t4). renumera() os
 * troca depois pela ordem em que aparecem em cada função. Nomes Lastro começam por letra,
 * então não colidem com esses. */
static int n_novo = 0;

static int novo(void) {
    return ++n_novo;
}

#define MAX_LACOS 256
static Laco lacos[MAX_LACOS];
static int n_lacos = 0;

void laco_abre(int eh_for) {
    if (n_lacos == MAX_LACOS) {
        fprintf(stderr, "mais de %d laços aninhados\n", MAX_LACOS);
        exit(1);
    }
    Laco *l = &lacos[n_lacos++];
    l->teste = novo();
    l->brk = novo();
    l->cont = eh_for ? 0 : l->teste;  /* no for, o continue vai ao incremento: rótulo só se usado */
}

int laco_cont(Laco *l) {
    if (!l->cont) l->cont = novo();
    return l->cont;
}

Laco *laco_topo(void) {
    return n_lacos ? &lacos[n_lacos - 1] : NULL;
}

void laco_fecha(void) {
    n_lacos--;
}

const char *c_tipo(const TypeDesc *t) {
    switch (t->kind) {
    case K_FLOAT:  return "double";
    case K_VOID:   return "void";
    case K_RECORD: return cod_fmt("_tipo_%s", t->name);
    case K_PTR:    return cod_fmt("%s *", c_tipo(t->elem));
    default:       return "int";  /* int, bool e erro */
    }
}

char *c_decl(const TypeDesc *t, const char *nome) {
    if (t->kind == K_ARRAY) {  /* int[2][3] m vira "int m[2][3]": o tamanho de fora vem primeiro */
        return c_decl(t->elem, cod_fmt("%s[%d]", nome, t->size));
    }
    return cod_fmt("%s %s", c_tipo(t), nome);
}

/* Põe 4 espaços no começo de cada linha não vazia. */
static char *indenta(const char *s) {
    size_t linhas = 1;
    for (const char *p = s; *p; p++) {
        linhas += *p == '\n';
    }
    char *out = malloc(strlen(s) + 4 * linhas + 1), *o = out;
    if (!out) {
        perror("indenta");
        exit(1);
    }
    for (int inicio = 1; *s; s++) {
        if (inicio && *s != '\n') {
            memcpy(o, "    ", 4);
            o += 4;
        }
        *o++ = *s;
        inicio = *s == '\n';
    }
    *o = '\0';
    return out;
}

char *gen_bloco(const char *cmds) {
    return cod_fmt("{\n%s}\n", indenta(cmds));
}

/* Próximo identificador C a partir de *p: devolve onde começa, põe o tamanho em *n e avança
 * *p para depois dele; NULL quando acabou. */
static const char *prox_id(const char **p, size_t *n) {
    const char *s = *p;
    while (*s && !isalpha((unsigned char)*s) && *s != '_') s++;
    if (!*s) return NULL;
    const char *q = s;
    while (isalnum((unsigned char)*q) || *q == '_') q++;
    *p = q;
    *n = q - s;
    return s;
}

/* Os n caracteres de nome aparecem em cod como identificador inteiro. Um acerto por acaso
 * (dentro de um texto, por exemplo) só custa um temporário a mais. */
static int usa_nome_n(const char *cod, const char *nome, size_t n) {
    size_t m;
    for (const char *id; (id = prox_id(&cod, &m));) {
        if (m == n && strncmp(id, nome, n) == 0) return 1;
    }
    return 0;
}

static int usa_nome(const char *cod, const char *nome) {
    return usa_nome_n(cod, nome, strlen(nome));
}

/* cod chama alguma função: f(...). */
static int chama(const char *cod) {
    size_t n;
    while (prox_id(&cod, &n)) {
        if (*cod == '(') return 1;
    }
    return 0;
}

/* O limite do for não muda durante o laço, então pode ficar direto no teste. Uma variável
 * local só muda no corpo pelo próprio nome (atribuição ou ref): basta ele não aparecer lá.
 * Ficam de fora chamada (efeito colateral), ponteiro e parâmetro ref, que viram (*x), e
 * índice, porque um array ref pode mudar por outro nome. */
static int limite_fixo(Atr fim, const char *corpo) {
    if (fim.eh_const) return 1;
    if (strstr(fim.cod, "(*") || strchr(fim.cod, '[')) return 0;
    const char *p = fim.cod;
    size_t n;
    for (const char *id; (id = prox_id(&p, &n));) {
        if (*p == '(' || usa_nome_n(corpo, id, n)) return 0;
    }
    return 1;
}

/* Número do rótulo na última linha de cod ("_L7: ;"), ou 0. */
static int rotulo_final(const char *cod) {
    size_t n = strlen(cod);
    if (n < 2) return 0;
    const char *p = cod + n - 2;
    while (p > cod && p[-1] != '\n') p--;
    int k, fim = 0;
    return sscanf(p, "_L%d: ;\n%n", &k, &fim) == 1 && p[fim] == '\0' ? k : 0;
}

/* Renumera os _Ln e _tn de uma função na ordem em que aparecem, a partir de 1. Os números de
 * novo() saem fora de ordem porque o parser monta o if de dentro antes do de fora. Rótulo em
 * C só vale dentro da função, então recomeçar em cada uma não colide. */
static char *renumera(const char *s) {
    int *num = calloc(n_novo + 1, sizeof *num), n_rot = 0, n_tmp = 0;
    char *out;
    size_t tam;
    FILE *f = open_memstream(&out, &tam);
    if (!num || !f) {
        perror("renumera");
        exit(1);
    }
    for (const char *q; *s; s = q) {
        q = s + 1;
        if (*s == '"') {  /* texto de escrever: copiado sem olhar dentro */
            while (*q && *q != '"') q += *q == '\\' && q[1] ? 2 : 1;
            q += *q == '"';
        } else if (isalpha((unsigned char)*s) || *s == '_') {
            while (isalnum((unsigned char)*q) || *q == '_') q++;
            size_t n = q - s;
            if (n > 2 && s[0] == '_' && (s[1] == 'L' || s[1] == 't') &&
                strspn(s + 2, "0123456789") == n - 2 && atoi(s + 2) <= n_novo) {
                int k = atoi(s + 2);
                if (!num[k]) num[k] = s[1] == 'L' ? ++n_rot : ++n_tmp;
                fprintf(f, "_%c%d", s[1], num[k]);
                continue;
            }
        }
        fwrite(s, 1, q - s, f);
    }
    fclose(f);
    free(num);
    return out;
}

static char *nega(Atr c) {
    return cod_fmt("!(%s)", c.cod);
}

char *gen_decl(const TypeDesc *t, const char *nome, Atr e) {
    if (usa_nome(e.cod, nome)) {
        /* "int x := x + 1" num escopo de dentro: em Lastro o x da direita é o de fora, mas em C
         * o x novo já vale no próprio inicializador. O valor passa antes por um temporário. */
        char *tmp = cod_fmt("_t%d", novo());
        return cod_fmt("%s%s", gen_decl(t, tmp, e), gen_decl(t, nome, atr(tmp, e.tipo, e.linha)));
    }
    if (t->kind == K_ARRAY) {  /* C não atribui array */
        return cod_fmt("%s;\nmemcpy(%s, %s, sizeof %s);\n", c_decl(t, nome), nome, e.cod, nome);
    }
    return cod_fmt("%s = %s;\n", c_decl(t, nome), e.cod);
}

/* Laços aninhados que copiam valor (do tipo do elemento) em cada alvo[i1]...[ik]. */
static char *preenche(const TypeDesc *t, const char *alvo, Atr valor, int k) {
    if (k == 0) {
        return gen_atrib(atr((char *)alvo, (TypeDesc *)t, valor.linha), valor);
    }
    int i = novo(), teste = novo(), fim = novo();
    /* bloco próprio, como o for: o contador só vive no laço e o corpo sai indentado */
    return gen_bloco(cod_fmt("int _t%d = 0;\n"
                   "_L%d: ;\n"
                   "if (_t%d >= %d) goto _L%d;\n"
                   "%s"
                   "_t%d = _t%d + 1;\n"
                   "goto _L%d;\n"
                   "_L%d: ;\n",
                   i,
                   teste,
                   i, t->size, fim,
                   preenche(t->elem, cod_fmt("%s[_t%d]", alvo, i), valor, k - 1),
                   i, i,
                   teste,
                   fim));
}

char *gen_decl_preenche(const TypeDesc *t, const char *nome, Atr e, int k) {
    const TypeDesc *elem = t;
    for (int d = 0; d < k; d++) elem = elem->elem;
    /* [0; ...] (int, float ou false) zera tudo: o inicializador {0} do C faz isso sem laço */
    if (strcmp(e.cod, "0") == 0) {
        return cod_fmt("%s = {0};\n", c_decl(t, nome));
    }
    Atr valor = coage(e, elem);
    char *antes = "";
    /* O valor vai direto no laço, salvo quando chama função ("novo No" daria um No por
     * elemento) ou usa o nome do array: em "int[3] v := [v[0]; 3]" num escopo de dentro, o
     * v[0] é o v de fora. Aí ele é calculado uma vez, antes de declarar o array. */
    if (chama(valor.cod) || usa_nome(valor.cod, nome)) {
        char *tmp = cod_fmt("_t%d", novo());
        antes = gen_decl(elem, tmp, valor);
        valor = atr(tmp, (TypeDesc *)elem, e.linha);
    }
    return cod_fmt("%s%s;\n%s", antes, c_decl(t, nome), preenche(t, nome, valor, k));
}

char *gen_decl_registro(TypeDesc *t, const char *nome, const Arg *valores, int linha) {
    if (t->kind != K_RECORD) {
        erro_semantico(linha, "'%s' não é registro; { ... } só inicializa registro", nome);
        return "";
    }

    /* Os campos são preenchidos direto na variável nova. Se um valor usa o próprio nome (o de
     * fora, em Lastro), eles vão antes para um temporário, como em gen_decl. */
    int sombra = 0;
    for (const Arg *v = valores; v; v = v->next) sombra |= usa_nome(v->cod, nome);
    char *tmp = sombra ? cod_fmt("_t%d", novo()) : cod_fmt("%s", nome);
    char *decl = c_decl(t, tmp);
    char *cod = cod_fmt("%s;\n", decl);
    free(decl);

    const Field *campo = t->fields;
    for (; campo && valores; campo = campo->next, valores = valores->next) {
        char *ctx = cod_fmt("inicialização do campo '%s'", campo->name);
        if (verifica_atribuicao(campo->type, valores->tipo, valores->linha, ctx)) {
            Atr alvo = atr(gen_campo(tmp, campo->name), campo->type, valores->linha);
            Atr valor = atr(valores->cod, valores->tipo, valores->linha);
            Atr inicializador = coage(valor, campo->type);
            char *atrib = gen_atrib(alvo, inicializador);
            char *anterior = cod;
            cod = cod_fmt("%s%s", anterior, atrib);
            free(anterior);
            free(atrib);
            free(alvo.cod);
            if (inicializador.cod != valor.cod) free(inicializador.cod);
        }
        free(ctx);
    }
    char *res = "";
    if (campo || valores) {
        erro_semantico(linha, "quantidade de valores incompatível na inicialização de '%s'", nome);
    } else {
        decl = sombra ? gen_decl(t, nome, atr(tmp, t, linha)) : "";
        res = cod_fmt("%s%s", cod, decl);
        if (sombra) free(decl);
    }
    free(cod);
    free(tmp);
    return res;
}

char *gen_atrib(Atr alvo, Atr e) {
    if (alvo.tipo->kind == K_ARRAY) {  /* tamanho pelo tipo: alvo pode ser parâmetro ref (ponteiro) */
        return cod_fmt("memcpy(%s, %s, sizeof(%s));\n", alvo.cod, e.cod, c_decl(alvo.tipo, ""));
    }
    return cod_fmt("%s = %s;\n", alvo.cod, e.cod);
}

char *gen_if(Atr c, const char *entao, const char *senao) {
    int fora = novo();
    if (!senao) {
        return cod_fmt("if (%s) goto _L%d;\n%s_L%d: ;\n", nega(c), fora, entao, fora);
    }
    /* else if: o if de dentro já termina num rótulo, que serve de fim para este também */
    int fim = rotulo_final(senao);
    char *rot_fim = "";
    if (!fim) {
        fim = novo();
        rot_fim = cod_fmt("_L%d: ;\n", fim);
    }
    return cod_fmt("if (%s) goto _L%d;\n%sgoto _L%d;\n_L%d: ;\n%s%s",
                   nega(c), fora, entao, fim, fora, senao, rot_fim);
}

char *gen_while(Laco l, Atr c, const char *corpo) {
    return cod_fmt("_L%d: ;\nif (%s) goto _L%d;\n%sgoto _L%d;\n_L%d: ;\n",
                   l.teste, nega(c), l.brk, corpo, l.teste, l.brk);
}

char *gen_for(Laco l, const char *var, Atr ini, Atr fim, const char *corpo) {
    char *decl, *lim = fim.cod;
    if (usa_nome(fim.cod, var)) {
        /* "for (int i := 1 to i)" num escopo de dentro: o i do limite é o de fora, então o
         * limite vai para um temporário antes de declarar o contador. O início também vai, para
         * ser calculado antes do limite, se usa o nome do contador ou se a ordem importa: uma
         * chamada com ref pode mudar o que a outra expressão lê. */
        char *ini_c = ini.cod, *ini_t = "";
        if (usa_nome(ini.cod, var) || chama(ini.cod) || chama(fim.cod)) {
            ini_c = cod_fmt("_t%d", novo());
            ini_t = cod_fmt("int %s = %s;\n", ini_c, ini.cod);
        }
        lim = cod_fmt("_t%d", novo());
        decl = cod_fmt("%sint %s = %s;\nint %s = %s;\n", ini_t, lim, fim.cod, var, ini_c);
    } else {
        decl = gen_decl(&type_int, var, ini);  /* temporário só se o início usa o nome do contador */
        if (!limite_fixo(fim, corpo)) {
            lim = cod_fmt("_t%d", novo());
            decl = cod_fmt("%sint %s = %s;\n", decl, lim, fim.cod);
        }
    }
    /* bloco próprio: dois for seguidos podem declarar o mesmo contador */
    return gen_bloco(cod_fmt("%s"
                             "_L%d: ;\n"
                             "if (%s > %s) goto _L%d;\n"
                             "%s%s"
                             "%s = %s + 1;\n"
                             "goto _L%d;\n"
                             "_L%d: ;\n",
                             decl,
                             l.teste,
                             var, lim, l.brk,
                             corpo, l.cont ? cod_fmt("_L%d: ;\n", l.cont) : "",
                             var, var,
                             l.teste,
                             l.brk));
}

char *gen_sub(const Subprog *sub, const char *corpo) {
    int eh_main = strcmp(sub->name, "main") == 0;
    const char *ret = sub->is_func ? c_tipo(sub->ret) : eh_main ? "int" : "void";
    char *params = "", *copias = "";

    for (Symbol *p = sub->params; p; p = p->next_param) {
        char *d;
        if (p->type->kind == K_ARRAY && !p->is_ref) {
            /* array por valor: o C passa ponteiro, então o corpo trabalha numa cópia local */
            char *orig = cod_fmt("_p_%s", p->name);
            d = c_decl(p->type, orig);
            copias = cod_fmt("%s%s;\nmemcpy(%s, %s, sizeof %s);\n",
                             copias, c_decl(p->type, p->name), p->name, orig, p->name);
        } else if (p->is_ref && p->type->kind != K_ARRAY) {
            d = cod_fmt("%s *%s", c_tipo(p->type), p->name);  /* usado como (*x) no corpo */
        } else {
            d = c_decl(p->type, p->name);  /* escalar por valor ou array ref */
        }
        params = *params ? cod_fmt("%s, %s", params, d) : d;
    }

    char *fim = eh_main && !sub->is_func ? "return 0;\n" : "";
    return renumera(cod_fmt("%s %s(%s) {\n%s}\n\n", ret, sub->name, *params ? params : "void",
                            indenta(cod_fmt("%s%s%s", copias, corpo, fim))));
}

#define PREFIXO_CAMPO "_campo_"

char *gen_campo(const char *base, const char *nome) {
    return cod_fmt("(%s." PREFIXO_CAMPO "%s)", base, nome);
}

char *gen_decl_type(const TypeDesc *t) {
    /* Prefixos evitam colisões dos nomes Lastro com palavras reservadas e macros de C. */
    char *campos = cod_fmt("");
    for (const Field *campo = t->fields; campo; campo = campo->next) {
        char *nome = cod_fmt(PREFIXO_CAMPO "%s", campo->name);
        char *decl = c_decl(campo->type, nome);
        char *anterior = campos;
        campos = cod_fmt("%s%s;\n", anterior, decl);
        free(anterior);
        free(decl);
        free(nome);
    }
    char *corpo = indenta(campos);
    /* struct com nome, declarado antes do corpo: um campo pode ser ponteiro para o próprio tipo */
    const char *nome = c_tipo(t);
    char *res = cod_fmt("typedef struct %s %s;\nstruct %s {\n%s};\n", nome, nome, nome, corpo);
    free(corpo);
    free(campos);
    return res;
}
