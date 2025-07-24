#ifndef CPU_H
#define CPU_H

#include "utils/hello.h"
#include <commons/log.h>
#include <commons/config.h>
#include "../../utils/src/utils/protocolo.h"

#define MAX_LINEA 256

// CACHE
typedef struct{
  uint32_t dir_fisica;
  int pid;
  int pagina;
  int marco;
  char* contenido;
  bool modificado;
  bool uso;
} entrada_cache_t;

extern entrada_cache_t* CACHE;

typedef struct {
  int pagina;
  uint32_t dir_fisica;
} resultado_traduccion_t;

// typedef struct{
//   int numero_entrada;
//   int uso;
//   int modificado;
// }punteros_de_cache;
// TLB
typedef struct {
  int pagina;
  int marco;
  uint64_t timestamp; // Para LRU
  bool valido; // cargado
} entrada_tlb_t;

extern entrada_tlb_t* TLB;

// estructura para solicitar marco a memoria
typedef struct{
  int pid;
  int pagina_nivel_1;
  int pagina_nivel_2;
  int pagina_nivel_3;
} solicitud_marco_memoria_t;

// respuesta de memoria a instruccion 
typedef struct {
  char* valor_respuesta; 
} respuesta_memoria_t;

// estructura para interrupcion
typedef struct {
  int pid;
  int pc;
  char motivo[256];
} interrupcion_t;

// estructura para la config de cpu
typedef struct {
  char* ip_kernel;
  char* ip_memoria;
  int puerto_memoria;
  int puerto_kernel_interrupt;
  int puerto_kernel_dispatch;
  int entradas_tlb;
  char* reemplazo_tlb;
  int entradas_cache;
  char* reemplazo_cache;
  int retardo_cache;
  char* log_level;
  // DATOS DE MEMORIA
  int tam_pagina; // bytes
  int entradas_tabla;
  int niveles;
  t_config* configuracion;
  t_config* config_mem; // Configuración de memoria
} cpu_config_t;

typedef struct {
  cpu_config_t* config;
  t_log* logger;
  char* identificador;
  char* nombre_conexion;
} argumentos_conexion_cpu;

// Traduccion de direcciones
typedef struct {
  int marco;
  int desplazamiento;
} direccion_fisica_t;

// Funciones de inicialización de configs y conexiones
t_log* inicializar_cpu_log(char* identificador_cpu);
cpu_config_t* inicializar_cpu_config(void);
void inicializar_cache(int entradas, char* algoritmo);
argumentos_conexion_cpu* cargar_argumentos_cpu(cpu_config_t* config, t_log* logger, char* identificador, char* nombre_conexion);

int conectar_y_hacer_handshake_con_kernel(argumentos_conexion_cpu* data);
int conexion_con_memoria(argumentos_conexion_cpu* data);

// Hilos
void* conectar_kernel_dispatch(void* args);
void* conectar_kernel_interrupt(void* args);

// Funciones para instrucciones
char* recibir_instruccion_de_memoria(int socket, int pc,int pid);
instruccion_t* decodificar_instruccion(char* linea_original);
op_code instruccion_string_a_enum(char* instruccion_string);
void mandar_instruccion_a_cpu(instruccion_t* instruccion, int modulo, op_code codigo_operacion);
char* instruccion_a_string(op_code tipo);

char* formatear_argumentos(instruccion_t* instruccion);

// recibir PID PC
pc_pid_proceso_t* recibir_pc_pid(int socket, argumentos_conexion_cpu* data);

//ejecución de instrucciones
void ejecutar_instruccion(instruccion_t* inst_dec, int socket_memoria, int socket_dispatch, pc_pid_proceso_t* pc_pid_proceso, argumentos_conexion_cpu* data);
void ejecutar_write(instruccion_t* inst_dec, int socket_memoria, pc_pid_proceso_t* pc_pid_proceso, argumentos_conexion_cpu* data);
void ejecutar_read(instruccion_t* inst_dec, int socket_memoria, pc_pid_proceso_t* pc_pid_proceso, argumentos_conexion_cpu* data);
resultado_traduccion_t traducir_direccion_logica(int direccion_logica, int pid, argumentos_conexion_cpu* data, int socket_memoria);
void escribir_cache(int pagina, argumentos_conexion_cpu* data, char* contenido);
void leer_cache(int pagina, argumentos_conexion_cpu* data);
uint32_t obtener_marco_de_memoria(int nro_pagina, int pid, argumentos_conexion_cpu* data, int socket_memoria);

// tlb, cache
void inicializar_tlb(int entradas_tlb, char* reemplazo_tlb);
void inicializar_cache(int entradas, char* algoritmo);
int consulta_tlb(int nro_pagina, int entradas_tlb);
int consulta_cache(int nro_pagina, int entradas_cache, int retardo_cache);
void cargar_pagina_tlb(int nro_pagina, char* reemplazo_tlb, int entradas_tlb, argumentos_conexion_cpu* data, int marco_memoria);
void actualizar_cache(int nro_pagina, argumentos_conexion_cpu* data, char* contenido, int socket_memoria, int pid, uint32_t desplazamiento);
void limpiar_cache(int pid, entrada_cache_t* cache, int entradas_cache, int socket_memoria, argumentos_conexion_cpu* data);
void enviar_pagina_a_memoria(uint32_t dir_fisica, char* contenido, int socket_memoria, int pid);
void liberar_recursos_cpu(void);

// MANEJO DE PAQUETES
void empaquetar_instruccion(t_paquete* paquete, instruccion_t* instruccion);
//instruccion_t* decodificar_instruccion(const char* instruccion_recibida);



#endif