#include <stdlib.h>	/* for malloc() */
#include <stdio.h>

#include "post.h"
#include "y.tab.h"
#include "newread.h"

char *emalloc(size_t n);    /* check return from malloc */
static Symbol *symlist = NULL; /* symbol table: linked list */

// find s in table
// return symbols with ((sp->simno == 0) || (sp->simno==simno))
// this allows multiple sims to be installed into table

Symbol *lookup(char *s, int simno)           /* find s in symbol table */
{
    Symbol *sp;

    for (sp=symlist; sp!=(Symbol *)0; sp=sp->next) {
        if (strcmp(sp->name, s)==0) {
	    if ((sp->simno<0) || (sp->simno==simno)) {
		return sp;
	    }
	}
    }
    return NULL;               // not found
}

Symbol *install(char *s, int t, DATUM *d, int simno)      /* install s in symbol table */
{
    Symbol *sp;

    sp = (Symbol *) emalloc(sizeof(Symbol));
    sp->name = emalloc(strlen(s)+1); /* +1 for '\0' */
    strcpy(sp->name, s);
    sp->type = t;
    sp->u.val = d;
    sp->next = symlist; /* put at front of list */
    sp->simno = simno;
    symlist = sp;
    return sp;
}

void symprint()
{
    Symbol *sp;
    size_t lw=0;
    size_t len=0;

    printf("\t");
    for (sp=symlist; sp!=(Symbol *)0; sp=sp->next) {
        if (sp->type == VAR && ((sp->simno<0) || sp->simno==cur_simno())) {
	    len=strlen(sp->name);
	    if ((lw+len+1) > 65) {
	       printf("\n\t");
	       lw=len+1;
	    } else {
	       lw+=(len+1);
	    }
            printf("%s ", sp->name);
	}
    }
    printf("\n");
}

char *emalloc(size_t n)    /* check return from malloc */
{
    char *p;

    p = (char *) malloc(n);
    if (p == 0)
        execerror("out of memory", (char *) 0);
    return p;
}
