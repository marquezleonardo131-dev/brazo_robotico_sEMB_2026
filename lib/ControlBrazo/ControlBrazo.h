
#ifndef CONTROL_BRAZO_H
#define CONTROL_BRAZO_H

#include <Arduino.h>

enum Articulacion : uint8_t
{
    BASE = 0,
    HOMBRO,
    CODO,
    MUNECA,
    GIRO,
    PINZA,
    TOTAL_SERVOS
};

// Inicializar servos, colas y tareas
bool iniciarBrazo();

// Recibir una posicion angular
bool enviarAngulo(
    Articulacion servo,
    int angulo
);

// Recibir directamente un ancho de pulso
bool enviarPWM(
    Articulacion servo,
    int pulso
);

#endif
