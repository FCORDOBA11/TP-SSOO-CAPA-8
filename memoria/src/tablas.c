#include "tablas.h"
#include <stdlib.h>

//Crea una tabla de nivel de paginacion multinivel
tabla_nivel* crear_tabla_nivel(int nivel, int entradas_por_tabla){
    tabla_nivel* tabla = malloc(sizeof(tabla_nivel)); //reserva memoria para estructura pcipal
    tabla->tablas_nivel = list_create(); //crea lista vacia para guardar tablas de paginas
    for(int i = 0; i < entradas_por_tabla; i++) { 
        tabla_paginas* tabla_pag = malloc(sizeof(tabla_paginas)); //reserva memoria para tabla de paginas
        tabla_pag->entradas = list_create(); //crea lista de entradas para tabla de paginas
        list_add(tabla->tablas_nivel, tabla_pag); //agrega tabla de paginas a la lista (nivel)
    }
    return tabla; //devuelve estructura
}

//Libera la memoria asociada a una tabla de nivel
void destruir_tabla_nivel(tabla_nivel* tabla){
    for (int i = 0; i < list_size(tabla->tablas_nivel); i++) {
        tabla_paginas* tabla_pag = list_get(tabla->tablas_nivel, i); //agarra la tabla de paginas
        list_destroy_and_destroy_elements(tabla_pag->entradas, free); //la libera
        free(tabla_pag); //libera la tabla de paginas
    }
    list_destroy(tabla->tablas_nivel); //libera lista de tabla de paginas
    free(tabla); //libera estructura principal
}
