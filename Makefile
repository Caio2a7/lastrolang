# Makefile do compilador Lastro.
#
# O compilador é construído em três etapas, nesta ordem:
#
#   make parser      bison: src/parser/parser.y -> build/y.tab.c (yyparse) e build/y.tab.h (códigos dos tokens)
#   make lexer       flex:  src/lexer/lexer.l   -> build/lex.yy.c (yylex); usa o y.tab.h, por isso vem depois
#   make compilador  gcc:   y.tab.c + lex.yy.c + src/semantic + src/gen -> build/compilador
#
# "make" sozinho faz as três. Cada etapa só roda de novo se a sua origem mudou.

BUILD   = build
TARGET  = $(BUILD)/compilador
SRCS    = $(wildcard src/semantic/*.c src/gen/*.c)
HDRS    = $(wildcard src/*/*.h)

CC      = gcc
CFLAGS  = -Wall -Isrc -I$(BUILD)
LEX     = lex
# -d gera o y.tab.h, -v gera o y.output (estados e itens), -t liga o trace usado por "compilador -t"
YACC    = yacc -d -v -t
# Compila o C que o Lastro gera: qualquer aviso do gcc vira erro.
CGEN    = $(CC) -Wall -Werror

all: compilador

# ---------------------------------------------------------------- build do compilador

parser: $(BUILD)/y.tab.c
lexer: $(BUILD)/lex.yy.c
compilador: $(TARGET)

# "&:" diz ao make que um único yacc gera os dois arquivos (sem ele, o yacc rodaria duas vezes).
$(BUILD)/y.tab.c $(BUILD)/y.tab.h &: src/parser/parser.y | $(BUILD)
	$(YACC) -o $(BUILD)/y.tab.c $<

$(BUILD)/lex.yy.c: src/lexer/lexer.l $(BUILD)/y.tab.h | $(BUILD)
	$(LEX) -o $@ $<

# Os .h entram como dependência para recompilar quando mudam, mas só os .c vão para o gcc.
$(TARGET): $(BUILD)/y.tab.c $(BUILD)/lex.yy.c $(SRCS) $(HDRS) | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $(filter %.c,$^)

$(BUILD):
	mkdir -p $@

# ---------------------------------------------------------------- uso

# Traduz um programa Lastro para C, compila com o gcc e executa: make run P=programas/05_mdc.txt
run: $(TARGET)
	@test -n "$(P)" || { echo "uso: make run P=programa.txt"; exit 1; }
	./$(TARGET) < $(P) > $(BUILD)/programa.c
	$(CGEN) -o $(BUILD)/programa $(BUILD)/programa.c
	./$(BUILD)/programa

# ---------------------------------------------------------------- testes

# Roda antes os testes em C (test-tabelas e test-tipos) e depois três grupos; o make para no
# primeiro grupo com falha.
#   tests/valido/ e programas/  o compilador aceita e o C gerado passa pelo gcc -Wall -Werror; se
#                               existe X.out, o binário roda com a entrada X.in (ou vazia) e a
#                               saída tem de ser igual a X.out
#   tests/invalido/             o compilador rejeita com a mensagem do comentário "// erro: linha N: ..."
#   tests/semantic/invalido/    o compilador rejeita com pelo menos um "erro semântico"
test: $(TARGET) test-tabelas test-tipos
	@echo "== Válidos e programas =="
	@falhas=0; for f in tests/valido/*.txt programas/*.txt; do \
		b=$${f%.txt}; ent=/dev/null; [ -f $$b.in ] && ent=$$b.in; \
		if ./$(TARGET) < $$f > $(BUILD)/teste.c 2>/dev/null && $(CGEN) -o $(BUILD)/teste $(BUILD)/teste.c && \
		   { [ ! -f $$b.out ] || timeout 10 ./$(BUILD)/teste < $$ent | diff $$b.out - > $(BUILD)/diff; }; \
		then echo "OK      $$f"; \
		else echo "FALHOU  $$f"; [ -s $(BUILD)/diff ] && sed 's/^/        /' $(BUILD)/diff; falhas=$$((falhas+1)); fi; \
		rm -f $(BUILD)/diff; \
	done; echo "$$falhas falha(s)"; echo; [ $$falhas -eq 0 ]
	@echo "== Inválidos (léxicos e sintáticos) =="
	@falhas=0; for f in tests/invalido/*.txt; do \
		esperado=$$(sed -n 's|^// erro: ||p' $$f); \
		saida=$$(./$(TARGET) < $$f 2>&1 >/dev/null); st=$$?; \
		if [ $$st -eq 1 ] && printf '%s\n' "$$saida" | grep -qF "$$esperado"; then echo "OK      $$f"; \
		else echo "FALHOU  $$f (esperado '$$esperado')"; printf '%s\n' "$$saida" | sed 's/^/        /'; falhas=$$((falhas+1)); fi; \
	done; echo "$$falhas falha(s)"; echo; [ $$falhas -eq 0 ]
	@echo "== Inválidos semânticos =="
	@falhas=0; for f in tests/semantic/invalido/*.txt; do \
		if ./$(TARGET) < $$f > /dev/null 2> $(BUILD)/erro; then echo "FALHOU  $$f (aceito)"; falhas=$$((falhas+1)); \
		elif grep -q "erro semântico" $(BUILD)/erro; then echo "OK      $$f"; \
		else echo "FALHOU  $$f (sem erro semântico)"; sed 's/^/        /' $(BUILD)/erro; falhas=$$((falhas+1)); fi; \
	done; echo "$$falhas falha(s)"; [ $$falhas -eq 0 ]

# Parâmetros por valor e ref: executa o programa e compara a saída com os comentários "// saida:".
test-parametros: $(TARGET)
	@falhas=0; for f in tests/parametros/*.txt; do \
		sed -n 's|.*// saida: ||p' $$f > $(BUILD)/esperado; \
		if ./$(TARGET) < $$f > $(BUILD)/param.c 2>/dev/null && \
		   $(CGEN) -o $(BUILD)/param $(BUILD)/param.c && \
		   ./$(BUILD)/param | diff $(BUILD)/esperado -; \
		then echo "OK    $$f"; else echo "FALHA $$f"; falhas=$$((falhas+1)); fi; \
	done; echo "$$falhas falha(s)"; [ $$falhas -eq 0 ]

# Coerções int -> float (critério 3A, issue #26): confere que cada "// cast:" aparece no C gerado,
# compila com gcc -Wall -Werror e compara a saída da execução com os comentários "// saida:".
test-coercoes: $(TARGET)
	@falhas=0; for f in tests/coercoes/*.txt; do \
		sed -n 's|.*// saida: ||p' $$f > $(BUILD)/esperado; \
		sed -n 's|.*// cast: ||p' $$f > $(BUILD)/casts; \
		if ./$(TARGET) < $$f > $(BUILD)/coercao.c 2>/dev/null && \
		   while IFS= read -r c; do grep -qF "$$c" $(BUILD)/coercao.c || exit 1; done < $(BUILD)/casts && \
		   $(CGEN) -o $(BUILD)/coercao $(BUILD)/coercao.c && \
		   ./$(BUILD)/coercao | diff $(BUILD)/esperado -; \
		then echo "OK    $$f"; else echo "FALHA $$f"; falhas=$$((falhas+1)); fi; \
	done; echo "$$falhas falha(s)"; [ $$falhas -eq 0 ]

# Testes em C, sem o parser: tabelas e pilha de escopos, e tipos das expressões.
# As mensagens de erro que aparecem são esperadas; o resultado é a última linha (OK).
test-tabelas: | $(BUILD)
	$(CC) $(CFLAGS) -o $(BUILD)/tabelas_test tests/tabelas_test.c $(SRCS)
	./$(BUILD)/tabelas_test

test-tipos: | $(BUILD)
	$(CC) $(CFLAGS) -o $(BUILD)/tipos_test tests/tipos_test.c $(SRCS)
	./$(BUILD)/tipos_test

# ---------------------------------------------------------------- conflitos (critério 1C, docs/conflitos.md)

# Mostra os conflitos da gramática do compilador (nenhum) e da variante didática (1 shift-reduce).
conflitos: $(BUILD)/y.tab.c $(BUILD)/dangling_else
	@echo "== Gramática do compilador ($(BUILD)/y.output) =="
	@grep -i "conflict" $(BUILD)/y.output || echo "Nenhum conflito reportado."
	@echo "== Variante didática com if sem chaves ($(BUILD)/dangling_else.output) =="
	@grep -i "conflict" $(BUILD)/dangling_else.output

# Gramática mínima com if sem chaves (dangling else), fora do compilador. O aviso do conflito
# é silenciado porque ele é o objetivo; o yacc o resolve com shift.
$(BUILD)/dangling_else: tests/conflitos/dangling_else.y | $(BUILD)
	$(YACC) -Wno-conflicts-sr -o $(BUILD)/dangling_else.tab.c $<
	$(CC) -Wall -o $@ $(BUILD)/dangling_else.tab.c

# Associatividade, precedência, if aninhado, ID seguido de ( ou [ e o dangling else.
test-conflitos: $(TARGET) $(BUILD)/dangling_else
	@sh tests/conflitos/testa.sh

# ---------------------------------------------------------------- relatório

# relatorio/ (LaTeX, modelo SBC) -> RELATORIO.pdf. Compila em build/relatorio para os arquivos
# auxiliares não sujarem relatorio/; o pdflatex roda 3 vezes por causa do bibtex, do sumário e das referências.
TEXDIR   = $(BUILD)/relatorio
TEXENV   = TEXINPUTS=$(CURDIR)/relatorio//: BIBINPUTS=$(CURDIR)/relatorio: BSTINPUTS=$(CURDIR)/relatorio:
PDFLATEX = $(TEXENV) pdflatex -interaction=nonstopmode -halt-on-error $(CURDIR)/relatorio/main.tex >/dev/null

doc: RELATORIO.pdf

RELATORIO.pdf: $(wildcard relatorio/*.tex relatorio/*.sty relatorio/*.bst relatorio/*.bib relatorio/secoes/*.tex)
	@mkdir -p $(TEXDIR)
	@cd $(TEXDIR) && { $(PDFLATEX) && $(TEXENV) bibtex -terse main && $(PDFLATEX) && $(PDFLATEX); } \
		|| { echo "erro no LaTeX: veja $(TEXDIR)/main.log"; exit 1; }
	@cp $(TEXDIR)/main.pdf $@
	@echo "gerado: $@"

clean:
	rm -rf $(BUILD)

.PHONY: all parser lexer compilador run test test-parametros test-coercoes test-tabelas test-tipos conflitos test-conflitos doc clean
