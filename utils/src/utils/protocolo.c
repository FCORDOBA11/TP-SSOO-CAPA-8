#include "protocolo.h"
#include <utils/hello.h>

void mandar_prceso_a_cpu(pcb_t* proceso, int modulo){
    t_paquete* paquete = crear_paquete(PROCESO);
    empaquetar_proceso_ejecucion(paquete,proceso);
    enviar_paquete(paquete, modulo);
    eliminar_paquete(paquete);    
    return;
}
void empaquetar_proceso_ejecucion(t_paquete* paquete,pcb_t* proceso){
    agregar_a_paquete(paquete, &(proceso->pid), sizeof(int)); 
    agregar_a_paquete(paquete, &(proceso->pc), sizeof(int));
    return;
}
//recibir paquete
//antes de reci 
/*pid_y_pc* datos = desempaquetar_pid_y_pc(paquete);
printf("Recibí pid=%d, pc=%d\n", datos->pid, datos->pc);
free(datos);*/
pid_y_pc* desempaquetar_pid_y_pc(t_paquete* paquete) {
    pid_y_pc* proceso = malloc(sizeof(pid_y_pc));

    int offset = 0;
    memcpy(&(proceso->pid), paquete->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);

    memcpy(&(proceso->pc), paquete->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);
    eliminar_paquete(paquete);
    return proceso;
}
// opcode recibir oppa
 ////
/*kernel*/
//mandar_prceso_a_cpu(proceso, cpu);