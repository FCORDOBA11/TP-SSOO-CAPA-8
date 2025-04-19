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
#include <netdb.h>

// int conectar(char* ip, int puerto);
int crear_conexion(char *ip, char *puerto);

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


    int puerto_io = config_get_int_value(config, "PUERTO_ESCUCHA_IO"); //Espera IO
    char* ip_memoria = config_get_string_value(config, "IP_MEMORIA"); // Recibe IO
    int puerto_memoria = config_get_int_value(config, "PUERTO_MEMORIA"); //Espera memoria
    int puerto_interrupt = config_get_int_value(config, "PUERTO_ESCUCHA_INTERRUPT"); //Espera CPU - Interrupt
    int puerto_dispatch = config_get_int_value(config, "PUERTO_ESCUCHA_DISPATCH"); //Espera CPU -Dispatch
    
    //printf("hola %d",puerto_io);
    

    //------------------------------
    
    //------------------------------

    // log_info(logger, "Kernel esta activo %d");
    // log_info(logger, puerto_io);
    
    
    //------------------------------------------------------------------------------------------
    /* MODULO MEMORIA */
    int socket_memoria = conectar(ip_memoria, puerto_memoria);
    if (socket_memoria == -1) {
        log_error(logger, "Fallo la conexión con la memoria.");
        return EXIT_FAILURE;
    }

    log_info(logger, "Conectado al memoria en %s:%d", "ip_memoria", puerto_memoria);

    log_info(logger, "Memoria conectada. Esperando peticiones...");
    char* handshake = "KERNEL";
    uint32_t size = strlen(handshake) + 1;
    send(socket_memoria, &size, sizeof(uint32_t), 0);
    send(socket_memoria, handshake, size, 0);
    log_info(logger, "Handshake enviado con nombre: %s", "kernel");


    
    int servidor_dispatch = iniciar_servidor(puerto_dispatch, logger);
    int servidor_interrupt = iniciar_servidor(puerto_interrupt, logger);
    
    if (servidor_dispatch == -1) {
        log_error(logger, "No se pudo iniciar servidor");
        return EXIT_FAILURE;
    }

    aceptar_conexion(servidor_dispatch, logger, "DISPATCH");
    aceptar_conexion(servidor_interrupt, logger, "INTERRUPT");
    esperar_conexion(puerto_io,"IO", logger);
    config_destroy(config);
    log_destroy(logger);
    return 0;
} 

    
    //------------------------------------------------------------------------------------------

    // REVISAR------------------------------------
    // enviar_mensaje("kernel", puerto_memoria);
    // int socket_memoria = crear_conexion(ip_memoria,puerto_memoria);
    // enviar_mensaje("valor", socket_memoria);
    // recibir_mensaje(puerto_memoria, logger);
     // función que lea del socket
    //----------------------------------------------------
    //log_info(logger, "Se conectó IO: %s");

    // enviar_mensaje("OK", puerto_memoria);
    // int servidor = socket(AF_INET, SOCK_STREAM, 0);
    // struct sockaddr_in direccion;
    // direccion.sin_family = AF_INET;
    // direccion.sin_addr.s_addr = INADDR_ANY;
    // direccion.sin_port = htons(puerto_io);

    // bind(servidor, (void*)&direccion, sizeof(direccion));
    // listen(servidor, 10);
    // while(1) {
    //      int cliente = accept(servidor, NULL, NULL);
    //      log_info(logger, "Nueva conexion aceptada");

    //  }
    // Enviar handshake (nombre del dispositivo)
    


int crear_conexion(char *ip, char *puerto){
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

// int conectar(char* ip, int puerto) {

//     int socket_io = socket(AF_INET, SOCK_STREAM, 0);
//     if (socket_io == -1)
//       return -1;


//     struct sockaddr_in direccion;
//     direccion.sin_family = AF_INET;
//     direccion.sin_port = htons(puerto);
//     direccion.sin_addr.s_addr = inet_addr(ip);

//     if (connect(socket_io, (void *)&direccion, sizeof(direccion)) != 0)
//     {
//         close(socket_io);
//         return -1;
//     }

//     return socket_io;
// };

