#include <utils/hello.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <commons/config.h>
#include <commons/log.h>

int main(int argc, char* argv[]) {
    
    t_log* logger = log_create("kernel.log", "KERNEL", true, LOG_LEVEL_INFO); //Crea el .log
    t_config* config = config_create("./kernel.config"); //Crea el .config
  
    
    if(logger == NULL){
        perror("ERROR - NO HAY LOGGER"); //Mensaje de error
        return 1;
    } //Verifica que el log tenga un valor    
    
    if(config == NULL){
        perror("ERROR - NO HAY CONFIG");//Mensaje de error
        return 1;
    } //Verifica que el config tenga un valor

    saludar("kernel"); //Verificacion

    return 0;

    
}
