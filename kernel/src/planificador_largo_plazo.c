#include "./include/estructuras.h"
#include <unistd.h>
#include <utils/protocolo.h>



void esperar_inicio_planificacion() {
    printf("Planificador en STOP. Presione Enter para iniciar...\n");
    getchar();
    printf("Planificador de Largo Plazo iniciado.\n");
}

bool solicitar_inicio_proceso_memoria(int pid, int tamanio, argumentos_conexion* args_memoria) {
    int socket_memoria = crear_conexion(args_memoria->logger, args_memoria->ip, args_memoria->puerto);

    t_paquete* paquete = crear_paquete(INIT_PROC_SYS);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    enviar_paquete(paquete, socket_memoria);

    int respuesta = 0;
    recv(socket_memoria, &respuesta, sizeof(int), MSG_WAITALL);

    eliminar_paquete(paquete);
    close(socket_memoria);

    return respuesta == 1;
}


bool menor_tamanio(void* a, void* b) {
    pcb_t* pcb_a = (pcb_t*)a;
    pcb_t* pcb_b = (pcb_t*)b;
    return pcb_a->tamanio < pcb_b->tamanio;
}


void* planificador_largo_plazo(void* _) {
    esperar_inicio_planificacion();
    argumentos_conexion* args = (argumentos_conexion*) _;
    while (1) {

        sem_wait(&sem_largo_plazo);

        // SUSP READY
        pthread_mutex_lock(&mutex_cola_susp_ready);
        while (!list_is_empty(cola_susp_ready)) {
            pcb_t* pcb = list_get(cola_susp_ready, 0);
            if (solicitar_inicio_proceso_memoria(pcb->pid, pcb->tamanio, args)) {
                list_remove(cola_susp_ready, 0);
                cambiar_estado(pcb, READY);
                sem_post(&sem_corto_plazo);
                log_info(logger, "Proceso %d pasó de SUSP READY a READY", pcb->pid);
            } else {
                break;
            }
        }
        pthread_mutex_unlock(&mutex_cola_susp_ready);

        // NEW
        pthread_mutex_lock(&mutex_cola_new);
        if (algoritmo_lp == FIFO) {
            while (!list_is_empty(cola_new)) {
                pcb_t* pcb = list_get(cola_new, 0);
                if (solicitar_inicio_proceso_memoria(pcb->pid, pcb->tamanio)) {
                    list_remove(cola_new, 0);
                    cambiar_estado(pcb, READY);
                    sem_post(&sem_corto_plazo);
                    log_info(logger, "Proceso %d pasó de NEW a READY", pcb->pid);
                } else {
                    break;
                }
            }
        } else if (algoritmo_lp == PMCP) {
            list_sort(cola_new, menor_tamanio);
            int i = 0;
            while (i < list_size(cola_new)) {
                pcb_t* pcb = list_get(cola_new, i);
                if (solicitar_inicio_proceso_memoria(pcb->pid, pcb->tamanio)) {
                    list_remove(cola_new, i);
                    cambiar_estado(pcb, READY);
                    log_info(logger, "Proceso %d pasó de NEW a READY", pcb->pid);
                    // No incrementes i porque la lista se achicó
                } else {
                    i++;
                }
            }
        }
        pthread_mutex_unlock(&mutex_cola_new);

    }
    return NULL;
}