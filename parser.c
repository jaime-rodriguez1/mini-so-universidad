#include "shell.h"

static char *trim_whitespace(char *str) {
    while (isspace((unsigned char)*str)) str++;
    if (*str == 0) return str;
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
    return str;
}

int parse_line(const char *line, Pipeline *pl) {
    memset(pl, 0, sizeof(Pipeline));

    char *buf = strdup(line);
    if (!buf) return -1;

    char *trimmed = trim_whitespace(buf);
    if (strlen(trimmed) == 0) {
        free(buf);
        return 0;
    }

    /* Detectar ejecución en segundo plano (&) */
    size_t len = strlen(trimmed);
    if (trimmed[len - 1] == '&') {
        pl->background = 1;
        trimmed[len - 1] = '\0';
        trimmed = trim_whitespace(trimmed);
    }

    /* Separar segmentos por tuberías (|) */
    char *saveptr_pipe = NULL;
    char *segment = strtok_r(trimmed, "|", &saveptr_pipe);

    while (segment != NULL && pl->num_cmds < MAX_CMDS) {
        Command *cmd = &pl->cmds[pl->num_cmds];
        char *seg_clean = trim_whitespace(segment);

        char *saveptr_tok = NULL;
        char *tok = strtok_r(seg_clean, " \t\r\n", &saveptr_tok);

        while (tok != NULL && cmd->argc < MAX_ARGS - 1) {
            if (strcmp(tok, "<") == 0) {
                tok = strtok_r(NULL, " \t\r\n", &saveptr_tok);
                if (tok) cmd->input_file = strdup(tok);
            } else if (strcmp(tok, ">") == 0) {
                tok = strtok_r(NULL, " \t\r\n", &saveptr_tok);
                if (tok) {
                    cmd->output_file = strdup(tok);
                    cmd->append_output = 0;
                }
            } else if (strcmp(tok, ">>") == 0) {
                tok = strtok_r(NULL, " \t\r\n", &saveptr_tok);
                if (tok) {
                    cmd->output_file = strdup(tok);
                    cmd->append_output = 1;
                }
            } else {
                cmd->argv[cmd->argc++] = strdup(tok);
            }
            tok = strtok_r(NULL, " \t\r\n", &saveptr_tok);
        }

        cmd->argv[cmd->argc] = NULL;
        if (cmd->argc > 0) {
            pl->num_cmds++;
        }
        segment = strtok_r(NULL, "|", &saveptr_pipe);
    }

    free(buf);
    return pl->num_cmds;
}

void free_pipeline(Pipeline *pl) {
    for (int i = 0; i < pl->num_cmds; i++) {
        for (int j = 0; j < pl->cmds[i].argc; j++) {
            free(pl->cmds[i].argv[j]);
        }
        free(pl->cmds[i].input_file);
        free(pl->cmds[i].output_file);
    }
}