//#include "../utils/src/utils/protocolo.h"
// #include "../../include/estructuras.h"
#include <utils/hello.h>
#include "../../kernel/src/include/estructuras.h"

typedef struct {
    int pid;
    int pc;

} pid_y_pc;

void mandar_prceso_a_cpu (pcb_t* proceso, int modulo);

void empaquetar_proceso_ejecucion(t_paquete* paquete,pcb_t* proceso);
pid_y_pc* desempaquetar_pid_y_pc(t_paquete* paquete);
pcb_t* desempaquetar_pcb_t(t_paquete* paquete);


typedef enum {
    MENSAJE,
    PCB,
    IO,
    INTERRUPCION,
    PID_MOTIVO,
    IO_SYS,
    FIN_PROC_SYS,
    INIT_PROC_SYS,
    PCB_A_CPU,
	PAQUETE,
	PROCESO,
	INSTRUCCION

    // ...otros tipos
} op_code;

typedef struct {
    int size;
    void* stream;
} t_buffer;

typedef struct {
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;


t_paquete* crear_paquete(op_code codigo_operacion);
void agregar_a_paquete(t_paquete* paquete, void* valor, int size); 
void enviar_paquete(t_paquete* paquete, int socket_cliente);
void eliminar_paquete(t_paquete* paquete);
