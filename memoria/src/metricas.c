#include "metricas.h"
#include "memoria.h"
#include <stdlib.h>
#include <stdlib.h>

extern t_log* memoria_logger;

metricas_proceso* crear_metricas(int pid){
    metricas_proceso* m = malloc(sizeof(metricas_proceso));
    m->pid = pid;
    m->accesos_tablas_paginas = 0;
    m->instrucciones_solicitadas = 0;
    m->bajadas_swap = 0;
    m->subidas_memoria = 0;
    m->lecturas_memoria = 0;
    m->escrituras_memoria = 0;
    return m;
}

void destruir_metricas(metricas_proceso* m){
    free(m);
}

void mostrar_metricas_log(metricas_proceso* m){
    log_info(memoria_logger, "PID: %d | Accesos Tablas: %d | Instrucciones: %d | Bajadas SWAP: %d | Subidas Memoria: %d | Lecturas Memoria: %d  Escrituras Memoria: %d",
                m->pid, m->accesos_tablas_paginas, m->instrucciones_solicitadas, m->bajadas_swap, 
                m->subidas_memoria, m->lecturas_memoria, m->escrituras_memoria);               
}

void inc_accesos_tablas(metricas_proceso* m) { m->accesos_tablas_paginas++; }
void inc_instrucciones(metricas_proceso* m) { m->instrucciones_solicitadas++; }
void inc_bajadas_swap(metricas_proceso* m) { m->bajadas_swap++; }
void inc_subidas_memoria(metricas_proceso* m) { m->subidas_memoria++; }
void inc_lecturas_memoria(metricas_proceso* m) { m->lecturas_memoria++; }
void inc_escrituras_memoria(metricas_proceso* m) { m->escrituras_memoria++; }