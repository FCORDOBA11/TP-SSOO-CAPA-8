#include "memoria_usuario.h"
#include "memoria.h"
#include "swap.h"
#include "metricas.h"
#include "tablas.h"
#include <time.h>
#include <sys/stat.h>

//Buscar un proceso en la lista global por su PID
proceso_mem* buscar_proceso_por_pid(int pid) {
    for (int i = 0; i < list_size(lista_procesos); i++) {
        proceso_mem* p = list_get(lista_procesos, i);
        if (p->pid == pid) return p;
    }
    return NULL;
}

//Atiende un pedido de lectura de memoria de usuario, devuelve un buffer con lo leido
void manejo_leer_memoria(int socket_cliente, t_log* logger, t_paquete* paquete){
    int pid;
    uint32_t direccion_fisica;
    int tamanio;

    int offset = 0;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);
    memcpy(&direccion_fisica, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&tamanio, paquete->buffer->stream + offset, sizeof(int));

    proceso_mem* proc = buscar_proceso_por_pid(pid);
    if(!proc){
        int fail = -1;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "No se encontro el proceso PID %d para leer memoria", pid);
        return;
    }
    if(tamanio <= 0){
        int fail = -2;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Tamanio de acceso invalido para PID %d: %d", proc->pid, tamanio);
        return;
    }
    if(direccion_fisica + tamanio > TAM_MEMORIA){
        int fail = -3;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Lectura fuera de los limites de la memoria para PID %d", proc->pid);
        return; 
    }

    char buffer[tamanio];
    void* origen = espacio_usuario + direccion_fisica;
    memcpy(buffer, origen, tamanio);
    t_paquete* paqueteEnviado = crear_paquete(READ);

    agregar_a_paquete(paqueteEnviado, &tamanio, sizeof(int));
    agregar_a_paquete(paqueteEnviado, &buffer, tamanio);
    
    enviar_paquete(paqueteEnviado, socket_cliente);
    eliminar_paquete(paqueteEnviado);

    int ok = 0;
    send(socket_cliente, &ok, sizeof(int), 0);

    inc_lecturas_memoria(proc->metricas);
    log_info(logger, "## PID: %d - Lectura - Dir. Física: %d - Tamaño: %d", pid, direccion_fisica, tamanio);

}

//Atiende un pedido de escritura de memoria de usuario, devuelve un 
void manejo_escribir_memoria(int socket_cliente, t_log* logger, t_paquete* paquete){
    int pid;
    uint32_t direccion_fisica;
    int tamanio;

    int offset = 0;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);
    memcpy(&direccion_fisica, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(&tamanio, paquete->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);
    
    proceso_mem* proc = buscar_proceso_por_pid(pid);
    if(!proc){
        int fail = -1;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "No se encontro el proceso PID %d para escribir memoria", pid);
        return;
    }

    if(tamanio <= 0){
        int fail = -2;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Tamanio de acceso invalido para PID %d: %d", proc->pid, tamanio);
        return;
    }
    if(direccion_fisica + tamanio > TAM_MEMORIA){
        int fail = -3;
        send(socket_cliente, &fail, sizeof(int), 0);
        log_error(logger, "Escritura fuera de los limites de la memoria para PID %d", proc->pid);
        return; 
    }

    char buffer[tamanio];
    memcpy(buffer, paquete->buffer->stream + offset, tamanio);

    void* destino = espacio_usuario + direccion_fisica;
    memcpy(destino, buffer, tamanio);
    int ok = 0;
    send(socket_cliente, &ok, sizeof(int), 0);

    inc_escrituras_memoria(proc->metricas);
    log_info(logger, "## PID: %d - Escritura - Dir. Física: %d - Tamaño: %d", 
            pid, direccion_fisica, tamanio);
}

//Atiende un pedido de memory dump para un proceso
void manejo_memory_dump(int socket_cliente, t_log* logger, t_paquete* paquete){
    int pid;
    
    int offset = 0;
    memcpy(&pid, paquete->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);
    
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
