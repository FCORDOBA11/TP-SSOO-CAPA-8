#ifndef KERNEL_H
#define KERNEL_H

#include "utils/hello.h"
#include <commons/config.h>
#include <commons/log.h>

char* IP_MEMORIA;
int PUERTO_MEMORIA;
int PUERTO_ESCUCHA_DISPATCH;
int PUERTO_ESCUCHA_INTERRUPT;
int PUERTO_ESCUCHA_IO;
char* ALGORITMO_CORTO_PLAZO;
char* ALGORITMO_INGRESO_A_READY;
int ALFA;
int ESTIMACION_INICIAL;
int TIEMPO_SUSPENSION;
char* LOG_LEVEL;
t_log* kernel_log;

/*typedef enum{
    FIFO,
    PMCP,
    SRT,
    SJF,
}algoritmos_plani;*/ //no hacee falta porquese cmpran directamente

// Funciones para inicializar log y configuración
t_log* inicializar_kernel_log(void);
t_config* inicializar_kernel_config(void);
bool solicitar_inicio_proceso_memoria(int pid, int tamanio);
#endif