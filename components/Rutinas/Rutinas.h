
#ifndef RUTINAS_H
#define RUTINAS_H

#include <Arduino.h>
#include "ControlBrazo.h"

struct Movimiento
{
    uint32_t tiempo;
    uint16_t pwm[TOTAL_SERVOS];
};

// Inicializacion
bool iniciarRutinas();

// Grabacion
bool iniciarGrabacion();
bool detenerGrabacion();
bool estaGrabando();

// Reproduccion
bool reproducirRutina();
bool cancelarReproduccion();
bool estaReproduciendo();

// Consultar rutina
void mostrarRutina();

// Almacenamiento no volatil NVS
bool guardarRutinaNVS();
bool cargarRutinaNVS();
#endif
