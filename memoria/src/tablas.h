#ifndef TABLAS_H
#define TABLAS_H

#include <commons/collections/list.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t frame;
    bool presente;
    bool modificado;
    bool uso;
} entrada_tabla_pag; //Entrada de tabla de paginas

typedef struct {
    t_list* entradas;
} tabla_paginas; //Tabla de paginas (lista de entradas)

typedef struct {
    t_list* tablas_nivel;
} tabla_nivel; //Nivel de jerarquia (lista tabla de paginas)

tabla_nivel* crear_tabla_nivel(int nivel, int entradas_por_tabla);
void destruir_tabla_nivel(tabla_nivel* tabla);

#endif