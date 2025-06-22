#ifndef UTILS_MANEJO_PCB_H_
#define UTILS_MANEJO_PCB_H_

#include <stdlib.h>
#include <stdio.h>

typedef enum {
	NEW,
	READY,
	BLOCKED,
	EXEC,
	EXIT, // <--- revisar nombre, conflicto con syscall EXIT
	SUSP_BLOKED,
	SUSP_READY
} estado_proceso;

typedef struct{
	int pid;
	int pc;
	int me[7];
	int mt[7];
	estado_proceso estado;
	int tamanio;
} pcb_t;

void destruir_pcb(pcb_t* proceso);
void cambiar_estado(pcb_t* pcb, estado_proceso nuevo_estado);
#endif 
