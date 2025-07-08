#include "memoria_usuario.h"
#include "memoria.h"
#include "swap.h"
#include "metricas.h"
#include "tablas.h"
#include <time.h>

//Calcula la cantidad de bits necesarios para representar un numero
int bits_necesarios(int x){
    int bits = 0;
    x--;
    while(x > 0) {
        bits++;
        x >>= 1;
    }
    return bits;
}

//Traduce una direccion logica a un marco y desplazamiento fisico usando paginacion multinivel
int traducir_direccion_logica(proceso_mem* proc, uint32_t direccion_logica, int* marco, int* desplazamiento, t_log* logger){
    int bits_por_nivel = bits_necesarios(ENTRADAS_POR_TABLA);
    int bits_desplazamiento = bits_necesarios(TAM_PAGINA);
    int offset = direccion_logica & ((1 << bits_desplazamiento) - 1);
    *desplazamiento = offset;

    int indices[CANTIDAD_NIVELES];
    uint32_t temp = direccion_logica >> bits_desplazamiento;
    for(int i = CANTIDAD_NIVELES - 1; i >= 0; i--) {
        indices[i] = temp & ((1 << bits_por_nivel) - 1);
        temp >>= bits_por_nivel;
    }

    //Recorrer las tablas multinivel
    tabla_nivel* tabla_actual = proc->tabla_principal;
    for(int nivel = 0; nivel < CANTIDAD_NIVELES - 1; nivel++){
        if (!tabla_actual || list_size(tabla_actual->tablas_nivel) <= indices[nivel]){
            log_error(logger, "Error al acceder a la tabla de nivel %d para PID %d", nivel, proc->pid);
            return -1;
        }
        tabla_paginas* tabla_pag = list_get(tabla_actual->tablas_nivel, indices[nivel]);
        tabla_actual = (tabla_nivel*) tabla_pag;
        inc_accesos_tablas(proc->metricas);
        usleep(RETARDO_MEMORIA * 1000);
    }

    tabla_paginas* tabla_final = (tabla_paginas*) tabla_actual;
    int idx_final = indices[CANTIDAD_NIVELES - 1];
    if(!tabla_final || list_size(tabla_final->entradas) <= idx_final){
        log_error(logger, "Tabla de paginas final nula o indice fuera de rango para PID %d", proc->pid);
        return -1;
    }
    entrada_tabla_pag* entrada = list_get(tabla_final->entradas, idx_final);
    if(!entrada || !entrada->presente){
        log_error(logger, "Entrada de tabla de paginas no presente o nula para PID %d, indice %d", proc->pid, idx_final);
        return -1;
    }

    *marco = entrada->frame;
    inc_accesos_tablas(proc->metricas);
    usleep(RETARDO_MEMORIA * 1000);
    log_info(logger, "## PID: %d - Direccion logica %d traducida a marco %d, desplazamiento %d", 
            proc->pid, direccion_logica, *marco, *desplazamiento);
    return 0;
}

//Buscar un proceso en la lista global por su PID
proceso_mem* buscar_proceso_por_pid(int pid) {
    for (int i = 0; i < list_size(lista_procesos); i++) {
        proceso_mem* p = list_get(lista_procesos, i);
        if (p->pid == pid) return p;
    }
    return NULL;
}

//Atiende un pedido de lectura de memoria de usuario
void manejo_leer_memoria(int socket_cliente, t_log* logger){
    int pid;
    uint32_t direccion_logica;
    int tamanio;
    recv(socket_cliente, &pid, sizeof(int), 0);
    recv(socket_cliente, &direccion_logica, sizeof(uint32_t), 0);
    recv(socket_cliente, &tamanio, sizeof(int), 0);

    proceso_mem* proc = buscar_proceso_por_pid(pid);
    if(!proc){
        int fail = -1;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "No se encontro el proceso PID %d para leer memoria", pid);
        return;
    }

    int marco, desplazamiento;
    if(traducir_direccion_logica(proc, direccion_logica, &marco, &desplazamiento, logger) < 0){
        int fail = -2;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Error al traducir direccion logica %d para PID %d", direccion_logica, pid);
        return;
    
    }
    if(tamanio <= 0 || tamanio > TAM_PAGINA){
        int fail = -3;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Tamanio de acceso invalido para PID %d: %d", proc->pid, tamanio);
        return;
    }
    if(desplazamiento + tamanio > TAM_PAGINA){
        int fail = -4;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Lectura fuera de los limites de la pagina para PID %d", proc->pid);
        return; 
    }

    if(desplazamiento == 0 && tamanio == TAM_PAGINA){
        log_info(logger, "Lectura de pagina completa solicitada para PID %d, marco %d", pid, marco);
    }

    char buffer[tamanio];
    void* origen = espacio_usuario + (marco * TAM_PAGINA) + desplazamiento;
    memcpy(buffer, origen, tamanio);
    send(socket_cliente, buffer, tamanio, 0);
    
    int ok = 0;
    send(socket_cliente, &ok, sizeof(int), 0);

    inc_lecturas_memoria(proc->metricas);
    log_info(logger, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d", pid, marco * TAM_PAGINA + desplazamiento, tamanio);

}

//Atiende un pedido de escritura de memoria de usuario
void manejo_escribir_memoria(int socket_cliente, t_log* logger){
    int pid;
    uint32_t direccion_logica;
    int tamanio;
    recv(socket_cliente, &pid, sizeof(int), 0);
    recv(socket_cliente, &direccion_logica, sizeof(uint32_t), 0);
    recv(socket_cliente, &tamanio, sizeof(int), 0);

    proceso_mem* proc = buscar_proceso_por_pid(pid);
    if(!proc){
        int fail = -1;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "No se encontro el proceso PID %d para escribir memoria", pid);
        return;
    }

    int marco, desplazamiento;
    if(traducir_direccion_logica(proc, direccion_logica, &marco, &desplazamiento, logger) < 0){
        int fail = -2;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Error al traducir direccion logica %d para PID %d", direccion_logica, pid);
        return;
    }
    if(tamanio <= 0 || tamanio > TAM_PAGINA){
        int fail = -3;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Tamanio de acceso invalido para PID %d: %d", proc->pid, tamanio);
        return;
    }
    if(desplazamiento + tamanio > TAM_PAGINA){
        int fail = -4;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Escritura fuera de los limites de la pagina para PID %d", proc->pid);
        return; 
    }

    if(desplazamiento == 0 && tamanio == TAM_PAGINA){
        log_info(logger, "Escritura de pagina completa solicitada para PID %d, marco %d", pid, marco);
    }

    char buffer[tamanio];
    int bytes_recibidos = recv(socket_cliente, buffer, tamanio, 0);
    if (bytes_recibidos != tamanio) {
        int fail = -5;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "No se recibieron todos los bytes para PID %d", proc->pid);
        return;
    }

    void* destino = espacio_usuario + (marco * TAM_PAGINA) + desplazamiento;
    memcpy(destino, buffer, tamanio);
    int ok = 0;
    send(socket_cliente, &ok, sizeof(int), 0);

    inc_escrituras_memoria(proc->metricas);
    log_info(logger, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d", 
            pid, marco * TAM_PAGINA + desplazamiento, tamanio);
}

//Atiende un pedido de memory dump para un proceso
void manejo_memory_dump(int socket_cliente, t_log* logger){
    int pid;
    recv(socket_cliente, &pid, sizeof(int), 0);

    proceso_mem* proc = buscar_proceso_por_pid(pid);
    if(!proc){
        int fail = -1;
        send (socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "No se encontro el proceso PID %d para realizar memory dump", pid);
        return;
    }
    
    int cantidad_paginas = 1;
    for (int i = 0; i < CANTIDAD_NIVELES; i++){
        cantidad_paginas *= ENTRADAS_POR_TABLA;
    }

    time_t now = time(NULL);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y%m%d%H%M%S", localtime(&now));
    char filename [256];
    snprintf(filename, sizeof(filename), "%s/memory_dump_%d_%s.bin", DUMP_PATH, pid, timestamp);

    mkdir(DUMP_PATH, 0777);
    FILE * dump = fopen(filename, "wb");
    if(!dump){
        int fail = -2;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "No se pudo crear el archivo dump para PID %d", pid);
        return;
    }

    for (int i = 0; i < cantidad_paginas; i++){
        int marco = proc->marcos_asignados[i];
        if(marco >=0){
            void* origen = espacio_usuario + (marco * TAM_PAGINA);
            fwrite(origen, 1, TAM_PAGINA, dump);
        } else {
            char vacio[TAM_PAGINA];
            memset(vacio, 0, TAM_PAGINA);
            fwrite(vacio, 1, TAM_PAGINA, dump);
        }
    }

    fclose(dump);
    int ok = 0;
    send(socket_cliente, &ok, sizeof(int), 0);
    log_info(logger, "## PID: %d - Memory Dump solicitado", pid);

}
