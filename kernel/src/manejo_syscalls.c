#include <./include/estructuras.h>
#include <unistd.h>

void atender_syscall(int socket_consola) {
    t_syscall* syscall = recibir_syscall(socket_consola);

    switch (syscall->tipo) {
        case INIT_PROC_SYS:
            pcb_t* pcb = crear_pcb(syscall->pid, syscall->size);
            log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb->pid);
            pthread_mutex_lock(&mutex_cola_new);
            queue_push(cola_new, pcb);
            pthread_mutex_unlock(&mutex_cola_new);
            break;

        case EXIT_SYS:
            // Manejar la finalización del proceso
            finalizar_proceso(syscall->pid);
            break;

        case IO_SYS:
            // Manejar la solicitud de IO
            manejar_solicitud_io(syscall->pid, syscall->dispositivo, syscall->duracion, socket_consola);
            break;

        default:
            log_warning(logger, "Syscall desconocida recibida");
            break;
    }

    destruir_syscall(syscall);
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
    t_syscall* syscall = calloc(1, sizeof(t_syscall));

    int tipo_syscall;
    recv(socket_cpu, &tipo_syscall, sizeof(int), 0);
    syscall->tipo = tipo_syscall;

    recv(socket_cpu, &syscall->pid, sizeof(int), 0);
}

    switch (syscall->tipo) {
        case INIT_PROC_SYS: {
            // Recibir string archivo
            int len_archivo;
            recv(socket_cpu, &len_archivo, sizeof(int), 0);

            syscall->nombre_archivo = malloc(len_archivo);
            recv(socket_cpu, syscall->nombre_archivo, len_archivo, 0);

            // Recibir tamaño
            recv(socket_cpu, &syscall->tamanio, sizeof(int), 0);
            break;
        }

        case IO_SYS: {
            int len_disp;
            recv(socket_cpu, &len_disp, sizeof(int), 0);

            syscall->dispositivo = malloc(len_disp);
            recv(socket_cpu, syscall->dispositivo, len_disp, 0);

            recv(socket_cpu, &syscall->duracion, sizeof(int), 0);
            break;
        }

        case EXIT_SYS:
        case DUMP_MEMORY_SYS:
            // Solo reciben PID, ya lo hicimos arriba
            break;

        default:
            log_error(logger, "Syscall desconocida recibida");
            free(syscall);
    }


pcb_t* buscar_pcb_por_pid(int pid) {
    // Buscar en cola_new
    t_list* todas_las_colas[] = { queue_to_list(cola_new), queue_to_list(cola_ready), queue_to_list(cola_exec), queue_to_list(cola_block), queue_to_list(cola_exit) };
    for (int i = 0; i < 5; i++) {
        t_list* lista = todas_las_colas[i];
        for (int j = 0; j < list_size(lista); j++) {
            pcb_t* pcb = list_get(lista, j);
            if (pcb->pid == pid) {
                list_destroy(lista); // Liberar la lista auxiliar
                return pcb;
            }
        }
        list_destroy(lista);
    }
    return NULL;
}

void finalizar_proceso(int pid) {
    // Buscar el PCB del proceso en las colas activas
    pcb_t* pcb = buscar_pcb_por_pid(pid);
    if (pcb == NULL) {
        log_warning(logger, "No se encontró el proceso con PID %d para finalizar.", pid);
        return;
    }

    // Cambiar el estado del proceso a EXIT o FINALIZADO
    pcb->estado = EXIT;

    // Realizar limpieza de recursos asociados al proceso
    //liberar_recursos_proceso(pcb);

    // Remover el PCB de las colas del sistema
    remover_pcb_de_colas(pcb);

    // Loggear la finalización
    log_info(logger, "## (%d) Proceso finalizado correctamente.", pid);

    // Liberar la estructura PCB
    destruir_pcb(pcb);
}

// Remueve el PCB de todas las colas del sistema
void remover_pcb_de_colas(pcb_t* pcb) {
    // Remover de cada cola si está presente
    queue_remove(cola_new, pcb);
    queue_remove(cola_ready, pcb);
    queue_remove(cola_exec, pcb);
    queue_remove(cola_block, pcb);
    queue_remove(cola_exit, pcb);
}


void manejar_solicitud_io(int pid, char* dispositivo, int duracion, int socekt_io) {
    pcb_t* pcb = buscar_pcb_por_pid(pid);
    if (pcb == NULL) {
        log_warning(logger, "No se encontró el proceso con PID %d para IO.", pid);
        return;
    }

    // 1. Validar que el dispositivo exista
    if (!io_existe(dispositivo)) {
        log_warning(logger, "Dispositivo IO '%s' no existe. Proceso %d finaliza.", dispositivo, pid);
        finalizar_proceso(pid);
        return;
    }

    // 2. Cambiar estado y encolar en la cola del dispositivo
    cambiar_estado(pcb, BLOCKED);
    inicializar_dispositivo_io(dispositivo, socket_io); // Asegúrate de que el dispositivo esté inicializado

    io_encolar_proceso(dispositivo, pcb, duracion);

    log_info(logger, "## (%d) Proceso bloqueado por IO en %s durante %d ms", pid, dispositivo, duracion);

    // 3. Si el dispositivo está libre, enviar la petición al módulo IO
    if (io_libre(dispositivo)) {
        io_enviar_peticion(dispositivo); // Implementa esta función para enviar PID y duración al módulo IO
    }

    recibir_fin_io(socket_io);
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

// Encola el proceso en la cola del dispositivo y guarda la duración (puedes usar una estructura auxiliar si necesitas)
void io_encolar_proceso(char* nombre, pcb_t* pcb, int duracion) {
    dispositivo_io_t* disp = obtener_dispositivo_io(nombre);
    if (!disp) return;

    t_io_request* req = malloc(sizeof(t_io_request));
    req->pcb = pcb;
    strncpy(req->dispositivo, nombre, sizeof(req->dispositivo));
    req->dispositivo[sizeof(req->dispositivo) - 1] = '\0';
    req->duracion = duracion;
    pthread_mutex_lock(&mutex_cola_blocked);
    queue_push(disp->cola_bloqueados, req);
    pthread_mutex_unlock(&mutex_cola_blocked);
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
    if (queue_is_empty(disp->cola_bloqueados)) return;

    pcb_t* pcb = queue_pop(disp->cola_bloqueados);
    disp->ocupado = true;

    // Suponiendo que tienes el socket y el protocolo: envía PID y duración
    int pid = pcb->pid;
    int duracion = pcb->tiempo_io; // O como lo guardes

    send(disp->socket_io, &pid, sizeof(int), 0);
    send(disp->socket_io, &duracion, sizeof(int), 0);

    // Guarda el PCB actual si necesitas saber quién está usando el IO
    // disp->pcb_actual = pcb;
}

// Cuando recibas fin de IO, debes marcar el dispositivo como libre y despachar el siguiente proceso si hay
void io_fin_operacion(char* nombre) {
    dispositivo_io_t* disp = obtener_dispositivo_io(nombre);
    if (!disp) return;
    disp->ocupado = false;

    // Si hay más procesos esperando, despacha el siguiente
    if (!queue_is_empty(disp->cola_bloqueados)) {
        io_enviar_peticion(nombre);
    }
}

void recibir_fin_io(int socket_io) {
    int pid;
    recv(socket_io, &pid, sizeof(int), 0);

    // Buscar el dispositivo por socket
    dispositivo_io_t* disp = buscar_dispositivo_por_socket(socket_io);
    if (!disp) return;

    // Pasar el proceso a READY
    pcb_t* pcb = buscar_pcb_por_pid(pid);
    if (pcb) {
        cambiar_estado(pcb, READY);
        log_info(logger, "## (%d) Proceso desbloqueado por IO en %s", pid, disp->nombre);
    }

    // Marcar el dispositivo como libre y despachar el siguiente
    io_fin_operacion(disp->nombre);
}

// Busca el dispositivo IO por su socket
dispositivo_io_t* buscar_dispositivo_por_socket(int socket_io) {
    for (int i = 0; i < list_size(dispositivos_io); i++) {
        dispositivo_io_t* disp = list_get(dispositivos_io, i);
        if (disp->socket_io == socket_io)
            return disp;
    }
    return NULL;
}

// Llamar esto después de agregar el dispositivo a la lista global
void inicializar_dispositivo_io(char* nombre, int socket_io) {
    dispositivo_io_t* disp = malloc(sizeof(dispositivo_io_t));
    disp->nombre = strdup(nombre);
    disp->cola_bloqueados = queue_create();
    disp->ocupado = false;
    disp->socket_io = socket_io;
    list_add(dispositivos_io, disp);

    // Si hay procesos esperando por este dispositivo, despachar el primero
    if (!queue_is_empty(disp->cola_bloqueados)) {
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
//         log_warning(logger, "Desconexión de IO '%s'. Proceso en ejecución pasa a EXIT.", disp->nombre);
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