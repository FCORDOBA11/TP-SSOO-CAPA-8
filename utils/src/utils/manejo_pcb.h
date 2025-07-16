#ifndef UTILS_MANEJO_PCB_H_
#define UTILS_MANEJO_PCB_H_

#include <stdlib.h>
#include <stdio.h>
#include <commons/temporal.h>

typedef enum {
	NEW,
	READY,
	BLOCKED,
	EXEC,
	SUSP_BLOKED,
	SUSP_READY,
	EXIT // <--- revisar nombre, conflicto con syscall EXIT
} estado_proceso;

typedef struct{
	int pid;
	int pc;
	int me[7];
	t_temporal* mt[7];//pasar a timaerh
	estado_proceso estado;
	int tamanio;
	int tiempo_io;
	double estimacion;
	char* nombre_archivo;
} pcb_t;



void destruir_pcb(pcb_t* proceso);
void cambiar_estado(pcb_t* pcb, estado_proceso nuevo_estado);
#endif 
