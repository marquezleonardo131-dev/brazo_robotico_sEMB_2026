#ifndef SERVO_MG995_H
#define SERVO_MG995_H

#include <Arduino.h>
#include "driver/ledc.h"

class ServoMG995
{
private:
    uint8_t pin;

    ledc_channel_t canal;

    int anguloMin;
    int anguloMax;
    int anguloActual;

    int pulsoMin;
    int pulsoMax;
    int pulsoActual;

    bool activo = false;

    static constexpr int RANGO_MAXIMO = 120;

    static constexpr uint32_t FRECUENCIA_PWM = 50;
    static constexpr uint32_t PERIODO_US = 20000;
    static constexpr uint32_t RESOLUCION_BITS = 16;

    static constexpr ledc_mode_t MODO_PWM =
        LEDC_LOW_SPEED_MODE;

    static constexpr ledc_timer_t TIMER_PWM =
        LEDC_TIMER_0;

    static bool timerInicializado;

    bool configurarTimer();

    uint32_t convertirDuty(int pulso);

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