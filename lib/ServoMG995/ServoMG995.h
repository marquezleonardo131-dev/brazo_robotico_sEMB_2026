
#ifndef SERVO_MG995_H
#define SERVO_MG995_H

#include <Arduino.h>
#include <ESP32Servo.h>

class ServoMG995 {

private:

    Servo servo;

    uint8_t pin;

    int anguloMin;
    int anguloMax;
    int anguloActual;

    int pulsoMin;
    int pulsoMax;

public:

    // Constructor
    ServoMG995(
        uint8_t pin,
        int anguloMin,
        int anguloMax,
        int anguloInicial,
        int pulsoMin = 1000,
        int pulsoMax = 2000
    );

    // Metodos
    void iniciar();
    void moverGrados(int grados);
    void moverPWM(int microsegundos);
    void incrementar(int grados);

    int obtenerAngulo();
    int obtenerPWM();

};

#endif
