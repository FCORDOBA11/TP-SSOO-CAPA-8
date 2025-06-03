#ifndef ESTRUCTURAS_HILOS
#define ESTRUCTURAS_HILOS

#include <pthread.h>
#include <semaphore.h>
#include <commons/collections/list.h>
#include <commons/log.h>



//STRUCTURAS
//---------------------------------------------------------------
typedef enum {
	NEW,
	READY,
	BLOCKED,
	EXEC,
	EXIT,
	SUSP_BLOKED,
	SUSP_READY
} estado_proceso;

typedef struct{
	int pid;
	int pc;
	int me[7];
	int mt[7];
	estado_proceso estado;
} pcb_t;

typedef struct{
	char* ip;
	t_log* logger;
	int puerto;
} argumentos_memoria;

extern t_list* cola_new;
extern t_list* cola_ready;
extern t_list* cola_exec;
extern t_list* cola_blocked;
extern t_list* cola_exit;
//-----------------------------------------------------------------

//SEMAFOROS
//-------------------------------------------------------------------------
extern pthread_mutex_t mutex_cola_new;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_exec;
extern pthread_mutex_t mutex_cola_blocked;
extern pthread_mutex_t mutex_cola_exit;

extern sem_t sem_procesos_en_ready;
extern sem_t sem_procesos_en_new;
extern sem_t multiprogramacion_disponible;
//----------------------------------------------------------------------------

#endif