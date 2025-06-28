#ifndef CPU_H
#define CPU_H

#include "utils/hello.h"
#include <commons/log.h>
#include <commons/config.h>
#include "../../utils/src/utils/protocolo.h"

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
extern entrada_tlb_t* TLB;
extern int ENTRADAS_TLB;

#define MAX_ARGS 3
#define MAX_ARG_LENGTH 64
#define MAX_LINEA 256
#define MAX_TLB_ENTRADAS 32

typedef struct {
  int pagina;
  int marco;
  uint64_t timestamp; // Para LRU
  bool valido;
} entrada_tlb_t;

/* typedef enum {
  NOOP,
  WRITE,
  READ,
  GOTO,
  IO_SYS,
  INIT_PROC_SYS,
  DUMP_MEMORY_SYS,
  EXIT_SYS,
  INVALID_INSTRUCTION
} op_code; */

// PROTOCOLO COMUNICACION CPU-MEMORIA
typedef enum {
  MEM_READ = 1,
  MEM_WRITE = 2,
  MEM_OK = 3,
  MEM_ERROR = 4,
} mensaje_tipo_t;

typedef struct {
  mensaje_tipo_t tipo;
  int pid;             // Proceso que solicita
  int direccion_fisica;
  int tamanio;         // Para lectura
  char datos[256];     // Para escritura o respuesta lectura
} mensaje_memoria_t;

typedef struct instruccion_decodificada{
  op_code tipo_instruccion; // Tipo de instruccion (NOOP, WRITE, READ...)
  int cantidad_argumentos; // Cantidad de argumentos que tiene la instruccion
  char argumentos[MAX_ARGS][MAX_ARG_LENGTH]; // Array con los argumentos
} instruccion_decodificada_t;

// Estructura para pid pc
typedef struct{
  int pid;
  int pc;
} pc_pid_proceso_t;

// Funciones de inicialización de configs y conexiones
t_log* inicializar_cpu_log(char* identificador_cpu);
t_config* inicializar_cpu_config(void);
int conectar_y_hacer_handshake_con_kernel(argumentos_conexion* data);
int conexion_con_memoria(argumentos_conexion* data, char* ip, int puerto);

// Carga argumentos para hilos
argumentos_conexion* cargar_argumentos(char* ip, t_log* logger, int  puerto, char* identificador, char* nombre_conexion);

// Hilos
void* conectar_kernel_dispatch(void* args);
void* conectar_kernel_interrupt(void* args);

// Funciones para instrucciones
pcb_t* recibir_pcb(int socket_dispatch, argumentos_conexion* data);
char* recibir_instruccion_de_memoria(int socket, int pc);
instruccion_decodificada_t* decodificar_instruccion(const char* linea_original);
op_code instruccion_string_a_enum(char* instruccion_string);
void mandar_instruccion_a_cpu(instruccion_decodificada_t* instruccion, int modulo);
char* instruccion_a_string(op_code tipo);

char* formatear_argumentos(instruccion_decodificada_t* instruccion);

// recibir PID PC
pc_pid_proceso_t* recibir_pc_pid(int socket, argumentos_conexion* data)

//ejecución de instrucciones
bool ejecutar_instruccion(instruccion_decodificada_t* inst_dec, int* socket_memoria, int socket_dispatch, pcb_t* pcb, argumentos_conexion* data);
mensaje_memoria_t ejecutar_write(instruccion_decodificada_t* inst_dec, int* socket_memoria, pcb_t* pcb);
mensaje_memoria_t ejecutar_read(instruccion_decodificada_t* inst_dec, int* socket_memoria, pcb_t* pcb);

// MANEJO DE PAQUETES
void empaquetar_instruccion(t_paquete* paquete, instruccion_decodificada_t* instruccion);
instruccion_decodificada_t* decodificar_instruccion(const char* instruccion_recibida);

// Traduccion de direcciones
typedef struct{
  int marco;
  int desplazamiento;
} direccion_fisica_t;

#endif