#ifndef CONTROL_JOYSTICK_H
#define CONTROL_JOYSTICK_H

#include <Arduino.h>

enum EstadoSistema
{
    MANUAL,
    AUTO_SELECCION,
    AUTO_GRABACION,
    AUTO_EJECUCION
};

void iniciarJoystick();
void actualizarJoystick();
bool joystickConectado();
EstadoSistema obtenerEstadoSistema();

#endif