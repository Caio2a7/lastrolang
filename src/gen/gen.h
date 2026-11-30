#ifndef GEN_H
#define GEN_H

/**
 * @file gen.h
 * @brief Geração do C simplificado: o controle de fluxo vira só "if (c) goto" e rótulos,
 *        sem while, for nem else. Todas as funções devolvem texto C em memória nova.
 */

#include "semantic/semantico.h"

/* Includes e os embutidos ler/escrever, emitidos antes de tudo. */
extern const char *gen_prologo;

/* Rótulos do laço mais interno: teste é o do início, brk o destino do break e cont o do
 * continue (no while é o teste; no for é 0 até o primeiro continue pedir um). */
typedef struct { int teste, brk, cont; } Laco;

/* Abre um laço com rótulos novos; chamado antes do corpo, para o break enxergá-los. */
void laco_abre(int eh_for);

/* Rótulo do continue de l, criado na primeira vez que é pedido. */
int laco_cont(Laco *l);

/* Laço mais interno, ou NULL fora de laço. */
Laco *laco_topo(void);

void laco_fecha(void);

/* Tipo C de um tipo Lastro: bool vira int. */
const char *c_tipo(const TypeDesc *t);

/* Declaração C sem ';': "int x", "int v[10]" ou "int m[2][3]". */
char *c_decl(const TypeDesc *t, const char *nome);

/* "{\n" + cmds indentados + "}\n". */
char *gen_bloco(const char *cmds);

/* int x = e;  arrays copiam com memcpy. Se e usa o nome x (o x de fora, em Lastro), e é
 * calculado antes num temporário, porque em C o x novo já valeria dentro de e. */
char *gen_decl(const TypeDesc *t, const char *nome, Atr e);

/* int[n][m] v := [e; n, m]: laços aninhados de preenchimento com goto, um por tamanho (k).
 * e só vai para temporário quando chama função ou usa o nome v. */
char *gen_decl_preenche(const TypeDesc *t, const char *nome, Atr e, int k);

char *gen_decl_registro(TypeDesc *t, const char *nome, const Arg *valores, int linha);

char *gen_atrib(Atr alvo, Atr e);

/* if/else; senao é NULL quando não há else. */
char *gen_if(Atr c, const char *entao, const char *senao);

char *gen_while(Laco l, Atr c, const char *corpo);

/* for (int var := ini to fim), inclusivo, com o valor de fim da entrada no laço. Se fim pode
 * mudar no corpo, vai para um temporário calculado uma vez; senão fica direto no teste e é
 * recalculado a cada volta, sempre com o mesmo valor (veja limite_fixo). */
char *gen_for(Laco l, const char *var, Atr ini, Atr fim, const char *corpo);

/* Cabeçalho e corpo de um subprograma; main vira int main(void). Rótulos e temporários são
 * renumerados a partir de 1 em cada subprograma. */
char *gen_sub(const Subprog *sub, const char *corpo);

char *gen_decl_type(const TypeDesc *t);

char *gen_campo(const char *base, const char *nome);

#endif
