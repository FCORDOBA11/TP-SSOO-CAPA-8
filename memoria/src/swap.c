#include "swap.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

t_list* tabla_swap = NULL;
static char* swap_path = NULL;
static size_t swap_size = 0;

bool inicializar_swap (const char* path, int tamanio){
    FILE* swapfile = fopen(path, "wb+");
    if (!swapfile) return false;
    ftruncate(fileno(swapfile), tamanio); // Ajusta el tamaño del archivo
    fclose(swapfile);
    swap_path = strdup(path);
    swap_size = tamanio;
    tabla_swap = list_create(); // Crea la tabla de swap
    return true;
}

void finalizar_swap(void) {
    if (swap_path) free(swap_path);
    if (tabla_swap) {
        list_destroy_and_destroy_elements(tabla_swap, free);
        tabla_swap = NULL;
    }
}

uint32_t buscar_offset_libre (size_t tamanio_pagina){
    uint32_t offset = 0;
    while (offset + tamanio_pagina <= swap_size) {
        bool ocupado = false;
        for (int i = 0; i < list_size(tabla_swap); i++) {
            entrada_swap_t* entrada = list_get(tabla_swap, i);//AVERIGUAR SEMAFORO
            if (entrada->offset == offset) {
                ocupado = true;
                break;
            }
        }
        if (!ocupado) return offset; // Retorna el primer offset libre
        offset += tamanio_pagina; // Incrementa el offset por el tamaño de la página
    }
    return (uint32_t)-1; // No hay espacio libre
}

uint32_t buscar_offset_de_pagina(uint32_t pid, uint32_t pagina){
    for (int i = 0; i < list_size(tabla_swap); i++){
        entrada_swap_t* entrada = list_get(tabla_swap, i);//AVERIGUAR SEMAFORO
        if (entrada->pid == pid && entrada->pagina == pagina) {
            return entrada->offset; // Retorna el offset de la página
        }
    }
    return (uint32_t) -1;
}

bool escribir_pagina_en_swap (uint32_t pid, uint32_t pagina, void* buffer, size_t tamanio_pagina) {
    uint32_t offset = buscar_offset_libre(tamanio_pagina);
    if (offset == (uint32_t)-1) return false;

    FILE* swapfile = fopen(swap_path, "r+b"); 
    if (!swapfile) return false;
    fseek(swapfile, offset, SEEK_SET);
    fwrite(buffer, tamanio_pagina, 1, swapfile);
    fclose(swapfile);

    entrada_swap_t* entrada = malloc(sizeof(entrada_swap_t)); 
    entrada->pid = pid;
    entrada->pagina = pagina;
    entrada->offset = offset;

    list_add(tabla_swap, entrada); //AVERIGUAR SEMAFORO

    return true;
}

bool leer_pagina_de_swap (uint32_t pid, uint32_t pagina, void* buffer, size_t tamanio_pagina) {
    uint32_t offset = buscar_offset_de_pagina(pid, pagina);
    if (offset == (uint32_t)-1) return false;

    FILE* swapfile = fopen(swap_path, "rb");
    if (!swapfile) return false;
    fseek(swapfile, offset, SEEK_SET);
    fread(buffer, tamanio_pagina, 1, swapfile);
    fclose(swapfile);

    return true;
}

void eliminar_paginas_de_proceso_en_swap (uint32_t pid){
    for (int i = 0; i < list_size(tabla_swap); i++) {
        entrada_swap_t* entrada = list_get(tabla_swap, i); //AVERIGUAR SEMAFORO
        if (entrada->pid == pid) {
            list_remove(tabla_swap, i);//AVERIGUAR SEMAFORO
            free (entrada);
        } else {
            i++;
        }
    }
}

/* MODUS OPERANDI
SUSPENCION DE PROCESO
for (int i = 0; i < cantidad_paginas; i++) {
    void* buffer_pagina = obtener_pagina_de_memoria(pid, i); // Tu función para obtener el puntero a la página i del proceso pid
    escribir_pagina_en_swap(pid, i, buffer_pagina, TAM_PAGINA);
} Esto guarda cada página del proceso en el swapfile y registra su ubicación en la estructura administrativa.

RENAUDACION DE PROCESO
for (int i = 0; i < cantidad_paginas; i++) {
    void* buffer_pagina = reservar_espacio_en_memoria(pid, i); // Tu función para reservar espacio para la página i
    leer_pagina_de_swap(pid, i, buffer_pagina, TAM_PAGINA);
} Esto lee cada página del swapfile y la copia a la memoria principal del proceso.

FINALIZACION DE UN PROCESO
eliminar_paginas_de_proceso_en_swap(pid); // Elimina todas las páginas del proceso pid de swap

*/