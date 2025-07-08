#ifndef MEMORIA_USUARIO_H
#define MEMORIA_USUARIO_H

#include <stdint.h>
#include <string.h>
#include "memoria.h"

int bits_necesarios(int x);
int traducir_direccion_logica(proceso_mem* proc, uint32_t direccion_logica, int* marco, int* desplazamiento, t_log* logger);
void manejo_leer_memoria(int socket_cliente, t_log* logger);
void manejo_escribir_memoria(int socket_cliente, t_log* logger);
void manejo_memory_dump(int socket_cliente, t_log* logger);

#endif