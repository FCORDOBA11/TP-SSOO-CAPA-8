#include "utils/hello.h"
#include "utils/protocolo.h"
#include <stdio.h>
#include <stdlib.h>
#include <commons/config.h>
#include <commons/log.h>
#include "cpu.h"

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

argumentos_conexion* cargar_argumentos(char* ip, t_log* logger, int  puerto, char* identificador) {
  argumentos_conexion* argumentos = malloc(sizeof(argumentos_conexion));
  argumentos->ip = ip;
  argumentos->logger = logger;
  argumentos->puerto = puerto;
  argumentos->identificador = identificador;
  return argumentos;
}

void* conectar_kernel_dispatch(void* args) {
  argumentos_conexion* data = (argumentos_conexion*)args;
  
  // Conexion al kernel
  int socket_dispatch = crear_conexion(data->logger, data->ip, data->puerto);
  if (socket_dispatch == -1) {
    log_error(data->logger, "Fallo la conexión con DISPATCH.");
    free(data);
    pthread_exit(NULL);
  }

  log_info(data->logger, "Conectado a DISPATCH en %s:%d", data->ip, data->puerto);
  log_info(data->logger, "%s conectada. Esperando peticiones...", data->identificador);

  // Enviar handshake
  char* handshake = data->identificador;
  uint32_t size = strlen(handshake) + 1;
  send(socket_dispatch, &size, sizeof(uint32_t), 0);
  send(socket_dispatch, handshake, size, 0);
  log_info(data->logger, "Handshake enviado con ID: %s", data->identificador);
  log_info(data->logger, "Conexión y handshake exitosos");

  // Recibir PCBs
  while (1) {
    log_info(data->logger, "Esperando PCB desde Kernel...");

    // recibo pcb de kernel
    // Primero recibe el tamaño a leer
    uint32_t size_paquete;
    int recvd = recv(socket_dispatch, &size_paquete, sizeof(uint32_t), MSG_WAITALL);
    if (recvd <= 0) {
      log_error(data->logger, "Fallo al recibir tamaño del paquete del Kernel.");
      break;
    }

    // Reservo buffer para el paquete
    void* buffer_paquete = malloc(size_paquete);
    if (!buffer_paquete) {
      log_error(data->logger, "No se pudo reservar memoria para paquete.");
      break;
    }

    // Recibo el stream completo del paquete
    recvd = recv(socket_dispatch, buffer_paquete, size_paquete, MSG_WAITALL);
    if (recvd <= 0) {
      log_error(data->logger, "Fallo al recibir paquete completo del Kernel.");
      free(buffer_paquete);
      break;
    }

    // Reconstruir paquete
    t_buffer* tbuffer = malloc(sizeof(t_buffer));
    tbuffer->size = size_paquete;
    tbuffer->stream = buffer_paquete;

    t_paquete paquete;
    paquete.buffer = tbuffer;

    // Desempaqueto el pcb
    pcb_t* pcb = desempaquetar_pcb_t(&paquete);

    if (pcb == NULL) {
      log_error(data->logger, "Error al desempaquetar PCB.");
      free(tbuffer);
      break;
    }

    log_info(data->logger, "## PID: %d - FETCH - Program Counter: %d", pcb->pid, pcb->pc);

    // Conexión a Memoria (efímera)
    int socket_memoria = crear_conexion(data->logger, IP_MEMORIA, PUERTO_MEMORIA);
    // checkeo de error
    if (socket_memoria == -1) {
      log_error(data->logger, "No se pudo conectar a Memoria para hacer FETCH");
      free(pcb);
      free(tbuffer);
      continue;
    }

    // Enviar el PC para obtener la instrucción
    send(socket_memoria, &(pcb->pc), sizeof(int), 0);

    // bloqueado hasta recibir la instrucción
    char instruccion_recibida[256]; 
    int recvd_instruccion = recv(socket_memoria, instruccion_recibida, sizeof(instruccion_recibida), MSG_WAITALL);
    if (recvd_instruccion <= 0) {
      log_error(data->logger, "Fallo al recibir instrucción de Memoria.");
      close(socket_memoria);
      free(pcb);
      continue;
    }

    // a modo debug
    log_info(data->logger, "Instrucción recibida sin decodificar: '%s'", instruccion_recibida);
    // FASE DECODE
    instruccion_decodificada_t* instruccion_decodificada = decodificar_instruccion(instruccion_recibida);
    // checkeo de error
    if (!instruccion_decodificada) {
      log_error(data->logger, "Error al decodificar instrucción.");
      close(socket_memoria);
      free(instruccion_decodificada);
      free(pcb);
      continue;
    }
    
    // a modo debug
    log_info(data->logger, "Instrucción decodificada: %s", instruccion_to_string(instruccion_decodificada->tipo));

    // FASE EXECUTE
    // solo para READ/WRITE
    mensaje_memoria_t mensaje;
    mensaje_memoria_t respuesta;

    switch (instruccion_decodificada->tipo) {
      // --------- INSTRUCCIONES NORMALES ---------- // 
      case NOOP:
        pcb->pc++;
        break;

      case WRITE:
        // COMUNICARSE CON MEMORIA A TRAVES DE SOCKETS
        send(socket_memoria, &(pcb->pid) , sizeof(int), 0); // PID

        int dir_fisica = atoi(instruccion_decodificada->argumentos[0]);
        send(socket_memoria, &dir_fisica, sizeof(int), 0); // DIRECCION A ESCRIBIR

        char* texto_a_escribir_memoria = instruccion_decodificada->argumentos[1];
        send(socket_memoria, texto_a_escribir_memoria, strlen(texto_a_escribir_memoria) + 1, 0); // DATOS A ESCRIBIR

        // NO SE QUE TIPO DE RESP
        char respuesta_memoria;
        recv(socket_memoria, &respuesta_memoria, sizeof(char), 0);

        if (respuesta.tipo == MEM_OK) {
          log_info(data->logger, "Escritura exitosa");
        }
        else {
          log_error(data->logger, "Error escribiendo memoria");
        }
        break;

      case READ:
        // COMUNICARSE CON MEMORIA A TRAVES DE SOCKETS

        send(socket_memoria, &(pcb->pid), sizeof(int), 0); // PID

        int dir_fisica_a_leer = atoi(instruccion_decodificada->argumentos[0]);
        send(socket_memoria, &dir_fisica_a_leer, sizeof(int), 0);
        // serializar mensaje antes de enviar
        int tamanio = instruccion_decodificada->argumentos[1];
        recv(socket_memoria, &tamanio, sizeof(int), 0);

        if (respuesta.tipo == MEM_OK) {
          log_info(data->logger, "Datos leídos: %.*s", respuesta.tamanio, respuesta.datos);
        }
        else {
          log_error(data->logger, "Error leyendo memoria");
        }

        break;

      case GOTO:
        int nuevo_pc = atoi(instruccion_decodificada->argumentos[0]);
        if (nuevo_pc == 0) {
          pcb->pc++;
        } else {
          pcb->pc = nuevo_pc;
        }
        break;

      // ---------------- INSTRUCCIONES PARA KERNEL ------------------------ // 
      case IO_SYS:
        // ENVIAR TIPO PRIMERO
        send(socket_dispatch, &(instruccion_decodificada->tipo_instruccion), sizeof(instruccion_t), 0);
        send(socket_dispatch, &(pcb->pid), sizeof(pbc), 0);

        /// NOMBRE DISPOTIVO
        char* nombre_dispositivo = instruccion_decodificada->argumentos[0];
        send(socket_dispatch, nombre_dispositivo, strlen(nombre_dispositivo) + 1, 0);
        // DURACION
        int duracion = atoi(instruccion_decodificada->argumentos[1]);
        send(socket_dispatch, duracion, sizeof(int), 0);
        break;

      case INIT_PROC_SYS:
        // ENVIAR TIPO PRIMERO
        send(socket_dispatch, &(instruccion_decodificada->tipo_instruccion), sizeof(instruccion_t), 0);
        send(socket_dispatch, &(pcb->pid), sizeof(pbc), 0);
        // NOMBRE PROCESO
        char* nombre_proceso = instruccion_decodificada->argumentos[0];
        send(socket_dispatch, nombre_proceso, strlen(nombre_proceso) + 1, 0);
        // TAMAÑO
        int tamanio_proceso = atoi(instruccion_decodificada->argumentos[1]);
        send(socket_dispatch, tamanio_proceso, sizeof(int), 0);

        break;

      case DUMP_MEMORY_SYS:
        // ENVIAR TIPO PRIMERO
        send(socket_dispatch, &(instruccion_decodificada->tipo_instruccion), sizeof(instruccion_t), 0);
        send(socket_dispatch, &(pcb->pid), sizeof(pbc), 0);

        break;

      case EXIT_SYS:
        // ENVIAR TIPO PRIMERO
        send(socket_dispatch, &(instruccion_decodificada->tipo_instruccion), sizeof(instruccion_t), 0);
        send(socket_dispatch, &(pcb->pid), sizeof(pbc), 0);

        break;

      default:
        log_error(data->logger, "Instrucción inválida");
    }
 
    // LIBERAR RECURSOS
    free(instruccion_decodificada); // puntero instruccion
    free(pcb); // puntero pcb
    free(tbuffer->stream); // puntero
    free(tbuffer); //
    
    close(socket_memoria); // conexión efímera con Memoria
  }

  free(data);
  pthread_exit(NULL);
}

void* conectar_kernel_interrupt(void* args) {
  argumentos_conexion* data = (argumentos_conexion*)args;
  int socket_dispatch = crear_conexion(data->logger, data->ip, data->puerto);
  if (socket_dispatch == -1) {
    log_error(data->logger, "Fallo la conexión con INTERRUPT.");
    pthread_exit(NULL);
  }

  log_info(data->logger, "Conectado a INTERRUPT en %s:%d", data->ip, data->puerto);
  log_info(data->logger, "%s conectada. Esperando peticiones...", data->identificador);
  char* handshake = data->identificador;
  uint32_t size = strlen(handshake) + 1;
  send(socket_dispatch, &size, sizeof(uint32_t), 0);
  send(socket_dispatch, handshake, size, 0);
  log_info(data->logger, "Handshake enviado con ID: %s", data->identificador);
  log_info(data->logger, "Conexión y handshake exitosos");

  return NULL;
}

// FUNCION DECODE
instruccion_decodificada_t* decodificar_instruccion(const char* instruccion_recibida) {
  // copio la instruccion recibida
  char instruccion_a_decodificar[MAX_LINEA];
  strncpy(instruccion_a_decodificar, instruccion_recibida, MAX_LINEA);
  instruccion_a_decodificar[strcspn(instruccion_a_decodificar, "\r\n")] = '\0';

  // defino un vector para ir guardando argumentos
  char* vector_instruccion_argumentos[MAX_ARGS + 1];
  int cantArgs = 0;
  char* argumento = strtok(instruccion_a_decodificar, " ");
  while (argumento && cantArgs < MAX_ARGS + 1) {
    vector_instruccion_argumentos[cantArgs++] = argumento;
    argumento = strtok(NULL, " ");
  }
  if (cantArgs == 0) return NULL;  // Línea vacía o mal formada

  instruccion_decodificada_t* instruccion = malloc(sizeof(instruccion_decodificada_t));
  if (!instruccion) return NULL;

  instruccion->tipo_instruccion = instruccion_string_a_enum(vector_instruccion_argumentos[0]);
  instruccion->cantidad_argumentos = cantArgs - 1;

  for (int i = 0; i < instruccion->cantidad_argumentos; i++) {
    strncpy(instruccion->argumentos[i], vector_instruccion_argumentos[i + 1], MAX_ARG_LENGTH);
    instruccion->argumentos[i][MAX_ARG_LENGTH - 1] = '\0'; // asegurar fin de cadena
  }

  return instruccion;
}

instruccion_t instruccion_string_a_enum(char* instruccion_string) {
  if (strcmp(instruccion_string, "NOOP") == 0) return NOOP;
  if (strcmp(instruccion_string, "WRITE") == 0) return WRITE;
  if (strcmp(instruccion_string, "READ") == 0) return READ;
  if (strcmp(instruccion_string, "GOTO") == 0) return GOTO;
  if (strcmp(instruccion_string, "IO_SYS") == 0) return IO_SYS;
  if (strcmp(instruccion_string, "INIT_PROC_SYS") == 0) return INIT_PROC_SYS;
  if (strcmp(instruccion_string, "DUMP_MEMORY_SYS") == 0) return DUMP_MEMORY_SYS;
  if (strcmp(instruccion_string, "EXIT_SYS") == 0) return EXIT_SYS;
  return INVALID_INSTRUCTION;
}

char* instruccion_to_string(instruccion_t tipo) {
  switch (tipo) {
    case NOOP: return "NOOP";
    case WRITE: return "WRITE";
    case READ: return "READ";
    case GOTO: return "GOTO";
    case IO_SYS: return "IO";
    case INIT_PROC_SYS: return "INIT_PROC";
    case DUMP_MEMORY_SYS: return "DUMP_MEMORY";
    case EXIT_SYS: return "EXIT";
    default: return "INSTRUCCION_INVALIDA";
  }
}