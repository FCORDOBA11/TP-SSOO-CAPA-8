#include <utils/hello.h>

void saludar(char* quien) {
    printf("Hola desde %s!!\n", quien);
};



/*void* recibir_buffer(int* size, int socket_cliente){
	void* buffer;

	recv(socket_cliente, size, sizeof(int), MSG_WAITALL);
	buffer = malloc(*size);
	recv(socket_cliente, buffer, *size, MSG_WAITALL);

	return buffer;
}

void recibir_mensaje(int socket_cliente, t_log* logger){
	int size;
	char* buffer = recibir_buffer(&size, socket_cliente);
	log_info(logger, "Me llego el mensaje %s", buffer);
	free(buffer);
}
*/


void enviar_mensaje(char* mensaje, int socket_cliente){	
	t_paquete* paquete = malloc(sizeof(t_paquete));

	paquete->codigo_operacion = MENSAJE;
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = strlen(mensaje) + 1;
	paquete->buffer->stream = malloc(paquete->buffer->size);
	memcpy(paquete->buffer->stream, mensaje, paquete->buffer->size);

	int bytes = paquete->buffer->size + 2*sizeof(int);

	void* a_enviar = serializar_paquete(paquete, bytes);

	send(socket_cliente, a_enviar, bytes, 0);

	free(a_enviar);
	eliminar_paquete(paquete);
};

void eliminar_paquete(t_paquete* paquete){
	free(paquete->buffer->stream);
	free(paquete->buffer);
	free(paquete);
};

void* serializar_paquete(t_paquete* paquete, int bytes){
	void * magic = malloc(bytes);
	int desplazamiento = 0;

	memcpy(magic + desplazamiento, &(paquete->codigo_operacion), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(magic + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento+= paquete->buffer->size;

	return magic;
};
/* int crear_conexion(char *ip, char* puerto)
{
	struct addrinfo hints;
	struct addrinfo *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(ip, puerto, &hints, &server_info);

	// Ahora vamos a crear el socket.
	// int socket_cliente = 0;
	int socket_cliente = socket(server_info->ai_family, server_info->ai_socktype, server_info->ai_protocol);

	// Ahora que tenemos el socket, vamos a conectarlo
	connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);

	freeaddrinfo(server_info);

	return socket_cliente;
}*/

int esperar_conexion(int puerto,char* nombre, t_log* logger ){
    int servidor = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in direccion;
    direccion.sin_family = AF_INET;
    direccion.sin_addr.s_addr = INADDR_ANY;
    direccion.sin_port = htons(puerto);

    bind(servidor, (void*)&direccion, sizeof(direccion));
    listen(servidor, 10);

    log_info(logger, "Esperando conexion en %s (puerto %d)...", nombre, puerto);

    int cliente = accept(servidor, NULL, NULL);
    
    // recibir handshake
    uint32_t size;
    recv(cliente, &size, sizeof(uint32_t), MSG_WAITALL);
   
    char* buffer = malloc(size);
    recv(cliente, buffer, size, MSG_WAITALL);
    
    log_info(logger, "Conectado en %s: %s",nombre, buffer);

    return cliente;

};
/*int esperar_cliente(int socket_servidor)
{
	// Quitar esta línea cuando hayamos terminado de implementar la funcion
	//assert(!"no implementado!");

	// Aceptamos un nuevo cliente
	int socket_cliente = accept(socket_servidor,NULL, NULL);
	log_info(logger, "Se conecto un cliente!");

	return socket_cliente;
}*/
/*
void enviar_mensaje(char* mensaje, int socket_cliente)
{
	t_paquete* paquete = malloc(sizeof(t_paquete));

	paquete->codigo_operacion = MENSAJE;
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = strlen(mensaje) + 1;
	paquete->buffer->stream = malloc(paquete->buffer->size);
	memcpy(paquete->buffer->stream, mensaje, paquete->buffer->size);

	int bytes = paquete->buffer->size + 2*sizeof(int);

	void* a_enviar = serializar_paquete(paquete, bytes);

	send(socket_cliente, a_enviar, bytes, 0);

	free(a_enviar);
	eliminar_paquete(paquete);
}
*/
t_paquete* crear_paquete(op_code codigo) {
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = codigo;
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = 0;
    paquete->buffer->stream = NULL;
    return paquete;
}

void agregar_a_paquete(t_paquete* paquete, void* valor, int size) {
    paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + size);
    memcpy(paquete->buffer->stream + paquete->buffer->size, valor, size);
    paquete->buffer->size += size;
}

void enviar_paquete(t_paquete* paquete, int socket) {
    int bytes = sizeof(op_code) + sizeof(int) + paquete->buffer->size;
    void* a_enviar = malloc(bytes);
    int offset = 0;

    memcpy(a_enviar + offset, &(paquete->codigo_operacion), sizeof(op_code));
    offset += sizeof(op_code);
    memcpy(a_enviar + offset, &(paquete->buffer->size), sizeof(int));
    offset += sizeof(int);
    memcpy(a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    send(socket, a_enviar, bytes, 0);
    free(a_enviar);
}

t_paquete* recibir_paquete(int socket) {
    t_paquete* paquete = malloc(sizeof(t_paquete));
    int bytes_recibidos;

    bytes_recibidos = recv(socket, &(paquete->codigo_operacion), sizeof(op_code), 0);
    if (bytes_recibidos <= 0) {
        free(paquete);
        return NULL;
    }

    paquete->buffer = malloc(sizeof(t_buffer));
    bytes_recibidos = recv(socket, &(paquete->buffer->size), sizeof(int), 0);
    if (bytes_recibidos <= 0) {
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    paquete->buffer->stream = malloc(paquete->buffer->size);
    bytes_recibidos = recv(socket, paquete->buffer->stream, paquete->buffer->size, 0);
    if (bytes_recibidos <= 0) {
        free(paquete->buffer->stream);
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    return paquete;
}

int conectar(char* ip, int puerto) {

    int socket_io = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_io == -1) return -1;

    struct sockaddr_in direccion;
    direccion.sin_family = AF_INET;
    direccion.sin_port = htons(puerto);
    direccion.sin_addr.s_addr = inet_addr(ip);

    if (connect(socket_io, (void *)&direccion, sizeof(direccion)) != 0){
        close(socket_io);
        return -1;
    }

    return socket_io;
};

int iniciar_servidor(int puerto, t_log* logger) {
    int servidor = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in direccion;

    direccion.sin_family = AF_INET;
    direccion.sin_addr.s_addr = INADDR_ANY;
    direccion.sin_port = htons(puerto);

    if (bind(servidor, (void*)&direccion, sizeof(direccion)) != 0) {
        log_error(logger, "Error en bind para puerto %d", puerto);
        return -1;
    }

    listen(servidor, 10);
    log_info(logger, "Servidor escuchando en puerto %d", puerto);
    return servidor;
}

int aceptar_conexion(int servidor, t_log* logger, char* nombre) {
    int cliente = accept(servidor, NULL, NULL);
    log_info(logger, "Se conectó un cliente a %s", nombre);

    uint32_t size;
    recv(cliente, &size, sizeof(uint32_t), MSG_WAITALL);
    char* buffer = malloc(size);
    recv(cliente, buffer, size, MSG_WAITALL);

    log_info(logger, "🤝 Handshake recibido en %s: %s", nombre, buffer);
    free(buffer);

    return cliente;
}
