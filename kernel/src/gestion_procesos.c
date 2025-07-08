#include "./include/estructuras.h"
#include <stdlib.h>
#include <stdio.h>
#include <kernel.h>
#include "../../utils/src/utils/manejo_pcb.h"

int pid_actual = 0;

pcb_t* crear_pcb(int tamanio) {
    pcb_t* nuevo_proceso = malloc(sizeof(pcb_t));
    nuevo_proceso->pid = pid_actual++;
    nuevo_proceso->estado = NEW;
    nuevo_proceso->pc =0;
    memset(nuevo_proceso->me, 0, sizeof(nuevo_proceso->me));
    memset(nuevo_proceso->mt, 0, sizeof(nuevo_proceso->mt));
    for(int i=1;i<7;i++){
        nuevo_proceso->mt[i]=temporal_create();
        temporal_stop(nuevo_proceso->mt[i]);
    }
    nuevo_proceso->mt[NEW]=temporal_create();
    nuevo_proceso->tamanio = tamanio;
    nuevo_proceso->estimacion = ESTIMACION_INICIAL;
    return nuevo_proceso;
}


char* estado_proceso_a_string(estado_proceso estado) {
    switch (estado) {
        case NEW: return "NEW";
        case READY: return "READY";
        case BLOCKED: return "BLOCKED";
        case EXEC: return "EXEC";
        case SUSP_BLOKED: return "SUSP_BLOKED";
        case SUSP_READY: return "SUSP_READY";
        case EXIT: return "EXIT";
        default: return "DESCONOCIDO";
    }
}

void cambiar_estado(pcb_t* pcb, estado_proceso nuevo_estado) {
    log_info(kernel_log, "## (%d) Pasa del estado %s al estado %s",
            pcb->pid,
            estado_proceso_a_string(pcb->estado),
            estado_proceso_a_string(nuevo_estado));
    pcb->estado = nuevo_estado;
    pcb->me[nuevo_estado]++;
    temporal_stop(pcb->mt[pcb->estado]);
    temporal_resume(pcb->mt[nuevo_estado]);
      // Encolar en la nueva cola
    switch (nuevo_estado) {
        case NEW:
            pthread_mutex_lock(&mutex_cola_new);
            list_add(cola_new, pcb);
            pthread_mutex_unlock(&mutex_cola_new);
            break;

        case READY:
            pthread_mutex_lock(&mutex_cola_ready);
            list_add(cola_ready, pcb);
            pthread_mutex_unlock(&mutex_cola_ready);
            
            break;

        case BLOCKED:
            pthread_mutex_lock(&mutex_cola_blocked);
            list_add(cola_blocked, pcb);
            pthread_mutex_unlock(&mutex_cola_blocked);
            break;

        case SUSP_READY:
            pthread_mutex_lock(&mutex_cola_susp_ready);
            list_add(cola_susp_ready, pcb);  
            pthread_mutex_unlock(&mutex_cola_susp_ready);
            break;           
        
        case SUSP_BLOKED:
            pthread_mutex_lock(&mutex_cola_susp_blocked);
            list_add(cola_susp_blocked, pcb);
            pthread_mutex_unlock(&mutex_cola_susp_blocked);
            break;
        case EXIT:
            pthread_mutex_lock(&mutex_cola_exit);
            list_add(cola_exit, pcb);
            pthread_mutex_unlock(&mutex_cola_exit);
            break;

        case EXEC:
            // No se encola en EXEC porque se está ejecutando, se gestiona por CPU
            break;
    }
    

}

bool finalizar_proceso(int pid) {
    // Crear conexión efímera a Memoria
    int socket_memoria = crear_conexion(kernel_log ,IP_MEMORIA, PUERTO_MEMORIA);
    if (socket_memoria == -1) return false;

    // Armar y enviar el paquete de finalización
    t_paquete* paquete = crear_paquete(FIN_PROC_SYS);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria);

    // Esperar respuesta de Memoria
    int respuesta = 0;
    recv(socket_memoria, &respuesta, sizeof(int), MSG_WAITALL);

    eliminar_paquete(paquete);
    close(socket_memoria); // Cerrar la conexión efímera

    return respuesta == 1;
}
void* loguear_metricas_estado() {
    return NULL;
}