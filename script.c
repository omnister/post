#define _POSIX_C_SOURCE 200809L

#include "script.h"
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/types.h>

#define MAXSIGNAL 31	/* biggest signal under linux */

static FILE *rcvfp;
static FILE *sendfp = NULL;
static int sendfd;
static int pid;
int kill(pid_t pid, int sig);

void syserr(char *msg) {
    fprintf(stderr, "ERROR: %s (%s)\n", msg, strerror(errno));
    exit(1);
}

void childsig(int x)
{
    fprintf(stderr,"child caught (%d) %s\n", x, strsignal(x)); 
}

int scriptopen(char* prog, char *arg1, char *arg2)
{
    int pfdout[2], pfdin[2];
    int err=0;

    /*
    if (scriptfeed("reset \n")) {
       printf("running\n");
       return (1);
    } else {
       printf("starting\n");
    }
    */

    do {				/* context for error checking */
	if(pipe(pfdout) == -1) { err++; break; };
	if(pipe(pfdin) == -1)  { err++; break; };
    } while(0); if (err) return(0);

    switch(pid=fork()) {			/* split off into parent-child */
    case -1: /* error */
        syserr("fork");
        break;
    case 0:  /* in child */				
	do {				/* context for error checking */
	    if (close(0) == -1)          {err++; break;};
	    if (dup(pfdout[0]) != 0)     {err++; break;};
	    if (close(1) == -1)          {err++; break;};
	    if (dup(pfdin[1]) != 1)      {err++; break;};
	    if (close(pfdout[0]) == -1)  {err++; break;};
	    if (close(pfdout[1]) == -1)  {err++; break;};
	    if (close(pfdin[0]) == -1)   {err++; break;};
	    if (close(pfdin[1]) == -1)   {err++; break;};

	    execlp(prog, prog, arg1, arg2, NULL); /* thus passes control to child */
	    err++; break;	/* should only get here if execlp fails */

	} while (0); if (err) return(0);
	break;
    }

    /* from here on down we are in parent */
    /* printf("parent: child pid = %d\n", pid); */

    do {				/* context for error checking */
     	if (close(pfdout[0]) == -1)  {err++; break;};
	if (close(pfdin[1]) == -1)   {err++; break;};
	sendfd=pfdout[1];
    } while (0); 
    

    if ((rcvfp=fdopen(pfdin[0],"r")) == NULL) {err++;};
    if ((sendfp=fdopen(pfdout[1], "w")) == NULL) {err++;};

    if (err) return(0);

    return(1);	/* success */
}

void onalarm(int x) 	/* kill child process on alarm */
{
    (void) x;
    fprintf(stderr, "child killed\n");
    kill(pid, SIGQUIT); 
    kill(pid, SIGKILL); 
}

int scriptclose(void) {
    /* return(0); */
    close(sendfd);	        /* send EOF */
    sendfp = NULL;
    return(1);
}

int scriptread(char *buf, int n, unsigned int timeout) {
    int status;

    close(sendfd);	/* send EOF */

    if (timeout != 0) {
	signal(SIGALRM, onalarm); 
	alarm(timeout);
    }

    if (wait(&status) == -1 || (status & 0177) != 0) {
       fprintf(stderr,"killed subprocess\n");
       return(0);
    } else {
       fgets(buf, n, rcvfp);
       kill(pid, SIGKILL); 	/* not interested in more output */
       return(1);
    }
}

int scriptfeed(char *msg) {

    if (sendfp == NULL) {
        return(0);
    }

    if (fprintf(sendfp, "%s",msg) < 0) {
    // if (fwrite(msg, 1, strlen(msg), sendfp) < 0) {
        return(0);
    } else {
	fflush(sendfp);
	return (1);
    }
}
