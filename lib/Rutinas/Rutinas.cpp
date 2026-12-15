
#include "Rutinas.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

// ==========================================
// CONFIGURACION
// ==========================================

static constexpr uint32_t INTERVALO_GRABACION = 100;
static constexpr uint32_t DURACION_MAXIMA = 60000;
static constexpr uint32_t MAX_MOVIMIENTOS = 602;

// ==========================================
// VARIABLES DE GRABACION
// ==========================================

static Movimiento rutina[MAX_MOVIMIENTOS];

static uint32_t cantidadMovimientos = 0;
static uint32_t tiempoInicio = 0;

static bool grabando = false;

static TaskHandle_t handleRutinas = nullptr;
static SemaphoreHandle_t mutexRutinas = nullptr;

// ==========================================
// REGISTRAR MOVIMIENTO
// ==========================================

// Debe llamarse con el mutex adquirido
static bool registrarMovimiento()
{
    if (cantidadMovimientos >= MAX_MOVIMIENTOS)
        return false;

    Movimiento movimiento;

    movimiento.tiempo = millis() - tiempoInicio;

    if (!obtenerPosicionesPWM(movimiento.pwm))
        return false;

    rutina[cantidadMovimientos] = movimiento;

    cantidadMovimientos++;

    return true;
}

// ==========================================
// TAREA DE GRABACION
// ==========================================

static void tareaRutinas(void* parametro)
{
    TickType_t tiempoAnterior = xTaskGetTickCount();

    for (;;)
    {
        vTaskDelayUntil(
            &tiempoAnterior,
            pdMS_TO_TICKS(INTERVALO_GRABACION)
        );

        xSemaphoreTake(
            mutexRutinas,
            portMAX_DELAY
        );

        bool finalizada = false;
        uint32_t total = 0;

        if (grabando)
        {
            if (!registrarMovimiento() ||
                millis() - tiempoInicio >= DURACION_MAXIMA ||
                cantidadMovimientos >= MAX_MOVIMIENTOS)
            {
                grabando = false;
                finalizada = true;
                total = cantidadMovimientos;
            }
        }

        xSemaphoreGive(mutexRutinas);

        if (finalizada)
        {
            Serial.println("GRABACION FINALIZADA");

            Serial.printf(
                "Registros almacenados: %lu\n",
                static_cast<unsigned long>(total)
            );
        }
    }
}

// ==========================================
// INICIALIZAR MODULO
// ==========================================

bool iniciarRutinas()
{
    if (handleRutinas != nullptr)
        return true;

    mutexRutinas = xSemaphoreCreateMutex();

    if (mutexRutinas == nullptr)
        return false;

    BaseType_t resultado = xTaskCreate(
        tareaRutinas,
        "RUTINAS",
        4096,
        nullptr,
        1,
        &handleRutinas
    );

    if (resultado != pdPASS)
    {
        vSemaphoreDelete(mutexRutinas);
        mutexRutinas = nullptr;
        handleRutinas = nullptr;

        return false;
    }

    Serial.println("MODULO DE RUTINAS INICIADO");

    return true;
}

// ==========================================
// INICIAR GRABACION
// ==========================================

bool iniciarGrabacion()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (grabando)
    {
        xSemaphoreGive(mutexRutinas);
        return false;
    }

    cantidadMovimientos = 0;
    tiempoInicio = millis();

    // Guardar la postura inicial
    grabando = registrarMovimiento();

    bool resultado = grabando;

    xSemaphoreGive(mutexRutinas);

    if (resultado)
    {
        Serial.println("========================");
        Serial.println("GRABACION INICIADA");
        Serial.println("Mueve el brazo normalmente");
        Serial.println("Presiona R para finalizar");
        Serial.println("========================");
    }

    return resultado;
}

// ==========================================
// DETENER GRABACION
// ==========================================

bool detenerGrabacion()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (!grabando)
    {
        xSemaphoreGive(mutexRutinas);
        return false;
    }

    // Guardar la ultima postura
    registrarMovimiento();

    grabando = false;

    uint32_t total = cantidadMovimientos;

    uint32_t duracion =
        rutina[total - 1].tiempo;

    xSemaphoreGive(mutexRutinas);

    Serial.println("========================");
    Serial.println("GRABACION FINALIZADA");

    Serial.printf(
        "Movimientos registrados: %lu\n",
        static_cast<unsigned long>(total)
    );

    Serial.printf(
        "Duracion: %.2f segundos\n",
        duracion / 1000.0
    );

    Serial.printf(
        "Memoria utilizada: %u bytes\n",
        static_cast<unsigned>(
            total * sizeof(Movimiento)
        )
    );

    Serial.println("Rutina almacenada en RAM");
    Serial.println("========================");

    return true;
}

// ==========================================
// CONSULTAR ESTADO
// ==========================================

bool estaGrabando()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    bool estado = grabando;

    xSemaphoreGive(mutexRutinas);

    return estado;
}

// ==========================================
// MOSTRAR RUTINA REGISTRADA
// ==========================================

void mostrarRutina()
{
    if (mutexRutinas == nullptr)
        return;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (grabando)
    {
        xSemaphoreGive(mutexRutinas);

        Serial.println(
            "Finaliza la grabacion primero"
        );

        return;
    }

    if (cantidadMovimientos == 0)
    {
        xSemaphoreGive(mutexRutinas);

        Serial.println("NO HAY RUTINA GRABADA");

        return;
    }

    Serial.println();
    Serial.println("RUTINA REGISTRADA");
    Serial.println(
        "Tiempo(ms),Base,Hombro,Codo,Muneca,Giro,Pinza"
    );

    for (uint32_t i = 0; i < cantidadMovimientos; i++)
    {
        Serial.printf(
            "%lu,%u,%u,%u,%u,%u,%u\n",
            static_cast<unsigned long>(rutina[i].tiempo),
            static_cast<unsigned>(rutina[i].pwm[0]),
            static_cast<unsigned>(rutina[i].pwm[1]),
            static_cast<unsigned>(rutina[i].pwm[2]),
            static_cast<unsigned>(rutina[i].pwm[3]),
            static_cast<unsigned>(rutina[i].pwm[4]),
            static_cast<unsigned>(rutina[i].pwm[5])
        );

        vTaskDelay(pdMS_TO_TICKS(10));
    }

    xSemaphoreGive(mutexRutinas);

    Serial.println("FIN DE LA RUTINA");
}
