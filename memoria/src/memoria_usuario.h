#ifndef MEMORIA_USUARIO_H
#define MEMORIA_USUARIO_H

#include <stdint.h>
#include <string.h>
#include "memoria.h"

proceso_mem* buscar_proceso_por_pid(int pid);
void manejo_leer_memoria(int socket_cliente, t_log* logger, t_paquete* paquete);
void manejo_escribir_memoria(int socket_cliente, t_log* logger, t_paquete* paquete);
void manejo_memory_dump(int socket_cliente, t_log* logger, t_paquete* paquete);

#endif