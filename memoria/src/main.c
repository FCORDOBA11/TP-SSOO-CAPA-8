#include <utils/hello.h>

int main(int argc, char* argv[]) {
    saludar("memoria");
    
    t_log *logger = log_create("memoria.log", "MEMORIA", true, LOG_LEVEL_INFO); // Crea .log
    t_config* config = config_create("memoria.config"); //lee el .config
    
    int puerto = config_get_int_value(config, "PUERTO_MEMORIA");
    
    printf("%d", puerto);

    int servidor = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in direccion;
    direccion.sin_family = AF_INET;
    direccion.sin_addr.s_addr = INADDR_ANY;
    direccion.sin_port = htons(puerto);

    bind(servidor, (void*)&direccion, sizeof(direccion));
    listen(servidor, 10);

    log_info(logger, "Memoria escuchando en puerto %d", puerto);
   
    while(1) {
        log_info(logger, "me meti en el while %d", puerto);
        int cliente = accept(servidor, NULL, NULL);
        log_info(logger, "Nueva conexion aceptada");

        
    }

    config_destroy(config);
    log_destroy(logger);


    return 0;
}
