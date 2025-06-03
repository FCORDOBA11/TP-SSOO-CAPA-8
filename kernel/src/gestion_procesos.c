// #include "./include/estructuras.h"
// #include <stdlib.h>
// #include <stdio.h>

// int pid_actual = 0;

// pcb_t* crear_proceso() {
//     pcb_t* nuevo_proceso = malloc(sizeof(pcb_t));
//     nuevo_proceso->pid = pid_actual++;
//     nuevo_proceso->estado = NEW;
//     nuevo_proceso->pc =0;
//     nuevo_proceso->me = {0,0,0,0,0,0,0};
//     nuevo_proceso->mt = {0,0,0,0,0,0,0};
//     nuevo_proceso->tamanio =0 ;
//     return nuevo_proceso;
// }

// void mover_a_ready(pcb_t* proceso) {
//     pthread_mutex_lock(&mutex_cola_ready); //bloqueo el mutex
//     list_add(cola_ready, proceso);
//     proceso->estado = READY;
//     pthread_mutex_unlock(&mutex_cola_ready);
//     log_info(logger, "%d, pasa del estado NEW al READY", proceso->pid);
//     sem_post(&sem_proceso_en_ready);
// }


