#include "./include/estructuras.h"
#include <unistd.h>
#include <utils/protocolo.h>
extern char* ALGORITMO_CORTO_PLAZO;
extern char* ALGORITMO_INGRESO_A_READY;
extern char* IP_MEMORIA;
extern int PUERTO_MEMORIA;
extern int TIEMPO_SUSPENSION;

extern sem_t sem_largo_plazo;
extern sem_t sem_corto_plazo;
extern pthread_mutex_t mutex_cola_new;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_exec;
extern pthread_mutex_t mutex_cola_blocked;
extern pthread_mutex_t mutex_cola_exit;
extern pthread_mutex_t mutex_cola_io;
extern pthread_mutex_t mutex_cola_susp_ready;
extern pthread_mutex_t mutex_creacion_de_p;
extern pthread_mutex_t mutex_fin_conexiones_cpu;
extern pthread_t conexions_cpus;

extern t_list* cola_susp_ready;
extern t_log* kernel_log;
extern t_list* lista_cpus;
pcb_t** procesos_en_ejecucion = NULL;

void esperar_inicio_planificacion() {
    log_info(kernel_log,"Planificador en STOP. Presione Enter para iniciar...\n");
    getchar();
    pthread_cancel(conexions_cpus);
    pthread_join(conexions_cpus, NULL);

    int cantidad_cpus = list_size(lista_cpus);
    procesos_en_ejecucion = malloc(sizeof(pcb_t*) * cantidad_cpus);
    for(int i = 0; i < cantidad_cpus; i++) {
    procesos_en_ejecucion[i] = NULL;
}

    for(int i =0; i < cantidad_cpus; i++){
        pthread_mutex_init(&mutex_exec[i], NULL);
        pthread_t hilo_planificador_corto;
        id_y_socket* cpu_data=malloc(sizeof(id_y_socket));
        cpu_t* cpu= list_get(lista_cpus,i);
        cpu_data->soket_dispch = cpu->sock_disp;
        cpu_data->id_cpu = cpu->id;
        pthread_create(&hilo_planificador_corto, NULL, planificador_corto_plazo,cpu_data);
        pthread_detach(hilo_planificador_corto);
        procesos_en_ejecucion[i] = NULL;

    }
    sem_post
    printf("Planificador de Largo Plazo iniciado.\n");

}

bool solicitar_inicio_proceso_memoria(char * nombre, int pid, int tamanio) {
    int socket_memoria = crear_conexion(kernel_log, IP_MEMORIA, PUERTO_MEMORIA);
    op_code codigo=KERNEL;
    send(socket_memoria,&codigo,sizeof(op_code),0);

    int tamanio_nombre = strlen(nombre)+1;
    t_paquete* paquete = crear_paquete(INIT_PROC_SYS);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete,&tamanio_nombre, sizeof(int));
    agregar_a_paquete(paquete,nombre, tamanio_nombre);
    enviar_paquete(paquete,socket_memoria);
    

    int respuesta = 1;
    recv(socket_memoria, &respuesta, sizeof(int), MSG_WAITALL);
    log_info(kernel_log,"pase la respuesta de memoria %d", respuesta);
    eliminar_paquete(paquete);
    close(socket_memoria);

    return respuesta == 0;
}
bool solicitar_desuspencion_proceso_memoria( int pid) {
    int socket_memoria = crear_conexion(kernel_log, IP_MEMORIA, PUERTO_MEMORIA);
    op_code codigo=KERNEL;
    send(socket_memoria,&codigo,sizeof(op_code),0);

    t_paquete* paquete = crear_paquete(DESUSPEND_PROC);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete,socket_memoria);
    

    int respuesta = 0;
    recv(socket_memoria, &respuesta, sizeof(int), MSG_WAITALL);

    eliminar_paquete(paquete);
    close(socket_memoria);

    return respuesta == 0; 
}
bool solicitar_suspencion_proceso_memoria(int pid) {
    int socket_memoria = crear_conexion(kernel_log, IP_MEMORIA, PUERTO_MEMORIA);
    op_code codigo=KERNEL;
    send(socket_memoria,&codigo,sizeof(op_code),0);
    t_paquete* paquete = crear_paquete(SUSPEND_PROC);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria);

    int respuesta = 0;
    recv(socket_memoria, &respuesta, sizeof(int), MSG_WAITALL);

    eliminar_paquete(paquete);
    close(socket_memoria);

    return respuesta == 0;
}

bool menor_tamanio(void* a, void* b) {
    pcb_t* pcb_a = (pcb_t*)a;
    pcb_t* pcb_b = (pcb_t*)b;
    return pcb_a->tamanio < pcb_b->tamanio;
}


void* planificador_largo_plazo(void* _) {
    esperar_inicio_planificacion();
    while (1) {

        sem_wait(&sem_largo_plazo);

        // SUSP READY
        pthread_mutex_lock(&mutex_cola_susp_ready);
        

        while (!list_is_empty(cola_susp_ready)) {
            pcb_t* pcb = list_get(cola_susp_ready, 0);
            if (solicitar_desuspencion_proceso_memoria(pcb->pid)) {
                list_remove(cola_susp_ready, 0);
                cambiar_estado(pcb, READY);
                //sem_post(&sem_corto_plazo);
                log_info(kernel_log, "Proceso %d pasó de SUSP READY a READY", pcb->pid);
            } else {
                break;
            }
           
        }
        pthread_mutex_unlock(&mutex_cola_susp_ready);

        // NEW
        pthread_mutex_lock(&mutex_cola_new);
        //log_info(kernel_log, "antes de algoritmo a FIFO");
        if (strcmp(ALGORITMO_INGRESO_A_READY,"FIFO")==0) {
            while (!list_is_empty(cola_new)) {
                pcb_t* pcb = list_get(cola_new, 0);
                if (solicitar_inicio_proceso_memoria(pcb->nombre_archivo,pcb->pid, pcb->tamanio)) {
                    list_remove(cola_new, 0);
                    cambiar_estado(pcb, READY);
                    //sem_post(&sem_corto_plazo);
                    log_info(kernel_log, "Proceso %d pasó de NEW a READY", pcb->pid);
                    //i++;
                } else {
                    // Si la memoria rechaza el proceso, avanza al siguiente
                    // Puedes agregar un log para debug
                    log_info(kernel_log, "Memoria rechazó el proceso %d, se intenta con el siguiente", pcb->pid);
                    // Avanza al siguiente proceso (si hay)
                    // Si quieres reintentar el mismo proceso en el futuro, no lo remuevas de la lista
                    // Si quieres descartarlo, puedes removerlo aquí
                    //i++;
                    break;
                }
            }
        } else if (strcmp(ALGORITMO_INGRESO_A_READY,"PMCP")==0) {
            list_sort(cola_new, menor_tamanio);
            int tam = list_size(cola_new);
            if(tam == 0){
                pthread_mutex_unlock(&mutex_cola_new);
                continue;
            }
            pcb_t* godines = list_get(cola_new, tam-1);
            log_warning(kernel_log, " ultimo luga e %d", godines->pid);
            
            log_info(kernel_log, "pase el list sort");
            //int i = 0;
            while (!list_is_empty(cola_new)) {
                pcb_t* pcb = list_get(cola_new,0);
                if (solicitar_inicio_proceso_memoria(pcb->nombre_archivo,pcb->pid, pcb->tamanio)) {
                    list_remove(cola_new, 0);
                    cambiar_estado(pcb, READY);
                    //sem_post(&sem_corto_plazo);
                    //log_info(kernel_log, "Proceso %d pasó de NEW a READY", pcb->pid);
                    // No incrementes i porque la lista se achicó
                } else {
                    //log_info(kernel_log,"itero %d",i);
                    // Si la memoria rechaza el proceso, avanza al siguiente
                    break;
                    //i++;
                }
            }
        }
        pthread_mutex_unlock(&mutex_cola_new);

    }
    return NULL;
}

void* mediano_plazo(pcb_t* pcb){
    usleep(TIEMPO_SUSPENSION*1000);
    if(pcb!=NULL){
    log_info(kernel_log, "pid es %d del que se va a bloquear", pcb->pid);
    pcb_t* pcb_actualizado=buscar_pcb_por_pid(pcb->pid);

    if(pcb_actualizado!=NULL){ 
        if(pcb_actualizado->estado!=EXIT&&pcb_actualizado->estado==BLOCKED&&pcb_actualizado->me[EXEC]==pcb->me[EXEC]&&pcb_actualizado->me[BLOCKED]==pcb->me[BLOCKED]){
            if(solicitar_suspencion_proceso_memoria(pcb->pid)){ 
            pthread_mutex_lock(&mutex_cola_blocked);
            int indice = buscar_indice(pcb_actualizado, cola_blocked);
            pcb_actualizado = list_remove(cola_blocked, indice);

            pthread_mutex_unlock(&mutex_cola_blocked);
            cambiar_estado(pcb_actualizado,SUSP_BLOKED);
            sem_post(&sem_largo_plazo);
            }else{
                log_info(kernel_log,"no se pudo suspender el proceso");
            }
        } else {
            //log_info(kernel_log, "No se bloquea");
        }
    }
    }
    //recibir_paquete_generico();
    return NULL;
}

int buscar_indice(pcb_t* pcb_buscado, t_list* lista){
    
    for(int i=0;i<list_size(lista);i++){
        pcb_t* pcb =list_get(lista,i);
        if(pcb_buscado->pid == pcb->pid) {
            return i;
        }
    }

}