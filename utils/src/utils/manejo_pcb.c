#include "manejo_pcb.h"

void destruir_pcb(pcb_t* proceso){
  remover_pcb_de_colas(proceso);
  free(proceso->nombre_archivo);
  free(proceso->temporizador_rafaga_actual);
  for(int i=0;i<7;i++) {
    free(proceso->mt[i]);
  }
  free(proceso);
}