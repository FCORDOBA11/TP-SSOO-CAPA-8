#include "utils/hello.h"
#include <stdio.h>
#include <stdlib.h>
#include <commons/config.h>
#include <commons/log.h>

char* IP_MEMORIA;
int PUERTO_MEMORIA = 0;
char* IP_KERNEL;
int PUERTO_KERNEL_DISPATCH = 0;
int PUERTO_KERNEL_INTERRUPT = 0;
int ENTRADAS_TLB = 0;
char* REEMPLAZO_TLB;
int ENTRADAS_CACHE = 0;
char* REEMPLAZO_CACHE;
int RETARDO_CACHE = 0;
char* LOG_LEVEL;

t_log* inicializar_cpu_log(char* identificador_cpu){
  char log_identificador_cpu[64];
  snprintf(log_identificador_cpu, sizeof(log_identificador_cpu), "%s.log", identificador_cpu);
  t_log* cpu_log = log_create(log_identificador_cpu, identificador_cpu, true, LOG_LEVEL_INFO); //Crea el .log
  if (cpu_log == NULL) {
    perror("ERROR - NO HAY LOGGER"); //Mensaje de error
    exit(EXIT_FAILURE);
  }


  return cpu_log;
}

t_config* inicializar_cpu_config(void) {
  t_config* cpu_config = config_create("config/cpu.config");

  if (cpu_config == NULL) {
    perror("ERROR - NO HAY CONFIG");
    exit(EXIT_FAILURE);  // corta el programa
  }

  IP_KERNEL = config_get_string_value(cpu_config, "IP_KERNEL");
  IP_MEMORIA = config_get_string_value(cpu_config, "IP_MEMORIA");
  PUERTO_MEMORIA = config_get_int_value(cpu_config, "PUERTO_MEMORIA");
  PUERTO_KERNEL_INTERRUPT = config_get_int_value(cpu_config, "PUERTO_KERNEL_INTERRUPT");
  PUERTO_KERNEL_DISPATCH = config_get_int_value(cpu_config, "PUERTO_KERNEL_DISPATCH");
  //ip_CPU = config_get_string_value(config, "IP_CPU"); // Recibe IO

  return cpu_config;
}

void *hilo_kernel(void *args)
{
  cpu_args_t *datos = (cpu_args_t *)args;

  int socket = crear_conexion(datos->logger, IP_KERNEL, datos->puerto);
  if (socket <= 0)
  {
    log_error(datos->logger, "Fallo conexión al Kernel (puerto %d)", datos->puerto);
    free(datos);
    return NULL;
  }

  enviar_handshake(datos->logger, socket, datos->identificador);

  if (datos->es_dispatch)
  {
    ciclo_de_instruccion(socket, datos->logger); // Lo definís vos
  }
  else
  {
    escuchar_interrupt(socket, datos->logger); // Lo definís vos
  }

  free(datos);
  return NULL;
}