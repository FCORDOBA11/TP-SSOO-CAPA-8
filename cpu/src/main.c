#include <utils/hello.h>

int conectar_con(char* ip, int puerto);

int main(int argc, char* argv[]) {
    saludar("cpu");
    t_log* logger = log_create("cpu.log", "CPU", true, LOG_LEVEL_INFO); //Crea el .log
    t_config* config = config_create("cpu.config"); //lee el .config
    int cpu = config_get_int_value(config, "PUERTO_KERNEL_INTERRUPT");
    
    
    printf("hola %d", cpu); //test cpu


    char* ip = config_get_string_value(config, "IP_KERNEL");
    int puerto_dispatch = config_get_int_value(config, "PUERTO_KERNEL_DISPATCH");
    int puerto_interrupt = config_get_int_value(config, "PUERTO_KERNEL_INTERRUPT");

    int sock_dispatch = conectar_con(ip, puerto_dispatch);
    int sock_interrupt = conectar_con(ip, puerto_interrupt);

    //handshake
    // uint32_t size = strlen(id) + 1;
    // send(sock_dispatch, &size, sizeof(uint32_t), 0);
    // send(sock_dispatch, id, size, 0);

    // send(sock_interrupt, &size, sizeof(uint32_t), 0);
    // send(sock_interrupt, id, size, 0);

    // log_info(logger, "CPU '%s' conectada al Kernel por dispatch (%d) e interrupt (%d)", id, puerto_dispatch, puerto_interrupt);

    while (1) pause();

    return 0;
}

int conectar_con(char* ip, int puerto) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    strict sockaddr_in direccion;
    doreccopm.sin_family = AF_INET;
    direccion.sin_port = htons(puerto);
    direccion.sin_addr.s_addr = inet_addr(ip);

    connect(sock, (void*)&direccion, sizeof(direccion));
    return sock;
};