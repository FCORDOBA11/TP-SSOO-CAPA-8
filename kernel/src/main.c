#include "kernel.h"
#include "../src/include/estructuras.h"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <commons/config.h>
#include <commons/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <netinet/in.h>
#include <unistd.h>
#include <netdb.h>
#include <signal.h>

int socket_serv_disp;
int socket_interrupt_server;

extern t_log* kernel_log;
extern t_config* kernel_config; 


extern sem_t sem_largo_plazo;
extern sem_t sem_corto_plazo;
extern sem_t nuevo_io;
extern int cant_io;
extern pthread_mutex_t mutex_exec[5]; 
pthread_t conexions_cpus;
extern t_list* lista_cpus;
extern pcb_t** procesos_en_ejecucion;
// int conectar(char* ip, int puerto);
void* conectarconmemoria(void* args);
void* crear_hilo_modulo_io(void* arg);
void* crear_conexiones_cpu(void*);

int main(int argc, char* argv[]) {
    if(argc != 3){
        printf("Uso: %s <archivo_pseudocodigo> <tamanio_proceso>\n", argv[0]);
        return EXIT_FAILURE;
    }

    char* nombre_proceso = argv[1];
    int tamanio_proceso = atoi(argv[2]);

    
    printf("Path pseudocodigo: %s\n", nombre_proceso);
    printf("Tamaño proceso: %d\n", tamanio_proceso);

    // inicializacion de Log y Config    
    kernel_log = inicializar_kernel_log();
    kernel_config = inicializar_kernel_config();     
    
    //inicializar listas
    cola_new = list_create();
    cola_ready = list_create();
    cola_exec = list_create();
    cola_blocked = list_create();
    cola_exit = list_create();
    cola_susp_blocked = list_create();
    //cola_io = list_create(); 
    cola_susp_ready = list_create();
    dispositivos_io = list_create();
    lista_cpus = list_create();
    lista_io_en_espera =list_create();


    
    //inicializar mutex

    pthread_mutex_init(&mutex_cola_new, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_exec, NULL);
    pthread_mutex_init(&mutex_cola_blocked, NULL);
    pthread_mutex_init(&mutex_cola_exit, NULL);
    pthread_mutex_init(&mutex_dispositivos_io, NULL);
    //pthread_mutex_init(&mutex_tipos_io, NULL);
    pthread_mutex_init(&mutex_cola_susp_blocked, NULL);
    pthread_mutex_init(&mutex_cola_susp_ready, NULL);
    pthread_mutex_init(&mutex_cola_bloqueados, NULL);
    pthread_mutex_init(&mutex_lista_cpus, NULL);
    
    // Inicializar sistema IO V2
    //inicializar_io_v2();
    

    //inicializar semaforos
    sem_init(&sem_corto_plazo, 0, 0);
    sem_init(&sem_largo_plazo, 0,1);
    sem_init(&nuevo_io,0,0);



    //crear hilos de planificacion
    

    printf("Kernel iniciado y listo para recibir procesos.\n");

    //crear proceso
    // for(int i=0;i<5;i++) {
    //     pcb_t* proceso = crear_proceso();
    //     mover_a_ready(proceso);
    // }
    
    //LAS CONEXIONES A MEMORIA SON EFIMERAS. AKA: SE CREAN SOLO POR DEMANDA
    //ESTO NO SE NECESITA
    /* pthread_t hilo_memoria;
    pthread_create(&hilo_memoria,NULL, conectarconmemoria, argumentos_memoria); */
    crear_pcb(tamanio_proceso,nombre_proceso);
    
    /*pthread_t hilo_planificador_corto;
    pthread_create(&hilo_planificador_corto, NULL, planificador_corto_plazo, NULL);*/
    pthread_t hilo_planificador_largo;
    pthread_create(&hilo_planificador_largo, NULL, planificador_largo_plazo, NULL);

    argumentos_conexion* memoria = cargar_argumentos(IP_MEMORIA,kernel_log,PUERTO_MEMORIA, "", "CONEXION_MEMORIA");

    //printf("Conectando a memoria en %s:%d\n", memoria->ip, memoria->puerto);
    
    /*pthread_t hilo_dispatch;
    argumentos_conexion* dispatch = cargar_argumentos("",kernel_log,PUERTO_ESCUCHA_DISPATCH,"","conexion_dispatch_cpu");
    pthread_create(&hilo_dispatch,NULL, crear_hilo_modulo,dispatch);

    pthread_t hilo_interrupt;
    argumentos_conexion* interrupt = cargar_argumentos("",kernel_log,PUERTO_ESCUCHA_INTERRUPT,"","conexion_interrupt_cpu");
    pthread_create(&hilo_interrupt,NULL, crear_hilo_modulo,interrupt);*/

    pthread_create(&conexions_cpus,NULL, crear_conexiones_cpu,NULL);
    
    pthread_t hilo_IO;
    argumentos_conexion* IO = cargar_argumentos("",kernel_log,PUERTO_ESCUCHA_IO,"","conexion con ios");
    pthread_create(&hilo_IO, NULL, crear_hilo_modulo_io,IO);
    printf("Hilos de conexión creados y esperando conexiones...\n");
    /* pthread_join(hilo_memoria,NULL); */
    /*pthread_join(hilo_interrupt,NULL);

    pthread_join(hilo_dispatch,NULL);*/
    pthread_detach(hilo_IO);

   // signal(SIGINT, sigint_handler);

    atexit(finalizar_kernel);
    
    //free(procesos_en_ejecucion);

    
    //config_destroy(kernel_config);
    //log_destroy(kernel_log);
    
    //finalizar_kernel();

    return 0;
} 


void* crear_hilo_modulo_io(void* arg){
    argumentos_conexiones* args = (argumentos_conexiones*) arg;
    int socket_modulo = iniciar_servidor(kernel_log, args->puerto);
    while(1){
        
        
        int cocket_psota = esperar_cliente(kernel_log,socket_modulo);
        if (socket_modulo == -1) {
            log_error(args->logger, "Fallo la conexión con el modulo.");
            return NULL;
        }
        //if (socket_modulo == 0 )sleep(100);
        /*int socket_dispatch_server = iniciar_servidor(args->logger, args->puerto);
        int socket_dispatch_cliente = esperar_cliente(args->logger, socket_dispatch_server);*/
    t_paquete* paquete = recibir_paquete(cocket_psota);
    
    // === NUEVA LÓGICA IO V2 ===
    int offset = 0;
    uint32_t size_nombre=0;
    //error aca
    
    memcpy(&size_nombre, paquete->buffer->stream + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    dispositivo_io_t* dispositivo_io = malloc(sizeof(dispositivo_io_t));
    dispositivo_io->nombre = malloc(size_nombre);
    memcpy(dispositivo_io->nombre, paquete->buffer->stream + offset, size_nombre);
    offset += size_nombre;
    dispositivo_io->nombre[size_nombre - 1] = '\0';
        

        
        dispositivo_io->cola_bloqueados = list_create();
        dispositivo_io->ocupado = false;
        dispositivo_io->socket_io=cocket_psota;
        
    //zona critica
        pthread_mutex_lock(&mutex_dispositivos_io);
        list_add(dispositivos_io , dispositivo_io);
        cant_io++;
        pthread_mutex_unlock(&mutex_dispositivos_io);
    //
    pthread_t hilo_io;
    pthread_create(&hilo_io, NULL, manejo_io,dispositivo_io->socket_io);
    pthread_detach(&hilo_io);
    
    }
    //poner swich
}

void* conectarconmemoria(void* arg){ 
    argumentos_memoria* args = (argumentos_memoria*) arg;
    int socket_memoria = crear_conexion(kernel_log,args->ip, args->puerto);
    if (socket_memoria == -1) {
        log_error(args->logger, "Fallo la conexión con la memoria.");
        return (void*)EXIT_FAILURE;
    }

    log_info(args->logger, "Conectado al memoria en %s:%d", "ip_memoria", args->puerto);
    log_info(args->logger, "Memoria conectada. Esperando peticiones...");
    char* handshake = "KERNEL";
    uint32_t size = strlen(handshake) + 1;
    send(socket_memoria, &size, sizeof(uint32_t), 0);
    send(socket_memoria, handshake, size, 0);
    log_info(args->logger, "Handshake enviado con nombre: %s", "kernel");

    return NULL;
    ///poner swich case
}

void* crear_conexiones_cpu(void*){
int id=1;
    socket_serv_disp = iniciar_servidor(kernel_log, PUERTO_ESCUCHA_DISPATCH);
    socket_interrupt_server = iniciar_servidor(kernel_log, PUERTO_ESCUCHA_INTERRUPT);
    while(1){
        cpu_t* cpu_a_cargar =malloc(sizeof(cpu_t));
        cpu_a_cargar->sock_disp = esperar_cliente(kernel_log,socket_serv_disp);
        if (cpu_a_cargar->sock_disp == -1) {
            log_error(kernel_log, "Fallo la conexión con el modulo.");
            return NULL;
        }
        cpu_a_cargar->sock_interr = esperar_cliente(kernel_log,socket_interrupt_server);
        if (cpu_a_cargar->sock_interr == -1) {
            log_error(kernel_log, "Fallo la conexión con el modulo.");
            return NULL;
        }
        cpu_a_cargar->id = id;
        cpu_a_cargar->ocupado = false;
        list_add(lista_cpus,cpu_a_cargar );
        id++;        
    }
}
void sigint_handler() {
    //getchar();
    finalizar_kernel();
    exit(0);
}


void finalizar_kernel() {

    config_destroy(kernel_config);
    log_destroy(kernel_log);

    list_destroy_and_destroy_elements(cola_ready, destruir_pcb);
    list_destroy_and_destroy_elements(cola_blocked, destruir_pcb);
    list_destroy_and_destroy_elements(cola_exec, destruir_pcb);
    list_destroy_and_destroy_elements(cola_exit, destruir_pcb);
    list_destroy_and_destroy_elements(cola_susp_blocked, destruir_pcb);
    list_destroy_and_destroy_elements(cola_susp_ready, destruir_pcb);
    list_destroy_and_destroy_elements(cola_new, destruir_pcb);
    list_destroy_and_destroy_elements(lista_io_en_espera, destruir_io_request);

    for(int i = 0; i < list_size(lista_cpus); i++) {
    cpu_t* cpu = list_get(lista_cpus, i);
    close(cpu->sock_disp);
    close(cpu->sock_interr);
}
    list_destroy_and_destroy_elements(lista_cpus, free);

    sem_destroy(&sem_corto_plazo);
    sem_destroy(&sem_largo_plazo);
    sem_destroy(&nuevo_io);

    close(socket_serv_disp);
    close(socket_interrupt_server);

    pthread_mutex_destroy(&mutex_cola_new);
    pthread_mutex_destroy(&mutex_cola_ready);
    pthread_mutex_destroy(&mutex_cola_exec);
    pthread_mutex_destroy(&mutex_cola_blocked);
    pthread_mutex_destroy(&mutex_cola_exit);
    pthread_mutex_destroy(&mutex_dispositivos_io);
    pthread_mutex_destroy(&mutex_cola_susp_blocked);
    pthread_mutex_destroy(&mutex_cola_susp_ready);
    pthread_mutex_destroy(&mutex_cola_bloqueados);
    pthread_mutex_destroy(&mutex_lista_cpus);

    free(procesos_en_ejecucion);

    printf("-------------___FINALIZADO KERNEL CORRECTAMENTE____---------------------");
}