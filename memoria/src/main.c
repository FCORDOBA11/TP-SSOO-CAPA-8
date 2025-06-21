#include "utils/hello.h"
#include "memoria.h"

int server_escuchar(t_log* logger, int socket_servidor);

int main(int argc, char* argv[]) {
    t_log* memoria_log = inicializar_log();
    t_config* memoria_config = inicializar_config();
    inicializar_estructuras();

    pthread_t hilo_servidor_memoria;
    argumentos_servidor_memoria* arg = cargar_argumentos(memoria_log, PUERTO_MEMORIA);
    pthread_create(&hilo_servidor_memoria, NULL, atender_cliente, arg);
    pthread_join(hilo_servidor_memoria, NULL);

    
    destruir_estructuras();
    config_destroy(memoria_config);
    log_destroy(memoria_log);
    free(arg);
    free(PATH_SWAPFILE);
    free(LOG_LEVEL);
    free(DUMP_PATH);

    return 0;
}


int server_escuchar(t_log* logger, int socket_servidor) {
    //char* server_name = "Memoria"; // <-- no se usa
    int socket_cliente = esperar_cliente(logger, socket_servidor);

    // if (cliente_socket != -1) {
    //     //pthread_t hilo;
    //     int *args = malloc(sizeof(int));
    //     args = &cliente_socket;
    //     //pthread_create(&hilo, NULL, (void*) procesar_conexion, (void*) args);
    //     //pthread_detach(hilo);
    //     return 1;
    //}
    return socket_cliente;
}

