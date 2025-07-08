#include "./include/estructuras.h"
#include <stdlib.h>
#include <stdio.h>
#include <kernel.h>
#include "../../utils/src/utils/manejo_pcb.h"

int pid_actual = 0;
extern char* ALGORITMO_CORTO_PLAZO;
extern cpu_t* verctor_de_cpus[5];
pcb_t* procesos_en_ejecucion[5] = {NULL};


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
#include "./include/estructuras.h"
#include <stdlib.h>
#include <stdio.h>
#include <kernel.h>
#include "../../utils/src/utils/manejo_pcb.h"

int pid_actual = 0;
extern char* ALGORITMO_CORTO_PLAZO;
pcb_t* procesos_en_ejecucion[5] = {NULL};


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

        evaluar_posible_desalojo(pcb);

    sem_post(&sem_corto_plazo);
            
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
            proceso_en_ejecucion = pcb;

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


void evaluar_posible_desalojo(pcb_t* nuevo_pcb) {
    if (strcmp(ALGORITMO_CORTO_PLAZO, "SRT") != 0)
        return;

    int cpu_elegida = -1;
    double estimacion_mayor = -1;

    for (int i = 0; i < 5; i++) {
        pthread_mutex_lock(&mutex_exec[i]);
        pcb_t* ejecutando = procesos_en_ejecucion[i];
        ejecutando->estimacion -= temporal_gettime(ejecutando->mt[EXEC]);

        if(ejecutando->estimacion < 0) {
            ejecutando->estimacion = 0;
        }
        if (ejecutando != NULL) {
            if (ejecutando->estimacion > estimacion_mayor) {
                estimacion_mayor = ejecutando->estimacion;
                cpu_elegida = i;
            }
        }
        pthread_mutex_unlock(&mutex_exec[i]);
    }

    if (cpu_elegida != -1 && nuevo_pcb->estimacion < estimacion_mayor) {
        log_info(kernel_log, "** Desalojo inteligente: (%d) < (%d), interrumpiendo CPU %d",
        nuevo_pcb->estimacion, estimacion_mayor, cpu_elegida);
        enviar_interrupcion_a_cpu(verctor_de_cpus[cpu_elegida]->sock_interr);
    }
}


void enviar_interrupcion_a_cpu(int socket_interrupt) {
    // Enviar una señal de interrupción al CPU por el socket correspondiente
    // Por protocolo, se suele enviar el PID del proceso a interrumpir.
    // Aquí se asume que el socket ya está conectado y listo para enviar.

    // Busca el proceso en ejecución en esa CPU
    int pid_a_interrumpir = -1;
    for (int i = 0; i < 5; i++) {
        if (verctor_de_cpus[i]->sock_interr == socket_interrupt && procesos_en_ejecucion[i] != NULL) {
            pid_a_interrumpir = procesos_en_ejecucion[i]->pid;
            break;
        }
    }
    if (pid_a_interrumpir == -1) {
        log_warning(kernel_log, "No se encontró proceso en ejecución para interrumpir en el socket %d", socket_interrupt);
        return;
    }

    // Enviar el PID al CPU por el socket de interrupción
    if (send(socket_interrupt, &pid_a_interrumpir, sizeof(int), 0) <= 0) {
        log_error(kernel_log, "Error al enviar interrupción a CPU (socket %d, PID %d)", socket_interrupt, pid_a_interrumpir);
    } else {
        log_info(kernel_log, "Interrupción enviada a CPU (socket %d) para PID %d", socket_interrupt, pid_a_interrumpir);
    }
}
//


//------------------------VER ESTO -----------------------------

// ...después de enviar_interrupcion_a_cpu(verctor_de_cpus[cpu_elegida]->sock_interr);

// 1. Recibir el PCB actualizado desde la CPU
pcb_t* pcb_actualizado = recibir_pcb_actualizado(verctor_de_cpus[cpu_elegida]->sock_cpu);

// 2. Agregar el PCB a la cola ready de forma segura
pthread_mutex_lock(&mutex_cola_ready);
list_add(cola_ready, pcb_actualizado);
pthread_mutex_unlock(&mutex_cola_ready);

// 3. (Opcional) Loggear el evento
log_info(kernel_log, "PCB %d recibido de CPU %d y agregado a READY", pcb_actualizado->pid, cpu_elegida);