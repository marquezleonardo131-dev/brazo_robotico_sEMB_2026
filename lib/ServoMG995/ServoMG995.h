
#ifndef SERVO_MG995_H
#define SERVO_MG995_H

#include <Arduino.h>
#include <ESP32Servo.h>

class ServoMG995
{
private:
    Servo servo;

    uint8_t pin;

    int anguloMin;
    int anguloMax;
    int anguloActual;

    int pulsoMin;
    int pulsoMax;
    int pulsoActual;

    bool activo = false;

    static constexpr int RANGO_MAXIMO = 120;

public:
    ServoMG995(
        uint8_t pin,
        int anguloMin,
        int anguloMax,
        int anguloInicial,
        int pulsoMin = 950,
        int pulsoMax = 2050
    );

    void iniciar();
    void detener();

    void moverGrados(int angulo);
    void moverPWM(int pulso);
    void incrementar(int incremento);

    int obtenerAngulo();
    int obtenerPWM();

    bool estaActivo();
};

#endif
