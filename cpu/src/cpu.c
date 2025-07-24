#include <pthread.h>
#include <math.h>
#include "cpu.h"
#include "../../utils/src/utils/manejo_pcb.h"
#include "../../kernel/src/include/estructuras.h"


bool hay_interrupcion = false;
int pid_interrumpido = -1;
pthread_mutex_t mutex_interrupcion = PTHREAD_MUTEX_INITIALIZER;
// INFO PARA TRADUCIR DIRECCIONES
// INFO DE CONFIG MEMORIA
int puntero_clock = 0; // apunta a la prox entrada;
entrada_cache_t* CACHE = NULL;
entrada_tlb_t* TLB = NULL;
extern t_list* puntero_de_reemplazo_chache;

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

//VERSION NUEVA
cpu_config_t* inicializar_cpu_config(void){
  t_config* cpu_config = config_create("config/cpu.config");
  t_config* memoria_config = config_create("../memoria/memoria.config");

  if(memoria_config == NULL){
    perror("ERROR - NO HAY CONFIG MEMORIA");
    exit(EXIT_FAILURE);  // corta el programa
  }

  if (cpu_config == NULL) {
    perror("ERROR - NO HAY CONFIG");
    exit(EXIT_FAILURE);  // corta el programa
  }

  cpu_config_t* config = malloc(sizeof(cpu_config_t));

  config->ip_kernel = config_get_string_value(cpu_config, "IP_KERNEL");
  config->ip_memoria = config_get_string_value(cpu_config, "IP_MEMORIA");
  config->puerto_memoria = config_get_int_value(cpu_config, "PUERTO_MEMORIA");
  config->puerto_kernel_interrupt = config_get_int_value(cpu_config, "PUERTO_KERNEL_INTERRUPT");
  config->puerto_kernel_dispatch = config_get_int_value(cpu_config, "PUERTO_KERNEL_DISPATCH");
  config->entradas_tlb = config_get_int_value(cpu_config, "ENTRADAS_TLB");
  config->reemplazo_tlb = config_get_string_value(cpu_config, "REEMPLAZO_TLB");
  config->reemplazo_cache = config_get_string_value(cpu_config, "REEMPLAZO_CACHE");
  config->entradas_cache = config_get_int_value(cpu_config, "ENTRADAS_CACHE");
  config->retardo_cache = config_get_int_value(cpu_config, "RETARDO_CACHE");
  config->log_level = config_get_string_value(cpu_config, "LOG_LEVEL");

  config->entradas_tabla = config_get_int_value(memoria_config, "ENTRADAS_POR_TABLA");
  config->tam_pagina = config_get_int_value(memoria_config, "TAM_PAGINA");
  config->niveles = config_get_int_value(memoria_config, "CANTIDAD_NIVELES");

  config->configuracion = cpu_config;
  config->config_mem = memoria_config;
  
  return config;
}

argumentos_conexion_cpu* cargar_argumentos_cpu(cpu_config_t* config, t_log* logger, char* identificador, char* nombre_conexion) {
  argumentos_conexion_cpu* argumentos = malloc(sizeof(argumentos_conexion_cpu));
  argumentos->config = config;
  argumentos->logger = logger;
  argumentos->identificador = identificador;
  argumentos->nombre_conexion = nombre_conexion;
  return argumentos;
}

void* conectar_kernel_dispatch(void* args) {
  argumentos_conexion_cpu* data = (argumentos_conexion_cpu*)args;
  // Conexion al kernel
  int socket_dispatch = conectar_y_hacer_handshake_con_kernel(data);
  ///NEW
  int socket_memoria = conexion_con_memoria(data);
  op_code codigo= CPU;
  send(socket_memoria, &codigo, sizeof(op_code), 0);
  // Recibir PCBs
  while (1) {
    log_info(data->logger, "Esperando PCB desde Kernel...");

    pc_pid_proceso_t* pc_pid_proceso = recibir_pc_pid(socket_dispatch, data);
    if(pc_pid_proceso == NULL) {
      log_error(data->logger, "Error al recibir PCB del Kernel.");
      continue;
    }

    bool proceso_activo = true;

    while(proceso_activo){
    log_info(data->logger, "## PID: %d - FETCH - Program Counter: %d", pc_pid_proceso->pid, pc_pid_proceso->pc);

      // conexion con memoria abierta
      //printf("DEBUG SOCKET MEMORIA PRIMERA CONEXION: %d\n", socket_memoria);

      if (socket_memoria == -1) {
        log_info(data->logger,"problemon ccon lo de el socket");
        continue;
      } 
      

      char* instruccion_recibida = recibir_instruccion_de_memoria(socket_memoria, pc_pid_proceso->pc,pc_pid_proceso->pid);
      // a modo debug
    
      log_info(data->logger, "Instrucción recibida sin decodificar: '%s'", instruccion_recibida);

      // FASE DECODE
      instruccion_t* instruccion_decodificada = decodificar_instruccion(instruccion_recibida);
      free(instruccion_recibida);

      
      if (!instruccion_decodificada) {
        log_error(data->logger, "Error al decodificar instrucción.");
        free(pc_pid_proceso);
        continue;
      }

      // a modo debug
      log_info(data->logger, "Instrucción decodificada: %s", instruccion_a_string(instruccion_decodificada->tipo_instruccion));

      // FASE EXECUTE
      ejecutar_instruccion(instruccion_decodificada, socket_memoria, socket_dispatch, pc_pid_proceso, data);
      // CHEQUEAR INTERRUPCIONES
      pthread_mutex_lock(&mutex_interrupcion);
      bool interrumpir = hay_interrupcion && (pid_interrumpido == pc_pid_proceso->pid);
      if (interrumpir) {
        hay_interrupcion = false;
      }
      pthread_mutex_unlock(&mutex_interrupcion);
      
      if (interrumpir) {
        limpiar_cache(pc_pid_proceso->pid, CACHE, data->config->entradas_cache, socket_memoria, data);
        // enviar PID y PC al kernel para notificar interrupción

        t_paquete* paquete = crear_paquete(INTERRUPCION);
        // PID Y PC
        agregar_a_paquete(paquete, &pc_pid_proceso->pid, sizeof(int));
        agregar_a_paquete(paquete, &pc_pid_proceso->pc, sizeof(int));

        enviar_paquete(paquete, socket_dispatch);
        eliminar_paquete(paquete);

        proceso_activo = false;
        break;
      }

      // revisar si fue syscall
      if (instruccion_decodificada->tipo_instruccion == EXIT_SYS || instruccion_decodificada->tipo_instruccion == IO_SYS || 
        instruccion_decodificada->tipo_instruccion == INIT_PROC_SYS || instruccion_decodificada->tipo_instruccion == DUMP_MEMORY_SYS) {
        proceso_activo = false;
      } 



      // LIBERAR RECURSOS
      free(instruccion_decodificada); // puntero instruccion
    }

    free(pc_pid_proceso);
    
  }

  close(socket_dispatch);
  close(socket_memoria);
  free(data);
  pthread_exit(NULL);
}

void* conectar_kernel_interrupt(void* args) {
  argumentos_conexion_cpu* data = (argumentos_conexion_cpu*)args;
  int socket_interrupt = conectar_y_hacer_handshake_con_kernel(data);

  while (1) {
    int pid_recibido;
    if (recv(socket_interrupt, &pid_recibido, sizeof(int), MSG_WAITALL) <= 0) {
      log_error(data->logger, "Fallo recepción en INTERRUPT");
      break;
    }

    pthread_mutex_lock(&mutex_interrupcion);
    hay_interrupcion = true;
    pid_interrumpido = pid_recibido;
    pthread_mutex_unlock(&mutex_interrupcion);

    log_info(data->logger, "## Llega interrupción al puerto Interrupt");
  }

  free(data);
  pthread_exit(NULL);
}

void ejecutar_instruccion(instruccion_t* inst_dec, int socket_memoria, int socket_dispatch, pc_pid_proceso_t* pc_pid_proceso, argumentos_conexion_cpu* data) {
  char* argumentos_str = formatear_argumentos(inst_dec);
  log_info(data->logger, "## PID: %d - Ejecutando: %s - %s", pc_pid_proceso->pid, instruccion_a_string(inst_dec->tipo_instruccion), argumentos_str);
  free(argumentos_str);

  op_code codigo_operacion;
  t_paquete* paquete = NULL;

  switch (inst_dec->tipo_instruccion) {
    // --------- INSTRUCCIONES NORMALES ---------- // 
    case NOOP:
      // No hace nada
      pc_pid_proceso->pc++;
      break;

    case WRITE:
      ejecutar_write(inst_dec, socket_memoria, pc_pid_proceso, data);
      pc_pid_proceso->pc++;

      break;

    case READ:
      ejecutar_read(inst_dec, socket_memoria, pc_pid_proceso, data);
      pc_pid_proceso->pc++;

      break;

    case GOTO:
      int nuevo_pc = atoi(inst_dec->argumentos[0]);
      pc_pid_proceso->pc = nuevo_pc;
      //modificar_pc = false;

      break;

    // ---------------- INSTRUCCIONES PARA KERNEL ------------------------ // 
    case IO_SYS:
      codigo_operacion = IO_SYS;
      pc_pid_proceso->pc ++;
      paquete = crear_paquete(codigo_operacion);
      // pid
      
      agregar_a_paquete(paquete, &(pc_pid_proceso->pid), sizeof(int));
      agregar_a_paquete(paquete,&(pc_pid_proceso->pc),sizeof(int));
      // largo char
      int largo = strlen(inst_dec->argumentos[0])+1;
      agregar_a_paquete(paquete, &largo, sizeof(int));
      // dispositivo
      agregar_a_paquete(paquete, inst_dec->argumentos[0], largo);
      // duracion
      //log_info(data->logger,"sali en la tele %s", inst_dec->argumentos[1]);
      int duracion= atoi(inst_dec->argumentos[1]);
      agregar_a_paquete(paquete, &duracion, sizeof(int));
      enviar_paquete(paquete, socket_dispatch);

      eliminar_paquete(paquete);

      break;

    case INIT_PROC_SYS:
      codigo_operacion = INIT_PROC_SYS;
      pc_pid_proceso->pc ++;      
      paquete = crear_paquete(codigo_operacion);

      agregar_a_paquete(paquete, &(pc_pid_proceso->pid), sizeof(int));
      agregar_a_paquete(paquete,&(pc_pid_proceso->pc),sizeof(int));
      // largo nombre
      int largo_proc = strlen(inst_dec->argumentos[0]) + 1;
      agregar_a_paquete(paquete, &largo_proc, sizeof(int));
      // nombre proceso
      //log_info(data->logger, " maldito archivo %s",inst_dec->argumentos[0]);
      agregar_a_paquete(paquete, inst_dec->argumentos[0], largo_proc);
      // tamaño
      int peso=atoi(inst_dec->argumentos[1]);
      agregar_a_paquete(paquete, &peso, sizeof(int));
      enviar_paquete(paquete, socket_dispatch);

      eliminar_paquete(paquete);

      break;

    case DUMP_MEMORY_SYS:
      codigo_operacion = DUMP_MEMORY_SYS;
      pc_pid_proceso->pc ++;
      paquete = crear_paquete(codigo_operacion);
      agregar_a_paquete(paquete, &(pc_pid_proceso->pid), sizeof(int));
      agregar_a_paquete(paquete,&(pc_pid_proceso->pc),sizeof(int));
      enviar_paquete(paquete, socket_dispatch);

      eliminar_paquete(paquete);

      break;

    case EXIT_SYS:
      codigo_operacion = EXIT_SYS;
      pc_pid_proceso->pc ++;
      paquete = crear_paquete(codigo_operacion);
      agregar_a_paquete(paquete, &(pc_pid_proceso->pid), sizeof(int));
      agregar_a_paquete(paquete,&(pc_pid_proceso->pc),sizeof(int));
      enviar_paquete(paquete, socket_dispatch);
      eliminar_paquete(paquete);
      limpiar_cache(pc_pid_proceso->pid, CACHE, data->config->entradas_cache, socket_memoria, data);

      break;

    default:
      log_error(data->logger, "Instrucción inválida");
  }
  return;
}

void ejecutar_write(instruccion_t* inst_dec, int socket_memoria, pc_pid_proceso_t* pc_pid_proceso, argumentos_conexion_cpu* data){
  int dir_logica = atoi(inst_dec->argumentos[0]);
  char* valor_a_escribir = inst_dec->argumentos[1];
  int tamanioValor = strlen(inst_dec->argumentos[1]);
  int tam_pagina = data->config->tam_pagina;
  int nro_pagina = dir_logica / tam_pagina;
  uint32_t desplazamiento = dir_logica % tam_pagina;

  // 1 - validar existencia CACHE
  if(data->config->entradas_cache > 0){
    int res = escribir_cache(nro_pagina, data, valor_a_escribir);
    if(res != 0){
      // Actualizar
      actualizar_cache(nro_pagina, data, valor_a_escribir, socket_memoria, pc_pid_proceso->pid, desplazamiento);
    }

    log_info(data->logger, "PID: %d - Acción: WRITE - Dirección física: %d - Valor: %s", pc_pid_proceso->pid, resultado.dir_fisica, valor_a_escribir);
  }

  // 2 - validar existencia TLB
  // if(data->config->entradas_tlb > 0){
    
  // }

  // 1 - escribir en CACHE     |       si la pag esta modidificada escribir en memeoria && meterte la nueva en la cache 

  // resultado_traduccion_t resultado = traducir_direccion_logica(dir_logica, pc_pid_proceso->pid, data, socket_memoria, valor_a_escribir);
  //pid (int)
  //dir fis (uint_32)
  //tamBuffer (int)
  // buffer (char *)

  // enviar solicitud de escritura
  // t_paquete* paquete = crear_paquete(WRITE);
  // agregar_a_paquete(paquete, &(pc_pid_proceso->pid), sizeof(int));

  // agregar_a_paquete(paquete, &resultado.dir_fisica, sizeof(uint32_t));
  // agregar_a_paquete(paquete, &tamanioValor, sizeof(int)); // +1 para incluir el '\0'
  // agregar_a_paquete(paquete, valor_a_escribir, tamanioValor); // valor a escribir 

  // enviar_paquete(paquete, socket_memoria);
  // eliminar_paquete(paquete);

  // recibir respuesta de memoria
  // int respuesta;
  // int bytes_recibidos = recv(socket_memoria, &respuesta, sizeof(int), MSG_WAITALL);
  // if (bytes_recibidos < 0) {
  //   log_error(data->logger, "Error al recibir respuesta de memoria");
  //   return;
  // }
  // si todo salió bien, loguear la acción

  // log_info(data->logger, "PID: %d - Acción: WRITE - Dirección física: %d - Valor: %s", pc_pid_proceso->pid, resultado.dir_fisica, valor_a_escribir);
}

void ejecutar_read(instruccion_t* inst_dec, int socket_memoria, pc_pid_proceso_t* pc_pid_proceso, argumentos_conexion_cpu* data) {
  int dir_logica = atoi(inst_dec->argumentos[0]);
  int tamanio = atoi(inst_dec->argumentos[1]);
  resultado_traduccion_t resultado = traducir_direccion_logica(dir_logica, pc_pid_proceso->pid, data, socket_memoria);

  leer_cache(resultado.pagina, data);
  // enviar solicitud de lectura
  t_paquete* paquete = crear_paquete(READ);
  agregar_a_paquete(paquete, &(pc_pid_proceso->pid), sizeof(int));
  agregar_a_paquete(paquete, &resultado.dir_fisica, sizeof(uint32_t));
  agregar_a_paquete(paquete, &tamanio, sizeof(int));
  enviar_paquete(paquete, socket_memoria);

  // recibir valor leído
  char* valor_leido = malloc(tamanio + 1);
  memset(valor_leido, 0, tamanio + 1);
  if (!valor_leido) {
    log_error(data->logger, "Error eliminar_paquete(paquete); de malloc en ejecutar_read");
    eliminar_paquete(paquete);
    return;
  }

  t_paquete* paquete_recibido = recibir_paquete_generico(socket_memoria);
  int offset = 0;
  int tamanio_recibido;
  memcpy(&tamanio_recibido,paquete_recibido->buffer->stream+offset, sizeof(int));
  offset += sizeof(int);
  memcpy(valor_leido,paquete_recibido->buffer->stream+offset, tamanio);
  //log_error(data->logger, "%d", tamanio_recibido);
  //log_error(data->logger, "PID: %d - Acción: READ - Dirección física: %d - Valor: %s", pc_pid_proceso->pid, dir_fisica, valor_leido);
  valor_leido[tamanio] = '\0'; 
  offset += tamanio;


  log_info(data->logger, "PID: %d - Acción: READ - Dirección física: %d - Valor: %s", pc_pid_proceso->pid, resultado.dir_fisica, valor_leido);
  free(valor_leido);
  eliminar_paquete(paquete_recibido);
  eliminar_paquete(paquete);
}

// FUNCION DECODE
instruccion_t* decodificar_instruccion(char* instruccion_recibida) {

 char instruccion_a_decodificar[MAX_LINEA];
  strncpy(instruccion_a_decodificar, instruccion_recibida, MAX_LINEA - 1);
  instruccion_a_decodificar[strcspn(instruccion_a_decodificar, "\r\n")] = '\0';

  // defino un vector para ir guardando argumentos
  char* vector_instruccion_argumentos[MAX_ARGS + 1];
  int cantArgs = 0;
  char* argumento = strtok(instruccion_a_decodificar, " ");
  while (argumento && (cantArgs < MAX_ARGS + 1)) { // mientras haya argumentos y espacio
    if(strcmp(argumento, "NOOP") == 0  || strcmp(argumento, "DUMP_MEMORY") == 0 || strcmp(argumento, "EXIT") == 0) {
      //strcpy(vector_instruccion_argumentos[cantArgs], argumento); --- si falla, cambiar funct d abajo
      vector_instruccion_argumentos[cantArgs] = argumento;
      cantArgs ++;
      break; 
    }
    vector_instruccion_argumentos[cantArgs++] = argumento;
    argumento = strtok(NULL, " ");
  }
  if (cantArgs == 0) return NULL;  // Línea vacía o mal formada

  instruccion_t* instruccion = malloc(sizeof(instruccion_t));
  if (!instruccion) return NULL;

  instruccion->tipo_instruccion = instruccion_string_a_enum(vector_instruccion_argumentos[0]);
  instruccion->cantidad_argumentos = cantArgs - 1;

  for (int i = 0; i < instruccion->cantidad_argumentos; i++) {
    strncpy(instruccion->argumentos[i], vector_instruccion_argumentos[i + 1], MAX_ARG_LENGTH);
    instruccion->argumentos[i][MAX_ARG_LENGTH - 1] = '\0'; // asegurar fin de cadena
  }

  return instruccion;
}

op_code instruccion_string_a_enum(char* instruccion_string) {
  //printf("ACA HAY ERROR - OPCODE: %s\n", instruccion_string);
  if (strcmp(instruccion_string, "NOOP") == 0) return NOOP;
  if (strcmp(instruccion_string, "WRITE") == 0) return WRITE;
  if (strcmp(instruccion_string, "READ") == 0) return READ;
  if (strcmp(instruccion_string, "GOTO") == 0) return GOTO;
  if (strcmp(instruccion_string, "IO") == 0) return IO_SYS;
  if (strcmp(instruccion_string, "INIT_PROC") == 0) return INIT_PROC_SYS;
  if (strcmp(instruccion_string, "DUMP_MEMORY") == 0) return DUMP_MEMORY_SYS;
  if (strcmp(instruccion_string, "EXIT") == 0) return EXIT_SYS;
  return INVALID_INSTRUCTION;
}

char* instruccion_a_string(op_code tipo) {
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

int conexion_con_memoria(argumentos_conexion_cpu* data){
  // Conexión a Memoria (efímera)
  int socket_memoria = crear_conexion(data->logger, data->config->ip_memoria, data->config->puerto_memoria);

  return socket_memoria;
}

char* recibir_instruccion_de_memoria(int socket, int pc, int pid) {
  // Enviar el PC para obtener la instrucción
  t_paquete* paquete_a_enviar = crear_paquete(OP_PEDIR_INSTRUCCION);
  agregar_a_paquete(paquete_a_enviar, &pc, sizeof(int));
  agregar_a_paquete(paquete_a_enviar, &pid, sizeof(int)); // Identificar el proceso
 // printf("SE COMUNICA CON SOCKET: %d\n", socket);
  //printf("pc: %d y pid: %d\n", pc, pid);
  enviar_paquete(paquete_a_enviar, socket);
  eliminar_paquete(paquete_a_enviar);
  
  t_paquete* paquete_a_recibir = recibir_paquete_generico(socket);
  int tamanioInst;
  int offset = 0;

  memcpy(&tamanioInst, paquete_a_recibir->buffer->stream + offset, sizeof(int));
  offset += sizeof(int);
  //printf("TAMAÑO RECIBIDO: %d\n", tamanioInst);
  char* instruccion = malloc(tamanioInst);
  if (!instruccion)
    return NULL;
  memcpy(instruccion, paquete_a_recibir->buffer->stream + offset, tamanioInst);
  offset += tamanioInst;
  //printf("la maldita instruccion %s\n", instruccion);

  eliminar_paquete(paquete_a_recibir);

  return instruccion;
}

int conectar_y_hacer_handshake_con_kernel(argumentos_conexion_cpu *data){
  char *ip;
  int puerto;

  if (strcmp(data->nombre_conexion, "DISPATCH") == 0){
    ip = data->config->ip_kernel;
    puerto = data->config->puerto_kernel_dispatch;
  }else if (strcmp(data->nombre_conexion, "INTERRUPT") == 0){
    ip = data->config->ip_kernel;
    puerto = data->config->puerto_kernel_interrupt;
  }

  int socket = crear_conexion(data->logger, ip, puerto);
  if (socket == -1)
  {
    log_error(data->logger, "Fallo la conexión con %s en %s:%d.", data->nombre_conexion, ip, puerto);
    free(data);
    pthread_exit(NULL);
  }

  log_info(data->logger, "Conectado a %s en %s:%d", data->nombre_conexion, ip, puerto);
  log_info(data->logger, "%s conectada. Esperando peticiones...", data->identificador);

  // Handshake
  char *handshake = data->identificador;
  uint32_t size = strlen(handshake) + 1;
  send(socket, &size, sizeof(uint32_t), 0);
  send(socket, handshake, size, 0);
  log_info(data->logger, "Handshake enviado con ID: %s", handshake);

  return socket;
}


pc_pid_proceso_t* recibir_pc_pid(int socket, argumentos_conexion_cpu* data) {
  t_paquete* paquete = recibir_paquete_generico(socket);
  if (!paquete) {
    log_error(data->logger, "Fallo al recibir paquete del Kernel.");
    return NULL;
  }

  pc_pid_proceso_t* pc_pid_proceso = desempaquetar_pc_pid(paquete);
  if (!pc_pid_proceso) {
    log_error(data->logger, "Fallo al desempaquetar PCB del Kernel.");
    eliminar_paquete(paquete);
    return NULL;
  }

  return pc_pid_proceso;
}


char* formatear_argumentos(instruccion_t* instruccion) {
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

void inicializar_cache(int entradas, char* algoritmo) {
  CACHE = malloc(sizeof(entrada_cache_t) * entradas);
  for (int i = 0; i < entradas; i++) {
    CACHE[i].pagina = -1;
    CACHE[i].marco = -1;
    CACHE[i].dir_fisica = -1;
    CACHE[i].modificado = false;
    CACHE[i].uso = false;
    memset(CACHE[i].contenido, 0, sizeof(CACHE[i].contenido));
  }
}

void escribir_cache(int pagina, argumentos_conexion_cpu* data, char* nuevo_contenido){
  int i;
  for(i = 0; i < data->config->entradas_cache; i++){
    if (CACHE[i].pagina == -1) {
      CACHE[i].modificado = true; // Actualizar estado de modificación
      CACHE[i].uso = true;
      CACHE[i].pagina = pagina;
      strncpy(CACHE[i].contenido, nuevo_contenido, sizeof(CACHE[i].contenido) - 1);
      CACHE[i].contenido[sizeof(CACHE[i].contenido) - 1] = '\0';
      return 0;
    } 
  }
}

void leer_cache(int pagina, argumentos_conexion_cpu* data) {
  // Recorremos la cache buscando la página
  for (int i = 0; i < data->config->entradas_cache; i++) {
    if (CACHE[i].pagina == pagina) {
      CACHE[i].uso = true; // Actualizar uso
      return; // Página encontrada en cache
    }
  }
}

void inicializar_tlb(int entradas_tlb, char* reemplazo_tlb) {
  // Inicializar TLB con las configuraciones
  TLB = malloc(sizeof(entrada_tlb_t) * entradas_tlb);
  for (int i = 0; i < entradas_tlb; i++) {
    TLB[i].valido = false;  // Marcás todas como vacías
  }
}

resultado_traduccion_t traducir_direccion_logica(int direccion_logica, int pid, argumentos_conexion_cpu* data, int socket_memoria){
  int entradas_tlb = data->config->entradas_tlb;
  int entradas_cache = data->config->entradas_cache;
  int tam_pagina = data->config->tam_pagina;
  int retardo_cache = data->config->retardo_cache;
  resultado_traduccion_t resultado_traduccion;

  int nro_pagina = direccion_logica / tam_pagina;
  uint32_t desplazamiento = direccion_logica % tam_pagina;
  
  // consultar cache primero
  if(entradas_cache > 0){
    uint32_t resultado_cache = consulta_cache(nro_pagina, entradas_cache, retardo_cache);
    if(resultado_cache != -1){
      log_info(data->logger, "PID: %d - Cache Hit - Página: %d", pid, nro_pagina);
      resultado_traduccion.dir_fisica = resultado_cache + desplazamiento;
      resultado_traduccion.pagina = nro_pagina;
      return resultado_traduccion; // Retornar dirección física
    } else {
      log_info(data->logger, "PID: %d - Cache Miss - Página: %d", pid, nro_pagina);
    }
  }
  
  // consulta tlb
  if(entradas_tlb > 0){
    uint32_t resultado_tlb = consulta_tlb(nro_pagina, entradas_tlb);
    if(resultado_tlb != -1){
      log_info(data->logger, "PID: %d - TLB HIT - Página: %d", pid, nro_pagina);
      resultado_traduccion.dir_fisica = resultado_tlb + desplazamiento;
      resultado_traduccion.pagina = nro_pagina;
      return resultado_traduccion; // Retornar dirección física
    } else {
      log_info(data->logger, "PID: %d - TLB MISS - Pagina: %d", pid, nro_pagina);
    }  
  }
  
  // Obtener marco desde memoria
  uint32_t marcoMemoria = obtener_marco_de_memoria(nro_pagina, pid, data, socket_memoria);

  log_info(data->logger, "PID: %d - OBTENER MARCO - Página: %d - Marco: %d", pid, nro_pagina, marcoMemoria);

  // cargar pagina cache
  if(entradas_cache > 0){
    cargar_pagina_cache(nro_pagina, data->config->reemplazo_cache, entradas_cache, data, socket_memoria, marcoMemoria, pid);
  }
  // cargar pagina tlb
  if(entradas_tlb > 0){
    cargar_pagina_tlb(nro_pagina, data->config->reemplazo_tlb, entradas_tlb, data, marcoMemoria);
  }

  resultado_traduccion.dir_fisica = marcoMemoria + desplazamiento; // Retornar dirección física
  resultado_traduccion.pagina = nro_pagina;

  return resultado_traduccion;
}

int consulta_tlb(int nro_pagina, int entradas_tlb) {
  // Recorremos TLB buscando la página
  int i;
  for(i = 0; i < entradas_tlb; i++) {
    if (TLB[i].pagina == nro_pagina && TLB[i].valido) {
      TLB[i].timestamp = time(NULL); // Actualizamos timestamp para LRU
      return TLB[i].marco; // TLB HIT
    }
  }
  return -1; 
}

void cargar_pagina_tlb(int nro_pagina, char* reemplazo_tlb, int entradas_tlb, argumentos_conexion_cpu* data, int marco_memoria) {
  // Buscar entrada vacía primero
  for (int i = 0; i < entradas_tlb; i++) {
    if (!TLB[i].valido) {
      TLB[i].pagina = nro_pagina;
      TLB[i].marco = marco_memoria; 
      TLB[i].valido = true;
      TLB[i].timestamp = time(NULL);
      return;
    }
  }
  // Reemplazo de TLB según el algoritmo
  if (strcmp(data->config->reemplazo_tlb, "FIFO") == 0) {
    // FIFO: reemplazar la primera entrada
    TLB[0].pagina = nro_pagina;
    TLB[0].marco = marco_memoria;
    TLB[0].valido = true;
    TLB[0].timestamp = time(NULL); // Actualizar timestamp
  } else if (strcmp(data->config->reemplazo_tlb, "LRU") == 0) {
    // LRU: reemplazar la entrada menos recientemente usada
    int lru_index = 0;
    time_t oldest_time = TLB[0].timestamp;

    for (int i = 1; i < entradas_tlb; i++) {
      if (TLB[i].timestamp < oldest_time) {
        oldest_time = TLB[i].timestamp;
        lru_index = i;
      }
    }

    TLB[lru_index].pagina = nro_pagina;
    TLB[lru_index].marco = marco_memoria;
    TLB[lru_index].valido = true;
    TLB[lru_index].timestamp = time(NULL); // Actualizar timestamp
  }
}

void limpiar_tlb(int entradas_tlb) {
  for (int i = 0; i < entradas_tlb; i++) {
    TLB[i].pagina = -1; // Indicar que está vacía
    TLB[i].marco = -1; // Indicar que no hay marco asociado
    TLB[i].valido = false;
    TLB[i].timestamp = 0; // Reiniciar timestamp
  }
}

int consulta_cache(int nro_pagina, int entradas_cache, int retardo_cache) {
  int i;
  usleep(retardo_cache*1000); // retardo 250ms
  for(i=0; i< entradas_cache; i++){
    if(CACHE[i].pagina == nro_pagina){
      // CACHE[i].uso = true; // Actualizar uso
      return CACHE[i].marco; // CACHE HIT
    }
  }

  return -1; // CACHE MISS
}

void actualizar_cache(int nro_pagina, argumentos_conexion_cpu* data, int socket_memoria, int pid, uint32_t desplazamiento) {
  // primero clock
  if (strcmp(data->config->reemplazo_cache, "CLOCK") == 0) {
    log_info(data->logger,"CARGANDO PAGINA CACHE CON %s \n", reemplazo_cache);
    while (1) {
      entrada_cache_t* entrada = &CACHE[puntero_clock];
      
      if (!entrada->uso) {
        printf("ENTRADA USO: %d\n", entrada->uso);
        if (entrada->modificado) {
          int marco_memoria = obtener_marco_de_memoria(nro_pagina, pid, data, socket_memoria, desplazamiento);
          uint32_t dir_fisica = marco_memoria + desplazamiento;

          enviar_pagina_a_memoria(dir_fisica, entrada->contenido, socket_memoria, pid);

          log_info(data->logger, "PID: %d - Memory Update - Página: %d - Frame: %d", pid, entrada->pagina, marco_memoria);
        }

        entrada->pagina = nro_pagina;
        entrada->marco = marco_memoria;
        entrada->modificado = false;
        entrada->uso = true;

        log_info(data->logger, "PID: %d - Cache Add - Página: %d", pid, entrada->pagina);
        puntero_clock = (puntero_clock + 1) % entradas_cache;
        return;
      }

      entrada->uso = false;
      puntero_clock = (puntero_clock + 1) % entradas_cache;
    
    }

  } else if(strcmp(data->config->reemplazo_cache, "CLOCK-M") == 0) {
    // CLOCK-M: similar a CLOCK pero con manejo de modificaciones
    log_info(data->logger,"Usando algoritmo %s para reemplazo de cache\n", reemplazo_cache);
    while (1) {
      entrada_cache_t* entrada = &CACHE[puntero_clock];

      if (!entrada->uso) {
        if (entrada->modificado) {
          int marco_memoria = obtener_marco_de_memoria(nro_pagina, pid, data, socket_memoria, desplazamiento);
          uint32_t dir_fisica = marco_memoria + desplazamiento;

          enviar_pagina_a_memoria(dir_fisica, entrada->contenido, socket_memoria, pid);
          
          log_info(data->logger, "PID: %d - Memory Update - Página: %d - Frame: %d", pid, entrada->pagina, marco_memoria);
        }

        entrada->pagina = nro_pagina;
        entrada->marco = marco_memoria;
        entrada->modificado = false;
        entrada->uso = true;

        log_info(data->logger, "PID: %d - Cache Add - Página: %d", pid, entrada->pagina);
        puntero_clock = (puntero_clock + 1) % entradas_cache;
        return;
      }

      entrada->uso = false;
      puntero_clock = (puntero_clock + 1) % entradas_cache;
    }
  } else {
    log_error(data->logger, "Algoritmo de reemplazo de cache no soportado: %s", reemplazo_cache);
  }
}

void limpiar_cache(int pid, entrada_cache_t* cache, int entradas_cache, int socket_memoria, argumentos_conexion_cpu* data) {
  for (int i = 0; i < entradas_cache; i++) {
    entrada_cache_t* entrada = &CACHE[i];
    if (entrada->modificado) {
      enviar_pagina_a_memoria(entrada->pagina, entrada->marco, socket_memoria, pid);
    }

    // Invalida la entrada
    entrada->pagina = -1;
    entrada->marco = -1;
    entrada->modificado = false;
    entrada->uso = false;
    memset(entrada->contenido, 0, sizeof(entrada->contenido));
  }
}

void enviar_pagina_a_memoria(uint32_t dir_fisica, char *contenido, int socket_memoria, int pid)
{
  t_paquete* paquete = crear_paquete(WRITE);
  agregar_a_paquete(paquete, &pid, sizeof(int));
  agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
  int tamanio = strlen(contenido)+1;
  agregar_a_paquete(paquete, &tamanio, sizeof(int));
  agregar_a_paquete(paquete, contenido, tamanio);
  enviar_paquete(paquete, socket_memoria);
  eliminar_paquete(paquete);
}

uint32_t obtener_marco_de_memoria(int nro_pagina, int pid, argumentos_conexion_cpu* data, int socket_memoria){
  int paginas[data->config->niveles];
  int i;
  //entrada_nivel_X = floor(nro_página / cant_entradas_tabla ^ (N - X)) % cant_entradas_tabla; 
  for(i = 0; i < data->config->niveles; i++){
    // paginas[i] = ((int)(nro_pagina / pow(data->config->entradas_tabla, data->config->niveles - 1))) % data->config->entradas_tabla;
    int divisor = pow(data->config->entradas_tabla, data->config->niveles - i - 1);
    paginas[i] = (nro_pagina / divisor) % data->config->entradas_tabla;
    log_info(data->logger,"los paginas que manda cpu son %d",paginas[i]);
  }
  t_paquete* paqueteEnviado = crear_paquete(SOLICITUD_MARCO_MEMORIA);
  agregar_a_paquete(paqueteEnviado, &pid, sizeof(int));
  int j;
  for(j=0; j < data->config->niveles; j++){
    agregar_a_paquete(paqueteEnviado, &paginas[j], sizeof(int));
  }
  enviar_paquete(paqueteEnviado, socket_memoria);
  eliminar_paquete(paqueteEnviado);

  uint32_t dir_fisica = 0;
  t_paquete* paquete_recibido = recibir_paquete_generico(socket_memoria);
  memcpy(&dir_fisica, paquete_recibido->buffer->stream, sizeof(uint32_t));
  eliminar_paquete(paquete_recibido);
  
  if(dir_fisica < 0) {
    log_error(data->logger, "Error de SOLICITUD_MARCO_MEMORIA al recibir marco de memoria");
    return -1; // Error al recibir marco
  }

  log_info(data->logger, "PID: %d - Marco recibido de Memoria: %d", pid, dir_fisica);

  return dir_fisica; // Retornar dirección física
}

void liberar_recursos_cpu(void) {
  if(CACHE != NULL){
    free(CACHE);
    CACHE = NULL;
  }
  if(TLB != NULL){
    free(TLB);
    TLB = NULL;
  }
}
