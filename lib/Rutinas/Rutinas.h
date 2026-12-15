
#ifndef RUTINAS_H
#define RUTINAS_H

#include <Arduino.h>
#include "ControlBrazo.h"

// Estructura de cada movimiento registrado
struct Movimiento
{
    uint32_t tiempo;
    uint16_t pwm[TOTAL_SERVOS];
};

// Inicializar modulo de rutinas
bool iniciarRutinas();

// Control de grabacion
bool iniciarGrabacion();
bool detenerGrabacion();

// Consultar estado
bool estaGrabando();

// Mostrar informacion de la rutina
void mostrarRutina();

#endif
