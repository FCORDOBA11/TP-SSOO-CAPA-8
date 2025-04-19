#include <utils/hello.h>

int conectar(char* ip, int puerto);

int main(int argc, char* argv[]) {

    if (argc != 2) {
        printf("Uso: %s [identificador_cpu]\n", argv[0]);
        return EXIT_FAILURE;
    }

    char* id = argv[1];

    t_log* logger = log_create("cpu.log", "CPU", true, LOG_LEVEL_INFO); //Crea el .log
    t_config* config = config_create("/home/utnso/Desktop/tp-1c/tp-2025-1c-Capa-8/cpu/cpu.config"); //lee el .config
    
    int cpu = 1;
    printf("hola %d", cpu); //test cpu


    char* ip_kernel = config_get_string_value(config, "IP_KERNEL");
    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA");
    int puerto_dispatch = config_get_int_value(config, "PUERTO_KERNEL_DISPATCH");
    int puerto_interrupt = config_get_int_value(config, "PUERTO_KERNEL_INTERRUPT");
    int puerto_memoria = config_get_int_value(config, "PUERTO_MEMORIA");

    uint32_t size = strlen(id) + 1;
    // HANDSHAKE KERNEL
    int sock_dispatch = conectar(ip_kernel, puerto_dispatch);
    send(sock_dispatch, &size, sizeof(uint32_t), 0);
    send(sock_dispatch, id, size, 0);
    // shutdown(sock_dispatch,SHUT_RDWR);
    
    int sock_memoria = conectar(ip_memoria, puerto_memoria);
    send(sock_memoria, &size, sizeof(uint32_t), 0 );
    send(sock_memoria, id, size, 0);
    // shutdown(sock_memoria,SHUT_RDWR);

    int sock_interrupt = conectar(ip_kernel, puerto_interrupt);
    send(sock_interrupt, &size, sizeof(uint32_t), 0);
    send(sock_interrupt, id, size, 0);
    // shutdown(sock_interrupt,SHUT_RDWR);
    

    log_info(logger, "CPU '%s' conectada al Kernel por dispatch (%d) e interrupt (%d)", id, puerto_dispatch, puerto_interrupt);

    //while (1) pause();

    return 0;
}