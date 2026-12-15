
#include "ServoMG995.h"

ServoMG995::ServoMG995(
    uint8_t pin,
    int anguloMin,
    int anguloMax,
    int anguloInicial,
    int pulsoMin,
    int pulsoMax
)
{
    this->pin = pin;

    this->anguloMin = constrain(
        anguloMin, 0, RANGO_MAXIMO
    );

    this->anguloMax = constrain(
        anguloMax,
        this->anguloMin,
        RANGO_MAXIMO
    );

    this->pulsoMin = pulsoMin;
    this->pulsoMax = pulsoMax;

    this->anguloActual = constrain(
        anguloInicial,
        this->anguloMin,
        this->anguloMax
    );

    this->pulsoActual = map(
        anguloActual,
        0,
        RANGO_MAXIMO,
        pulsoMin,
        pulsoMax
    );
}

void ServoMG995::iniciar()
{
    if (activo)
        return;

    servo.setPeriodHertz(50);

    servo.attach(pin, pulsoMin, pulsoMax);

    activo = servo.attached();

    if (activo)
        moverPWM(pulsoActual);
}

void ServoMG995::detener()
{
    if (activo)
    {
        servo.detach();
        activo = false;
    }
}

void ServoMG995::moverGrados(int angulo)
{
    if (!activo)
        return;

    angulo = constrain(
        angulo,
        anguloMin,
        anguloMax
    );

    int pulso = map(
        angulo,
        0,
        RANGO_MAXIMO,
        pulsoMin,
        pulsoMax
    );

    moverPWM(pulso);
}

void ServoMG995::moverPWM(int pulso)
{
    if (!activo)
        return;

    int limiteMin = map(
        anguloMin,
        0,
        RANGO_MAXIMO,
        pulsoMin,
        pulsoMax
    );

    int limiteMax = map(
        anguloMax,
        0,
        RANGO_MAXIMO,
        pulsoMin,
        pulsoMax
    );

    pulsoActual = constrain(
        pulso,
        limiteMin,
        limiteMax
    );

    // Control directo mediante PWM
    servo.writeMicroseconds(pulsoActual);

    // Estimacion angular
    anguloActual = map(
        pulsoActual,
        pulsoMin,
        pulsoMax,
        0,
        RANGO_MAXIMO
    );
}

void ServoMG995::incrementar(int incremento)
{
    moverGrados(anguloActual + incremento);
}

int ServoMG995::obtenerAngulo()
{
    return anguloActual;
}

int ServoMG995::obtenerPWM()
{
    return pulsoActual;
}

bool ServoMG995::estaActivo()
{
    return activo;
}
