#ifndef SHELL_H
#define SHELL_H

#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/sysinfo.h>

#define MAX_LINE 2048
#define MAX_ARGS 64
#define MAX_CMDS 16
#define NUM_SEARCH_THREADS 4

typedef struct {
    char *argv[MAX_ARGS];
    int argc;
    char *input_file;
    char *output_file;
    int append_output; /* 0: sobrescribir (>), 1: añadir al final (>>) */
} Command;

typedef struct {
    Command cmds[MAX_CMDS];
    int num_cmds;
    int background;    /* 1 si termina en '&', 0 en primer plano */
} Pipeline;

/* parser.c */
int parse_line(const char *line, Pipeline *pl);
void free_pipeline(Pipeline *pl);

/* executor.c */
void setup_shell_signals(void);
int execute_pipeline(Pipeline *pl);

/* search_mt.c */
int cmd_buscar_texto(int argc, char **argv);

/* mem_diag.c */
int cmd_mem_status(void);

#endif