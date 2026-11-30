#include "shell.h"

/* Manejador asíncrono para recolectar procesos hijos en background y evitar zombis */
static void sigchld_handler(int sig) {
    (void)sig;
    int saved_errno = errno;
    int status;
    while (waitpid(-1, &status, WNOHANG) > 0) {
        /* Proceso hijo en segundo plano finalizado limpiamente */
    }
    errno = saved_errno;
}

void setup_shell_signals(void) {
    /* La shell ignora SIGINT (Ctrl+C); solo los procesos hijos en primer plano lo reciben */
    struct sigaction sa_int;
    memset(&sa_int, 0, sizeof(sa_int));
    sa_int.sa_handler = SIG_IGN;
    sigaction(SIGINT, &sa_int, NULL);

    /* Captura terminación de procesos hijos en segundo plano */
    struct sigaction sa_chld;
    memset(&sa_chld, 0, sizeof(sa_chld));
    sa_chld.sa_handler = sigchld_handler;
    sa_chld.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &sa_chld, NULL);
}

static void mostrar_ayuda(void) {
    printf("\n=== MINI-SO SHELL AVANZADA (Sistemas Operativos) ===\n");
    printf("Comandos internos:\n");
    printf("  cd <directorio>                  -> Cambiar directorio actual\n");
    printf("  buscar_texto <palabra> <archivo> -> Búsqueda paralela multi-hilo con mutex\n");
    printf("  mem_status                       -> Diagnóstico en tiempo real de RAM y Swap\n");
    printf("  help                             -> Mostrar esta ayuda\n");
    printf("  exit                             -> Salir de la shell\n");
    printf("Características soportadas:\n");
    printf("  comando &                        -> Ejecución concurrente en segundo plano\n");
    printf("  cmd1 | cmd2 | cmd3               -> Tuberías (IPC mediante pipes)\n");
    printf("  cmd < entrada.txt > salida.txt   -> Redirección de E/S (soporta >>)\n\n");
}

static int es_comando_interno(const char *cmd) {
    return (strcmp(cmd, "cd") == 0 ||
            strcmp(cmd, "exit") == 0 ||
            strcmp(cmd, "help") == 0 ||
            strcmp(cmd, "buscar_texto") == 0 ||
            strcmp(cmd, "mem_status") == 0);
}

static int ejecutar_interno(Command *cmd) {
    if (strcmp(cmd->argv[0], "exit") == 0) {
        return -1;
    }
    if (strcmp(cmd->argv[0], "cd") == 0) {
        const char *ruta = (cmd->argc > 1) ? cmd->argv[1] : getenv("HOME");
        if (!ruta) ruta = "/";
        if (chdir(ruta) != 0) {
            perror("mini_so: cd");
        }
        return 0;
    }
    if (strcmp(cmd->argv[0], "help") == 0) {
        mostrar_ayuda();
        return 0;
    }
    if (strcmp(cmd->argv[0], "buscar_texto") == 0) {
        return cmd_buscar_texto(cmd->argc, cmd->argv);
    }
    if (strcmp(cmd->argv[0], "mem_status") == 0) {
        return cmd_mem_status();
    }
    return 0;
}

static int aplicar_redirecciones(const Command *cmd) {
    if (cmd->input_file) {
        int fd_in = open(cmd->input_file, O_RDONLY);
        if (fd_in < 0) {
            perror("Error abriendo archivo de entrada");
            return -1;
        }
        if (dup2(fd_in, STDIN_FILENO) < 0) {
            perror("Error en dup2 entrada");
            close(fd_in);
            return -1;
        }
        close(fd_in);
    }

    if (cmd->output_file) {
        int flags = O_WRONLY | O_CREAT | (cmd->append_output ? O_APPEND : O_TRUNC);
        int fd_out = open(cmd->output_file, flags, 0644);
        if (fd_out < 0) {
            perror("Error abriendo archivo de salida");
            return -1;
        }
        if (dup2(fd_out, STDOUT_FILENO) < 0) {
            perror("Error en dup2 salida");
            close(fd_out);
            return -1;
        }
        close(fd_out);
    }
    return 0;
}

int execute_pipeline(Pipeline *pl) {
    if (pl->num_cmds == 0) return 0;

    /* Si es un único comando interno sin redirecciones ni background, se ejecuta directo */
    if (pl->num_cmds == 1 && !pl->background &&
        !pl->cmds[0].input_file && !pl->cmds[0].output_file &&
        es_comando_interno(pl->cmds[0].argv[0])) {
        return ejecutar_interno(&pl->cmds[0]);
    }

    int num_pipes = pl->num_cmds - 1;
    int pipes[MAX_CMDS][2];

    for (int i = 0; i < num_pipes; i++) {
        if (pipe(pipes[i]) < 0) {
            perror("Error creando tubería (pipe)");
            return 1;
        }
    }

    pid_t pids[MAX_CMDS];

    for (int i = 0; i < pl->num_cmds; i++) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("Error en fork()");
            return 1;
        }

        if (pid == 0) {
            /* PROCESO HIJO */
            if (!pl->background) {
                struct sigaction sa_def;
                memset(&sa_def, 0, sizeof(sa_def));
                sa_def.sa_handler = SIG_DFL;
                sigaction(SIGINT, &sa_def, NULL);
            }

            if (i > 0) {
                dup2(pipes[i - 1][0], STDIN_FILENO);
            }
            if (i < num_pipes) {
                dup2(pipes[i][1], STDOUT_FILENO);
            }

            for (int j = 0; j < num_pipes; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            if (aplicar_redirecciones(&pl->cmds[i]) < 0) {
                exit(EXIT_FAILURE);
            }

            if (es_comando_interno(pl->cmds[i].argv[0])) {
                int res = ejecutar_interno(&pl->cmds[i]);
                fflush(stdout);
                exit(res == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
            }

            execvp(pl->cmds[i].argv[0], pl->cmds[i].argv);
            fprintf(stderr, "mini_so: comando no encontrado: %s\n", pl->cmds[i].argv[0]);
            exit(EXIT_FAILURE);
        } else {
            pids[i] = pid;
        }
    }

    /* PROCESO PADRE: cerrar extremos de pipes */
    for (int i = 0; i < num_pipes; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }

    if (pl->background) {
        printf("[Background PID %d] Ejecutándose en segundo plano...\n", pids[pl->num_cmds - 1]);
    } else {
        for (int i = 0; i < pl->num_cmds; i++) {
            int status;
            waitpid(pids[i], &status, 0);
        }
    }

    return 0;
}