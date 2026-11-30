#include "shell.h"

typedef struct {
    int thread_id;
    const char *filepath;
    const char *pattern;
    off_t start_offset;
    off_t end_offset;
    int matches_found;
} search_task_t;

/* Mutex global para garantizar exclusión mutua al imprimir en la consola */
static pthread_mutex_t print_mutex = PTHREAD_MUTEX_INITIALIZER;

static void *worker_buscar_texto(void *arg) {
    search_task_t *task = (search_task_t *)arg;
    task->matches_found = 0;

    if (task->start_offset >= task->end_offset) {
        return NULL;
    }

    FILE *fp = fopen(task->filepath, "r");
    if (!fp) {
        return NULL;
    }

    fseeko(fp, task->start_offset, SEEK_SET);

    char line[4096];
    off_t current_pos = task->start_offset;

    while (current_pos < task->end_offset && fgets(line, sizeof(line), fp) != NULL) {
        size_t len = strlen(line);
        current_pos += (off_t)len;

        if (strstr(line, task->pattern) != NULL) {
            task->matches_found++;
            line[strcspn(line, "\r\n")] = '\0';

            /* Sección Crítica: bloqueo con mutex para evitar condiciones de carrera */
            pthread_mutex_lock(&print_mutex);
            printf("[Hilo %d | Byte %lld] %s\n",
                   task->thread_id,
                   (long long)(current_pos - (off_t)len),
                   line);
            fflush(stdout);
            pthread_mutex_unlock(&print_mutex);
        }
    }

    fclose(fp);
    return NULL;
}

static off_t ajustar_al_siguiente_salto(FILE *fp, off_t pos, off_t max_size) {
    if (pos <= 0) return 0;
    if (pos >= max_size) return max_size;

    fseeko(fp, pos, SEEK_SET);
    int c;
    while ((c = fgetc(fp)) != EOF) {
        pos++;
        if (c == '\n') break;
    }
    return pos;
}

int cmd_buscar_texto(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Uso: buscar_texto <patron> <archivo>\n");
        return 1;
    }

    const char *pattern = argv[1];
    const char *filepath = argv[2];

    struct stat st;
    if (stat(filepath, &st) != 0 || !S_ISREG(st.st_mode)) {
        perror("buscar_texto: no se puede acceder al archivo");
        return 1;
    }

    off_t total_size = st.st_size;
    if (total_size == 0) {
        printf("El archivo '%s' está vacío.\n", filepath);
        return 0;
    }

    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        perror("buscar_texto: fopen");
        return 1;
    }

    pthread_t threads[NUM_SEARCH_THREADS];
    search_task_t tasks[NUM_SEARCH_THREADS];
    off_t chunk = total_size / NUM_SEARCH_THREADS;

    off_t prev_end = 0;
    for (int i = 0; i < NUM_SEARCH_THREADS; i++) {
        tasks[i].thread_id = i + 1;
        tasks[i].filepath = filepath;
        tasks[i].pattern = pattern;
        tasks[i].start_offset = prev_end;

        if (i == NUM_SEARCH_THREADS - 1) {
            tasks[i].end_offset = total_size;
        } else {
            off_t raw_end = (i + 1) * chunk;
            tasks[i].end_offset = ajustar_al_siguiente_salto(fp, raw_end, total_size);
        }
        prev_end = tasks[i].end_offset;
    }
    fclose(fp);

    printf("Buscando '%s' en '%s' (%lld bytes) usando %d hilos...\n",
           pattern, filepath, (long long)total_size, NUM_SEARCH_THREADS);

    for (int i = 0; i < NUM_SEARCH_THREADS; i++) {
        if (pthread_create(&threads[i], NULL, worker_buscar_texto, &tasks[i]) != 0) {
            perror("Error creando hilo de búsqueda");
        }
    }

    int total_matches = 0;
    for (int i = 0; i < NUM_SEARCH_THREADS; i++) {
        pthread_join(threads[i], NULL);
        total_matches += tasks[i].matches_found;
    }

    printf("Búsqueda finalizada. Total de coincidencias encontradas: %d\n", total_matches);
    return 0;
}