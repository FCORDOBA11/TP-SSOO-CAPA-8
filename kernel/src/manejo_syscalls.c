#include "./include/estructuras.h"
#include <unistd.h>
#include <utils/protocolo.h>
#include <kernel.h>
#include "../../utils/src/utils/manejo_pcb.c"
extern pthread_mutex_t mutex_cola_bloqueados;
extern sem_t nuevo_io;
extern t_list* lista_cpus;
extern pcb_t** procesos_en_ejecucion;

void* atender_syscall(t_syscall* syscall) {
    pcb_t* pcb;//= malloc(sizeof(pcb_t));
    switch (syscall->tipo) {
        case INIT_PROC_SYS:
            //log_info(kernel_log, "pcb se crea con el nombre %s",syscall->nombre_archivo );
            pcb = crear_pcb( syscall->tamanio,syscall->nombre_archivo);
            //pcb = buscar_pcb_por_pid(syscall->pid);
            //pcb->pc = syscall->pc;

            //cambiar_estado(pcb, READY);
            //sem_post(&sem_corto_plazo);
            sem_post(&sem_largo_plazo);
            
            break;

        case EXIT_SYS:
            //pthread_mutex_lock(&mutex_cola_exit);
            pcb =buscar_pcb_por_pid(syscall->pid);
            //pcb->pc = syscall->pc;
            cambiar_estado(pcb, EXIT);
            
            //pthread_mutex_unlock(&mutex_cola_exit);
            
            // Limpiar procesos_en_ejecucion para este proceso
            for(int i = 0; i < list_size(lista_cpus); i++) {
                pthread_mutex_lock(&mutex_exec[i]);
                if(procesos_en_ejecucion[i] != NULL && procesos_en_ejecucion[i]->pid == syscall->pid) {
                    procesos_en_ejecucion[i] = NULL;
                    pthread_mutex_unlock(&mutex_exec[i]);
                    break;
                }
                pthread_mutex_unlock(&mutex_exec[i]);
            }
            
            sem_post(&sem_corto_plazo);
            sem_post(&sem_largo_plazo); // Despertar al planificador de largo plazo

            log_info(kernel_log, "Proceso %d finalizado por syscall EXIT", syscall->pid);
            finalizar_proceso(syscall->pid);
            destruir_pcb(pcb);
            //loguear_metricas_estado(buscar_pcb_por_pid(syscall->pid));
            break;

        case IO_SYS:
            // Manejar la solicitud de IO
            dispositivo_io_t* dispositivo = buscar_dispositivo_io_por_nombre(dispositivos_io, syscall->dispositivo);
            if(!dispositivo){
                log_info(kernel_log,"no existe dipositivo io");
                finalizar_proceso_por_io(syscall->pid);
                pthread_mutex_lock(&mutex_dispositivos_io);
                while(!list_is_empty(lista_io_en_espera)){
                    t_io_request* req=list_remove(lista_io_en_espera,0);
                    finalizar_proceso_por_io(req->pcb->pid);
                    destruir_io_request(req);
                }
                pthread_mutex_unlock(&mutex_dispositivos_io);
                break;
            }
            //log_info(kernel_log, "mira flaco pid - %d |pc -%d| disp %s - dur %d | %d no joda punieta  \n",  syscall->pid,syscall->pc, syscall->dispositivo, syscall->duracion, dispositivo->socket_io);
            //buscar_pcb_por_pid(syscall->pid);
            manejar_solicitud_io(syscall->pid,syscall->pc, syscall->dispositivo, syscall->duracion, dispositivo->socket_io);
            break;
        
        case DUMP_MEMORY_SYS: {
            syscall_dump_memory(syscall->pid, syscall->pc);
            break;
        }
        case INTERRUPCION:{
            pcb_t* pcb = buscar_pcb_por_pid(syscall->pid);
            if (pcb != NULL) {
            pcb->pc = syscall->pc;
            log_info(kernel_log, "Interrupcion!!!!%d", syscall->pid);

            cambiar_estado(pcb, READY);

            }
            break;
        }

        default:
            log_warning(kernel_log, "Syscall desconocida recibida");
            break;
    }

    destruir_syscall(syscall);
    return NULL;
}


void destruir_syscall(t_syscall* syscall) {
    if (!syscall) return;

    if (syscall->nombre_archivo)
        free(syscall->nombre_archivo);

    if (syscall->dispositivo)
        free(syscall->dispositivo);

    free(syscall);
}

t_syscall* recibir_syscall(int socket_cpu) {
    t_paquete* paquete = recibir_paquete_generico(socket_cpu);
    if (!paquete) return NULL;

    t_syscall* syscall = calloc(1, sizeof(t_syscall));
    int offset = 0;

    // El tipo de syscall es el op_code
    syscall->tipo = paquete->codigo_operacion;

    // Recibir PID (siempre está primero)
    memcpy(&syscall->pid, paquete->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);
    
    memcpy(&syscall->pc, paquete->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);

     // Actualizar el PC del PCB con el recibido

    switch (syscall->tipo) {
        case INIT_PROC_SYS: {
            // Recibir longitud y string archivo
            int len_archivo;
            memcpy(&len_archivo, paquete->buffer->stream + offset, sizeof(int));
            offset += sizeof(int);

            syscall->nombre_archivo = malloc(len_archivo);
            memcpy(syscall->nombre_archivo, paquete->buffer->stream + offset, len_archivo);
            offset += len_archivo;

            // Recibir tamaño
            memcpy(&syscall->tamanio, paquete->buffer->stream + offset, sizeof(int));
            offset += sizeof(int);
            break;
        }
        case IO_SYS: {
            // Recibir longitud y string dispositivo
            int len_disp;
            memcpy(&len_disp, paquete->buffer->stream + offset, sizeof(int));
            offset += sizeof(int);

            syscall->dispositivo = malloc(len_disp);
            memcpy(syscall->dispositivo, paquete->buffer->stream + offset, len_disp);
            offset += len_disp;

            // Recibir duración
            memcpy(&(syscall->duracion), paquete->buffer->stream + offset, sizeof(int));
            offset += sizeof(int);
            break;
        }
        case EXIT_SYS: {
            // Recibir PID ya se recibio
            break;
        }
        case DUMP_MEMORY_SYS: {
            // Recibir PID ya se recibio
            
            break;
        }
        case INTERRUPCION:{
            break;
        }
        default:
            log_error(kernel_log, "Syscall desconocida recibida");
            destruir_syscall(syscall);
            syscall = NULL;
            break;
    }

    eliminar_paquete(paquete);
    return syscall;
}


pcb_t* buscar_en_lista(t_list* lista, pthread_mutex_t* mutex, int pid) {
    pcb_t* resultado = NULL;
    pthread_mutex_lock(mutex);
    for (int i = 0; i < list_size(lista); i++) {
        pcb_t* pcb = list_get(lista, i);
        if (pcb->pid == pid) {
            resultado = pcb;
            break;
        }
    }
    pthread_mutex_unlock(mutex);
    return resultado;

}

pcb_t* buscar_pcb_por_pid(int pid) {
    pcb_t* pcb = NULL;

    // Buscar en listas
    if ((pcb = buscar_en_lista(cola_new,&mutex_cola_new ,pid))) return pcb;
    if ((pcb = buscar_en_lista(cola_ready,&mutex_cola_ready,pid))) return pcb;
    if ((pcb = buscar_en_lista(cola_exec,&mutex_cola_exec ,pid))) return pcb;
    if ((pcb = buscar_en_lista(cola_blocked,&mutex_cola_blocked, pid))) return pcb;
    if ((pcb = buscar_en_lista(cola_exit,&mutex_cola_exit,pid))) return pcb;
    if ((pcb = buscar_en_lista(cola_susp_ready,&mutex_cola_susp_ready,pid))) return pcb;
    if ((pcb = buscar_en_lista(cola_susp_blocked,&mutex_cola_susp_blocked, pid))) return pcb;

    return NULL;
}

void finalizar_proceso_por_io(int pid) {
    // Buscar el PCB del proceso en las colas activas
    pcb_t* pcb = buscar_pcb_por_pid(pid);
    if (pcb == NULL) {
        log_warning(kernel_log, "No se encontró el proceso con PID %d para finalizar.", pid);
        return;
    }

    // Cambiar el estado del proceso a EXIT o FINALIZADO
    cambiar_estado(pcb, EXIT);
    sem_post(&sem_largo_plazo); // Despertar al planificador de largo plazo
    sem_post(&sem_corto_plazo); // Despertar al planificador de corto plazo
    remover_pcb_de_colas(pcb);
    // Avisar a Memoria (conexión efímera)
    int resp_fin = finalizar_proceso(pid);
    log_warning(kernel_log, "PID (%d) FINALIZO PROCESOS RESPUESTA %d", pid, resp_fin);

    // Realizar limpieza de recursos asociados al proceso
    //liberar_recursos_proceso(pcb);

    // Remover el PCB de las colas del sistema

    // kernel_logear la finalización
    //log_info(kernel_log, "## (%d) Proceso finalizado correctamente.", pid);

    // Liberar la estructura PCB
    destruir_pcb(pcb);
}



void remover_pcb_de_colas(pcb_t* pcb) {
    t_list* listas[] = {
        cola_new,
        cola_ready,
        cola_exec,
        cola_blocked,
        cola_susp_ready,
        cola_susp_blocked,
        cola_exit
    };
    pthread_mutex_t* mutexes[] = {
        &mutex_cola_new,
        &mutex_cola_ready,
        &mutex_cola_exec,
        &mutex_cola_blocked,
        &mutex_cola_susp_ready,
        &mutex_cola_susp_blocked,
        &mutex_cola_exit
    };
    int num_listas = sizeof(listas) / sizeof(listas[0]);

    for (int l = 0; l < num_listas; l++) {
        t_list* lista = listas[l];
        pthread_mutex_t* mutex = mutexes[l];
        int index = -1;
        pthread_mutex_lock(mutex);
        for (int i = 0; i < list_size(lista); i++) {
            if (list_get(lista, i) == pcb) {
                index = i;
                break;
            }
        }
        if (index != -1) {
            
            list_remove(lista, index);
            // No break: si el PCB está en más de una lista, lo elimina de todas
        }
        pthread_mutex_unlock(mutex);
    }
}

void manejar_solicitud_io(int pid,int pc, char* dispositivo, int duracion, int socket_io) {
    pcb_t* pcb = buscar_pcb_por_pid(pid);
    if (pcb == NULL) {
        log_warning(kernel_log, "No se encontró el proceso con PID %d para IO.", pid);
        return;
    }
    //log_info(kernel_log, "el socket io es %d", socket_io);
    // 1. Validar que el dispositivo exista
    if (!io_existe(dispositivo)) {
        log_warning(kernel_log, "Dispositivo IO '%s' no existe. Proceso %d finaliza.", dispositivo, pid);
        finalizar_proceso_por_io(pid);
        return;
    }
    pcb->pc=pc;
    pcb->tiempo_io= duracion;
    // 2. Cambiar estado y encolar en la cola del dispositivo
    cambiar_estado(pcb, BLOCKED);
    sem_post(&sem_corto_plazo);
    //inicializar_dispositivo_io(dispositivo, socket_io); // Asegúrate de que el dispositivo esté inicializado

    //buscar_dispositivo_por_socket(socket_io); // Asegúrate de que el dispositivo esté inicializado

    io_encolar_proceso(dispositivo, pcb, duracion);
    //io_encolar_proceso_general(dispositivo, pcb, duracion);
    log_info(kernel_log, " PID - (%d) - Proceso bloqueado por IO en %s durante %d ms", pid, dispositivo, duracion);

    // 3. Si el dispositivo está libre, enviar la petición al módulo IO
    if (io_libre(dispositivo)) {
        //log_info(kernel_log, "pase el dispositivo %s", dispositivo);
        sem_post(&nuevo_io);
        log_info("## (%d) - Bloqueado por IO: <%s>", pid, dispositivo);
        //io_enviar_peticion(dispositivo); // Implementa esta función para enviar PID y duración al módulo IO
    }

    //recibir_fin_io(socket_io,pid);
}

// Busca si existe el dispositivo IO por nombre
bool io_existe(char* nombre) {
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        dispositivo_io_t* disp = list_get(dispositivos_io, i);
        if (strcmp(disp->nombre, nombre) == 0)
            return true;
    }
    return false;
}

// Devuelve el puntero al dispositivo IO por nombre
dispositivo_io_t* obtener_dispositivo_io(char* nombre) {
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        dispositivo_io_t* disp = list_get(dispositivos_io, i);
        if (strcmp(disp->nombre, nombre) == 0)
            return disp;
    }
    return NULL;
}

// Encola el proceso en la cola del dispositivo y guarda la duración
void io_encolar_proceso(char* nombre, pcb_t* pcb, int duracion) {
    dispositivo_io_t* disp = obtener_dispositivo_io(nombre);
    if (!disp) return;

    t_io_request* req = malloc(sizeof(t_io_request));
    req->pcb = pcb;
    strncpy(req->dispositivo, nombre, sizeof(req->dispositivo));
    req->dispositivo[sizeof(req->dispositivo) - 1] = '\0';
    req->duracion = duracion;
    pthread_mutex_lock(&mutex_cola_bloqueados);
    list_add(lista_io_en_espera, req);
    pthread_mutex_unlock(&mutex_cola_bloqueados);
    return;
}


// Devuelve true si el dispositivo está libre
bool io_libre(char* nombre) {
    dispositivo_io_t* disp = obtener_dispositivo_io(nombre);
    if (!disp) return false;
    return !disp->ocupado;
}

// Envía la petición al módulo IO (debes implementar el protocolo real)
void io_enviar_peticion(char* nombre) {
    dispositivo_io_t* disp = obtener_dispositivo_io(nombre);
    if (!disp) return;
    if (list_is_empty(disp->cola_bloqueados)) return;

    pthread_mutex_lock(&mutex_cola_bloqueados);
    t_io_request* req = list_remove(disp->cola_bloqueados, 0);
    pthread_mutex_unlock(&mutex_cola_bloqueados);
    disp->ocupado = true;

    int pid = req->pcb->pid;
    int duracion = req->duracion; // O como lo guardes
    //log_info(kernel_log,"soket io %d", disp->socket_io);
    // Usar paquete para enviar PID y duración
    t_paquete* paquete = crear_paquete(IO_SYS);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &duracion, sizeof(int));
    enviar_paquete(paquete, disp->socket_io);
    eliminar_paquete(paquete);

    // Si necesitás guardar el PCB actual
    // disp->pcb_actual = pcb;
}

// Cuando recibas fin de IO, debes marcar el dispositivo como libre y despachar el siguiente proceso si hay
void io_fin_operacion(char* nombre) {
    dispositivo_io_t* disp = obtener_dispositivo_io(nombre);
    if (!disp) return;
    disp->ocupado = false;

    // Si hay más procesos esperando, despacha el siguiente
    if (!list_is_empty(disp->cola_bloqueados)) {
        io_enviar_peticion(nombre);
    }
}


/*void* recibir_fin_io(int socket_io,int pid) {
    t_paquete* paquete = recibir_paquete_generico(socket_io);
    if (!paquete){
        finalizar_proceso_por_io(pid);
        dispositivo_io_t* dispostivo =buscar_dispositivo_por_socket(socket_io);
        return;
    } 

    pid = 0;

    // Suponemos que el op_code es FIN_IO y solo se envía el PID
    if (paquete->codigo_operacion == FIN_IO) {
        memcpy(&pid, paquete->buffer->stream, sizeof(int));
    } else {
        eliminar_paquete(paquete);
        return;
    }

    // Buscar el dispositivo por socket
    dispositivo_io_t* disp = buscar_dispositivo_por_socket(socket_io);
    if (!disp) {
        eliminar_paquete(paquete);
        return;
    }

    // Pasar el proceso a READY
    pcb_t* pcb = buscar_pcb_por_pid(pid);
    if (pcb) {
        cambiar_estado(pcb, READY);
        sem_post(&sem_corto_plazo); // Despertar al planificador de corto plazo
        log_info(kernel_log, "## (%d) Proceso desbloqueado por IO en %s", pid, disp->nombre);
    }

    // Marcar el dispositivo como libre y despachar el siguiente
    io_fin_operacion(disp->nombre);

    eliminar_paquete(paquete);
}*/

// Busca el dispositivo IO por su socket
dispositivo_io_t* buscar_dispositivo_por_socket(int socket_io) {
    pthread_mutex_lock(&mutex_dispositivos_io);
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        dispositivo_io_t* disp = list_get(dispositivos_io, i);
        if (disp->socket_io == socket_io) {
            pthread_mutex_unlock(&mutex_dispositivos_io);
            return disp;
        }
    }
    pthread_mutex_unlock(&mutex_dispositivos_io);
    return NULL;
}

// Llamar esto después de agregar el dispositivo a la lista global
void inicializar_dispositivo_io(char* nombre, int socket_io) {
    dispositivo_io_t* disp = malloc(sizeof(dispositivo_io_t));
    disp->nombre = strdup(nombre);
    disp->cola_bloqueados = list_create();
    disp->ocupado = false;
    disp->socket_io = socket_io;
    list_add(dispositivos_io, disp);

    // Si hay procesos esperando por este mismo dispositivo, despachar el primero
    if (!list_is_empty(disp->cola_bloqueados)) {
        io_enviar_peticion(nombre);
    }
}
// void manejar_desconexion_io(int socket_io) {
//     dispositivo_io_t* disp = buscar_dispositivo_por_socket(socket_io);
//     if (!disp) return;

//     // 1. Si hay un proceso ejecutando IO, pasarlo a EXIT
//     if (disp->ocupado) {
//         // Si guardás el request actual, usalo aquí. Si no, podés buscar el PCB por el último PID enviado.
//         // Suponiendo que guardás el último request:
//         // finalizar_proceso(disp->request_actual->pcb->pid);
//         // free(disp->request_actual);

//         // Si no guardás el request, no podrás saber el PID exacto, pero podrías llevar un registro.
//         // Como mínimo, logueá el evento:
//         log_warning(kernel_log, "Desconexión de IO '%s'. Proceso en ejecución pasa a EXIT.", disp->nombre);
//         // Si podés, finalizá el proceso.
//     }

//     // 2. Todos los procesos encolados también van a EXIT
//     while (!queue_is_empty(disp->cola_bloqueados)) {
//         t_io_request* req = queue_pop(disp->cola_bloqueados);
//         finalizar_proceso(req->pcb->pid);
//         free(req);
//     }

//     // 3. Remover el dispositivo de la lista global
//     list_remove_element(dispositivos_io, disp);
//     queue_destroy(disp->cola_bloqueados);
//     free(disp->nombre);
//     free(disp);
// }


void syscall_dump_memory(int pid,int pc) {
    // Crear conexión efímera a Memoria
    int socket_memoria = crear_conexion(kernel_log, IP_MEMORIA, PUERTO_MEMORIA);
    op_code codigo=KERNEL;
    send(socket_memoria,&codigo,sizeof(op_code),0);

    if (socket_memoria == -1) {
        log_error(kernel_log, "No se pudo conectar a Memoria para DUMP_MEMORY");
        cambiar_estado(buscar_pcb_por_pid(pid), EXIT);
        
        sem_post(&sem_largo_plazo); // Despertar al planificador de largo plazo
        finalizar_proceso(pid);
        return;
    }

    // Armar y enviar el paquete de DUMP_MEMORY
    t_paquete* paquete = crear_paquete(DUMP_MEMORY_SYS);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    enviar_paquete(paquete, socket_memoria);

    // Bloquear el proceso mientras espera la respuesta
    pcb_t* pcb = buscar_pcb_por_pid(pid);
    pcb->pc=pc;
    cambiar_estado(pcb, BLOCKED);

    // Esperar respuesta de Memoria
    int respuesta = 0;
    ssize_t bytes_recibidos = recv(socket_memoria, &respuesta, sizeof(int), MSG_WAITALL);

    eliminar_paquete(paquete);
    close(socket_memoria);

    if (bytes_recibidos < 0) {
    log_error(kernel_log, "Error al recibir respuesta de Memoria para DUMP_MEMORY (PID=%d)", pid);
    cambiar_estado(pcb, EXIT);
    sem_post(&sem_largo_plazo); // Despertar al planificador de largo plazo
    finalizar_proceso(pid);
    log_info(kernel_log, "Dump de memoria fallido para PID=%d. Proceso finalizado.", pid);
    return;
    }

    if (respuesta == 0) {
        cambiar_estado(pcb, READY);
        //sem_post(&sem_corto_plazo); // Despertar al planificador de corto plazo
        log_info(kernel_log, "Dump de memoria exitoso para PID=%d", pid);
    } else {
        cambiar_estado(pcb, EXIT);
        sem_post(&sem_largo_plazo); // Despertar al planificador de largo plazo
        finalizar_proceso(pid);
        log_info(kernel_log, "Dump de memoria fallido para PID=%d. Proceso finalizado.", pid);
    }
}

dispositivo_io_t* buscar_dispositivo_io_por_nombre(t_list* dispositivos_io, char* nombre_buscado) {
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        dispositivo_io_t* dispositivo = list_get(dispositivos_io, i);
        if (strcmp(dispositivo->nombre, nombre_buscado) == 0) {
            //log_info(kernel_log, "soket de miercole %d", dispositivo->socket_io);
            return dispositivo;
        }
    }
    log_error(kernel_log,"no se encuenta el io");
    return NULL;
}

void* manejo_io(int socket_io){
    while(1){
        sem_wait(&nuevo_io);
        t_io_request* req; //= malloc(sizeof(t_io_request));
        pthread_mutex_lock(&mutex_cola_bloqueados);
        req = list_remove(lista_io_en_espera,0);
        pthread_mutex_unlock(&mutex_cola_bloqueados);
        t_paquete* paquete = crear_paquete(IO_SYS);
        agregar_a_paquete(paquete, &req->pcb->pid, sizeof(int));
        agregar_a_paquete(paquete, &req->duracion, sizeof(int));
        enviar_paquete(paquete, socket_io);
        eliminar_paquete(paquete);


        t_paquete* paquete_recibido = recibir_paquete_generico(socket_io);
        if (!paquete_recibido){
            finalizar_proceso_por_io(req->pcb->pid);
            destruir_io_request(req);
            dispositivo_io_t* dispositivo_io = buscar_dispositivo_por_socket(socket_io);
            pthread_mutex_lock(&mutex_dispositivos_io);
            list_remove_element(dispositivos_io , dispositivo_io);
            destruir_dispositivo_io(dispositivo_io);
            if(list_size(dispositivos_io)==0){
            while(!list_is_empty(lista_io_en_espera)){
                    t_io_request* req=list_remove(lista_io_en_espera,0);
                    finalizar_proceso_por_io(req->pcb->pid);
                    destruir_io_request(req);
            }
            list_destroy(lista_io_en_espera);
            list_destroy(dispositivos_io);
            }

            if(list_size(dispositivos_io)!=0) {
                destruir_io_request(req);
            }
            pthread_mutex_unlock(&mutex_dispositivos_io);
            //dispositivo_io_t* dispostivo =buscar_dispositivo_por_socket(socket_io);
            break;
        } 

        int pid = 0;

        // Suponemos que el op_code es FIN_IO y solo se envía el PID
        if (paquete_recibido->codigo_operacion == FIN_IO) {
            memcpy(&pid, paquete_recibido->buffer->stream, sizeof(int));
            eliminar_paquete(paquete_recibido);
            } else {
            eliminar_paquete(paquete_recibido);
            break;
        }

        // Buscar el dispositivo por socket
        //dispositivo_io_t* disp = buscar_dispositivo_por_socket(socket_io);
        /*if (!disp) {
        eliminar_paquete(paquete);
        return;
        }*/

        // Pasar el proceso a READY
        pcb_t* pcb = buscar_pcb_por_pid(pid);
        if (pcb) {
            if(pcb->estado==BLOCKED){ 
            cambiar_estado(pcb, READY);
            //sem_post(&sem_corto_plazo); // Despertar al planificador de corto plazo
            log_info(kernel_log, "## (%d) finalizó IO y pasa a READY", pcb->pid);
            //log_info(kernel_log, " (%d) Proceso desbloqueado por IO en %s", pid, req->dispositivo);
            destruir_io_request(req);
            }else if (pcb->estado==SUSP_BLOKED){
                cambiar_estado(pcb, SUSP_READY);
                sem_post(&sem_largo_plazo);
               // log_info(kernel_log, " (%d) Proceso desbloqueado por IO en %s", pid, req->dispositivo);
                destruir_io_request(req);

            }

        }
    }
    

}

void destruir_dispositivo_io(dispositivo_io_t* disp) {
    free(disp->nombre);
    close(disp->socket_io);
    list_destroy_and_destroy_elements(disp->cola_bloqueados, free);
    free(disp);
}

void destruir_io_request(t_io_request* req) {
    if(req) free(req);
}