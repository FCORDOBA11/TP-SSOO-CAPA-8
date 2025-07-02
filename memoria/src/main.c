#include "utils/hello.h"
#include "memoria.h"

int server_escuchar(t_log* logger, int socket_servidor);

int main(int argc, char* argv[]) {
    t_log* memoria_log = inicializar_log();
    t_config* memoria_config = inicializar_config();
    
    argumentos_servidor_memoria* arg = cargar_argumentos_memoria(memoria_log, PUERTO_MEMORIA);

    int socket_server_memoria = iniciar_servidor(arg->logger, arg->puerto);

    if (socket_server_memoria == -1) {
        log_error(data->logger, "Error: fallo al iniciar servidor en puerto %d.", arg->puerto);
        return NULL;
    }

    inicializar_estructuras();

    server_escuchar(arg, socket_server_memoria);

    log_info(data->logger, "Servidor iniciado correctamente en puerto %d, esperando conexiones...", arg->puerto);


    config_destroy(memoria_config);
    log_destroy(memoria_log);

    return 0;
}


void* server_escuchar(argumentos_servidor_memoria* args, int socket_servidor) {
    
    while (1) {
        int socket_cliente = esperar_cliente(args->logger, socket_servidor);
        if (socket_cliente != -1) {
            pthread_t hilo_servidor_memoria;
            argumentos_servidor_memoria* data;
            data->logger = args->logger;
            data->puerto = args->puerto;
            data->socket_cliente = (int*) socket_cliente;
            int *fd_conexion_ptr = malloc(sizeof(int));
            *fd_conexion_ptr = data;
            pthread_create(
                &hilo, 
                NULL, 
                (void*) atender_peticion, 
                (void*) fd_conexion_ptr
            );
            pthread_detach(hilo_servidor_memoria);
        }
    }
}

