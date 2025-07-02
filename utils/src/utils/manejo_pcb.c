#include "manejo_pcb.h"

void destruir_pcb(pcb_t* proceso){
  free(proceso);
}

