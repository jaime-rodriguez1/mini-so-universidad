#include "shell.h"

static unsigned long extraer_valor_kb(const char *contenido, const char *clave) {
    const char *pos = strstr(contenido, clave);
    if (!pos) return 0;
    pos += strlen(clave);
    unsigned long valor = 0;
    if (sscanf(pos, "%lu", &valor) != 1) return 0;
    return valor;
}

int cmd_mem_status(void) {
    /* Lectura directa del pseudo-sistema de archivos del kernel (/proc/meminfo) */
    int fd = open("/proc/meminfo", O_RDONLY);
    if (fd < 0) {
        perror("mem_status: error abriendo /proc/meminfo");
        return 1;
    }

    char buffer[8192];
    ssize_t bytes = read(fd, buffer, sizeof(buffer) - 1);
    close(fd);

    if (bytes <= 0) {
        perror("mem_status: error leyendo /proc/meminfo");
        return 1;
    }
    buffer[bytes] = '\0';

    unsigned long mem_total_kb     = extraer_valor_kb(buffer, "MemTotal:");
    unsigned long mem_free_kb      = extraer_valor_kb(buffer, "MemFree:");
    unsigned long mem_avail_kb     = extraer_valor_kb(buffer, "MemAvailable:");
    unsigned long buffers_kb       = extraer_valor_kb(buffer, "Buffers:");
    unsigned long cached_kb        = extraer_valor_kb(buffer, "Cached:");
    unsigned long swap_total_kb    = extraer_valor_kb(buffer, "SwapTotal:");
    unsigned long swap_free_kb     = extraer_valor_kb(buffer, "SwapFree:");
    unsigned long committed_as_kb  = extraer_valor_kb(buffer, "Committed_AS:");

    /* Llamada al sistema sysinfo() para estado global del kernel */
    struct sysinfo si;
    if (sysinfo(&si) != 0) {
        perror("mem_status: sysinfo");
        return 1;
    }

    double mem_total_mb = mem_total_kb / 1024.0;
    double mem_avail_mb = mem_avail_kb / 1024.0;
    double mem_free_mb  = mem_free_kb / 1024.0;
    double mem_used_mb  = mem_total_mb - mem_avail_mb;
    double pct_ram      = (mem_total_mb > 0) ? (mem_used_mb / mem_total_mb) * 100.0 : 0.0;

    double swap_total_mb = swap_total_kb / 1024.0;
    double swap_free_mb  = swap_free_kb / 1024.0;
    double swap_used_mb  = swap_total_mb - swap_free_mb;
    double pct_swap      = (swap_total_mb > 0) ? (swap_used_mb / swap_total_mb) * 100.0 : 0.0;

    printf("\n================ DIAGNÓSTICO DE MEMORIA (MINI-SO) ================\n");
    printf("[Memoria Física (RAM)]\n");
    printf("  Total instalada    : %10.2f MB\n", mem_total_mb);
    printf("  Disponible real    : %10.2f MB\n", mem_avail_mb);
    printf("  Libre sin asignar  : %10.2f MB\n", mem_free_mb);
    printf("  En uso activo      : %10.2f MB (%.1f%%)\n", mem_used_mb, pct_ram);
    printf("  Buffers / Caché    : %10.2f MB / %.2f MB\n", buffers_kb / 1024.0, cached_kb / 1024.0);

    printf("\n[Memoria Virtual (Swap y Asignación)]\n");
    printf("  Swap Total         : %10.2f MB\n", swap_total_mb);
    printf("  Swap Libre         : %10.2f MB\n", swap_free_mb);
    printf("  Swap Usada         : %10.2f MB (%.1f%%)\n", swap_used_mb, pct_swap);
    printf("  Memoria Comprometida (Committed_AS): %.2f MB\n", committed_as_kb / 1024.0);

    printf("\n[Estado de Asignación del Kernel]\n");
    printf("  Procesos activos   : %hu\n", si.procs);
    printf("  Unidad de memoria  : %u bytes\n", si.mem_unit);
    printf("  Estado general     : %s\n", pct_ram < 85.0 ? "OPTIMO" : "CARGA ALTA");
    printf("==================================================================\n\n");

    return 0;
}