#ifndef CPU_H
#define CPU_H

#include <commons/config.h>
#include <commons/log.h>


extern char* IP_MEMORIA;
extern int PUERTO_MEMORIA;
extern char* IP_KERNEL;
extern int PUERTO_KERNEL_DISPATCH;
extern int PUERTO_KERNEL_INTERRUPT;
extern int ENTRADAS_TLB;
extern char* REEMPLAZO_TLB;
extern int ENTRADAS_CACHE;
extern char* REEMPLAZO_CACHE;
extern int RETARDO_CACHE;
extern char* LOG_LEVEL;

// Funciones para inicializar log y configuración
t_log* inicializar_cpu_log(char* identificador_cpu);
t_config* inicializar_cpu_config(void);

typedef struct{
  char* identificador;
  t_log* logger;
  int puerto;
  int es_dispatch;
}cpu_args_t;

#endif