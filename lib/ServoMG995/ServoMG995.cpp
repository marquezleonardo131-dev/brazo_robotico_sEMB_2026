
#include "ServoMG995.h"

// Constructor
ServoMG995::ServoMG995(
    uint8_t pin,
    int anguloMin,
    int anguloMax,
    int anguloInicial,
    int pulsoMin,
    int pulsoMax
) {
    this->pin = pin;

    this->anguloMin = constrain(anguloMin, 0, 180);
    this->anguloMax = constrain(
        anguloMax, this->anguloMin, 180
    );

    this->pulsoMin = pulsoMin;
    this->pulsoMax = pulsoMax;

    this->anguloActual = constrain(
        anguloInicial,
        this->anguloMin,
        this->anguloMax
    );
}

// Inicializacion del servo
void ServoMG995::iniciar() {

    servo.setPeriodHertz(50);

    servo.attach(pin, pulsoMin, pulsoMax);

    moverGrados(anguloActual);
}

// Movimiento mediante grados
void ServoMG995::moverGrados(int grados) {

    anguloActual = constrain(
        grados,
        anguloMin,
        anguloMax
    );

    int pwm = map(
        anguloActual,
        0, 180,
        pulsoMin, pulsoMax
    );

    servo.writeMicroseconds(pwm);
}

// Movimiento mediante PWM
void ServoMG995::moverPWM(int microsegundos) {

    microsegundos = constrain(
        microsegundos,
        pulsoMin,
        pulsoMax
    );

    int grados = map(
        microsegundos,
        pulsoMin, pulsoMax,
        0, 180
    );

    moverGrados(grados);
}

// Movimiento relativo
void ServoMG995::incrementar(int grados) {

    moverGrados(anguloActual + grados);
}

// Obtener posicion ordenada
int ServoMG995::obtenerAngulo() {

    return anguloActual;
}

// Obtener PWM ordenado
int ServoMG995::obtenerPWM() {

    return map(
        anguloActual,
        0, 180,
        pulsoMin, pulsoMax
    );
}
