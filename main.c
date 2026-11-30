#include "shell.h"

int main(void) {
    char line[MAX_LINE];
    char cwd[1024];
    Pipeline pl;

    setup_shell_signals();

    printf("Mini-SO Shell v1.0 — Ingeniería de Sistemas (Uniamazonia II-2026)\n");
    printf("Escriba 'help' para ver los comandos disponibles o 'exit' para salir.\n");

    while (1) {
        if (getcwd(cwd, sizeof(cwd)) != NULL) {
            printf("\033[1;32mmini-so\033[0m:\033[1;34m%s\033[0m$ ", cwd);
        } else {
            printf("mini-so$ ");
        }
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            printf("\n");
            break; /* Ctrl+D (EOF) */
        }

        int n = parse_line(line, &pl);
        if (n < 0) {
            fprintf(stderr, "Error asignando memoria para el comando.\n");
            continue;
        }
        if (n == 0) {
            free_pipeline(&pl);
            continue;
        }

        int status = execute_pipeline(&pl);
        free_pipeline(&pl);

        if (status == -1) {
            break; /* Comando 'exit' */
        }
    }

    printf("Saliendo de Mini-SO...\n");
    return EXIT_SUCCESS;
}