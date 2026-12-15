
#include <Arduino.h>
#include "ServoMG995.h"

// ==========================================
// OBJETOS DE LOS SERVOMOTORES
// ==========================================

// GPIO, angulo minimo, angulo maximo,
// angulo inicial, PWM minimo, PWM maximo

ServoMG995 base   (13, 0, 120, 0, 950, 2050);
ServoMG995 hombro (14, 0, 120, 0, 950, 2050);
ServoMG995 codo   (25, 0, 120, 60, 950, 2050);
ServoMG995 muneca (26, 0, 120, 60, 950, 2050);
ServoMG995 giro   (32, 0, 120, 60, 950, 2050);
ServoMG995 pinza  (33, 0, 120, 60, 950, 2050);

// Arreglo de objetos
ServoMG995* servos[] = {
    &base,
    &hombro,
    &codo,
    &muneca,
    &giro,
    &pinza
};

const char* nombres[] = {
    "BASE",
    "HOMBRO",
    "CODO",
    "MUNECA",
    "GIRO",
    "PINZA"
};

// ==========================================
// LIMITES EXPERIMENTALES DE CADA SERVO
// ==========================================

const int limitesMin[] = {
    950, 950, 950, 950, 950, 950
};

const int limitesMax[] = {
    2050, 2050, 2050, 2050, 2050, 2050
};

// ==========================================
// CONFIGURACION DE LA PRUEBA
// ==========================================

// 0 = BASE
// 1 = HOMBRO
// 2 = CODO
// 3 = MUNECA
// 4 = GIRO
// 5 = PINZA

const int SERVO_PRUEBA = 4;

const int PASO_PWM = 5;
const unsigned long INTERVALO = 100;

const int CICLOS_MAXIMOS = 2;

int pulso = 1500;
int direccion = 1;
int ciclos = 0;

bool pruebaActiva = false;

unsigned long tiempoAnterior = 0;

// ==========================================
// SIMULACION DEL JOYSTICK
// ==========================================

void simularJoystick()
{
    if (!pruebaActiva)
        return;

    unsigned long tiempoActual = millis();

    if (tiempoActual - tiempoAnterior < INTERVALO)
        return;

    tiempoAnterior = tiempoActual;

    int minimo = limitesMin[SERVO_PRUEBA];
    int maximo = limitesMax[SERVO_PRUEBA];

    pulso += PASO_PWM * direccion;

    if (pulso >= maximo)
    {
        pulso = maximo;
        direccion = -1;
    }
    else if (pulso <= minimo)
    {
        pulso = minimo;
        direccion = 1;
        ciclos++;
    }

    servos[SERVO_PRUEBA]->moverPWM(pulso);

    Serial.printf(
        "%lu ms | %s | "
        "PWM: %d us | "
        "Angulo estimado: %d grados | "
        "Ciclos: %d\n",
        tiempoActual,
        nombres[SERVO_PRUEBA],
        servos[SERVO_PRUEBA]->obtenerPWM(),
        servos[SERVO_PRUEBA]->obtenerAngulo(),
        ciclos
    );

    // Finalizar automaticamente la prueba
    if (ciclos >= CICLOS_MAXIMOS &&
        direccion == 1 &&
        pulso >= 1500)
    {
        servos[SERVO_PRUEBA]->moverPWM(1500);

        pruebaActiva = false;

        Serial.println("PRUEBA FINALIZADA");
        Serial.println("Servo en posicion central");
    }
}

// ==========================================
// CONFIGURACION INICIAL
// ==========================================

void setup()
{
    Serial.begin(115200);

    Serial.println("============================");
    Serial.println("BRAZO ROBOTICO");
    Serial.println("CARACTERIZACION INDIVIDUAL");
    Serial.println("============================");

    Serial.printf(
        "Servo seleccionado: %s\n",
        nombres[SERVO_PRUEBA]
    );

    Serial.printf(
        "PWM minimo: %d us\n",
        limitesMin[SERVO_PRUEBA]
    );

    Serial.printf(
        "PWM maximo: %d us\n",
        limitesMax[SERVO_PRUEBA]
    );

    servos[SERVO_PRUEBA]->iniciar();

    if (!servos[SERVO_PRUEBA]->estaActivo())
    {
        Serial.println("ERROR AL INICIAR SERVO");
        return;
    }

    servos[SERVO_PRUEBA]->moverPWM(1500);

    Serial.println("Iniciando en 3 segundos...");

    delay(3000);

    tiempoAnterior = millis();
    pruebaActiva = true;
}

// ==========================================
// PROGRAMA PRINCIPAL
// ==========================================

void loop()
{
    simularJoystick();
}
