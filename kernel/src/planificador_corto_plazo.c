// #include "./include/estructuras.h"
// #include <unistd.h>

// void* planificador_corto_plazo(void* arg) {  //argumento para pasarle una funcion a pthread_create()
//     while(1) {
//         sem_wait(&sem_procesos_en_ready);

//         pthread_mutex_lock(&mutex_cola_ready);
//         pcb_t* proceso = list_remove(cola_ready, 0);
//         pthread_mutex_unlock(&mutex_cola_ready);

//         pthread_mutex_lock(&mutex_cola_exec);
//         list_add(cola_exec, proceso);
//         proceso->estado = EXEC;
//         log_info(logger, "%d, pasa del estado READY al EXEC", proceso->pid);
//         pthread_mutex_unlock(&mutex_cola_exec);

//         //enviar cpu
//         // t_paquete* paquete = crear_paquete()
//     }
//     return NULL;
// }