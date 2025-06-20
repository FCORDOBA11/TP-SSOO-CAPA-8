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

bool hay_interrupcion = false;
int pid_interrumpido = -1;
pthread_mutex_t mutex_interrupcion = PTHREAD_MUTEX_INITIALIZER;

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

argumentos_conexion* cargar_argumentos(char* ip, t_log* logger, int  puerto, char* identificador, char* nombre_conexion) {
  argumentos_conexion* argumentos = malloc(sizeof(argumentos_conexion));
  argumentos->ip = ip;
  argumentos->logger = logger;
  argumentos->puerto = puerto;
  argumentos->identificador = identificador;
  argumentos->nombre_conexion = nombre_conexion;
  return argumentos;
}

void* conectar_kernel_dispatch(void* args) {
  argumentos_conexion* data = (argumentos_conexion*)args;
  
  // Conexion al kernel
  int socket_dispatch = conectar_y_hacer_handshake_con_kernel(data);

  // Recibir PCBs
  while (1) {
    log_info(data->logger, "Esperando PCB desde Kernel...");

    pcb_t* pcb = recibir_pcb(socket_dispatch, data);

    log_info(data->logger, "## PID: %d - FETCH - Program Counter: %d", pcb->pid, pcb->pc);

    int* socket_memoria = conexion_con_memoria(data, IP_MEMORIA, PUERTO_MEMORIA);
    if (socket_memoria == -1) {
      destruir_pcb(pcb);
      continue;
    }

    char* instruccion_recibida = recibir_instruccion_de_memoria(socket_memoria, pcb->pc);
    // a modo debug
    log_info(data->logger, "Instrucción recibida sin decodificar: '%s'", instruccion_recibida);

    // FASE DECODE
    instruccion_decodificada_t* instruccion_decodificada = decodificar_instruccion(instruccion_recibida);
    // checkeo de error
    if (!instruccion_decodificada) {
      log_error(data->logger, "Error al decodificar instrucción.");
      close(socket_memoria);
      free(instruccion_decodificada);
      destruir_pcb(pcb);
      continue;
    }
    
    // a modo debug
    log_info(data->logger, "Instrucción decodificada: %s", instruccion_a_string(instruccion_decodificada->tipo_instruccion));
  

    // FASE EXECUTE
    // solo para READ/WRITE
    ejecutar_instruccion(instruccion_decodificada, socket_memoria, pcb, data);

    // CHEQUEAR INTERRUPCIONES
    pthread_mutex_lock(&mutex_interrupcion);
    bool interrumpir = hay_interrupcion && (pid_interrumpido == pcb->pid);
    if (interrumpir) {
      hay_interrupcion = false;
    }
    pthread_mutex_unlock(&mutex_interrupcion);

    if (interrumpir) {
      // enviar PID y PC al kernel para notificar interrupción
      send(socket_dispatch, &(pcb->pid), sizeof(int), 0);
      send(socket_dispatch, &(pcb->pc), sizeof(int), 0);
      log_info(data->logger, "Interrupción enviada al Kernel para PID %d", pcb->pid);

      destruir_pcb(pcb);
      break; 
    }

    // si no hubo interrupción, continuar normal
    if(modificar_pc){
      pcb->pc++;
    }

 
    // LIBERAR RECURSOS
    free(instruccion_decodificada); // puntero instruccion
    destruir_pcb(pcb); // puntero pcb
    close(socket_memoria); // conexión efímera con Memoria
  }

  free(data);
  pthread_exit(NULL);
}

void* ejecutar_instruccion(instruccion_decodificada_t* inst_dec, int* socket_memoria, pcb_t* pcb, argumentos_conexion* data) {

  char* argumentos_str = formatear_argumentos(inst_dec);
  log_info(data->logger, "## PID: %d - Ejecutando: %s - <PARAMETROS>", pcb->pid, instruccion_a_string(inst_dec->tipo_instruccion), argumentos_str);
  free(argumentos_str);

  bool modificar_pc = true;
  switch (inst_dec->tipo_instruccion) {
    // --------- INSTRUCCIONES NORMALES ---------- // 
    case NOOP:
      // No hace nada
      break;

    case WRITE:
      mensaje_memoria_t respuesta = ejecutar_write(inst_dec, socket_memoria, pcb);

      if (respuesta.tipo == MEM_OK) {
        log_info(data->logger, "Escritura exitosa");
      }
      else {
        log_error(data->logger, "Error escribiendo memoria");
      }

      break;

    case READ:
      mensaje_memoria_t respuesta = ejecutar_read(inst_dec, socket_memoria, pcb);

      if (respuesta.tipo == MEM_OK) {
        log_info(data->logger, "Datos leídos: %.*s", respuesta.tamanio, respuesta.datos);
      }
      else {
        log_error(data->logger, "Error leyendo memoria");
      }
      
      break;

    case GOTO:
      int nuevo_pc = atoi(inst_dec->argumentos[0]);
      pcb->pc = nuevo_pc;
      modificar_pc = false;
      break;

    // ---------------- INSTRUCCIONES PARA KERNEL ------------------------ // 
    case IO_SYS:
      break;
    case INIT_PROC_SYS:
      break;
    case DUMP_MEMORY_SYS:
      mandar_instruccion_a_cpu(inst_dec, socket_dispatch);
      break;

    case EXIT_SYS:
      // ENVIAR TIPO PRIMERO
      send(socket_dispatch, &(inst_dec->tipo_instruccion), sizeof(instruccion_t), 0);
      send(socket_dispatch, &(pcb->pid), sizeof(int), 0);

      break;

    default:
      log_error(data->logger, "Instrucción inválida");
  }
}

mensaje_memoria_t ejecutar_write(instruccion_decodificada_t* inst_dec, int* socket_memoria, pcb_t* pcb) {
  // COMUNICARSE CON MEMORIA A TRAVES DE SOCKETS
  mensaje_memoria_t respuesta;

  send(socket_memoria, &(pcb->pid) , sizeof(int), 0); // PID

  int dir_fisica = atoi(inst_dec->argumentos[0]);
  send(socket_memoria, &dir_fisica, sizeof(int), 0); // DIRECCION A ESCRIBIR

  char* texto_a_escribir_memoria = inst_dec->argumentos[1];
  send(socket_memoria, texto_a_escribir_memoria, strlen(texto_a_escribir_memoria) + 1, 0); // DATOS A ESCRIBIR

  // NO SE QUE TIPO DE RESP
  char respuesta_memoria;
  recv(socket_memoria, &respuesta_memoria, sizeof(char), 0);

  return respuesta;
}

mensaje_memoria_t ejecutar_read(instruccion_decodificada_t* inst_dec, int* socket_memoria, pcb_t* pcb) {
  // COMUNICARSE CON MEMORIA A TRAVES DE SOCKETS
  mensaje_memoria_t respuesta;

  send(socket_memoria, &(pcb->pid), sizeof(int), 0); // PID

  int dir_fisica_a_leer = atoi(inst_dec->argumentos[0]);
  send(socket_memoria, &dir_fisica_a_leer, sizeof(int), 0);
  // serializar mensaje antes de enviar
  int tamanio = atoi(inst_dec->argumentos[1]);
  recv(socket_memoria, &tamanio, sizeof(int), 0);

  return respuesta;
}

void* conectar_kernel_interrupt(void* args) {
  argumentos_conexion* data = (argumentos_conexion*)args;
  int socket_interrupt = conectar_y_hacer_handshake_con_kernel(data);

  while(1){
    int pid_recibido;
    if (recv(socket_interrupt, &pid_recibido, sizeof(int), 0) <= 0) {
      log_error(data->logger, "Fallo recepción en INTERRUPT");
      break;
    }

    pthread_mutex_lock(&mutex_interrupcion);
    hay_interrupcion = true;
    pid_interrumpido = pid_recibido;
    pthread_mutex_unlock(&mutex_interrupcion);

    log_info(data->logger, "## Llega interrupción al puerto Interrupt");
  }


  pthread_exit(NULL);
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

char* instruccion_a_string(instruccion_t tipo) {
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

void mandar_instruccion_a_cpu(instruccion_decodificada_t* instruccion, int modulo) {
  t_paquete* paquete = crear_paquete(INSTRUCCION);
  empaquetar_instruccion(paquete, instruccion);
  enviar_paquete(paquete, modulo);
  eliminar_paquete(paquete);
  return;
}

void empaquetar_instruccion(t_paquete* paquete, instruccion_decodificada_t* instruccion) {
  agregar_a_paquete(paquete, &(instruccion->tipo_instruccion), sizeof(instruccion_t));
  agregar_a_paquete(paquete, &(instruccion->cantidad_argumentos), sizeof(int));
  for (int i = 0; i < instruccion->cantidad_argumentos; i++) {
    int arg_len = strlen(instruccion->argumentos[i]) + 1;
    agregar_a_paquete(paquete, &arg_len, sizeof(int)); // primero el largo
    agregar_a_paquete(paquete, instruccion->argumentos[i], arg_len); // después el string
  }
}

int conexion_con_memoria(argumentos_conexion* data, char* ip, int puerto){
  // Conexión a Memoria (efímera)
  int socket_memoria = crear_conexion(data->logger, IP_MEMORIA, PUERTO_MEMORIA);

  return socket_memoria;
}

char* recibir_instruccion_de_memoria(int socket, int pc) {
  // Enviar el PC para obtener la instrucción
  send(socket, &pc, sizeof(int), 0);

  uint32_t size;
  if (recv(socket, &size, sizeof(uint32_t), MSG_WAITALL) <= 0)
    return NULL;

  char* instruccion = malloc(size);
  if (!instruccion)
    return NULL;

  if (recv(socket, instruccion, size, MSG_WAITALL) <= 0) {
    free(instruccion);
    return NULL;
  }

  return instruccion; // No te olvides de hacer free luego
}

int conectar_y_hacer_handshake_con_kernel(argumentos_conexion* data) {
  // Conexion al kernel
  int socket = crear_conexion(data->logger, data->ip, data->puerto);
  if (socket == -1) {
    log_error(data->logger, "Fallo la conexión con %s.", data->nombre_conexion);
    free(data);
    pthread_exit(NULL);
  }

  log_info(data->logger, "Conectado a %s en %s:%d", data->nombre_conexion, data->ip, data->puerto);
  log_info(data->logger, "%s conectada. Esperando peticiones...", data->identificador);

  // Enviar handshake
  char* handshake = data->identificador;
  uint32_t size = strlen(handshake) + 1;
  send(socket, &size, sizeof(uint32_t), 0);
  send(socket, handshake, size, 0);
  log_info(data->logger, "Handshake enviado con ID: %s", data->identificador);
  log_info(data->logger, "Conexión y handshake exitosos");

  return socket;
}

pcb_t* recibir_pcb(int socket_dispatch, argumentos_conexion* data) {
  uint32_t size_paquete;
  if (recv(socket_dispatch, &size_paquete, sizeof(uint32_t), MSG_WAITALL) <= 0) {
    log_error(data->logger, "Fallo al recibir tamaño del paquete del Kernel.");
    return NULL;
  }

  void* buffer_paquete = malloc(size_paquete);
  if(!buffer_paquete) return NULL;

  // Recibo el stream completo del paquete
  if (recv(socket_dispatch, buffer_paquete, size_paquete, MSG_WAITALL) <= 0) {
    log_error(data->logger, "Fallo al recibir paquete completo del Kernel.");
    free(buffer_paquete);
    return NULL;
  }

  t_buffer* tbuffer = malloc(sizeof(t_buffer));
  if (!tbuffer) {
    free(buffer_paquete);
    return NULL;
  }

  tbuffer->size = size_paquete;
  tbuffer->stream = buffer_paquete;

  t_paquete paquete;
  paquete.buffer = tbuffer;

  pcb_t* pcb = desempaquetar_pcb_t(&paquete);

  free(tbuffer->stream);
  free(tbuffer);

  return pcb;
}

char* formatear_argumentos(instruccion_decodificada_t* instruccion) {
  if (!instruccion || !instruccion->argumentos || instruccion->cantidad_argumentos == 0)
    return strdup("");

  size_t total_len = 0;
  for (int i = 0; i < instruccion->cantidad_argumentos; i++) {
    total_len += strlen(instruccion->argumentos[i]) + 1; // espacio o null
  }

  char* resultado = malloc(total_len);
  if (!resultado) return NULL;

  resultado[0] = '\0';

  for (int i = 0; i < instruccion->cantidad_argumentos; i++) {
    strcat(resultado, instruccion->argumentos[i]);
    if (i < instruccion->cantidad_argumentos - 1) {
      strcat(resultado, " ");
    }
  }

  return resultado;
}