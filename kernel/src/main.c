#include <utils/hello.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <commons/config.h>
#include <commons/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netinet/in.h>
#include <unistd.h>
#include<netdb.h>



int main(int argc, char* argv[]) {
    
    t_log* logger = log_create("kernel.log", "KERNEL", true, LOG_LEVEL_INFO); //Crea el .log
    t_config* config = config_create("kernel.config"); //lee el .config
  
    
    if(logger == NULL){
        perror("ERROR - NO HAY LOGGER"); //Mensaje de error
        return 1;
    } //Verifica que el log tenga un valor    
    
    if(config == NULL){
        perror("ERROR - NO HAY CONFIG");//Mensaje de error
        return 1;
    } //Verifica que el config tenga un valor

    saludar("kernel"); //Verificacion


    char* puerto_io = config_get_string_value(config, "PUERTO_ESCUCHA_IO"); //Espera IO
    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA"); //Espera CPU -Dispatch
    char* puerto_interrupt = config_get_string_value(config, "PUERTO_ESCUCHA_INTERRUPT"); //Espera CPU - Interrupt
    char* puerto_memoria = config_get_string_value(config, "PUERTO_MEMORIA");
    //printf("hola %d",puerto_io);
    //enviar_mensaje("kernel", puerto_memoria);
    //esperar_conexion(puerto_io, logger,"Kernel");
    log_info(logger, "Kernel esta activo %d", puerto);

    int socket_memoria = crear_conexion(ip_memoria, puerto_memoria);
    enviar_mensaje("valor", socket_memoria);
    // REVISAR
    recibir_mensaje(puerto_memoria, logger); // función que lea del socket
    log_info(logger, "Se conectó IO: %s");
    enviar_mensaje("OK", puerto_memoria);

    
    config_destroy(config);
    return 0;
}

int crear_conexion(char *ip, char *puerto)
{
    struct addrinfo hints;
	struct addrinfo *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(ip, puerto, &hints, &server_info);

	// Ahora vamos a crear el socket.
	//int socket_cliente = 0;
	int socket_cliente = socket(server_info->ai_family,
                         server_info->ai_socktype,
                         server_info->ai_protocol);

	// Ahora que tenemos el socket, vamos a conectarlo
	
	connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);	
	freeaddrinfo(server_info);

	return socket_cliente;
}