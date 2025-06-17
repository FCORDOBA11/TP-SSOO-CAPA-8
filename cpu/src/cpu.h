#ifndef CPU_H
#define CPU_H

#include <commons/log.h>
#include <commons/config.h>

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

#define MAX_ARGS 3
#define MAX_ARG_LENGTH 64
#define MAX_LINEA 256

typedef struct {
  char* ip;
  int puerto;
  char* identificador;
  t_log* logger;
} argumentos_conexion;

typedef enum instruccion {
  NOOP = 1,
  WRITE = 2,
  READ = 3,
  GOTO = 4,
  IO = 5,
  INIT_PROC = 6,
  DUMP_MEMORY = 7,
  EXIT = 8,
  INVALID_INSTRUCTION = 9
} instruccion_t;

typedef struct instruccion_decodificada{
  instruccion_t tipo_instruccion; // Tipo de instruccion (NOOP, WRITE, READ...)
  int cantidad_argumentos; // Cantidad de argumentos que tiene la instruccion
  char argumentos[MAX_ARGS][MAX_ARG_LENGTH]; // Array con los argumentos
} instruccion_decodificada_t;

// Funciones de inicialización
t_log* inicializar_cpu_log(char* identificador_cpu);
t_config* inicializar_cpu_config(void);

// Carga argumentos para hilos
argumentos_conexion* cargar_argumentos(char* ip, t_log* logger, int  puerto, char* identificador);

// Hilos
void* conectar_kernel_dispatch(void* args);
void* conectar_kernel_interrupt(void* args);

// Funciones para instrucciones
instruccion_decodificada_t* decodificar_instruccion(const char* linea_original);
instruccion_t instruccion_string_a_enum(const char* str);
const char* instruccion_to_string(instruccion_t tipo);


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

#endif