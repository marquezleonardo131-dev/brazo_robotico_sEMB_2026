#include <Arduino.h>

#include "ControlBrazo.h"
#include "Rutinas.h"
#include "ControlJoystick.h"

static bool sistemaListo = false;

// ==========================================
// CONFIGURACION INICIAL
// ==========================================

void setup()
{
    Serial.begin(115200);

    delay(1000);

    Serial.println("============================");
    Serial.println("BRAZO ROBOTICO ESP32");
    Serial.println("FREERTOS + BLUEPAD32 + NVS");
    Serial.println("============================");

    if (!iniciarBrazo())
    {
        Serial.println("ERROR INICIANDO BRAZO");
        return;
    }

    if (!iniciarRutinas())
    {
        Serial.println("ERROR INICIANDO RUTINAS");
        return;
    }

    cargarRutinaNVS();

    Serial.println("PRUEBA DE TAREA BASE");

    enviarPWM(BASE, 1600);

    delay(2000);

    enviarPWM(BASE, 1500);

    delay(2000);
    iniciarJoystick();

    sistemaListo = true;

    Serial.println("SISTEMA INICIALIZADO");
}

// ==========================================
// BUCLE PRINCIPAL
// ==========================================

void loop()
{
    if (sistemaListo)
    {
        actualizarJoystick();
    }

    delay(1);
}