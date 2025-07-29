
#include "memoria.h"

int main(int argc, char* argv[]) {
    char* path_config= argv[1];
    t_log* memoria_log = inicializar_log();
    t_config* memoria_config = inicializar_config(path_config);
    inicializar_estructuras(memoria_log);
    servidor_multihilo(PUERTO_MEMORIA, memoria_log);
    
    destruir_estructuras();
    config_destroy(memoria_config);
    log_destroy(memoria_log);

    return 0;
}