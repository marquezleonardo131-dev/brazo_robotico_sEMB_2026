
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

// Inicializar el brazo
bool iniciarBrazo();

// Control mediante angulos
bool enviarAngulo(
    Articulacion servo,
    int angulo
);

// Control mediante PWM
bool enviarPWM(
    Articulacion servo,
    int pulso
);

// Consultar PWM individual
int obtenerPWMActual(
    Articulacion servo
);

// Consultar PWM de los seis servos
bool obtenerPosicionesPWM(
    uint16_t posiciones[TOTAL_SERVOS]
);

#endif
