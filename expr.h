#pragma once

#include "symbol.h"

typedef struct Expr Expr;

Expr *node(int op, Symbol *sym, Expr *left, Expr *right);
Expr *literal(double value, int imaginary);
void free_expr(Expr *e);
void define_function(Expr *call, Expr *body);
DATUM *evaluate(Expr *e);
