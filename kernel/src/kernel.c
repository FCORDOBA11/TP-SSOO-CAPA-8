
#include <stdio.h>
#include <stdlib.h>
#include <kernel.h>
#include <commons/config.h>
#include <commons/log.h>

extern char* IP_MEMORIA;
extern int PUERTO_MEMORIA = 0;
extern int PUERTO_ESCUCHA_DISPATCH = 0;
extern int PUERTO_ESCUCHA_INTERRUPT = 0;
extern int PUERTO_ESCUCHA_IO = 0;
extern char* ALGORITMO_CORTO_PLAZO;
extern char* ALGORITMO_INGRESO_A_READY;
extern int ALFA = 0;
extern int ESTIMACION_INICIA = 0;
extern int TIEMPO_SUSPENSION = 0;
extern char* LOG_LEVEL;


t_log* inicializar_kernel_log(void){
  kernel_log = log_create("kernel.log", "KERNEL", true, LOG_LEVEL_INFO);
  if (kernel_log == NULL) {
    perror("ERROR - NO HAY LOGGER"); //Mensaje de error
    exit(EXIT_FAILURE);
  }


  return kernel_log;
}

t_config* inicializar_kernel_config(void) {
  t_config* kernel_config = config_create("kernel.config");

  if (kernel_config == NULL) {
    perror("ERROR - NO HAY CONFIG");
    exit(EXIT_FAILURE);  // corta el programa
  }

  PUERTO_ESCUCHA_IO = config_get_int_value(kernel_config, "PUERTO_ESCUCHA_IO");
  IP_MEMORIA = config_get_string_value(kernel_config, "IP_MEMORIA");
  PUERTO_MEMORIA = config_get_int_value(kernel_config, "PUERTO_MEMORIA");
  PUERTO_ESCUCHA_INTERRUPT = config_get_int_value(kernel_config, "PUERTO_ESCUCHA_INTERRUPT");
  PUERTO_ESCUCHA_DISPATCH = config_get_int_value(kernel_config, "PUERTO_ESCUCHA_DISPATCH");
  ALGORITMO_CORTO_PLAZO= config_get_string_value(kernel_config,"ALGORITMO_CORTO_PLAZO");
  ALGORITMO_INGRESO_A_READY = config_get_string_value(kernel_config,"ALGORITMO_INGRESO_A_READY");
  //ip_CPU = config_get_string_value(config, "IP_CPU"); // Recibe IO

  return kernel_config;
}