
#include <Arduino.h>
#include "ControlBrazo.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// ==========================================
// SIMULACION DEL JOYSTICK
// ==========================================

void tareaJoystickSimulado(void* parametro)
{
    vTaskDelay(pdMS_TO_TICKS(3000));

    Serial.println("PRUEBA BASE");
    enviarAngulo(BASE, 65);

    vTaskDelay(pdMS_TO_TICKS(2000));

    Serial.println("PRUEBA HOMBRO");
    enviarAngulo(HOMBRO, 65);

    vTaskDelay(pdMS_TO_TICKS(2000));

    Serial.println("PRUEBA CODO");
    enviarAngulo(CODO, 55);

    vTaskDelay(pdMS_TO_TICKS(2000));

    Serial.println("PRUEBA MUNECA");
    enviarAngulo(MUNECA, 65);

    vTaskDelay(pdMS_TO_TICKS(2000));

    Serial.println("PRUEBA GIRO");
    enviarAngulo(GIRO, 55);

    vTaskDelay(pdMS_TO_TICKS(2000));

    Serial.println("PRUEBA PINZA");
    enviarAngulo(PINZA, 65);

    vTaskDelay(pdMS_TO_TICKS(2000));

    Serial.println("REGRESANDO A HOME");

    enviarAngulo(BASE, 60);
    vTaskDelay(pdMS_TO_TICKS(2000));

    enviarAngulo(HOMBRO, 60);
    vTaskDelay(pdMS_TO_TICKS(2000));

    enviarAngulo(CODO, 60);
    vTaskDelay(pdMS_TO_TICKS(2000));

    enviarAngulo(MUNECA, 60);
    vTaskDelay(pdMS_TO_TICKS(2000));

    enviarAngulo(GIRO, 60);
    vTaskDelay(pdMS_TO_TICKS(2000));

    enviarAngulo(PINZA, 60);
    vTaskDelay(pdMS_TO_TICKS(2000));

    Serial.println("PRUEBA FINALIZADA");
    Serial.println("MANTENIENDO POSICION");

    // Eliminar solamente la tarea de prueba
    vTaskDelete(nullptr);
}

void setup()
{
    Serial.begin(115200);

    Serial.println("========================");
    Serial.println("BRAZO ROBOTICO FREERTOS");
    Serial.println("========================");

    if (!iniciarBrazo())
    {
        Serial.println("ERROR AL INICIAR BRAZO");
        return;
    }

    if (xTaskCreate(
        tareaJoystickSimulado,
        "JOYSTICK_SIM",
        4096,
        nullptr,
        1,
        nullptr
    ) != pdPASS)
    {
        Serial.println("ERROR CREANDO PRUEBA");
    }
}

void loop()
{
    vTaskDelay(pdMS_TO_TICKS(1000));
}
