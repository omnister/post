/* Expressions used by the calculator and by saved function definitions. */
#include <stdlib.h>
#include <stdarg.h>
#include "post.h"
#include "y.tab.h"
#include "newread.h"
#include "expr.h"

struct Expr {
    int op;
    Symbol *sym;
    double value;
    Expr *left, *right;
};

struct Function {
    Symbol *first, *second;
    Expr *body;
};

/* Arguments are local to one call. Never overwrite a waveform or a
 * variable in the symbol table while evaluating a function. */
struct Call {
    struct Function *fn;
    DATUM *first, *second;
    struct Call *caller;
};

struct Error {
    char *message, *name;
};

Expr *node(int op, Symbol *sym, Expr *left, Expr *right)
{
    Expr *e = (Expr *)emalloc(sizeof(*e));
    *e = (Expr){op, sym, 0, left, right};
    return e;
}

Expr *literal(double value, int imaginary)
{
    Expr *e = node(imaginary ? I : NUMBER, NULL, NULL, NULL);
    e->value = value;
    return e;
}

void free_expr(Expr *e)
{
    if (e) {
	free_expr(e->left);
	free_expr(e->right);
	free(e);
    }
}

static Symbol *parameter(Expr *e)
{
    return e && e->op == VAR && !e->left ? e->sym : NULL;
}

void define_function(Expr *call, Expr *body)
{
    Symbol *s = call->sym;
    Symbol *first = parameter(call->left);
    Symbol *second = parameter(call->right);
    char *error = NULL;

    if (s->type == VAR)
	error = "cannot redefine variable as function";
    else if (!first || (call->right && !second) || first == second)
	error = "expected distinct parameter names for";
    free_expr(call);
    if (error) {
	free_expr(body);
	execerror(error, s->name);
    }

    if (s->type == FUNCTION) {
	free_expr(s->u.defn->body);
    } else {
	free_dat(s->u.val);
	s->type = FUNCTION;
	s->simno = -1;	/* available in all simulations, like built-ins */
	s->u.defn = (struct Function *)emalloc(sizeof(*s->u.defn));
    }
    *s->u.defn = (struct Function){first, second, body};
}

/* Keep plot labels in terms of the call, not the expanded function. */
#ifdef __GNUC__
__attribute__((format(printf, 2, 3)))
#endif
static void label(DATUM *d, const char *format, ...)
{
    va_list args;
    int n;

    if (!d) return;
    va_start(args, format);
    n = vsnprintf(NULL, 0, format, args);
    va_end(args);
    if (n < 0) return;
    char *text = emalloc((size_t)n + 1);
    va_start(args, format);
    vsnprintf(text, (size_t)n + 1, format, args);
    va_end(args);
    free(d->def);
    d->def = text;
}

static DATUM *eval_expr(Expr *e, struct Call *call, struct Error *err);

static DATUM *invoke(Symbol *s, DATUM *a, DATUM *b, struct Call *call,
		     struct Error *err)
{
    DATUM *result;
    if (s->type == BLTIN) {
	result = s->u.ptr(a, b);
    } else {
	struct Function *fn = s->u.defn;
	if ((fn->second != NULL) != (b != NULL)) {
	    *err = (struct Error){"wrong number of arguments to", s->name};
	    return NULL;
	}
	for (struct Call *p = call; p; p = p->caller) {
	    if (p->fn == fn) {
		*err = (struct Error){"recursive call to", s->name};
		return NULL;
	    }
	}
	struct Call frame = {fn, a, b, call};
	result = eval_expr(fn->body, &frame, err);
    }
    if (!call) {
	if (b)
	    label(result, "%s(%s,%s)", s->name, a->def, b->def);
	else
	    label(result, "%s(%s)", s->name, a->def);
    }
    return result;
}

static DATUM *variable(Symbol *s, DATUM *a, DATUM *b, struct Call *call,
		       struct Error *err)
{
    DATUM *value = NULL, *result;
    if (call && s == call->fn->first)
	value = call->first;
    else if (call && s == call->fn->second)
	value = call->second;
    else {
	/* A script may have been read before loading the current rawfile. */
	Symbol *current = call ? lookup(s->name, cur_simno()) : s;
	if (current && current->type == FUNCTION) {
	    if (a) return invoke(current, a, b, call, err);
	    *err = (struct Error){"missing arguments to", s->name};
	    return NULL;
	}
	if (current && current->type == VAR)
	    value = current->u.val;
    }
    if (!a) {
	/* Unassigned variables start at zero. */
	result = value ? dup_dat(value) : new_dat(0, 0);
	if (!call) label(result, "%s", s->name);
    } else if (!value || b) {
	*err = (struct Error){value ? "expected one argument to" :
				     "undefined function", s->name};
	return NULL;
    } else {
	result = interp(value, a);
	if (!call) label(result, "%s(%g)", s->name, a->re);
    }
    return result;
}

static DATUM *eval_expr(Expr *e, struct Call *call, struct Error *err)
{
    static const BINOP op[] = {
	['+'] = ADD, ['-'] = SUB, ['*'] = MULT, ['/'] = DIV, ['^'] = POW
    };
    DATUM *a = NULL, *b = NULL, *result = NULL;
    if (e->left && !(a = eval_expr(e->left, call, err)))
	return NULL;
    if (e->right && !(b = eval_expr(e->right, call, err))) {
	if (a) free_dat(a);
	return NULL;
    }

    switch (e->op) {
    case NUMBER:
	result = new_dat(e->value, 0);
	if (!call) label(result, "%g", e->value);
	break;
    case I:
	result = new_dat(0, e->value);
	if (!call) label(result, "%gI", e->value);
	break;
    case VAR:
	result = variable(e->sym, a, b, call, err);
	break;
    case BLTIN:
	result = invoke(e->sym, a, b, call, err);
	break;
    case ',':
	b->iv = a->re;
	free_dat(a);
	return b;
    case ';':
	return link_dat(a, b);
    case '(':
	if (!call) label(a, "(%s)", a->def);
	return a;
    case UNARYPLUS:
	return b;
    case UNARYMINUS:
	a = new_dat(0, 0);
	result = binary(SUB, a, b);
	if (!call) label(result, "-%s", b->def);
	break;
    case '+': case '-': case '*': case '/': case '^':
	if (e->op == '/' && b->re == 0 && b->im == 0) {
	    *err = (struct Error){"division by zero", ""};
	} else {
	    result = binary(op[e->op], a, b);
	    if (!call) label(result, "%s%c%s", a->def, e->op, b->def);
	}
	break;
    }
    if (a) free_dat(a);
    if (b) free_dat(b);
    return result;
}

DATUM *evaluate(Expr *e)
{
    struct Error err = {0};
    DATUM *result = eval_expr(e, NULL, &err);
    free_expr(e);
    if (err.message)
	execerror(err.message, err.name);
    return result;
}
