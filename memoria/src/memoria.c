#include "memoria.h"
#include "utils/hello.h"
#include <stdio.h>
#include <stdlib.h>

int PUERTO_MEMORIA = 0;
extern t_log* memoria_logger;

t_log* inicializar_log(void) {
  t_log* memoria_log = log_create("memoria.log", "MEMORIA", true, LOG_LEVEL_INFO); // Crea .log
  if (memoria_log == NULL) {
    perror("ERROR - NO HAY LOGGER"); //Mensaje de error
    free(memoria_log);
    exit(EXIT_FAILURE);  // corta el programa
  }
  log_info(memoria_log, "----------LOG MODULO MEMORIA----------");
  return memoria_log;
}

t_config* inicializar_config(void) {
  t_config* memoria_config = config_create("memoria.config");

  if (memoria_config == NULL) {
    perror("ERROR - NO HAY CONFIG");
    free(memoria_config);
    exit(EXIT_FAILURE);  // corta el programa
  }
  
  PUERTO_MEMORIA = config_get_int_value(memoria_config, "PUERTO_MEMORIA");
  TAM_MEMORIA = config_get_int_value(memoria_config, "TAM_MEMORIA");
  TAM_PAGINA = config_get_int_value(memoria_config, "TAM_PAGINA");
  ENTRADAS_POR_TABLA = config_get_int_value(memoria_config, "ENTRADAS_POR_TABLA");
  CANTIDAD_NIVELES = config_get_int_value(memoria_config, "CANTIDAD_NIVELES");
  RETARDO_MEMORIA = config_get_int_value(memoria_config, "RETARDO_MEMORIA");
  PATH_SWAPFILE = config_get_string_value(memoria_config, "PATH_SWAPFILE");
  RETARDO_SWAP = config_get_int_value(memoria_config, "RETARDO_SWAP");
  LOG_LEVEL = config_get_string_value(memoria_config, "LOG_LEVEL");
  DUMP_PATH = config_get_string_value(memoria_config, "DUMP_PATH");
  PATH_INSTRUCCIONES = config_get_string_value(memoria_config, "PATH_INSTRUCCIONES");

  return memoria_config;
}

argumentos_servidor_memoria* cargar_argumentos(t_log* logger, int puerto){
  argumentos_servidor_memoria* argumentos = malloc(sizeof(argumentos_servidor_memoria));
  argumentos->logger = logger;
  argumentos->puerto = puerto;

  return argumentos;
}

void inicializar_espacio_usuario(void) {
  espacio_usuario = malloc(TAM_MEMORIA);
  if(!espacio_usuario){
    log_error(memoria_logger, "Error al reservar el espacio de usuario.");
    exit(EXIT_FAILURE);
  }
  memset(espacio_usuario, 0, TAM_MEMORIA); // Inicializa el espacio de usuario a cero
}

void destruir_espacio_usuario(void) {
  free (espacio_usuario);
}

void* atender_cliente(void* arg){
  argumentos_servidor_memoria* data = (argumentos_servidor_memoria*) arg;
  int socket_server_memoria = iniciar_servidor(data->logger, data->puerto);
  if (socket_server_memoria == -1) {
    log_error(data->logger, "Error: fallo al iniciar servidor en puerto %d.", data->puerto);
    return NULL;
  }

  log_info(data->logger, "Servidor iniciado correctamente en puerto %d, esperando conexiones...", data->puerto);

  while (1) {
    struct sockaddr_in cliente_addr;
    socklen_t addr_len = sizeof(cliente_addr);
    int cliente_socket = accept(socket_server_memoria, (struct sockaddr*)&cliente_addr, &addr_len);
    if (cliente_socket == -1) {
      log_error(data->logger, "Error en accept()");
      continue;
    }

    log_info(data->logger, "Nueva conexión aceptada");

    atender_peticion(cliente_socket, data->logger);
    log_info(data->logger, "Petición atendida, cerrando conexión con cliente");

    close(cliente_socket);
  }

  close(socket_server_memoria);
  return NULL;
}

void inicializar_estructuras (void){
  
  inicializar_espacio_usuario(); // Reserva espacio de usuario
  int cant_marcos = TAM_MEMORIA / TAM_PAGINA;
  char* bits = calloc(1, cant_marcos / 8 + 1);
  bitmap_marcos = bitarray_create_with_mode (bits, cant_marcos/8 + 1, LSB_FIRST);
  log_info(memoria_logger, "Bitmap inicializado con %d marcos libres", cant_marcos);
  lista_procesos = list_create();
  inicializar_swap(PATH_SWAPFILE, TAM_MEMORIA);

} 

void destruir_estructuras (void){
  
  destruir_espacio_usuario();
  bitarray_destroy(bitmap_marcos);
  list_destroy_and_destroy_elements(lista_procesos, free);
  finalizar_swap(TAM_MEMORIA);
}

int calculo_pags_necesarias (int tamanio){ //REVISAR
  return (tamanio + TAM_PAGINA - 1)/ TAM_PAGINA;
} //Calcula cantidad de paginas necesarias

bool marcos_libres (int paginas){//REVISAR
  int libres = 0;
  int total_marcos = TAM_MEMORIA / TAM_PAGINA;
  for(int i = 0; i < total_marcos; i++){
    if(!bitarray_test_bit(bitmap_marcos, i)){
      libres++;
    }
  }
  return libres >= paginas;
} //Verifica espacio libre en memoria (Marcos)

void crear_proceso(int pid, int pags_necesarias){//REVISAR

  log_info(memoria_logger, "Creando proceso PID %d con %d paginas", pid, pags_necesarias);
  proceso_mem* proceso = malloc(sizeof(proceso_mem));
  if (!proceso) {
    log_error(memoria_logger, "No se pudo reservar memoria para el proceso");
    return;
}
  proceso->marcos_asign = malloc(sizeof(int)* pags_necesarias);
  if(!proceso->marcos_asign) {
    log_error(memoria_logger, "No se pudo reservar memoria para los marcos del proceso PID %d", pid);
    free(proceso);
    return;
  } //Reserva memoria para los marcos asignados al proceso
  proceso->pid = pid;
  proceso->paginas_asign = pags_necesarias;


  int asignados = 0;
  for (int i = 0; i < bitarray_get_max_bit(bitmap_marcos) && asignados < pags_necesarias; i++) {
    if (!bitarray_test_bit(bitmap_marcos, i)) {
      bitarray_set_bit(bitmap_marcos, i);
      proceso->marcos_asign[asignados++] = i;
    }
  }
  if (asignados < pags_necesarias) {
    log_error(memoria_logger, "No se pudieron asignar todos los marcos");
    free(proceso->marcos_asign);
    free(proceso);
    return false;
  }
  proceso->instrucciones = cargar_instrucciones(pid);
  if (!proceso->instrucciones) {
    log_error(memoria_logger, "No se pudieron cargar las instrucciones para el proceso PID %d", pid);
    free(proceso->marcos_asign);
    free(proceso);
    return;
  } //Carga las instrucciones del proceso desde el archivo
  log_info(memoria_logger, "## PID: %d - Proceso creado con %d paginas", pid, pags_necesarias);

  pthread_mutex_lock (&acc_lista_proc); //Aisla la lista para agregar al proceso en memoria
  list_add(lista_procesos, proceso);
  pthread_mutex_unlock (&acc_lista_proc); //Libera la lista
  return;
} //Crea la estructura del proceso

char** cargar_instrucciones(int pid){//REVISAR

  char path[256];
  sprintf(path, sizeof(path), "%s%d", PATH_INSTRUCCIONES, pid);
  FILE* archivo = fopen(path, "r");

  if(!archivo){
    log_error(memoria_logger, "No se pudo abrir el script PID %d", pid);
    return NULL;
  } 
  
  char** instrucciones = NULL; //Array de strings
  if (!instrucciones) {
      log_error(memoria_logger, "No se pudo reservar memoria para instrucciones");
      fclose(archivo);
      return NULL;
    }
  char* linea = NULL; //Linea de archivo
  size_t len = 0;
  int cont = 0; //Cant de instrucciones leidas
  ssize_t read;
  while ((read = getline(&linea, &len, archivo)) != -1){
    instrucciones [cont++] = strdup(strtok(linea, "\n"));
  }

  free(linea);
  fclose(archivo);
  return instrucciones;

}

void manejo_init_proc (int socket_cliente){//REVISAR
  int pid;
  int tamanio;
  int bCheck;
  
  bCheck = recv(socket_cliente, &pid, sizeof(int), 0);
  if(bCheck <= 0){
    log_error(memoria_logger, "Error recibiendo PID");
    return;
  }
  bCheck = recv(socket_cliente, &tamanio, sizeof(int), 0);
    if(bCheck <= 0){
    log_error(memoria_logger, "Error recibiendo tamanio de proceso");
    return;
  }

  int paginas = calculo_pags_necesarias(tamanio);
  
  if(marcos_libres(paginas)){ //Crea si hay espacio
    crear_proceso(pid, paginas);
    int ok = 0;
    send (socket_cliente, &ok, sizeof(int), 0);
    log_info(memoria_logger, "## PID: %d - Proceso creado - Tamanio: %d", pid, tamanio);
  } else { //Si no hay espacio, tira error al logger
    int fail = -1;
    send (socket_cliente, &fail,sizeof(int), 0);
    log_info(memoria_logger, "## PID: %d - FALLO AL CREAR PROCESO - Memoria insuficiente", pid);
  }

} //Al recibir ordenes de KERNEL, crea un nuevo proceso SI HAY ESPACIO LIBRE

void manejo_pedir_instruccion(int socket_cliente){//REVISAR
  int pid;
  int pc;
  int bCheck;

  bCheck = recv(socket_cliente, &pid, sizeof(int), 0); //Recibe pid
  if(bCheck <= 0){
    log_error(memoria_logger, "Error recibiendo PID");
    return;
  }

  bCheck = recv(socket_cliente, &pc, sizeof(int), 0); //Recibe pc
  if(bCheck <= 0){
    log_error(memoria_logger, "Error recibiendo PC");
    return;
  }

  if (pc >= ENTRADAS_POR_TABLA) {
    log_error(memoria_logger, "PC fuera de rango: %d", pc);
    int error = -1;
    send(socket_cliente, &error, sizeof(int), 0);
    return;
  } //Verifica que el PC no sea mayor a la cantidad de entradas por tabla


  pthread_mutex_lock(&acc_lista_proc); //Aisla la lista para recorrerla
  proceso_mem* proceso = NULL;
  for(int i = 0; i < list_size(lista_procesos); i++){
    proceso_mem* p = list_get(lista_procesos, i);
    if(p->pid == pid){
      proceso = p;
      break;
    }
  } //Busca el proceso en la lista y lo asigna a proceso
  pthread_mutex_unlock(&acc_lista_proc); //Libera la lista
  
  if(proceso == NULL){
    log_error(memoria_logger, "PID %d no encontrado al pedir instruccion", pid);
    int error = -1;
    send(socket_cliente, &error, sizeof(int), 0);
    return;
  } //Se asegura que el proceso exista

  char* instruccion = proceso->instrucciones[pc]; //Agarra la instruccion correspondiente
  int longitud = strlen(instruccion)+1;
  send(socket_cliente, &longitud, sizeof(int), 0);
  send(socket_cliente, instruccion, longitud, 0);
  log_info(memoria_logger, "## PID %d - Obtener instruccion: %d - Instruccion: %s", pid, pc, instruccion);
  //Envia la instruccion al CPU (Longitud de instruccion y string)

} //Recibe el PID y PC del CPU y devuelve la instruccion que corresponde

void atender_peticion(int socket_cliente, t_log* logger) {//CORREGIR
    int cod_op;
    int bCheck = recv(socket_cliente, &cod_op, sizeof(int), 0);
    if (bCheck <= 0) {
        log_error(logger, "Error recibiendo código de operación");
        return;
    }
    switch (cod_op) {
        case INIT_PROC_SYS:
            manejo_init_proc(socket_cliente);
            break;
        //case //ACA FALTA EL CASE DE PEDIR_INSTRUCCION
            //manejo_pedir_instruccion(socket_cliente);
            //break;
        default:
            log_error(logger, "Código de operación desconocido: %d", cod_op);
    }
}