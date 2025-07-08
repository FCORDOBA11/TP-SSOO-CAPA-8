//#include "../utils/src/utils/protocolo.h"
// #include "../../include/estructuras.h"
/* #include <utils/hello.h> */
/* #include "../../kernel/src/include/estructuras.h" */

#ifndef PROTOCOLO_H
#define PROTOCOLO_H

#include "hello.h"
#include "manejo_pcb.h"

typedef struct {
    int size;
    void* stream;
} t_buffer;

typedef enum {
    NOOP,
    WRITE,
    READ,
    GOTO,
    IO_SYS,
    INIT_PROC_SYS,
    SUSPEND_PROC,
    DUMP_MEMORY_SYS,
    EXIT_SYS,
    INVALID_INSTRUCTION,
    FIN_IO,
    FIN_PROC_SYS,
    PCB_A_CPU,
    IO_NOMBRE
} op_code;

typedef struct {
    op_code codigo_operacion;
    t_buffer* buffer;
} t_paquete;

typedef struct {
    pcb_t* pcb;
    char dispositivo[16];
    int duracion;
} t_io_request;



/* void mandar_prceso_a_cpu (pcb_t* proceso, int modulo); */

void empaquetar_proceso_ejecucion(t_paquete* paquete,pcb_t* proceso);
pcb_t* desempaquetar_pcb_t(t_paquete* paquete);


t_paquete* crear_paquete(op_code codigo_operacion);
void agregar_a_paquete(t_paquete* paquete, void* valor, int size); 
void enviar_paquete(t_paquete* paquete, int socket_cliente);
void eliminar_paquete(t_paquete* paquete);
t_paquete* recibir_paquete_generico(int socket_cliente);

///
#endif