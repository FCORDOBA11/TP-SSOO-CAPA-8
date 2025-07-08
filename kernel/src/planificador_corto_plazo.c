#include "./include/estructuras.h"
#include <unistd.h>
extern char* ALGORITMO_CORTO_PLAZO;


void* planificador_corto_plazo(void* args) {
    while (1) {
        sem_wait(&sem_corto_plazo);

        pthread_mutex_lock(&mutex_cola_ready);
        pcb_t* pcb = NULL;

        if (strcmp(ALGORITMO_CORTO_PLAZO, "FIFO") == 0) {
            if (!list_is_empty(cola_ready))
                pcb = list_remove(cola_ready, 0);
        }
        //SJF y SRT: seleccioná el de menor estimación
        else if (strcmp(ALGORITMO_CORTO_PLAZO, "SJF") == 0 || strcmp(ALGORITMO_CORTO_PLAZO, "SRT") == 0) {
            int min_idx = -1;
            double min_estim = 1e9;
            for (int i = 0; i < list_size(cola_ready); i++) {
                pcb_t* candidato = list_get(cola_ready, i);
                if (candidato->estimacion < min_estim) {
                    min_estim = candidato->estimacion;
                    min_idx = i;
                }
            }
            if (min_idx != -1){
                pcb = list_remove(cola_ready, min_idx);
        }
    }

        pthread_mutex_unlock(&mutex_cola_ready); 



        if (!pcb) continue;

        cambiar_estado(pcb, EXEC);
        log_info(kernel_log, "## (%d) Pasa del estado READY al estado EXEC", pcb->pid);

        
        //Enviar PCB a la CPU 
        t_temporal* tiempoEnExecute = temporal_create();
        enviar_pcb_a_cpu(pcb,soketcpu);

    int tiempo_estimado_restante = pcb->estimacion;
    while(strcmp(ALGORITMO_CORTO_PLAZO, "SRT") == 0 && tiempo_estimado_restante < ESTIMACION_INICIAL && tiempo_estimado_restante > 0) {

        int tiempo_ejecutado = temporal_gettime(tiempoEnExecute);
        tiempo_estimado_restante -= tiempo_ejecutado;

        if (pcb->estimacion_restante < 0) pcb->estimacion_restante = 0;

    }

    if(tiempo_estimado_restante > ESTIMACION_INICIAL) {

        

    }
        //Esperar respuesta de la CPU (manejo de syscalls en manejo_syscalls.c)
        t_syscall* respuesta = recibir_syscall(socket_dispatch_cpu);


        int rafaga_real = temporal_gettime(tiempoEnExecute);
        temporal_destroy(tiempoEnExecute);

        //Actualizar estimacion
        double estimacion_anterior = pcb->estimacion;
        pcb->estimacion = ALFA * rafaga_real + (1 - ALFA) * estimacion_anterior;

        //Delegar manejo de syscalls a manejo_syscalls.c
        atender_syscall(socket_io, respuesta);  //ver tema socket



        free(respuesta);
    }
    return NULL;
}


void enviar_pcb_a_cpu(pcb_t* pcb) {
    t_paquete* paquete = crear_paquete(PCB_A_CPU);
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    agregar_a_paquete(paquete, &(pcb->pc), sizeof(int));

    enviar_paquete(paquete, socket_dispatch_cpu);
    eliminar_paquete(paquete);
}

