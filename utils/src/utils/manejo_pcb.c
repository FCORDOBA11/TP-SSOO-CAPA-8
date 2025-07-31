#include "manejo_pcb.h"

void destruir_pcb(pcb_t* proceso){
pthread_mutex_lock(&mutex_cola_bloqueados);
  
  if(proceso) remover_pcb_de_colas(proceso);
  
  if(proceso->nombre_archivo) free(proceso->nombre_archivo);
  if(proceso->temporizador_rafaga_actual) free(proceso->temporizador_rafaga_actual);
  for(int i=0;i<7;i++) {
    if(proceso->mt[i]) free(proceso->mt[i]);
  }
  if(proceso) free(proceso);
  pthread_mutex_unlock(&mutex_cola_bloqueados);
}
