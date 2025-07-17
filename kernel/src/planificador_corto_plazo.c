#include "./include/estructuras.h"
#include <unistd.h>
extern char* ALGORITMO_CORTO_PLAZO;
extern int ALFA;
extern t_list* lista_cpus;
extern pcb_t** procesos_en_ejecucion;


void* planificador_corto_plazo(void* args) {
    while (1) {
        sem_wait(&sem_corto_plazo);
        log_info(kernel_log, "pase corto");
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
        
        

        
        
        int cpu_id = obtener_id_cpu_libre();  //HACER
        pthread_mutex_lock(&mutex_exec[cpu_id]);
        procesos_en_ejecucion[cpu_id] = pcb;
        pthread_mutex_unlock(&mutex_exec[cpu_id]);


        cambiar_estado(pcb, EXEC);

        t_temporal* tiempoEnExecute = temporal_create();
       
        //esta de mas
        //log_info(kernel_log, "## (%d) Pasa del estado READY al estado EXEC", pcb->pid);
        
        //Enviar PCB a la CPU 
        cpu_t* cpu =list_get(lista_cpus,cpu_id);
        enviar_pcb_a_cpu(pcb, cpu->sock_interr); //CAMBIAR A LISTA DE CPUS


        //Esperar respuesta de la CPU (manejo de syscalls en manejo_syscalls.c)
        t_syscall* respuesta = recibir_syscall(cpu->sock_disp);
        
        int rafaga_real = temporal_gettime(tiempoEnExecute);
        

        temporal_destroy(tiempoEnExecute);

        //Actualizar estimacion
        double estimacion_anterior = pcb->estimacion;
        pcb->estimacion = ALFA * rafaga_real + (1 - ALFA) * estimacion_anterior;

        //Delegar manejo de syscalls a manejo_syscalls.c
        atender_syscall(respuesta);



        //free(respuesta);
    }
    return NULL;
}


void enviar_pcb_a_cpu(pcb_t* pcb, int socket) {
    t_paquete* paquete = crear_paquete(PCB_A_CPU);
    agregar_a_paquete(paquete, &(pcb->pid), sizeof(int));
    agregar_a_paquete(paquete, &(pcb->pc), sizeof(int));

    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
}


int obtener_id_cpu_libre(void) {
    int tam = list_size(lista_cpus);
    for (int i = 0; i < tam; i++) {
        cpu_t* cpu = (cpu_t*) list_get(lista_cpus, i);
        if (!cpu->ocupado) {
            return cpu->id;
        }
    }
    return -1; // No hay CPU libre
}

